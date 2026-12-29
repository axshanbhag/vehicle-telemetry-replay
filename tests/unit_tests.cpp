#include <initializer_list>
#include <sstream>
#include <string>

#include "can_frame.hpp"
#include "check.hpp"
#include "fault_monitor.hpp"
#include "message_source.hpp"
#include "parser.hpp"
#include "replay.hpp"
#include "speed_history.hpp"

namespace {

void test_parse_accepts_valid_rows() {
    const auto reading = parse("7,70,14,-5");
    CHECK(reading.has_value());
    if (reading) {
        CHECK(reading->time == 7);
        CHECK(reading->speed == 70);
        CHECK(reading->charge == 14);
        CHECK(reading->temperature == -5);
    }
    CHECK(parse("7,70,14,61\r").has_value());
}

void test_parse_checks_range_edges() {
    CHECK(parse("0,0,0,-50").has_value());
    CHECK(parse("2147483647,300,100,200").has_value());
    CHECK(!parse("-1,0,0,0"));
    CHECK(!parse("0,-1,0,0"));
    CHECK(!parse("0,301,0,0"));
    CHECK(!parse("0,0,-1,0"));
    CHECK(!parse("0,0,101,0"));
    CHECK(!parse("0,0,0,-51"));
    CHECK(!parse("0,0,0,201"));
}

void test_parse_rejects_malformed_rows() {
    for (const char* row : {"", "\r", ",,,", "1,2,3", "1,2,3,", "1,2,3,4,", "1,2,3,4,5",
                            "1,,3,4", "1, 2,3,4", "1,2,3,4 ", "1,2.5,3,4", "1,+2,3,4",
                            "1,2,3,4\r\r", "2147483648,2,3,4", "a,2,3,4"}) {
        if (parse(row)) {
            ++failures;
            std::cerr << "parse accepted malformed row: " << row << '\n';
        }
    }
}

void test_speed_history_averages_a_partial_window() {
    SpeedHistory history;
    CHECK(history.add(10) == 10.0);
    CHECK(history.add(20) == 15.0);
    CHECK(history.add(0) == 10.0);
}

void test_speed_history_replaces_the_oldest() {
    SpeedHistory history;
    for (int speed : {10, 20, 30, 40}) history.add(speed);
    CHECK(history.add(50) == 30.0);
    CHECK(history.add(60) == 40.0);  // 10 leaves
    double mean = 0;
    for (int i = 0; i < 12; ++i) mean = history.add(7);  // wraps more than twice
    CHECK(mean == 7.0);
}

void test_fault_on_high_values() {
    using Event = Fault::Event;
    Fault fault{60, 55};
    CHECK(fault.update(59) == Event::none);
    CHECK(fault.update(60) == Event::started);
    CHECK(fault.update(200) == Event::none);
    CHECK(fault.update(56) == Event::none);
    CHECK(fault.update(55) == Event::cleared);
    CHECK(fault.update(59) == Event::none);
    CHECK(fault.update(61) == Event::started);
}

void test_fault_on_low_values() {
    using Event = Fault::Event;
    Fault fault{15, 20};
    CHECK(fault.update(16) == Event::none);
    CHECK(fault.update(15) == Event::started);
    CHECK(fault.update(0) == Event::none);
    CHECK(fault.update(19) == Event::none);
    CHECK(fault.update(20) == Event::cleared);
    CHECK(fault.update(16) == Event::none);
}

void test_monitor_tracks_faults_independently() {
    FaultMonitor monitor;
    std::ostringstream output;
    monitor.update({0, 0, 15, 60}, output);
    monitor.update({1, 0, 15, 55}, output);
    monitor.update({2, 0, 20, 60}, output);
    CHECK(output.str() ==
          "t=0: high temperature started\n"
          "t=0: low charge started\n"
          "t=1: high temperature cleared\n"
          "t=2: high temperature started\n"
          "t=2: low charge cleared\n");
    CHECK(monitor.alerts() == 3);
}

std::string bytes(std::initializer_list<int> values) {
    std::string result;
    for (int value : values) result.push_back(static_cast<char>(value));
    return result;
}

FrameStatus read_status(const std::string& log) {
    std::istringstream input(log);
    CanFrame frame;
    return read_frame(input, frame);
}

// time 0x01020304, speed 300 (100101100), charge 85 (1010101), temperature -10
const std::string status_frame =
    bytes({0x01, 0x20, 7, 0x01, 0x02, 0x03, 0x04, 0x96, 0x55, 40});

void test_frame_byte_order_and_bit_fields() {
    std::istringstream input(status_frame);
    CanFrame frame;
    CHECK(read_frame(input, frame) == FrameStatus::ok);
    CHECK(frame.id == 0x120);  // 0x2001 if the ID bytes were swapped
    CHECK(frame.length == 7);
    const auto reading = decode_vehicle_status(frame);
    CHECK(reading.has_value());
    if (reading) {
        CHECK(reading->time == 0x01020304);
        CHECK(reading->speed == 300);
        CHECK(reading->charge == 85);
        CHECK(reading->temperature == -10);
    }
    CHECK(read_frame(input, frame) == FrameStatus::end);
}

void test_frame_bytes_above_127_are_not_sign_extended() {
    std::istringstream input(bytes({0x01, 0x20, 7, 0x00, 0x80, 0xFF, 0xFE, 0x00, 0x80 | 50, 250}));
    CanFrame frame;
    CHECK(read_frame(input, frame) == FrameStatus::ok);
    const auto reading = decode_vehicle_status(frame);
    CHECK(reading.has_value());
    if (reading) {
        CHECK(reading->time == 0x0080FFFE);
        CHECK(reading->speed == 1);
        CHECK(reading->charge == 50);
        CHECK(reading->temperature == 200);
    }
}

void test_frame_truncated_at_every_byte() {
    CHECK(read_status("") == FrameStatus::end);
    for (std::size_t size = 1; size < status_frame.size(); ++size) {
        const auto expected = size < 3 ? FrameStatus::truncated_header : FrameStatus::truncated_data;
        CHECK(read_status(status_frame.substr(0, size)) == expected);
    }
}

void test_frame_header_limits() {
    CHECK(read_status(bytes({0x07, 0xFF, 0})) == FrameStatus::ok);
    CHECK(read_status(bytes({0x08, 0x00, 0})) == FrameStatus::bad_id);
    CHECK(read_status(bytes({0x01, 0x20, 8, 1, 2, 3, 4, 5, 6, 7, 8})) == FrameStatus::ok);
    CHECK(read_status(bytes({0x01, 0x20, 9, 1, 2, 3, 4, 5, 6, 7, 8, 9})) == FrameStatus::bad_length);
}

void test_decode_rejects_bad_payloads() {
    const CanFrame good{0x120, 7, {0, 0, 0, 1, 0x05, 50, 75}};
    CHECK(decode_vehicle_status(good).has_value());
    const auto changed = [&](std::size_t index, int value) {
        CanFrame frame = good;
        frame.data[index] = static_cast<std::uint8_t>(value);
        return decode_vehicle_status(frame).has_value();
    };
    CHECK(!changed(0, 0x80));  // time over INT_MAX
    CHECK(!changed(4, 0xFF));  // speed over 300
    CHECK(!changed(5, 101));   // charge over 100
    CHECK(!changed(6, 251));   // temperature over 200
    CanFrame frame = good;
    frame.id = 0x121;
    CHECK(!decode_vehicle_status(frame));
    frame = good;
    frame.length = 6;
    CHECK(!decode_vehicle_status(frame));
}

void test_replay_skips_unknown_ids_and_continues_after_a_bad_payload() {
    const std::string log =
        bytes({0x01, 0x20, 7, 0, 0, 0, 1, 0x05, 50, 75}) +   // 10 km/h, 50%, 25 C
        bytes({0x03, 0x00, 3, 0x01, 0x20, 7}) +              // unknown ID; data resembles a header
        bytes({0x03, 0x01, 0}) +                             // unknown ID, no data
        bytes({0x01, 0x20, 1, 0}) +                          // known ID, wrong length
        bytes({0x01, 0x20, 7, 0, 0, 0, 2, 0x0A, 50, 110});   // 20 km/h, 50%, 60 C
    std::istringstream input(log);
    std::ostringstream output;
    CanSource source(input);
    CHECK(replay(source, output) == 0);
    CHECK(output.str() ==
          "frame 4: invalid reading\n"
          "t=2: high temperature started\n"
          "accepted=2 rejected=1 gaps=0 alerts=1 unknown=2 recent_speed_kph=15.0\n");
}

void test_replay_summarizes_frames_before_the_damage() {
    std::istringstream input(status_frame + status_frame.substr(0, 5));
    std::ostringstream output;
    CanSource source(input);
    CHECK(replay(source, output) == 2);
    CHECK(output.str() ==
          "frame 2: truncated data\n"
          "accepted=1 rejected=1 gaps=0 alerts=0 recent_speed_kph=300.0\n");
}

}  // namespace

int main() {
    test_parse_accepts_valid_rows();
    test_parse_checks_range_edges();
    test_parse_rejects_malformed_rows();
    test_speed_history_averages_a_partial_window();
    test_speed_history_replaces_the_oldest();
    test_fault_on_high_values();
    test_fault_on_low_values();
    test_monitor_tracks_faults_independently();
    test_frame_byte_order_and_bit_fields();
    test_frame_bytes_above_127_are_not_sign_extended();
    test_frame_truncated_at_every_byte();
    test_frame_header_limits();
    test_decode_rejects_bad_payloads();
    test_replay_skips_unknown_ids_and_continues_after_a_bad_payload();
    test_replay_summarizes_frames_before_the_damage();
    if (failures == 0) std::cout << "all unit tests passed\n";
    return failures == 0 ? 0 : 1;
}

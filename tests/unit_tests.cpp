#include <sstream>

#include "check.hpp"
#include "fault_monitor.hpp"
#include "parser.hpp"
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
    if (failures == 0) std::cout << "all unit tests passed\n";
    return failures == 0 ? 0 : 1;
}

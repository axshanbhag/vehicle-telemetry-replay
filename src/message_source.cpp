#include "message_source.hpp"

#include <istream>
#include <string>

#include "can_frame.hpp"
#include "parser.hpp"

std::optional<Message> CsvSource::next() {
    if (done) return std::nullopt;
    std::string line;
    if (row == 0) {
        ++row;
        if (!std::getline(input, line) ||
            (line != "time_s,speed_kph,charge_pct,temp_c" &&
             line != "time_s,speed_kph,charge_pct,temp_c\r")) {
            done = true;
            return Message{Message::Kind::failed, row, {}, "Invalid or missing CSV header"};
        }
    }
    if (!std::getline(input, line)) {
        done = true;
        if (!input.bad()) return std::nullopt;
        return Message{Message::Kind::failed, row, {}, "Could not read complete input"};
    }
    ++row;
    const auto reading = parse(line);
    if (!reading) return Message{Message::Kind::invalid, row};
    return Message{Message::Kind::reading, row, *reading};
}

std::optional<Message> CanSource::next() {
    if (done) return std::nullopt;
    CanFrame frame;
    const auto status = read_frame(input, frame);
    ++frame_number;
    const auto stop = [&](Message::Kind kind, const char* error) {
        done = true;
        return Message{kind, frame_number, {}, error};
    };
    switch (status) {
        case FrameStatus::ok: break;
        case FrameStatus::end: done = true; return std::nullopt;
        case FrameStatus::truncated_header: return stop(Message::Kind::corrupt, "truncated header");
        case FrameStatus::truncated_data: return stop(Message::Kind::corrupt, "truncated data");
        case FrameStatus::bad_id: return stop(Message::Kind::corrupt, "ID is over 11 bits");
        case FrameStatus::bad_length: return stop(Message::Kind::corrupt, "length is over 8 bytes");
        case FrameStatus::read_error:
            return stop(Message::Kind::failed, "Could not read complete input");
    }
    if (frame.id != vehicle_status_id) return Message{Message::Kind::unknown, frame_number};
    const auto reading = decode_vehicle_status(frame);
    if (!reading) return Message{Message::Kind::invalid, frame_number};
    return Message{Message::Kind::reading, frame_number, *reading};
}

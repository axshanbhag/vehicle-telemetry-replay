#pragma once

#include <cstddef>
#include <iosfwd>
#include <optional>

#include "reading.hpp"

// One item from a log, in the order it was read.
struct Message {
    enum class Kind {
        reading,  // a valid reading
        invalid,  // one bad record; the next record is still readable
        unknown,  // a well-formed frame with an ID this tool does not decode
        corrupt,  // the rest of the log cannot be located; always the last message
        failed,   // the log is unusable; always the last message
    };
    Kind kind = Kind::invalid;
    std::size_t number = 0;   // row or frame number, counted from 1
    Reading reading{};        // set for Kind::reading
    const char* error = "";   // set for Kind::corrupt and Kind::failed
};

class MessageSource {
public:
    virtual ~MessageSource() = default;
    virtual const char* record_name() const = 0;
    // Returns the next message, or nullopt at the end of the log.
    virtual std::optional<Message> next() = 0;
};

class CsvSource : public MessageSource {
    std::istream& input;
    std::size_t row = 0;
    bool done = false;
public:
    explicit CsvSource(std::istream& csv) : input(csv) {}
    const char* record_name() const override { return "row"; }
    std::optional<Message> next() override;
};

class CanSource : public MessageSource {
    std::istream& input;
    std::size_t frame_number = 0;
    bool done = false;
public:
    explicit CanSource(std::istream& log) : input(log) {}
    const char* record_name() const override { return "frame"; }
    std::optional<Message> next() override;
};

#pragma once

#include <array>
#include <cstdint>
#include <iosfwd>
#include <optional>

#include "reading.hpp"

// One logged frame, modeled on classic CAN: an 11-bit ID and up to 8 data bytes.
struct CanFrame {
    std::uint16_t id = 0;
    std::uint8_t length = 0;
    std::array<std::uint8_t, 8> data{};
};

enum class FrameStatus {
    ok,
    end,               // clean end of the log, on a frame boundary
    truncated_header,
    truncated_data,
    bad_id,            // bits above the 11-bit ID are set
    bad_length,        // more than 8 data bytes
    read_error,
};

// Reads one frame: ID (2 bytes, big-endian), length (1 byte), then the data bytes.
// The format has no sync marker, so after any status but ok the stream position is
// not a known frame boundary and the caller must stop.
FrameStatus read_frame(std::istream& input, CanFrame& frame);

constexpr std::uint16_t vehicle_status_id = 0x120;
constexpr std::uint8_t vehicle_status_length = 7;

// Decodes a vehicle status frame. Multi-byte fields are big-endian:
//   bytes 0-3  time, seconds
//   bytes 4-5  speed in the upper 9 bits (km/h), charge in the lower 7 bits (%)
//   byte  6    temperature + 50 (degrees C)
// Returns nullopt for the wrong ID or length, or an out-of-range value.
std::optional<Reading> decode_vehicle_status(const CanFrame& frame);

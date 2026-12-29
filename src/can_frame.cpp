#include "can_frame.hpp"

#include <istream>
#include <limits>

namespace {

// istream works in char, which may be signed, so bytes are converted before shifting.
template <std::size_t N>
std::streamsize read_bytes(std::istream& input, std::array<std::uint8_t, N>& bytes,
                           std::size_t count) {
    std::array<char, N> buffer{};
    input.read(buffer.data(), static_cast<std::streamsize>(count));
    for (std::size_t i = 0; i < N; ++i) bytes[i] = static_cast<std::uint8_t>(buffer[i]);
    return input.gcount();
}

}  // namespace

FrameStatus read_frame(std::istream& input, CanFrame& frame) {
    std::array<std::uint8_t, 3> header{};
    const auto header_bytes = read_bytes(input, header, header.size());
    if (input.bad()) return FrameStatus::read_error;
    if (header_bytes == 0) return FrameStatus::end;
    if (header_bytes < 3) return FrameStatus::truncated_header;

    frame.id = static_cast<std::uint16_t>(header[0] << 8 | header[1]);
    frame.length = header[2];
    if ((frame.id & ~0x7FF) != 0) return FrameStatus::bad_id;
    if (frame.length > frame.data.size()) return FrameStatus::bad_length;

    const auto data_bytes = read_bytes(input, frame.data, frame.length);
    if (input.bad()) return FrameStatus::read_error;
    if (data_bytes < frame.length) return FrameStatus::truncated_data;
    return FrameStatus::ok;
}

std::optional<Reading> decode_vehicle_status(const CanFrame& frame) {
    if (frame.id != vehicle_status_id || frame.length != vehicle_status_length) {
        return std::nullopt;
    }
    const auto& data = frame.data;
    // Widen before shifting: data[0] << 24 on a promoted int could overflow.
    const std::uint32_t time = std::uint32_t{data[0]} << 24 | std::uint32_t{data[1]} << 16 |
                               std::uint32_t{data[2]} << 8 | std::uint32_t{data[3]};
    if (time > static_cast<std::uint32_t>(std::numeric_limits<int>::max())) return std::nullopt;

    const unsigned packed = unsigned{data[4]} << 8 | data[5];
    Reading reading{};
    reading.time = static_cast<int>(time);
    reading.speed = static_cast<int>(packed >> 7);
    reading.charge = static_cast<int>(packed & 0x7F);
    reading.temperature = int{data[6]} - 50;
    if (!is_valid(reading)) return std::nullopt;
    return reading;
}

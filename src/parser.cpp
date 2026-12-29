#include "parser.hpp"

#include <charconv>
#include <system_error>

std::optional<Reading> parse(std::string_view line) {
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    Reading result{};
    for (int* field : {&result.time, &result.speed, &result.charge, &result.temperature}) {
        const auto comma = line.find(',');
        const auto token = line.substr(0, comma);
        if (token.empty() || ((field == &result.temperature) != (comma == line.npos))) {
            return std::nullopt;
        }
        const auto end = token.data() + token.size();
        const auto [position, error] = std::from_chars(token.data(), end, *field);
        if (error != std::errc{} || position != end) return std::nullopt;
        if (comma != line.npos) line.remove_prefix(comma + 1);
    }
    if (!is_valid(result)) return std::nullopt;
    return result;
}

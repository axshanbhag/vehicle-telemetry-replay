#pragma once

#include <optional>
#include <string_view>

#include "reading.hpp"

// Parses one "time_s,speed_kph,charge_pct,temp_c" row, with or without a trailing '\r'.
// Returns nullopt for a malformed or out-of-range row.
std::optional<Reading> parse(std::string_view line);

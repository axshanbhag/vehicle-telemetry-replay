#pragma once

#include <array>
#include <cstddef>

// Mean of the last five speeds, in constant time and fixed memory.
class SpeedHistory {
    std::array<int, 5> speeds{};
    std::size_t next = 0, count = 0;
    int sum = 0;
public:
    // Adds a speed, replacing the oldest once full, and returns the new mean.
    double add(int speed);
};

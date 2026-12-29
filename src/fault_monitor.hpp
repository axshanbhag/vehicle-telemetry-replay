#pragma once

#include <cstddef>
#include <iosfwd>

#include "reading.hpp"

// Separate start and clear thresholds (hysteresis) stop a reading that hovers
// around one value from raising a new alert on every sample.
class Fault {
    int start, clear;
    bool active = false;
public:
    enum class Event { none, started, cleared };

    // A fault with start > clear trips on high values; start < clear trips on low ones.
    constexpr Fault(int start_at, int clear_at) : start(start_at), clear(clear_at) {}

    Event update(int value);
};

// Tracks every fault for one vehicle and writes a line when one starts or clears.
class FaultMonitor {
    Fault temperature{60, 55}, charge{15, 20};
    std::size_t alert_count = 0;

    void report(Fault::Event event, int time, const char* name, std::ostream& output);
public:
    void update(const Reading& reading, std::ostream& output);
    std::size_t alerts() const { return alert_count; }
};

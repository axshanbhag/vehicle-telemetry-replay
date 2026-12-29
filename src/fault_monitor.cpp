#include "fault_monitor.hpp"

#include <ostream>

Fault::Event Fault::update(int value) {
    const bool trips_high = start > clear;
    const int limit = active ? clear : start;
    // Starting a high fault and clearing a low fault both mean rising to the limit.
    const bool reached = trips_high != active ? value >= limit : value <= limit;
    if (!reached) return Event::none;
    active = !active;
    return active ? Event::started : Event::cleared;
}

void FaultMonitor::report(Fault::Event event, int time, const char* name, std::ostream& output) {
    if (event == Fault::Event::none) return;
    const bool started = event == Fault::Event::started;
    if (started) ++alert_count;
    output << "t=" << time << ": " << name << (started ? " started\n" : " cleared\n");
}

void FaultMonitor::update(const Reading& reading, std::ostream& output) {
    report(temperature.update(reading.temperature), reading.time, "high temperature", output);
    report(charge.update(reading.charge), reading.time, "low charge", output);
}

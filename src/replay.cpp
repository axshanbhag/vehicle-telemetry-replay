#include "replay.hpp"

#include <cstddef>
#include <iomanip>
#include <optional>
#include <ostream>

#include "fault_monitor.hpp"
#include "speed_history.hpp"

int replay(MessageSource& source, std::ostream& output) {
    SpeedHistory history;
    FaultMonitor faults;
    std::optional<int> last;
    std::size_t accepted = 0, rejected = 0, unknown = 0, gaps = 0;
    double mean = 0;
    bool corrupt = false;

    while (const auto message = source.next()) {
        const auto reject = [&](const char* reason) {
            ++rejected;
            output << source.record_name() << ' ' << message->number << ": " << reason << '\n';
        };
        switch (message->kind) {
            case Message::Kind::reading: break;
            case Message::Kind::invalid: reject("invalid reading"); continue;
            case Message::Kind::unknown: ++unknown; continue;
            case Message::Kind::corrupt: reject(message->error); corrupt = true; continue;
            case Message::Kind::failed: output << message->error << '\n'; return 2;
        }
        const Reading& sample = message->reading;
        if (last && sample.time <= *last) {
            reject("non-increasing timestamp");
            continue;
        }
        if (last && sample.time - *last > 1) {
            ++gaps;
            output << "t=" << sample.time << ": missing samples=" << sample.time - *last - 1 << '\n';
        }
        last = sample.time;
        ++accepted;
        mean = history.add(sample.speed);
        faults.update(sample, output);
    }

    output << "accepted=" << accepted << " rejected=" << rejected
           << " gaps=" << gaps << " alerts=" << faults.alerts();
    if (unknown) output << " unknown=" << unknown;
    if (accepted) output << " recent_speed_kph=" << std::fixed << std::setprecision(1) << mean;
    output << '\n';
    return accepted && !corrupt ? 0 : 2;
}

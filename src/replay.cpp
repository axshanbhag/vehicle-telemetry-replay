#include "replay.hpp"

#include <cstddef>
#include <iomanip>
#include <istream>
#include <optional>
#include <ostream>
#include <string>

#include "fault_monitor.hpp"
#include "parser.hpp"
#include "speed_history.hpp"

int replay(std::istream& input, std::ostream& output) {
    std::string line;
    if (!std::getline(input, line) ||
        (line != "time_s,speed_kph,charge_pct,temp_c" &&
         line != "time_s,speed_kph,charge_pct,temp_c\r")) {
        output << "Invalid or missing CSV header\n";
        return 2;
    }
    SpeedHistory history;
    std::optional<int> last;
    std::size_t accepted = 0, rejected = 0, gaps = 0, row = 1;
    double mean = 0;
    FaultMonitor faults;
    while (std::getline(input, line)) {
        ++row;
        const auto sample = parse(line);
        if (!sample || (last && sample->time <= *last)) {
            ++rejected;
            output << "row " << row << (sample ? ": non-increasing timestamp\n" : ": invalid reading\n");
            continue;
        }
        if (last && sample->time - *last > 1) {
            ++gaps;
            output << "t=" << sample->time << ": missing samples=" << sample->time - *last - 1 << '\n';
        }
        last = sample->time;
        ++accepted;
        mean = history.add(sample->speed);
        faults.update(*sample, output);
    }
    if (input.bad()) {
        output << "Could not read complete input\n";
        return 2;
    }
    output << "accepted=" << accepted << " rejected=" << rejected
           << " gaps=" << gaps << " alerts=" << faults.alerts();
    if (accepted) output << " recent_speed_kph=" << std::fixed << std::setprecision(1) << mean;
    output << '\n';
    return accepted ? 0 : 2;
}

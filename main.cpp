#include <array>
#include <charconv>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>

struct Reading {
    int time, speed, charge, temperature;
};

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
    if (result.time < 0 || result.speed < 0 || result.speed > 300 ||
        result.charge < 0 || result.charge > 100 ||
        result.temperature < -50 || result.temperature > 200) {
        return std::nullopt;
    }
    return result;
}

class SpeedHistory {
    std::array<int, 5> speeds{};
    std::size_t next = 0, count = 0;
    int sum = 0;
public:
    double add(int speed) {
        sum += speed - speeds[next];
        speeds[next] = speed;
        next = (next + 1) % speeds.size();
        if (count < speeds.size()) ++count;
        return static_cast<double>(sum) / count;
    }
};

// Separate start and clear thresholds (hysteresis) stop a reading that hovers
// around one value from raising a new alert on every sample.
class Fault {
    int start, clear;
    bool active = false;
public:
    enum class Event { none, started, cleared };

    // A fault with start > clear trips on high values; start < clear trips on low ones.
    constexpr Fault(int start_at, int clear_at) : start(start_at), clear(clear_at) {}

    Event update(int value) {
        const bool trips_high = start > clear;
        const int limit = active ? clear : start;
        // Starting a high fault and clearing a low fault both mean rising to the limit.
        const bool reached = trips_high != active ? value >= limit : value <= limit;
        if (!reached) return Event::none;
        active = !active;
        return active ? Event::started : Event::cleared;
    }
};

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
    std::size_t accepted = 0, rejected = 0, alerts = 0, gaps = 0, row = 1;
    double mean = 0;
    Fault temperature{60, 55}, charge{15, 20};
    const auto report = [&](Fault::Event event, int time, const char* name) {
        if (event == Fault::Event::none) return;
        const bool started = event == Fault::Event::started;
        if (started) ++alerts;
        output << "t=" << time << ": " << name << (started ? " started\n" : " cleared\n");
    };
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
        report(temperature.update(sample->temperature), sample->time, "high temperature");
        report(charge.update(sample->charge), sample->time, "low charge");
    }
    if (input.bad()) {
        output << "Could not read complete input\n";
        return 2;
    }
    output << "accepted=" << accepted << " rejected=" << rejected
           << " gaps=" << gaps << " alerts=" << alerts;
    if (accepted) output << " recent_speed_kph=" << std::fixed << std::setprecision(1) << mean;
    output << '\n';
    return accepted ? 0 : 2;
}

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Usage: telemetry LOG.csv\n";
        return 2;
    }
    std::ifstream input(argv[1]);
    if (!input) {
        std::cerr << "Could not open " << argv[1] << '\n';
        return 2;
    }
    return replay(input, std::cout);
}

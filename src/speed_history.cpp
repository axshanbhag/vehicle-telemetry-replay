#include "speed_history.hpp"

double SpeedHistory::add(int speed) {
    sum += speed - speeds[next];
    speeds[next] = speed;
    next = (next + 1) % speeds.size();
    if (count < speeds.size()) ++count;
    return static_cast<double>(sum) / count;
}

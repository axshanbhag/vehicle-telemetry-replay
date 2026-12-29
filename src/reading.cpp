#include "reading.hpp"

bool is_valid(const Reading& reading) {
    return reading.time >= 0 &&
           reading.speed >= 0 && reading.speed <= 300 &&
           reading.charge >= 0 && reading.charge <= 100 &&
           reading.temperature >= -50 && reading.temperature <= 200;
}

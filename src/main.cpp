#include <fstream>
#include <iostream>

#include "replay.hpp"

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

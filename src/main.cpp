#include <fstream>
#include <iostream>
#include <string_view>

#include "message_source.hpp"
#include "threaded_replay.hpp"

int main(int argc, char** argv) {
    const bool can = argc == 3 && std::string_view(argv[1]) == "--can";
    if (argc != 2 && !can) {
        std::cerr << "Usage: telemetry LOG.csv\n       telemetry --can LOG.bin\n";
        return 2;
    }
    const char* path = argv[argc - 1];
    std::ifstream input(path, can ? std::ios::binary : std::ios::in);
    if (!input) {
        std::cerr << "Could not open " << path << '\n';
        return 2;
    }
    if (can) {
        CanSource source(input);
        return threaded_replay(source, std::cout);
    }
    CsvSource source(input);
    return threaded_replay(source, std::cout);
}

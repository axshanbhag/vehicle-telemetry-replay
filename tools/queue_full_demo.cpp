// Shows what each full-queue policy costs when processing is slower than the input.
// 200 messages are due 1 ms apart, processing takes 2 ms, and the queue holds 8.
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <thread>

#include "bounded_queue.hpp"

namespace {

using Clock = std::chrono::steady_clock;
using std::chrono::milliseconds;

double to_ms(Clock::duration duration) {
    return std::chrono::duration<double, std::milli>(duration).count();
}

void run(const char* name, bool drop_when_full) {
    constexpr int total = 200;
    BoundedQueue<int> queue(8);
    const auto start = Clock::now();
    const auto due = [&](int number) { return start + milliseconds(number); };

    int dropped = 0;
    Clock::duration reader_late{};
    std::thread reader([&] {
        for (int i = 0; i < total; ++i) {
            std::this_thread::sleep_until(due(i));
            reader_late = std::max(reader_late, Clock::now() - due(i));
            if (!drop_when_full) {
                queue.push(i);
            } else if (!queue.try_push(i)) {
                ++dropped;
            }
        }
        queue.close();
    });

    int processed = 0;
    Clock::duration oldest{};
    while (const auto number = queue.pop()) {
        oldest = std::max(oldest, Clock::now() - due(*number));
        std::this_thread::sleep_for(milliseconds(2));
        ++processed;
    }
    reader.join();
    std::cout << std::fixed << std::setprecision(0) << name << ": processed=" << processed
              << " dropped=" << dropped << " full_waits=" << queue.full_waits()
              << " reader_max_late_ms=" << to_ms(reader_late)
              << " oldest_message_ms=" << to_ms(oldest) << '\n';
}

}  // namespace

int main() {
    run("wait when full", false);
    run("drop when full", true);
}

#include <atomic>
#include <sstream>
#include <stdexcept>
#include <streambuf>
#include <string>
#include <thread>

#include "bounded_queue.hpp"
#include "check.hpp"
#include "message_source.hpp"
#include "replay.hpp"
#include "threaded_replay.hpp"

namespace {

void test_order_is_kept_when_storage_wraps() {
    BoundedQueue<int> queue(3);
    int next_in = 0, next_out = 0;
    for (int round = 0; round < 5; ++round) {
        CHECK(queue.push(next_in++));
        CHECK(queue.push(next_in++));
        CHECK(queue.pop() == next_out++);
        CHECK(queue.pop() == next_out++);
    }
}

void test_try_push_refuses_when_full_and_keeps_contents() {
    BoundedQueue<int> queue(2);
    CHECK(queue.try_push(1));
    CHECK(queue.try_push(2));
    CHECK(!queue.try_push(3));
    CHECK(queue.pop() == 1);
    CHECK(queue.try_push(4));
    CHECK(queue.pop() == 2);
    CHECK(queue.pop() == 4);
}

void test_close_drains_then_ends() {
    BoundedQueue<int> queue(2);
    CHECK(queue.push(1));
    queue.close();
    CHECK(!queue.push(2));
    CHECK(!queue.try_push(2));
    CHECK(queue.pop() == 1);
    CHECK(!queue.pop());
}

void test_zero_capacity_is_refused() {
    bool threw = false;
    try {
        BoundedQueue<int> queue(0);
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
}

void test_push_waits_until_there_is_room() {
    BoundedQueue<int> queue(1);
    CHECK(queue.push(1));
    std::atomic<bool> pushed{false};
    std::thread producer([&] {
        queue.push(2);
        pushed = true;
    });
    while (queue.full_waits() == 0) std::this_thread::yield();
    CHECK(!pushed);
    CHECK(queue.pop() == 1);
    CHECK(queue.pop() == 2);
    producer.join();
    CHECK(pushed);
}

void test_close_wakes_a_waiting_push() {
    BoundedQueue<int> queue(1);
    CHECK(queue.push(1));
    bool stored = true;
    std::thread producer([&] { stored = queue.push(2); });
    while (queue.full_waits() == 0) std::this_thread::yield();
    queue.close();
    producer.join();
    CHECK(!stored);
}

void test_close_wakes_a_waiting_pop() {
    BoundedQueue<int> queue(1);
    bool ended = false;
    std::thread consumer([&] { ended = !queue.pop(); });
    queue.close();
    consumer.join();
    CHECK(ended);
}

void test_nothing_is_lost_or_reordered_between_threads() {
    constexpr int total = 50000;
    BoundedQueue<int> queue(4);
    std::thread producer([&] {
        for (int i = 0; i < total; ++i) queue.push(i);
        queue.close();
    });
    int expected = 0;
    bool in_order = true;
    while (const auto item = queue.pop()) in_order = in_order && *item == expected++;
    producer.join();
    CHECK(in_order);
    CHECK(expected == total);
}

void test_dropping_between_threads_accounts_for_every_item() {
    constexpr int total = 50000;
    BoundedQueue<int> queue(4);
    int stored = 0;
    std::thread producer([&] {
        for (int i = 0; i < total; ++i) stored += queue.try_push(i);
        queue.close();
    });
    int received = 0, previous = -1;
    bool in_order = true;
    while (const auto item = queue.pop()) {
        in_order = in_order && *item > previous;
        previous = *item;
        ++received;
    }
    producer.join();
    CHECK(in_order);
    CHECK(received == stored);
}

std::string long_log() {
    std::string log = "time_s,speed_kph,charge_pct,temp_c\n";
    for (int i = 0; i < 2000; ++i) {
        const int time = i % 97 == 0 ? 0 : i;  // some repeated timestamps, which also leave gaps
        log += std::to_string(time) + ',' + std::to_string(i % 320) + ',' +
               std::to_string(i % 100) + ',' + std::to_string(i % 70) + '\n';
    }
    return log;
}

void test_threaded_output_matches_single_threaded() {
    for (const std::string& log : {long_log(), std::string("wrong header\n"), std::string()}) {
        std::istringstream plain_input(log);
        std::ostringstream plain_output;
        CsvSource plain_source(plain_input);
        const int plain_code = replay(plain_source, plain_output);
        for (std::size_t capacity : {1, 2, 64}) {
            std::istringstream input(log);
            std::ostringstream output;
            CsvSource source(input);
            CHECK(threaded_replay(source, output, capacity) == plain_code);
            CHECK(output.str() == plain_output.str());
        }
    }
}

struct FullDisk : std::streambuf {};  // every write fails

void test_processing_failure_releases_a_waiting_reader() {
    std::istringstream input(long_log());
    CsvSource source(input);
    FullDisk disk;
    std::ostream output(&disk);
    output.exceptions(std::ios::badbit);
    bool threw = false;
    try {
        threaded_replay(source, output, 1);
    } catch (const std::ios::failure&) {
        threw = true;
    }
    CHECK(threw);
}

struct ThrowingSource : MessageSource {
    const char* record_name() const override { return "row"; }
    std::optional<Message> next() override { throw std::runtime_error("reader failed"); }
};

void test_reader_exception_reaches_the_caller() {
    ThrowingSource source;
    std::ostringstream output;
    bool threw = false;
    try {
        threaded_replay(source, output);
    } catch (const std::runtime_error&) {
        threw = true;
    }
    CHECK(threw);
}

}  // namespace

int main() {
    test_order_is_kept_when_storage_wraps();
    test_try_push_refuses_when_full_and_keeps_contents();
    test_close_drains_then_ends();
    test_zero_capacity_is_refused();
    test_push_waits_until_there_is_room();
    test_close_wakes_a_waiting_push();
    test_close_wakes_a_waiting_pop();
    test_nothing_is_lost_or_reordered_between_threads();
    test_dropping_between_threads_accounts_for_every_item();
    test_threaded_output_matches_single_threaded();
    test_processing_failure_releases_a_waiting_reader();
    test_reader_exception_reaches_the_caller();
    if (failures == 0) std::cout << "all queue tests passed\n";
    return failures == 0 ? 0 : 1;
}

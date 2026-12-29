#pragma once

#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

// Fixed-capacity FIFO for passing items between threads. All storage is allocated
// up front. When the queue is full the caller chooses the policy: push() waits,
// and try_push() returns false so the caller can drop the item.
template <typename T>
class BoundedQueue {
    std::vector<T> slots;
    std::size_t head = 0, count = 0, waits = 0;
    bool closed = false;
    mutable std::mutex mutex;
    std::condition_variable not_full, not_empty;

    // Caller holds the mutex and has checked that there is room.
    void store(T item) {
        slots[(head + count) % slots.size()] = std::move(item);
        ++count;
    }
public:
    explicit BoundedQueue(std::size_t capacity) : slots(capacity) {
        if (capacity == 0) throw std::invalid_argument("queue capacity must be at least 1");
    }

    // Waits for room. Returns false, without storing the item, if the queue is closed.
    bool push(T item) {
        {
            std::unique_lock lock(mutex);
            if (count == slots.size() && !closed) ++waits;
            not_full.wait(lock, [&] { return count < slots.size() || closed; });
            if (closed) return false;
            store(std::move(item));
        }
        not_empty.notify_one();
        return true;
    }

    // Never waits for room. Returns false if the queue is full or closed.
    bool try_push(T item) {
        {
            std::lock_guard lock(mutex);
            if (closed || count == slots.size()) return false;
            store(std::move(item));
        }
        not_empty.notify_one();
        return true;
    }

    // Waits for an item. Returns nullopt once the queue is closed and empty.
    std::optional<T> pop() {
        std::optional<T> item;
        {
            std::unique_lock lock(mutex);
            not_empty.wait(lock, [&] { return count > 0 || closed; });
            if (count == 0) return std::nullopt;
            item = std::move(slots[head]);
            head = (head + 1) % slots.size();
            --count;
        }
        not_full.notify_one();
        return item;
    }

    // Refuses new items and wakes every waiting thread. Queued items can still be popped.
    void close() {
        {
            std::lock_guard lock(mutex);
            closed = true;
        }
        not_full.notify_all();
        not_empty.notify_all();
    }

    // Number of push() calls that found the queue full.
    std::size_t full_waits() const {
        std::lock_guard lock(mutex);
        return waits;
    }
};

#include "threaded_replay.hpp"

#include <future>

#include "bounded_queue.hpp"
#include "replay.hpp"

namespace {

using MessageQueue = BoundedQueue<Message>;

// Closes the queue on every exit path, including exceptions, so that neither
// thread is left waiting for the other.
struct CloseOnExit {
    MessageQueue& queue;
    ~CloseOnExit() { queue.close(); }
};

class QueueSource : public MessageSource {
    MessageQueue& queue;
    const char* name;
public:
    QueueSource(MessageQueue& messages, const char* record) : queue(messages), name(record) {}
    const char* record_name() const override { return name; }
    std::optional<Message> next() override { return queue.pop(); }
};

}  // namespace

int threaded_replay(MessageSource& source, std::ostream& output, std::size_t queue_capacity) {
    MessageQueue queue(queue_capacity);
    QueueSource queued(queue, source.record_name());

    // Declared after the queue: the future's destructor joins the reader first.
    auto reader = std::async(std::launch::async, [&] {
        CloseOnExit closer{queue};
        while (const auto message = source.next()) {
            if (!queue.push(*message)) return;
        }
    });

    int exit_code = 0;
    {
        CloseOnExit closer{queue};
        exit_code = replay(queued, output);
    }
    reader.get();  // rethrows an exception from the reader
    return exit_code;
}

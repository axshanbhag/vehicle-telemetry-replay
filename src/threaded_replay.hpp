#pragma once

#include <cstddef>
#include <iosfwd>

#include "message_source.hpp"

// Same output and exit code as replay(), but a second thread reads the source while
// the calling thread processes. The reader waits when the queue is full, so no
// message is lost.
int threaded_replay(MessageSource& source, std::ostream& output, std::size_t queue_capacity = 64);

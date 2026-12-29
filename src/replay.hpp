#pragma once

#include <iosfwd>

#include "message_source.hpp"

// Replays a log and writes events and a summary. Returns the process exit code:
// 0, or 2 if the log is damaged or has no valid readings.
int replay(MessageSource& source, std::ostream& output);

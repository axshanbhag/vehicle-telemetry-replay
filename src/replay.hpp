#pragma once

#include <iosfwd>

// Replays a CSV log and writes events and a summary.
// Returns the process exit code: 0, or 2 if the log has no usable readings.
int replay(std::istream& input, std::ostream& output);

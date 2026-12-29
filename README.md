# Vehicle Telemetry Replay

A C++17 command-line tool that summarizes simulated vehicle telemetry and flags gaps, invalid readings, high temperatures, and low charge.

```sh
cmake -S . -B build
cmake --build build
./build/telemetry sample.csv
ctest --test-dir build --output-on-failure
```

The demo ends with `accepted=7 rejected=2 gaps=1 alerts=2 recent_speed_kph=50.0`. The input is a CSV of integer readings taken once per second. The replay checks timestamps against the last accepted reading, so a duplicate or out-of-order record cannot move the clock backward or change the rolling speed average. The five-sample circular buffer replaces the oldest accepted speed in constant time and uses fixed memory.

Each fault is a two-state machine with separate start and clear thresholds, so a reading that hovers around one value raises a single alert:

| Fault | Starts at | Clears at |
|---|---|---|
| High temperature | 60°C or above | 55°C or below |
| Low charge | 15% or below | 20% or above |

The replay prints one line when a fault starts and one when it clears. `alerts` counts starts only. Rejected rows never reach the fault logic, and a fault stays active across a gap because missing samples are not evidence of recovery.

The thresholds are illustrative settings for simulated data. The parser accepts plain comma-delimited integer fields. A run returns 2 for an unreadable file, invalid header, or zero valid readings.

## Binary frames

`telemetry --can LOG.bin` reads frames modeled on classic CAN. To try it, convert the sample log (invalid rows are skipped):

```sh
python3 tools/csv_to_can.py sample.csv build/sample.bin
./build/telemetry --can build/sample.bin
```

Each frame is an 11-bit ID in 2 bytes, a length in 1 byte, and 0 to 8 data bytes. Multi-byte values are big-endian. This is a simplified log format, not the bit layout on a real bus, which also carries a checksum and other control bits.

ID `0x120` is the vehicle status message, with 7 data bytes:

| Bytes | Field | Encoding |
|---|---|---|
| 0-3 | Time | Unsigned seconds |
| 4-5, upper 9 bits | Speed | 1 km/h per bit |
| 4-5, lower 7 bits | Charge | 1% per bit |
| 6 | Temperature | Value minus 50, in °C |

| Problem | What the replay does |
|---|---|
| Unknown ID | Skips the frame using its length and counts it as `unknown` |
| Known ID with a wrong length or out-of-range value | Rejects the frame and continues |
| Truncated frame, ID over 11 bits, or length over 8 | Prints the summary so far, stops, and returns 2 |

The last group stops the replay because the format has no sync marker. Once a header is wrong, nothing shows where the next frame begins, and guessing could turn data bytes into false readings.

## Two threads

One thread reads and decodes the log. The main thread checks timestamps, tracks faults and prints. They share a 64-message queue with fixed storage, guarded by one mutex and two condition variables. Whichever side finishes or fails first closes the queue, which wakes the other side.

When the queue is full, `telemetry` makes the reader wait. A file can wait, and dropping rows would create false gaps. A live bus cannot wait, so the queue also has `try_push`, which refuses the item at once.

`./build/queue_full_demo` compares both policies with 200 messages due 1 ms apart, 2 ms of processing each, and a queue of 8. One run on a 4-core Linux machine gave:

| When full | Processed | Dropped | Times the reader found it full | Latest the reader ran | Oldest message when processed |
|---|---|---|---|---|---|
| Wait | 200 | 0 | 185 | 215 ms | 234 ms |
| Drop the new message | 102 | 98 | Does not wait | under 1 ms | 17 ms |

Waiting keeps every message, but the delay grows for as long as input outpaces processing. Dropping keeps the delay bounded at about one queue's worth of work, but loses about half the data. A larger queue absorbs a short burst; it cannot fix a processor that is always too slow.

To check for data races with ThreadSanitizer:

```sh
cmake -S . -B build-tsan -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_CXX_FLAGS=-fsanitize=thread
cmake --build build-tsan
ctest --test-dir build-tsan --output-on-failure
```

### Debugging note: a race the tests missed

- **Found:** ThreadSanitizer reported nothing, so locks were removed on purpose to see whether it would. Removing the lock from `pop` was reported. Removing it from `try_push` was not, and every test still passed.
- **Cause:** ThreadSanitizer only sees code that threads actually run at the same time. `push` had a two-thread test, but `try_push` was only called from one thread.
- **Fixed:** `test_dropping_between_threads_accounts_for_every_item` calls `try_push` and `pop` from different threads. With the lock removed, ThreadSanitizer now reports the race. The shipped `try_push` always had its lock; the gap was in the tests.

## Layout

| File in `src/` | Job |
|---|---|
| `reading` | The reading type and its accepted ranges |
| `parser` | Turns one CSV row into a reading |
| `can_frame` | Reads binary frames and decodes the status message |
| `message_source` | Presents CSV rows and binary frames as one message type |
| `speed_history` | Five-sample rolling mean |
| `fault_monitor` | Fault state machines and their thresholds |
| `bounded_queue` | Fixed-size queue between two threads |
| `threaded_replay` | Runs the reader and the replay on separate threads |
| `replay` | Timestamp checks, event order and the summary |

`tests/unit_tests.cpp` and `tests/queue_tests.cpp` call these pieces directly. `tests/test_cli.py` runs the built program.

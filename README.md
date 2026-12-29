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

## Layout

| File in `src/` | Job |
|---|---|
| `reading` | The reading type and its accepted ranges |
| `parser` | Turns one CSV row into a reading |
| `speed_history` | Five-sample rolling mean |
| `fault_monitor` | Fault state machines and their thresholds |
| `replay` | Timestamp checks, event order and the summary |

`tests/unit_tests.cpp` calls these pieces directly. `tests/test_cli.py` runs the built program.

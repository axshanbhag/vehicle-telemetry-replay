# Vehicle Telemetry Replay

A C++17 command-line tool that summarizes simulated vehicle telemetry and flags gaps, invalid readings, high temperatures, and low charge.

```sh
c++ -std=c++17 -Wall -Wextra -Wpedantic -O2 main.cpp -o telemetry
./telemetry sample.csv
python3 test.py
```

The demo ends with `accepted=7 rejected=2 gaps=1 alerts=4 recent_speed_kph=50.0`. The input is a CSV of integer readings taken once per second. The replay checks timestamps against the last accepted reading, so a duplicate or out-of-order record cannot move the clock backward or change the rolling speed average. The five-sample circular buffer replaces the oldest accepted speed in constant time and uses fixed memory.

The 60°C and 15% thresholds are illustrative settings for simulated data. The parser accepts plain comma-delimited integer fields. A run returns 2 for an unreadable file, invalid header, or zero valid readings.

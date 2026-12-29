"""Convert a telemetry CSV to the binary frame log that `telemetry --can` reads.

Usage: python3 tools/csv_to_can.py sample.csv sample.bin

Rows that are not four integers, or that do not fit the frame's fields, are skipped.
"""
import csv
import struct
import sys

VEHICLE_STATUS_ID = 0x120


def frame(can_id, data):
    return struct.pack(">HB", can_id, len(data)) + data


def vehicle_status(time, speed, charge, temperature):
    if not (0 <= speed < 512 and 0 <= charge < 128):
        raise ValueError("speed or charge does not fit its bit field")
    return frame(VEHICLE_STATUS_ID, struct.pack(">IHB", time, speed << 7 | charge, temperature + 50))


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    with open(sys.argv[1], newline="") as source, open(sys.argv[2], "wb") as target:
        rows = csv.reader(source)
        next(rows, None)
        for number, row in enumerate(rows, start=2):
            try:
                target.write(vehicle_status(*map(int, row)))
            except (ValueError, TypeError, struct.error):
                print(f"row {number}: skipped", file=sys.stderr)


if __name__ == "__main__":
    main()

import os
import pathlib
import subprocess
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent
TELEMETRY = os.environ.get("TELEMETRY", ROOT / "build" / "telemetry")
HEADER = "time_s,speed_kph,charge_pct,temp_c"

class TelemetryTest(unittest.TestCase):
    def run_log(self, body, header=HEADER):
        with tempfile.TemporaryDirectory() as folder:
            log = pathlib.Path(folder) / "log.csv"
            log.write_text(header + "\n" + body)
            return subprocess.run([TELEMETRY, log], capture_output=True, text=True)

    def test_demo(self):
        result = subprocess.run(
            [TELEMETRY, ROOT / "sample.csv"], capture_output=True, text=True
        )
        self.assertEqual(result.returncode, 0)
        self.assertIn("row 8: invalid reading", result.stdout)
        self.assertIn("row 9: non-increasing timestamp", result.stdout)
        self.assertIn("t=7: missing samples=1", result.stdout)
        self.assertIn("accepted=7 rejected=2 gaps=1 alerts=2 recent_speed_kph=50.0", result.stdout)

    def test_thresholds_and_duplicate(self):
        result = self.run_log("0,10,16,59\n1,20,15,60\n1,300,0,200\n")
        self.assertEqual(result.returncode, 0)
        self.assertIn("accepted=2 rejected=1 gaps=0 alerts=2 recent_speed_kph=15.0", result.stdout)

    def test_temperature_bouncing_around_threshold_alerts_once(self):
        temperatures = [59, 60, 59, 61, 58, 60, 56, 60]
        result = self.run_log("".join(f"{t},10,50,{c}\n" for t, c in enumerate(temperatures)))
        self.assertEqual(result.stdout.count("high temperature"), 1)
        self.assertIn("t=1: high temperature started\n", result.stdout)
        self.assertIn("alerts=1 ", result.stdout)

    def test_temperature_clears_at_lower_threshold_then_can_restart(self):
        temperatures = [60, 56, 55, 54, 59, 60]
        result = self.run_log("".join(f"{t},10,50,{c}\n" for t, c in enumerate(temperatures)))
        self.assertEqual(
            [line for line in result.stdout.splitlines() if "temperature" in line],
            ["t=0: high temperature started", "t=2: high temperature cleared",
             "t=5: high temperature started"])
        self.assertIn("alerts=2 ", result.stdout)

    def test_low_charge_clears_at_higher_threshold(self):
        charges = [16, 15, 16, 14, 19, 20, 16, 15]
        result = self.run_log("".join(f"{t},10,{c},25\n" for t, c in enumerate(charges)))
        self.assertEqual(
            [line for line in result.stdout.splitlines() if "charge" in line],
            ["t=1: low charge started", "t=5: low charge cleared", "t=7: low charge started"])
        self.assertIn("alerts=2 ", result.stdout)

    def test_rejected_reading_does_not_change_fault_state(self):
        # The row at t=1 repeats a timestamp, so its 20 degrees must not clear the fault.
        result = self.run_log("0,10,50,25\n1,10,50,60\n1,10,50,20\n2,10,50,60\n")
        self.assertEqual(result.stdout.count("high temperature"), 1)
        self.assertNotIn("cleared", result.stdout)

    def test_bad_fields(self):
        result = self.run_log("0,0,101,0\n0,0,50,0,0\n0,99999999999,50,0\n0,0,50\n")
        self.assertEqual(result.returncode, 2)
        self.assertIn("accepted=0 rejected=4 gaps=0 alerts=0", result.stdout)

    def test_bad_header(self):
        result = self.run_log("0,10,100,20", header="wrong")
        self.assertEqual(result.returncode, 2)
        self.assertIn("Invalid or missing CSV header", result.stdout)

    def test_converted_log_matches_csv(self):
        body = "0,10,50,25\n1,300,15,60\n2,0,0,-50\n5,70,100,200\n70000,9,20,55\n"
        with tempfile.TemporaryDirectory() as folder:
            source = pathlib.Path(folder) / "log.csv"
            binary = pathlib.Path(folder) / "log.bin"
            source.write_text(HEADER + "\n" + body)
            subprocess.run([sys.executable, ROOT / "tools" / "csv_to_can.py", source, binary], check=True)
            result = subprocess.run([TELEMETRY, "--can", binary], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0)
        self.assertIn("accepted=5 ", result.stdout)
        self.assertEqual(result.stdout, self.run_log(body).stdout)

if __name__ == "__main__":
    unittest.main()

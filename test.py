import pathlib
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parent
HEADER = "time_s,speed_kph,charge_pct,temp_c"

class TelemetryTest(unittest.TestCase):
    def run_log(self, body, header=HEADER):
        with tempfile.TemporaryDirectory() as folder:
            log = pathlib.Path(folder) / "log.csv"
            log.write_text(header + "\n" + body)
            return subprocess.run([ROOT / "telemetry", log], capture_output=True, text=True)

    def test_demo(self):
        result = subprocess.run(
            [ROOT / "telemetry", ROOT / "sample.csv"], capture_output=True, text=True
        )
        self.assertEqual(result.returncode, 0)
        self.assertIn("row 8: invalid reading", result.stdout)
        self.assertIn("row 9: non-increasing timestamp", result.stdout)
        self.assertIn("t=7: missing samples=1", result.stdout)
        self.assertIn("accepted=7 rejected=2 gaps=1 alerts=4 recent_speed_kph=50.0", result.stdout)

    def test_thresholds_and_duplicate(self):
        result = self.run_log("0,10,16,59\n1,20,15,60\n1,300,0,200\n")
        self.assertEqual(result.returncode, 0)
        self.assertIn("accepted=2 rejected=1 gaps=0 alerts=2 recent_speed_kph=15.0", result.stdout)

    def test_bad_fields(self):
        result = self.run_log("0,0,101,0\n0,0,50,0,0\n0,99999999999,50,0\n0,0,50\n")
        self.assertEqual(result.returncode, 2)
        self.assertIn("accepted=0 rejected=4 gaps=0 alerts=0", result.stdout)

    def test_bad_header(self):
        result = self.run_log("0,10,100,20", header="wrong")
        self.assertEqual(result.returncode, 2)
        self.assertIn("Invalid or missing CSV header", result.stdout)

if __name__ == "__main__":
    unittest.main()

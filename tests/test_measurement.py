"""Exercise route attribution without a display or profiler."""
import copy
import json
from pathlib import Path
import sys
import unittest

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "tools/qa"))
from route import analyze, timings


class Measurement(unittest.TestCase):
    def setUp(self):
        self.limits = json.loads((root / "data/measurement.json").read_text())
        self.keys = ["florida", "bay"]
        self.warm = self.limits["warmup_frames"]
        self.rows = [
            {"frame": str(i + 1), "ms": "90" if i < self.warm else "10",
             "gpu_ms": "10", "cpu_ms": "5", "Wasm bytes": "268435456.000",
             "Tile revision": str(1 + (i > self.warm)), "Tile number": str(1 + (i > self.warm)),
             "Ground revision": str(1 + (i > self.warm + 1))}
            for i in range(self.warm + 100)
        ]

    def analyze(self, rows=None):
        return analyze(self.rows if rows is None else rows, self.limits, self.keys)

    def test_positions_and_context(self):
        self.rows[self.warm + 1]["ms"] = "20"
        self.rows[self.warm + 2]["ms"] = "28"
        report = self.analyze()
        self.assertTrue(report["ok"])
        self.assertEqual(report["wall_ms"]["samples"], 100)
        self.assertEqual(report["wall_ms"]["max"], 28)
        self.assertEqual(report["arrivals"], [{"frame": self.warm + 2, "tile": "bay", "ms": 20,
                                              "ratio": 2, "first_ground_change_after": 1, "context_max_ms": 28}])

    def test_each_budget(self):
        for key, value in [("ms", "20.001"), ("Tile misses", "1"), ("gpu_ms", ""),
                           ("Wasm bytes", str(self.limits["wasm_limit_bytes"]))]:
            with self.subTest(key=key):
                rows = copy.deepcopy(self.rows)
                rows[self.warm + 1][key] = value
                self.assertFalse(self.analyze(rows)["ok"])
        for row in self.rows[-2:]:
            row["gpu_ms"] = "21"
        self.assertFalse(self.analyze()["ok"])
        self.assertEqual(timings(range(1, 101))["p95"], 95)
        self.assertEqual(timings(range(1, 101))["p99"], 99)

    def test_unverified_trace(self):
        self.assertFalse(self.analyze(self.rows[:self.warm + 1])["ok"])
        for key, value in [("frame", "0"), ("Tile number", "9"), ("Tile revision", "4"),
                           ("ms", "nan"), ("cpu_ms", "-1"), ("gpu_ms", "inf")]:
            with self.subTest(key=key):
                rows = copy.deepcopy(self.rows)
                rows[-1][key] = value
                with self.assertRaises(ValueError):
                    self.analyze(rows)

    def test_async_gpu_readback(self):
        for web, platform in [(True, "web"), (False, "windows")]:
            rows = copy.deepcopy(self.rows)
            cap = self.limits["pending_gpu_slots"][platform]
            for row in rows[-cap:]:
                row["gpu_ms"] = ""
            report = analyze(rows, self.limits, self.keys, web)
            self.assertTrue(report["ok"])
            self.assertEqual(report["gpu_ms"]["pending_at_end"], cap)
            self.assertEqual(report["gpu_ms"]["samples"], 100 - cap)
            self.assertEqual(report["wall_ms"]["samples"], 100)
            rows[-1]["Tile misses"] = "1"
            self.assertFalse(analyze(rows, self.limits, self.keys, web)["ok"])
            del rows[-1]["Tile misses"]
            rows[-cap-2]["gpu_ms"] = ""
            self.assertFalse(analyze(rows, self.limits, self.keys, web)["ok"])
            rows[-cap-1]["gpu_ms"] = ""
            self.assertFalse(analyze(rows, self.limits, self.keys, web)["ok"])
            for row in rows:
                row["gpu_ms"] = ""
            self.assertFalse(analyze(rows, self.limits, self.keys, web)["ok"])

    def test_native(self):
        for row in self.rows:
            del row["Wasm bytes"]
        report = analyze(self.rows, self.limits, self.keys, web=False)
        self.assertTrue(report["ok"])
        self.assertIsNone(report["wasm_bytes"])


if __name__ == "__main__":
    unittest.main()

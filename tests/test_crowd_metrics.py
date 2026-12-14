"""tools/parity/crowd_metrics.py without retail data: reversals, path length and the engaged count of made-up traces."""
import importlib.util
import json
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("crowd_metrics", ROOT / "tools/parity/crowd_metrics.py")
crowd = importlib.util.module_from_spec(spec)
spec.loader.exec_module(crowd)


def track(unit, points, start=1):
    return [f"{start + n} P {unit} {x} {y}" for n, (x, y) in enumerate(points)]


class CrowdMetrics(unittest.TestCase):
    def test_a_unit_pacing_back_and_forth_reverses_at_each_turn(self):
        pace = [(0, 0), (0, 27), (0, 54), (0, 27), (0, 0), (0, 27)]
        m = crowd.metrics(track(0, pace))
        self.assertEqual(m["reversals"], 2)
        self.assertEqual(m["path"], 135)

    def test_a_turn_under_120_degrees_and_a_short_step_are_no_reversal(self):
        bend = [(0, 0), (27, 0), (27, 27), (27, 28), (54, 28)]
        self.assertEqual(crowd.metrics(track(0, bend))["reversals"], 0)

    def test_the_engaged_count_takes_each_units_first_swing(self):
        rows = track(0, [(0, 0), (1, 0)]) + track(1, [(0, 0), (1, 0)]) + ["40 A 0", "90 A 0", "120 A 1"]
        self.assertEqual(crowd.metrics(rows)["engaged"], {50: 1, 100: 1, 150: 2, 200: 2, 250: 2})

    def test_a_comparison_file_reads_native_rows_and_the_retail_reference(self):
        with tempfile.TemporaryDirectory() as tmp:
            ref = Path(tmp) / "ref.json"
            ref.write_text(json.dumps({"key": "k", "rows": track(0, [(0, 0), (27, 0)])}), encoding="utf-8")
            cmp = Path(tmp) / "comparison.json"
            cmp.write_text(json.dumps({"reference": str(ref), "rows": track(0, [(0, 0)])}), encoding="utf-8")
            self.assertEqual(sorted(crowd.load(cmp)), ["native", "retail"])


if __name__ == "__main__":
    unittest.main()

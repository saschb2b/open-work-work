#!/usr/bin/env python3
"""tools/oww_tick.py: the engine's per-tick lines become ticks, percentiles and a budget verdict
(docs/games/warcraft-3/performance.md). Made-up log lines, no game. make test-oww-tick runs this."""
from pathlib import Path
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import oww_tick  # noqa: E402

SECTIONS = "scripts {s:.2f}/{s:.2f} ai 0.70/0.70 clients 0.01/0.01 entities {e:.2f}/{e:.2f} path 0.10/0.10 ui 0.20/0.20 " \
           "collide 0.30/0.30 frees 0.00/0.00 fow 0.40/0.40 select 0.05/0.05"


def frame(total: float, scripts: float = 1.0, entities: float = 2.0, jass: float = 0.5, frames: int = 1) -> str:
    """A wc3_frame_profile line as g_perf.c prints it."""
    return (f"WC3 frame profile: 0s frames={frames} avg={total:.2f}ms max={total:.2f}ms units=120 edicts=900/16000 | "
            f"jass {jass:.2f}/{jass:.2f} | " + SECTIONS.format(s=scripts, e=entities) + " | pools -")


def tick(n: int, send: float) -> str:
    return f"[SV_TICK] frame={n} game_ms=4.000 send_ms={send:.3f} build_ms={send / 2:.3f}"


class Ticks(unittest.TestCase):
    def test_pairs_each_frame_with_the_snapshots_after_it(self):
        ticks = oww_tick.ticks_of([frame(4.0), "noise", tick(1, 0.5), frame(6.0, entities=3.5), tick(2, 1.0)])
        self.assertEqual([t["tick"] for t in ticks], [4.5, 7.0])
        self.assertEqual([t["snapshots"] for t in ticks], [0.5, 1.0])
        self.assertEqual([t["snap_build"] for t in ticks], [0.25, 0.5])
        self.assertEqual(ticks[1]["entities"], 3.5)
        self.assertEqual(ticks[0]["jass"], 0.5)
        self.assertEqual(ticks[0]["units"], 120)

    def test_a_tick_without_its_frame_line_is_left_out(self):
        """Before the level starts G_RunFrame returns before timing anything; the server still ticks."""
        ticks = oww_tick.ticks_of([tick(1, 0.2), tick(2, 0.2), frame(3.0), tick(3, 0.2), tick(4, 0.2)])
        self.assertEqual([t["frame"] for t in ticks], [3])

    def test_a_line_averaging_several_frames_is_not_a_tick(self):
        self.assertEqual(oww_tick.ticks_of([frame(3.0, frames=10), tick(1, 0.2)]), [])


class Stats(unittest.TestCase):
    def test_nearest_rank_percentiles(self):
        values = [float(v) for v in range(1, 101)]
        self.assertEqual(oww_tick.percentile(values, 50), 50.0)
        self.assertEqual(oww_tick.percentile(values, 95), 95.0)
        self.assertEqual(oww_tick.percentile(values, 99), 99.0)
        self.assertEqual(oww_tick.percentile([7.0], 99), 7.0)
        self.assertEqual(oww_tick.percentile([], 99), 0.0)

    def test_one_slow_tick_in_a_hundred_reaches_p99_not_p95(self):
        lines = []
        for n in range(100):
            lines += [frame(40.0 if n == 50 else 4.0), tick(n, 0.0)]
        stats = oww_tick.summary(oww_tick.ticks_of(lines))["tick"]
        self.assertEqual((stats["p95"], stats["p99"], stats["max"]), (4.0, 4.0, 40.0))
        lines += [frame(40.0), tick(100, 0.0)]
        self.assertEqual(oww_tick.summary(oww_tick.ticks_of(lines))["tick"]["p99"], 40.0)

    def test_csv_has_a_row_per_tick(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "t.csv"
            oww_tick.write_csv(path, oww_tick.ticks_of([frame(4.0), tick(7, 0.5)]))
            head, row = path.read_text(encoding="utf-8").splitlines()
            self.assertEqual(head.split(",")[:4], ["frame", "units", "edicts", "tick"])
            self.assertEqual(row.split(",")[:4], ["7", "120", "900", "4.5"])


class Command(unittest.TestCase):
    def test_runs_fast_forward_with_both_profiles_and_a_bounded_frame_count(self):
        # CI has no game data, so the data folder is made up rather than looked for (oww.data_dir exits without one)
        with mock.patch.object(oww_tick.oww, "data_dir", return_value=Path("wc3")):
            cmd = oww_tick.command(Path("game"), "Maps/x.w3m", 100, 10, False, ["+set", "a", "1"])
        self.assertEqual(cmd[cmd.index("-data") + 1], "wc3")
        self.assertIn("-com_fast_forward", cmd)
        self.assertEqual(cmd[cmd.index("com_profile") + 1], "2")
        self.assertLess(float(cmd[cmd.index("wc3_frame_profile") + 1]), 0.001)
        self.assertEqual(cmd[-4:], ["+map", "Maps/x.w3m", "+com_frame_limit", str(110 + oww_tick.LOAD_LOOPS)])
        self.assertLess(cmd.index("a"), cmd.index("+map"))


if __name__ == "__main__":
    unittest.main()

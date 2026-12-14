#!/usr/bin/env python3
"""tools/oww_tickhash.py: two runs' `wc3_state_hash 2` lines (core/g_state_hash.c) are the same game, or the first
frame and edicts where they went apart (docs/games/warcraft-3/server-tick.md#same-game-every-run). Made-up lines, no
game. make test-oww-tick runs this."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import oww_tickhash  # noqa: E402


def frame(n: int, h: str, rand: str = "0000000000000001", units: int = 10) -> str:
    return f"WC3 state hash: frame={n} hash={h} rand={rand} direct=77617233 units={units} edicts=900"


def edict(n: int, e: int, h: str, hp: float = 400.0) -> str:
    return f"WC3 state edict: frame={n} n={e} class=68666f6f player=0 hash={h} pos=0.000,0.000 hp={hp:.3f}"


class Compare(unittest.TestCase):
    def test_the_same_lines_are_the_same_game(self):
        lines = [frame(1, "aa"), edict(2, 40, "e1"), frame(2, "bb"), "noise", frame(3, "cc")]
        same, report = oww_tickhash.compare(oww_tickhash.parse(lines), oww_tickhash.parse(lines))
        self.assertTrue(same)
        self.assertIn("match on all 3 frames (1-3)", report[0])

    def test_names_the_first_frame_and_the_edict_that_went_apart(self):
        a = [frame(1, "aa"), edict(2, 40, "e1", 380.0), edict(2, 41, "e2"), frame(2, "bb"), frame(3, "cc")]
        b = [frame(1, "aa"), edict(2, 40, "e9", 377.0), edict(2, 41, "e2"), frame(2, "b2", units=9), frame(3, "c2")]
        same, report = oww_tickhash.compare(oww_tickhash.parse(a), oww_tickhash.parse(b))
        self.assertFalse(same)
        self.assertIn("at frame 2", report[0])
        self.assertIn("units 10/9", report[0])
        self.assertIn("edict 40", report[1])
        self.assertIn("hp=380.000", report[1])
        self.assertIn("hp=377.000", report[2])
        self.assertEqual(len(report), 3, "edict 41 changed the same way in both runs")

    def test_an_edict_that_changed_in_one_run_only(self):
        a = [frame(1, "aa"), edict(2, 7, "e1"), frame(2, "bb")]
        b = [frame(1, "aa"), frame(2, "b2")]
        _, report = oww_tickhash.compare(oww_tickhash.parse(a), oww_tickhash.parse(b))
        self.assertIn("(unchanged)", report[2])

    def test_a_draw_nothing_shows_yet_is_named(self):
        a = [frame(1, "aa"), frame(2, "bb", rand="0000000000000002")]
        b = [frame(1, "aa"), frame(2, "b2", rand="0000000000000003")]
        _, report = oww_tickhash.compare(oww_tickhash.parse(a), oww_tickhash.parse(b))
        self.assertIn("only the random streams (rand 0000000000000002/0000000000000003", report[1])

    def test_no_hashed_frames_is_a_failure_not_a_match(self):
        same, report = oww_tickhash.compare(oww_tickhash.parse(["noise"]), oww_tickhash.parse([frame(1, "aa")]))
        self.assertFalse(same)
        self.assertIn("wc3_state_hash set?", report[0])


if __name__ == "__main__":
    unittest.main()

#!/usr/bin/env python3
"""tools/oww_match.py: the lobby two computers are seated in, what becomes of a game's rows, and the servers' lifetimes
(docs/games/warcraft-3/match-runner.md). A Python stub plays the server, no game data. make test-oww-match runs this."""
from pathlib import Path
import subprocess
import sys
import tempfile
import textwrap
import time
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import oww_match as match  # noqa: E402

ROWS = """\
\tcall Preload( "MATCH minute 1 player 0 food 9 gold 20 lumber 40 mined 320 heroes 0 units 8 buildings 5 score 1650" )
\tcall Preload( "MATCH minute 1 player 1 food 10 gold 25 lumber 90 mined 300 heroes 1 units 9 buildings 4 score 1900" )
"""
END = '\tcall Preload( "MATCH end 1432 player 1 defeat" )\n'

# Plays the game its folder's name asks for: home-1 is decided and waits for the quit, home-2 runs to its frame limit,
# home-3 crashes and home-4 hangs.
STUB = """
import os, sys, time
from pathlib import Path
home = Path(os.environ["XDG_DATA_HOME"])
assert "+com_frame_limit" in sys.argv and (home / "start.cfg").exists()
assert (home / "warcraft-3/Maps/probe.w3x").exists()
rows = home / "warcraft-3/CustomMapData/match.txt"
rows.parent.mkdir()
number = int(home.name[-1])
rows.write_text(ROWS + (END if number == 1 else ""), encoding="utf-8")
print("server", number, "seed", sys.argv[sys.argv.index("wc3_seed") + 1])
if number == 1:
    commands = Path(sys.argv[sys.argv.index("com_cmdfile") + 1])
    while not commands.exists():
        time.sleep(0.01)
    assert commands.read_text(encoding="utf-8") == "quit\\n"
if number == 3:
    sys.exit(7)
if number == 4:
    time.sleep(60)
"""


class Sides(unittest.TestCase):
    def test_a_side_is_a_race_and_a_level(self):
        self.assertEqual(match.side("undead:normal"), {"name": "undead:normal", "race": 3, "level": 1})
        self.assertEqual(match.side("human"), {"name": "human:insane", "race": 1, "level": 2})
        self.assertEqual(match.side("elf:hard"), {"name": "elf:hard", "race": 4, "level": 3})
        self.assertEqual(match.side("orc:master"), {"name": "orc:master", "race": 2, "level": 4})
        for wrong in ("undeed", "human:brutal", ""):
            with self.assertRaisesRegex(ValueError, "RACE"):
                match.side(wrong)

    def test_the_lobby_seats_the_sides_in_the_slots_of_the_order(self):
        sides = [match.side("human"), match.side("elf:easy")]
        lines = match.lobby("Maps/probe.w3x", sides, [1, 0]).splitlines()
        self.assertEqual(lines[0], 'lobby_start_local "Maps/probe.w3x"')
        self.assertEqual(lines[3:], ["lobby_slot 0 1 0 2 4 0 0 0 100 B", "lobby_slot 1 1 1 2 1 1 1 2 100 A",
                                     'map "Maps/probe.w3x"'])


class Rows(unittest.TestCase):
    def test_a_defeat_is_the_other_sides_win(self):
        game = match.report(ROWS + END, [0, 1])
        self.assertEqual((game["winner"], game["seconds"]), ("A", 1432))
        self.assertEqual(game["minutes"]["A"], [dict(minute=1, food=9, gold=20, lumber=40, mined=320, heroes=0, units=8,
                                                     buildings=5, score=1650)])

    def test_swapped_slots_swap_the_sides(self):
        game = match.report(ROWS + END, [1, 0])
        self.assertEqual((game["winner"], game["minutes"]["B"][0]["score"]), ("B", 1650))
        self.assertEqual(match.report(END.replace("defeat", "victory"), [1, 0])["winner"], "A")

    def test_an_undecided_game_names_who_was_ahead(self):
        game = match.report(ROWS, [0, 1])
        self.assertIsNone(game["winner"])
        self.assertEqual(match.ahead(game), "B ahead 1650:1900")
        self.assertEqual(match.ahead(match.report("", [0, 1])), "nobody ahead 0:0")


class Verdict(unittest.TestCase):
    def test_the_sign_test(self):
        self.assertEqual(match.chance(0, 0), 1.0)
        self.assertEqual(match.chance(3, 3), 1.0)
        self.assertAlmostEqual(match.chance(5, 0), 0.0625)
        self.assertEqual(match.chance(2, 9), match.chance(9, 2))

    def test_a_broken_game_counts_for_nobody(self):
        games = [{"winner": "A", "exit": 0}] * 5 + [{"winner": "B", "exit": -11}, {"winner": None, "exit": 0}]
        self.assertEqual(match.summary([match.side("human"), match.side("orc")], games),
                         "A human:insane 5, B orc:insane 0, undecided 1, broken 1, of 7; "
                         "equal sides differ this much in 6% of such series")


class Servers(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.out = Path(folder.name)
        stub = self.out / "stub.py"
        stub.write_text(f"ROWS = {ROWS!r}\nEND = {END!r}\n{textwrap.dedent(STUB)}", encoding="utf-8")
        (self.out / "probe.w3x").touch()
        self.setup = dict(binary="server", data=self.out, target=self.out / "probe.w3x", out=self.out, minutes=1.0,
                          timeout=30.0, seed=40, sides=[match.side("human"), match.side("orc")])
        self.children = []
        popen = subprocess.Popen

        def start(argv, **rest):
            self.assertEqual(argv[0], "server")
            self.children.append(popen([sys.executable, str(stub), *argv[1:]], **rest))
            return self.children[-1]

        for patch in (mock.patch.object(match.subprocess, "Popen", side_effect=start), mock.patch("builtins.print")):
            patch.start()
            self.addCleanup(patch.stop)

    def test_a_decided_game_is_told_to_quit_and_a_crash_is_reported(self):
        games = match.play(self.setup, 3, 2)
        self.assertEqual([g["game"] for g in games], [1, 2, 3])
        self.assertEqual([g["exit"] for g in games], [0, 0, 7])
        self.assertEqual([g["winner"] for g in games], ["A", None, None])
        self.assertEqual([(g["seed"], g["slots"]) for g in games], [(40, ["A", "B"]), (41, ["B", "A"]), (42, ["A", "B"])])
        self.assertIn("(seed 42, A in slot 0): exit 7 in minute 2", match.line(games[2]))
        self.assertIn("server 3 seed 42", (self.out / "game-3.log").read_text(encoding="utf-8"))
        self.assertEqual(list(self.out.glob("home-*")), [])

    def test_a_game_over_its_wall_time_is_stopped(self):
        with mock.patch.dict(self.setup, timeout=0.2):
            game = match.Game(4, self.setup)
            self.addCleanup(match.oww.stop_child, game.proc)
            deadline = time.monotonic() + 20
            while (result := game.poll()) is None and time.monotonic() < deadline:
                time.sleep(0.05)
        self.assertTrue(result["exit"])

    def test_an_interrupted_series_stops_its_servers(self):
        with mock.patch.object(match.Game, "poll", side_effect=KeyboardInterrupt), self.assertRaises(KeyboardInterrupt):
            match.play(self.setup, 4, 4)
        self.assertEqual(len(self.children), 4)
        self.assertTrue(all(child.poll() is not None for child in self.children))


if __name__ == "__main__":
    unittest.main()

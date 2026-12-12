"""Tests for the campaign completion driver (tools/wc3_campaign_complete.py): the parts that need no game."""

from __future__ import annotations

import argparse
import importlib.util
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.dont_write_bytecode = True  # exec_module below must not leave tools/__pycache__ behind
sys.path.insert(0, str(ROOT / "tools"))
SPEC = importlib.util.spec_from_file_location("wc3_campaign_complete", ROOT / "tools/wc3_campaign_complete.py")
CC = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = CC  # dataclasses look their module up while the class is built
assert SPEC.loader
SPEC.loader.exec_module(CC)


class FakeGame:
    """Records the command files the driver sends; answers roster queries from a list."""

    def __init__(self, own=(), enemy=()):
        self.sent: list[list[str]] = []
        self.units = {"own": list(own), "enemy": list(enemy)}
        self.statuses: list[dict[str, str]] = []  # what status() answers, in order; then None (no answer)
        self.output: list[str] = []  # game output lines since the last answered status
        self.running = True

    def send(self, *commands):
        self.sent.append(list(commands))
        return True

    def status(self):
        return (self.statuses.pop(0), []) if self.statuses else None

    def since(self, mark):
        return self.output

    def alive(self):
        return self.running

    def mark(self):
        return 0

    def quests(self):
        return []

    def roster(self, rel):
        return [u for units in self.units.values() for u in units] if rel == "" else self.units.get(rel, [])


def unit(number, rel="enemy", kind="structure", player=2, x=0.0, y=0.0, hidden=False, inv=False, code="hbar",
         items=()):
    return CC.Unit(number, code, player, rel, kind, x, y, hidden, inv, tuple(items))


def driver(game, plan=None, scripted_win=True):
    args = argparse.Namespace(patience=45.0, idle_limit=600.0, victory_wait=300.0, menu_wait=60.0, expect_next="",
                              scripted_win=scripted_win)
    return CC.Driver(game, CC.Run("Test.w3m"), plan or {}, {"gg_rct_Goal": (100.0, 100.0, 300.0, 300.0)}, args)


class ScriptTests(unittest.TestCase):
    def test_next_level_reads_set_next_level(self):
        script = 'call SetNextLevelBJ( "Maps\\\\Campaign\\\\Human08.w3m" )\ncall CustomVictoryBJ( Player(1), true, true )'
        self.assertEqual(CC.next_level(script), "Maps/Campaign/Human08.w3m")
        self.assertEqual(CC.next_level("call CustomVictoryBJ( Player(0), false, true )"), "")

    def test_parse_rects(self):
        rects = CC.parse_rects("    set gg_rct_Goal = Rect( -512.0, 64.0, 128.5, 1024.0 )\n")
        self.assertEqual(rects, {"gg_rct_Goal": (-512.0, 64.0, 128.5, 1024.0)})

    def test_campaign_order_follows_next_levels_then_the_rest(self):
        names = ["Human02.w3m", "Human01.w3m", "Human02Interlude.w3m", "Human03.w3m", "Human03Secret.w3m"]
        edges = {"Human01.w3m": "Maps/Campaign/Human02.w3m", "Human02.w3m": "Maps\\Campaign\\Human02Interlude.w3m",
                 "Human02Interlude.w3m": "Maps/Campaign/Human03.w3m"}
        self.assertEqual(CC.campaign_order(names, edges),
                         ["Human01.w3m", "Human02.w3m", "Human02Interlude.w3m", "Human03.w3m", "Human03Secret.w3m"])

    def test_parse_wts_keys_strings_by_number(self):
        wts = "STRING 66\n{\nPursue Illidan\n}\n\nSTRING 71\n// comment\n{\nSave the |cffffcc00Ships|r\n}\n"
        self.assertEqual(CC.parse_wts(wts), {"66": "Pursue Illidan", "71": "Save the |cffffcc00Ships|r"})

    def test_zones_belong_to_their_mission_and_run_inside_it(self):
        self.assertEqual(CC.zone_of("Maps/FrozenThrone/Campaign/OrcX01_03.w3x"), "orcx01")
        self.assertEqual(CC.zone_of("Maps\\FrozenThrone\\Campaign\\OrcX01.w3x"), "orcx01")
        self.assertNotEqual(CC.zone_of("OrcX02.w3x"), CC.zone_of("OrcX01.w3x"))
        missions = [{"filename": n, "next": "", "title": n} for n in ("OrcX01.w3x", "OrcX01_02.w3x", "OrcX01_03.w3x")]
        self.assertEqual([[m["filename"] for m in c] for c in CC.chains(missions, [])], [["OrcX01.w3x"]])
        rows = CC.zone_rows(missions, [CC.Run("OrcX01.w3x", zones=["OrcX01_02.w3x", "OrcX01.w3x"])])
        self.assertEqual([(r.mission, r.result, r.detail) for r in rows],
                         [("OrcX01_02.w3x", "zone", "zone of OrcX01.w3x: entered"),
                          ("OrcX01_03.w3x", "zone", "zone of OrcX01.w3x: not entered by the driver")])

    def test_mission_campaign(self):
        self.assertEqual(CC.mission_campaign("NightElfX01.w3x"), "NightElfX")
        self.assertEqual(CC.mission_campaign("OrcX01_02.w3x"), "OrcX")
        self.assertEqual(CC.mission_campaign("Undead05interlude.w3m"), "Undead")
        self.assertEqual(CC.mission_campaign("BonusCredits.w3m"), "BonusCredits")


class RosterTests(unittest.TestCase):
    def test_parse_roster(self):
        units = CC.parse_roster(["ROSTER 77 Hart player=1 rel=own kind=hero x=-10 y=20 hidden=0 inv=1",
                                 "STATUS map=x", "ROSTER_END 1"])
        self.assertEqual(len(units), 1)
        self.assertEqual((units[0].number, units[0].code, units[0].player, units[0].kind), (77, "Hart", 1, "hero"))
        self.assertTrue(units[0].inv)
        self.assertFalse(units[0].hidden)

    def test_pick_target_skips_hidden_invulnerable_creeps_and_kind(self):
        units = [unit(1), unit(2, kind="unit"), unit(3, hidden=True), unit(4, inv=True), unit(5, player=12),
                 unit(6, rel="friend"), unit(7, player=6)]
        self.assertEqual([u.number for u in CC.pick_target(units, {"kind": "structures"}, set())], [1, 7])
        self.assertEqual([u.number for u in CC.pick_target(units, {"kind": "units"}, set())], [2])
        self.assertEqual([u.number for u in CC.pick_target(units, {"kind": "all", "players": [12]}, set())], [5])
        self.assertEqual([u.number for u in CC.pick_target(units, {"kind": "structures", "players": [6]}, {1})],
                         [7])
        gates = [unit(30, "neutral", "destructable", code="DTg1"), unit(31, "neutral", "destructable", code="LTlt"),
                 unit(32, "neutral", "destructable", code="DTg3", inv=True)]
        self.assertEqual([u.number for u in CC.pick_target(gates + units, {"kind": "destructables",
                                                                          "rawcodes": ["DTg1", "DTg3"]}, set())], [30])


class DriverTests(unittest.TestCase):
    def test_destroy_gives_each_unit_its_nearest_target_then_kills_stale_ones_directly(self):
        game = FakeGame(own=[unit(10, "own", "hero", 1, 0, 0), unit(11, "own", "unit", 1, 1000, 0)],
                        enemy=[unit(20, x=50), unit(21, x=900), unit(22, x=5000)])
        drive = driver(game)
        self.assertFalse(drive.destroy({"kind": "structures"}, 0.0))
        self.assertEqual(game.sent[-1], ["select 10", "smart 20", "select 11", "smart 21"])
        game.units["enemy"] = [unit(21, x=900), unit(22, x=5000)]  # 20 died; 10 is free again
        self.assertFalse(drive.destroy({"kind": "structures"}, 10.0))
        self.assertEqual(game.sent[-1], ["select 10", "smart 22"])
        self.assertFalse(drive.destroy({"kind": "structures"}, 50.0))  # 21 has stood for 50 s: direct kill
        self.assertEqual(game.sent[-1], ["unit kill 21"])  # by number: a `select` can be a target click
        self.assertEqual(drive.run.direct_kills, 1)
        game.units["enemy"] = []
        self.assertTrue(drive.destroy({"kind": "structures"}, 51.0))

    def test_goto_orders_the_army_to_the_rect_and_ends_inside(self):
        game = FakeGame(own=[unit(10, "own", "hero", 1, 0, 0)])
        drive = driver(game)
        self.assertFalse(drive.goto({"rect": "gg_rct_Goal"}, 0.0))
        self.assertEqual(game.sent[-1], ["select 10", "smartpoint 200 200"])
        game.units["own"] = [unit(10, "own", "hero", 1, 150, 150)]
        self.assertTrue(drive.goto({"rect": "gg_rct_Goal"}, 5.0))

    def test_goto_with_a_unit_waits_for_that_unit(self):
        game = FakeGame(own=[unit(10, "own", "hero", 1, 0, 0, code="Orex"), unit(11, "own", "unit", 1, 150, 150, code="ngzc")])
        step = {"rect": "gg_rct_Goal", "unit": "Orex"}
        self.assertFalse(driver(game).goto(step, 0.0))  # the pet is inside, Rexxar is not
        game.units["own"][0] = unit(10, "own", "hero", 1, 160, 160, code="Orex")
        self.assertTrue(driver(game).goto(step, 1.0))

    def test_victory_dialog_gets_continue_other_dialogs_their_first_plain_button(self):
        game = FakeGame()
        drive = driver(game)
        drive.answer([("5", "9", "|cffffcc00Q|ruit Mission"), ("5", "8", "|cffffcc00C|rontinue")], 0)
        self.assertEqual(game.sent[-1], ["jassdialog 5 8"])
        drive.answer([("6", "1", "Quit"), ("6", "2", "Stay")], -1)
        self.assertEqual(game.sent[-1], ["jassdialog 6 2"])
        drive.answer([("6", "1", "Quit"), ("6", "2", "Stay")], -1)  # the same button is not clicked twice
        self.assertEqual(len(game.sent), 2)

    def test_tick_skips_cinematics_follows_zones_and_finishes_on_the_next_mission(self):
        def look(map_name, t, ui="game", control="1", result="-1"):
            return {"map": f"Maps\\FrozenThrone\\Campaign\\{map_name}", "t": str(t), "ui": ui, "control": control,
                    "result": result, "score": "0"}
        game = FakeGame()
        drive = driver(game, {"steps": [{"wait": 1000}]})
        game.statuses = [look("OrcX01.w3x", 20, "cinematic", "0"), look("OrcX01.w3x", 23, "cinematic", "0"),
                         look("OrcX01_02.w3x", 40), look("OrcX01_02.w3x", 50, result="0"), look("OrcX02.w3x", 5)]
        self.assertFalse(drive.tick())
        self.assertFalse(drive.tick())  # the same map again is no zone change: Escape after 2 s of cinematic
        self.assertEqual(game.sent[-1], ["cinematic stop"])
        self.assertFalse(drive.tick())  # into a zone of the same mission
        self.assertEqual(drive.run.zones, ["OrcX01_02.w3x"])
        self.assertFalse(drive.tick())
        self.assertTrue(drive.tick())
        self.assertEqual((drive.run.result, drive.run.ending), ("finished", "own"))
        self.assertEqual(drive.run.next_map, "Maps/FrozenThrone/Campaign/OrcX02.w3x")

    def test_give_waits_for_the_shown_carrier_then_fills_it(self):
        game = FakeGame(own=[unit(40, "friend", "structure", 4, code="h003", hidden=True)])
        drive = driver(game)
        self.assertFalse(drive.give({"give": "h003", "items": ["ratc", "rde1"]}, 10.0))  # still hidden
        game.units["own"] = [unit(40, "friend", "structure", 4, code="h003")]
        self.assertTrue(drive.give({"give": "h003", "items": ["ratc", "rde1"]}, 20.0))
        self.assertEqual(game.sent[-1], ["select 40", "give item ratc", "give item rde1"])

    def test_expect_passes_on_the_items_and_blocks_after_its_timeout(self):
        step = {"expect": "h003", "items": ["ratc", "rde1"], "timeout": 60}
        game = FakeGame(own=[unit(40, "friend", "structure", 12, code="h003", items=["rde1", "ratc", "pghe"])])
        self.assertTrue(driver(game).expect(step, 0.0))
        game.units["own"] = [unit(40, "friend", "structure", 12, code="h003", items=["ratc"])]
        drive = driver(game)
        self.assertFalse(drive.expect(step, 30.0))
        with self.assertRaisesRegex(CC.Blocked, "h003 carries ratc; expected ratc,rde1"):
            drive.expect(step, 61.0)

    def test_a_plan_that_falls_short_ends_with_one_scripted_win(self):
        game = FakeGame()
        drive = driver(game)
        self.assertFalse(drive.give_up("plan done"))
        self.assertEqual(game.sent[-1], ["win"])
        self.assertEqual(drive.run.fallback, "plan done")
        self.assertTrue(drive.give_up("still nothing"))  # the second time it is the blocker
        self.assertEqual((drive.run.result, drive.run.detail), ("blocker", "still nothing"))
        strict = driver(FakeGame(), scripted_win=False)
        self.assertTrue(strict.give_up("plan done"))
        self.assertEqual(strict.run.result, "blocker")

    def test_menu_marker_is_the_disconnect_of_a_finished_game(self):
        self.assertTrue(CC.MENU_RE.search("CL_Disconnect: Game ended."))
        self.assertFalse(CC.MENU_RE.search("CL_Disconnect: Server disconnected"))

    def test_an_interlude_won_and_changed_between_two_looks_finishes(self):
        def look(name, t, player):
            return {"map": f"Maps\\Campaign\\{name}", "t": str(t), "player": player, "ui": "cinematic",
                    "control": "0", "result": "-1", "score": "0"}
        game = FakeGame()
        game.statuses = [look("Human02Interlude.w3m", 30, "3"), look("Human03.w3m", 1, "1")]  # each map seats its own
        drive = driver(game, {"steps": []})
        self.assertFalse(drive.tick())
        game.output = ["WC3: player 3 removed: victory"]  # CustomVictoryBJ(p, false, false), then ChangeLevel
        self.assertTrue(drive.tick())
        self.assertEqual((drive.run.result, drive.run.next_map), ("finished", "Maps/Campaign/Human03.w3m"))

    def test_a_credits_map_won_and_left_between_two_looks_finishes(self):
        game = FakeGame()
        game.statuses = [{"map": "Maps\\Campaign\\BonusCredits.w3m", "t": "23.9", "player": "0", "ui": "cinematic",
                          "control": "0", "result": "-1", "score": "0"}]
        drive = driver(game, {"steps": []})
        drive.args.menu_wait = 0.0
        self.assertFalse(drive.tick())
        game.output = ["WC3: player 0 removed: victory", "CL_Disconnect: Game ended."]
        self.assertTrue(drive.tick())  # silence, with no menu wait left
        self.assertEqual((drive.run.result, drive.run.ending, drive.run.detail),
                         ("finished", "own", "victory; the campaign returned to the menu"))
        game.output = ["WC3: player 1 removed: victory", "CL_Disconnect: Game ended."]  # another player's victory
        drive = driver(game, {"steps": []})
        drive.args.menu_wait = 0.0
        self.assertTrue(drive.tick())
        self.assertEqual(drive.run.result, "blocker")

    def test_markdown_counts_finished_missions(self):
        runs = [CC.Run("Human07.w3m", "The Culling", "finished", "victory; next map Maps/Campaign/Human08.w3m loaded",
                       ending="own", sim=600.0, direct_kills=2,
                       quests=["done required Purge the City", "open optional The Inn"]),
                CC.Run("Human08.w3m", result="finished", detail="victory", ending="win", fallback="plan done"),
                CC.Run("Human09.w3m", result="blocker", detail="defeat")]
        text = CC.render_markdown(runs)
        self.assertIn("2 of 3 missions finished, 1 by their own victory", text)
        self.assertIn("| The Culling | `Human07.w3m` | finished | 10.0 min |", text)
        self.assertIn("2 direct kills", text)
        self.assertIn("quests done 1/2, open: The Inn", text)
        self.assertIn("| finished (scripted win) |", text)
        self.assertIn("plan fell short: plan done", text)


if __name__ == "__main__":
    unittest.main()

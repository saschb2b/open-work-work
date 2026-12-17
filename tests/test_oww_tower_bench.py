"""Engine-level tower measurements, without game data or a retail installation."""
from itertools import product
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import oww_tower_bench as bench


class TowerBench(unittest.TestCase):
    def test_real_attacks_cover_the_table_and_each_weapon(self):
        lanes = bench.lanes()
        self.assertEqual(len(lanes), len({lane.name for lane in lanes}))
        self.assertLessEqual(len(lanes), 14*14)
        grid = {(lane.attack, lane.defense) for lane in lanes if lane.name.startswith("attack.")}
        self.assertEqual(grid, set(product(bench.ATTACKS, bench.DEFENSES)))
        self.assertEqual(len(grid), 49)
        self.assertEqual({lane.weapon for lane in lanes}, {
            "normal", "instant", "missile", "msplash", "mbounce", "mline", "artillery", "aline"})
        self.assertTrue(any(lane.point for lane in lanes))
        variants = {(lane.weapon, lane.ability) for lane in lanes if lane.ability}
        self.assertEqual(variants, set(product(bench.WEAPONS, bench.EFFECTS.values())))

    def test_fixture_has_one_order_per_lane_and_no_missing_objects(self):
        script, units, schema = bench.fixture()
        self.assertEqual(script.count("call TB_Lane("), len(bench.lanes()))
        self.assertIn(b"hgtw", units)
        self.assertIn("attack.pierce.fort", schema)
        self.assertIn("script.magic.fire.small", schema)
        self.assertIn("script.normal.cold.medium", schema)
        self.assertIn("script.spells.lightning.divine", schema)
        self.assertEqual((script, units, schema), bench.fixture())

    def test_mismatch_names_the_field_and_both_measurements(self):
        schema = {"attack.pierce.fort": ("hits", "life")}
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "comparison.csv"
            different = bench.compare(path, schema, ["attack.pierce.fort 1 50"], ["attack.pierce.fort 1 75"])
            self.assertEqual(different, [("attack.pierce.fort", "life", 50, 75)])
            self.assertIn("attack.pierce.fort,life,50,75", path.read_text(encoding="utf-8"))
            line = bench.summary(1, [("armor.chaos.-4", "first_x100", 12192, 12193)])
            self.assertIn("armor.chaos.-4  first 121.92 / 121.93", line)

    def test_summary_shows_a_cadence_error_even_after_many_identical_spill_failures(self):
        diff = [("weapon.aline", "at160_x100", 0, 5000)]
        diff.extend((f"effect.aline.{i}", "at160_x100", 0, 5000) for i in range(14))
        diff.append(("rate.fast", "starts", 13, 12))
        display = bench.summary(20, diff)
        self.assertIn("16/20 cases differ", display)
        self.assertIn("weapon.aline  at160 0.00 / 50.00", display)
        self.assertIn("15 cases", display)
        self.assertIn("rate.fast  starts 13 / 12", display)

    def test_missing_duplicate_unexpected_or_bad_observations_never_pass(self):
        for rows in ([], ["a 1", "a 1"], ["b 1"], ["a 1 2"], ["a broken"]):
            with self.subTest(rows=rows), self.assertRaises(ValueError):
                bench.decode({"a": ("life",)}, rows)
        with self.assertRaisesRegex(ValueError, "outside"):
            bench.decode({"invalid": ("count",)}, ["invalid 1"])

    def test_bad_recording_cannot_replace_the_reference_or_leave_a_stale_report(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            arena = root / "test.w3x"
            arena.write_bytes(b"fixture")
            args = Mock(misc=None, record=False, ensure=True, timeout=60)
            schema = {"rate.fast": ("starts",), "invalid": ("count",)}
            report = root / "build/tower-bench/comparison.csv"
            trace = ["rate.fast 13", "invalid 0"]

            def sample(target, result, out, timeout):
                rows = [*trace, "done S end"]
                Path(out).write_text("".join(f'call Preload( "PROBE {row}" )\n' for row in rows), encoding="utf-8")
                return True, "ok"

            with (patch.object(bench.oww, "ROOT", root), patch.object(bench.oww, "data_dir", return_value=root),
                  patch.object(bench.oww, "main_checkout", return_value=root),
                  patch.object(bench.oww, "run_make", return_value=(True, "ok")),
                  patch.object(bench, "prepare", return_value=(arena, schema)),
                  patch.object(bench.parity.oww_retail, "run", side_effect=sample) as retail,
                  patch.object(bench.parity, "native", return_value=trace.copy()), patch("builtins.print")):
                self.assertEqual(bench.run(args), 0)
                self.assertTrue(report.exists())
                args.record = True
                trace.pop()
                with self.assertRaisesRegex(ValueError, "missing 1"):
                    bench.run(args)
                self.assertFalse(report.exists())
                self.assertFalse(report.with_suffix(".json").exists())
                args.record = args.ensure = False
                retail.reset_mock()
                self.assertEqual(bench.run(args), 0)
                retail.assert_not_called()


if __name__ == "__main__":
    unittest.main()

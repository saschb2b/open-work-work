"""Short agent feedback must preserve evidence, failures and the checks a rerun performs."""
import contextlib
from io import StringIO
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import lint
import oww
import oww_parity as parity


class Feedback(unittest.TestCase):
    def test_help_shows_the_index_and_defers_examples(self):
        for args in (["--help"], ["--examples"]):
            with (patch.object(sys, "argv", ["oww.py", *args]), contextlib.redirect_stdout(StringIO()) as out,
                  self.assertRaises(SystemExit) as stopped):
                oww.main()
            self.assertEqual(stopped.exception.code, 0)
            help_text = out.getvalue()
            if args == ["--help"]:
                self.assertIn("loop", help_text)
                self.assertIn("--examples", help_text)
                self.assertNotIn("tools/oww.py parity PROBE", help_text)
            else:
                self.assertIn("tools/oww.py parity PROBE", help_text)

    def test_instruction_budget_counts_utf8_bytes(self):
        with patch.object(lint, "read_text", return_value="é" * 4097):
            self.assertTrue(any("AGENTS.md" in line for line in lint.check_agent_rules([])))

    def test_large_pass_counts_runs_and_keeps_warnings(self):
        lines = ["=== 12/12 assertions passed in 3 test(s) ==="] * 20
        lines += [f"editor: error: bad argument {i}" for i in range(100)]
        lines += ["path.c:7: warning: unused foo"] * 3
        result = oww.complaints_of(lines, "test")
        self.assertIn("240/240 assertions passed in 60 test(s)", "\n".join(result))
        self.assertIn("path.c:7: warning: unused foo  [x3]", result)
        self.assertLessEqual(len(result), 8)
        self.assertIn("more", result[-1])

    def test_failure_after_noise_still_shows_its_location_and_counts(self):
        lines = [f"editor: error: bad argument {i}" for i in range(100)]
        lines += ["    FAIL [unit] order() [test.c:11]: 1 != 2",
                  "=== 4/5 assertions passed in 2 test(s) ===", "make: *** [test] Error 1"]
        result = oww.complaints_of(lines, "test")
        for line in lines[-3:]:
            self.assertIn(line, result)

    def test_failure_outranks_a_page_of_warnings(self):
        warnings = [f"file.c:{i}: warning: old" for i in range(100)]
        fail = "    FAIL [unit] order() [test.c:11]: 1 != 2"
        self.assertIn(fail, oww.complaints_of(warnings + [fail], "test"))

    def test_parallel_output_does_not_lose_shards_or_adjacent_warnings(self):
        summary = "=== 4/4 assertions passed in 1 test(s) ==="
        lines = [summary, "." + summary, "sample: warning: missing" + summary,
                 "=== 6/6 assertions passed in 1 test(s)other: warning: interrupted"]
        result = oww.complaints_of(lines, "test")
        self.assertIn("18/18 assertions passed in 4 test(s)", "\n".join(result))
        self.assertIn("sample: warning: missing", result)
        self.assertIn("other: warning: interrupted", result)

    def test_summary_does_not_merge_zero_runs_or_failed_assertions_into_passes(self):
        lines = ["=== 0/0 assertions passed in 0 test(s) ===",
                 "=== 2/3 assertions passed in 1 test(s) ==="]
        result = oww.complaints_of(lines + ["=== 4/4 assertions passed in 1 test(s) ==="] * 5, "test")
        for line in lines:
            self.assertIn(line, result)

    def test_diagnostic_quoting_a_summary_does_not_turn_a_crash_into_success(self):
        output = "unexpected output: === 1/1 assertions passed in 1 test(s) ==="
        with (patch.object(oww, "make_prerequisites", return_value=["test-inputs"]),
              patch.object(oww, "run_make", return_value=(True, "ok")),
              patch.object(oww, "keep_log", return_value=Path("test.log")),
              patch.object(oww, "run_owned") as process):
            process.return_value.returncode = 0
            process.return_value.stdout = output
            process.return_value.stderr = ""
            self.assertFalse(oww.run_test("core", "unit.*")[0])

    def test_parity_prints_where_a_long_row_differs(self):
        prefix = "step=10 " + "x " * 400
        a = prefix + "life=60 max=90"
        b = prefix + "life=70 max=90"
        diff = parity.changes(["idle", a, a, "end"], ["idle", b, b, "extra", "end"])
        message = parity.summary(Path("comparison.json"), 4, 5, diff)
        self.assertIn("2/2", message)
        self.assertIn("2x", message)
        self.assertIn("life=60", message)
        self.assertIn("life=70", message)
        self.assertIn("extra", message)
        self.assertIn("comparison.json", message)
        self.assertLess(len(message), 360)
        self.assertEqual(diff[0]["retail"], a)

    def test_report_lists_omissions_and_missing_rows(self):
        diff = parity.changes([str(i) for i in range(10)], [])
        message = parity.summary(Path("comparison.json"), 10, 0, diff)
        self.assertIn("1/-", message)
        self.assertIn("more", message)
        self.assertIn("10", message)
        self.assertEqual(len(diff), 10)

    def test_decimal_padding_does_not_distract_from_the_first_real_difference(self):
        a = "x=1.000 " * 20 + "health=90"
        b = "x=1.000000 " * 20 + "health=91"
        message = parity.summary(Path("comparison.json"), 1, 1, parity.changes([a], [b]))
        for field in ("health=90", "health=91"):
            self.assertIn(field, message)


class Loop(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.report = self.root / "build/parity/walk/comparison.json"
        self.probe = self.root / "tools/parity/probes/walk.j"
        self.probe.parent.mkdir(parents=True)
        self.probe.write_text('function Probe_Start takes nothing returns nothing\n'
                              '    call PreloadGenEnd("result.txt")\nendfunction\n', encoding="utf-8")
        stack = contextlib.ExitStack()
        self.addCleanup(stack.close)
        stack.enter_context(patch.object(oww, "ROOT", self.root))
        stack.enter_context(patch.object(oww, "main_checkout", return_value=self.root))
        stack.enter_context(patch.object(oww, "data_dir", return_value=self.root))
        self.make = stack.enter_context(patch.object(oww, "run_make", return_value=(True, "ok")))
        stack.enter_context(patch.object(oww, "LOGS", self.root / "build/logs"))
        stack.enter_context(patch.object(oww, "make_prerequisites", return_value=["test-bin", "test-assets"]))
        passed = subprocess.CompletedProcess([], 0, "=== 3/3 assertions passed in 1 test(s) ===\n", "")
        self.test = stack.enter_context(patch.object(oww, "run_owned", return_value=passed))
        self.prepare = stack.enter_context(patch.object(parity, "prepare", return_value=self.probe))
        self.retail = stack.enter_context(patch.object(parity.oww_retail, "run", side_effect=self.measure))
        self.native = stack.enter_context(patch.object(parity, "native", return_value=["idle"]))

    def measure(self, target, result, out, timeout):
        Path(out).write_text('call Preload("PROBE idle")\ncall Preload("PROBE done S end")\n', encoding="utf-8")
        return True, "ok"

    def cli(self, *args):
        with (patch.object(sys, "argv", ["oww.py", *args]), contextlib.redirect_stdout(StringIO()),
              contextlib.redirect_stderr(StringIO())):
            return oww.main()

    def test_repeat_runs_fresh_checks_and_never_rerecords(self):
        self.assertEqual(self.cli("parity", "walk", "--ensure"), 0)
        self.assertEqual(self.cli("parity", "walk", "--ensure"), 0)
        self.assertEqual(self.retail.call_count, 2)
        self.assertEqual(self.cli("loop", "orders.*", "walk"), 0)
        self.native.return_value = ["moving"]
        self.assertEqual(self.cli("loop"), 1)
        self.assertEqual(self.test.call_count, 2)
        self.assertEqual([c.args[0] for c in self.make.call_args_list], ["build"] * 2 + ["check", "build"] * 2)
        self.assertEqual(self.make.call_args_list[2].args, ("check", "test-bin", "test-assets"))
        self.assertEqual(json.loads(self.report.read_text(encoding="utf-8"))["rows"], ["moving"])
        self.probe.write_text(self.probe.read_text(encoding="utf-8") + "// edit", encoding="utf-8")
        self.assertEqual(self.cli("loop"), 2)
        self.assertEqual(self.retail.call_count, 2)
        self.assertFalse(self.report.exists())

    def test_failed_checks_stop_before_game_and_remove_stale_report(self):
        self.report.parent.mkdir(parents=True)
        self.report.touch()
        self.make.return_value = False, "compile failed"
        self.assertNotEqual(self.cli("loop", "orders.*", "walk"), 0)
        self.test.assert_not_called()
        self.assertFalse(self.report.exists())
        self.make.return_value = True, "ok"
        self.test.return_value = subprocess.CompletedProcess([], 1, "=== 0/1 assertions passed in 1 test(s) ===", "")
        self.assertNotEqual(self.cli("loop"), 0)
        self.prepare.assert_not_called()
        self.native.assert_not_called()

    def test_test_only_and_no_previous_invocation(self):
        self.assertEqual(self.cli("loop"), 2)
        self.assertEqual(self.cli("loop", "move.*", "--suite", "commands"), 0)
        self.assertEqual(self.cli("loop"), 0)
        command = self.test.call_args.args[0]
        self.assertEqual(Path(command[0]).name, "test_commands" + oww.EXE)
        self.assertEqual(command[1:], ["move.*"])
        self.assertEqual(self.test.call_count, 2)
        self.native.assert_not_called()

    def test_check_warning_and_roc_arguments_survive_a_repeat(self):
        self.make.return_value = True, "check ok\nfoo.c:42: warning: missing type"
        self.assertEqual(self.cli("loop", "orders.*", "--roc"), 0)
        with patch.object(sys, "argv", ["oww.py", "loop"]), contextlib.redirect_stdout(StringIO()) as out:
            self.assertEqual(oww.main(), 0)
        self.assertIn("foo.c:42: warning: missing type", out.getvalue())
        self.assertNotIn("-tft", self.test.call_args.args[0])

    def test_cannot_mix_editions_or_replay_damaged_arguments(self):
        for args in [("orders.*", "walk", "--roc"), ("orders.*", "--import", "test=missing"),
                     ("orders.*", "--suite", "commands", "--roc")]:
            self.assertEqual(self.cli("loop", *args), 2)
        store = self.root / "build/loop.json"
        store.parent.mkdir(exist_ok=True)
        for bad in ("{}", "invalid", json.dumps(dict(cwd=str(Path.cwd()), args=[1]))):
            store.write_text(bad, encoding="utf-8")
            self.assertEqual(self.cli("loop"), 2)
        self.test.assert_not_called()
        self.retail.assert_not_called()

    def test_repeat_preserves_map_and_rereads_imports(self):
        misc = self.root / "misc.txt"
        misc.touch()
        options = ("--stock", "other.w3m", "--import", f"war3mapMisc.txt={misc}")
        self.assertEqual(self.cli("parity", "walk", "--ensure", *options), 0)
        self.assertEqual(self.cli("loop", "orders.*", "walk", *options), 0)
        self.assertEqual(self.cli("loop"), 0)
        self.assertEqual(self.prepare.call_args.args[2], self.root / "other.w3m")
        self.assertEqual(self.prepare.call_args.args[4], [("war3mapMisc.txt", misc)])
        misc.unlink()
        self.assertEqual(self.cli("loop"), 2)
        self.assertFalse(self.report.exists())
        self.assertEqual(self.native.call_count, 3)

    def test_map_comes_from_the_game_or_from_this_checkouts_build(self):
        made = self.root / "build/flat.w3x"
        with patch.object(oww, "data_dir", return_value=self.root / "game"):
            self.assertEqual(self.cli("parity", "walk", "--ensure", "--stock", str(made)), 0)
            self.assertEqual(self.prepare.call_args.args[2], made)
            self.assertEqual(self.cli("parity", "walk", "--stock", str(self.root / "else/flat.w3x")), 2)
            self.assertEqual(self.cli("parity", "walk", "--stock", "../else/flat.w3x"), 2)
            self.assertEqual(self.cli("parity", "walk", "--stock", str(made.with_suffix(".txt"))), 2)
        self.assertEqual(self.prepare.call_count, 1)

    def test_explicit_record_still_measures_and_corrupt_fixture_never_counts(self):
        self.assertEqual(self.cli("parity", str(self.probe), "--record"), 0)
        self.assertEqual(self.cli("parity", "walk", "--record"), 0)
        self.assertEqual(self.retail.call_count, 4)
        fixture = Path(json.loads(self.report.read_text(encoding="utf-8"))["reference"])
        fixture.write_text("{}", encoding="utf-8")
        self.assertEqual(self.cli("parity", "walk", "--ensure"), 2)
        self.assertEqual(self.retail.call_count, 4)
        self.assertFalse(self.report.exists())

    def test_ensure_rechecks_after_another_worktree_records_the_same_probe(self):
        @contextlib.contextmanager
        def lock(path, what):
            key = path.stem
            parity.write(path.with_suffix(".json"), dict(key=key, rows=["idle"]))
            yield

        with patch("oww_shared.locked", side_effect=lock):
            self.assertEqual(self.cli("parity", "walk", "--ensure"), 0)
        self.retail.assert_not_called()


if __name__ == "__main__":
    unittest.main()

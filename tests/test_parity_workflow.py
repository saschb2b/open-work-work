"""Deterministic comparisons and cross-worktree dispatch without game data or GitHub."""
import json
from pathlib import Path
import sys
import tempfile
import time
import unittest
from unittest.mock import Mock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import oww_parity as parity
import oww_queue as queue


class Compare(unittest.TestCase):
    def test_native_quits_as_soon_as_the_trace_is_written(self):
        with tempfile.TemporaryDirectory() as tmp:
            work = Path(tmp)
            target = work / "probe.w3m"
            target.touch()

            def game(name, cmd, timeout, env):
                # A frame is 0.1 s of game time. A probe of 432 s used to end at 360 without its result.
                self.assertEqual((cmd[cmd.index("+com_frame_limit") + 1], timeout), ("6000", 600))
                self.assertIn("com_cmdfile", cmd)
                commands = Path(cmd[cmd.index("com_cmdfile") + 1])
                trace = work / "warcraft-3/CustomMapData/result.txt"
                trace.parent.mkdir()
                trace.write_text('call Preload( "PROBE idle 0" )\ncall Preload( "PROBE done S end" )\n',
                                 encoding="utf-8")
                deadline = time.monotonic() + 3
                while not commands.exists() and time.monotonic() < deadline:
                    time.sleep(0.01)
                self.assertEqual(commands.read_text(encoding="utf-8"), "quit\n")

            with patch.object(parity, "invoke", side_effect=game):
                self.assertEqual(parity.native(work, work, target, "result.txt", 600.0), ["idle 0"])

    def test_prepare_calls_plain_probe_and_replay_does_not_start_retail(self):
        source = "globals\nendglobals\nfunction main takes nothing returns nothing\nendfunction\n"
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            script = root / "probe.j"
            script.write_text('// globals\n// endglobals\nfunction Probe_Start takes nothing returns nothing\n'
                              '    call PreloadGenEnd("result.txt")\nendfunction\n', encoding="utf-8")
            args = Mock(probe=script, stock="map.w3m", record=True, imports=[], timeout=180.0)

            def invoke(name, command, timeout):
                if name == "parity-extract":
                    return source
                self.assertIn("call Probe_Start()", command[-3].read_text(encoding="utf-8"))
                command[-1].write_bytes(b"fixture")

            def retail(target, result, out, timeout):
                self.assertEqual((result, timeout), ("result.txt", 180.0))
                Path(out).write_text('call Preload( "PROBE idle 0" )\ncall Preload( "PROBE done S end" )\n',
                                     encoding="utf-8")
                return True, "ok"

            with (patch.object(parity.oww, "ROOT", root), patch.object(parity.oww, "data_dir", return_value=root),
                  patch.object(parity.oww, "main_checkout", return_value=root),
                  patch.object(parity, "invoke", side_effect=invoke),
                  patch.object(parity.oww_retail, "run", side_effect=retail) as wine,
                  patch.object(parity, "native", side_effect=[["idle 0"], ["idle 1"]]),
                  patch.object(parity.oww, "run_make", return_value=(True, "ok")) as make,
                  patch("builtins.print")):
                self.assertEqual(parity.run(args), 0)
                make.assert_called_with("build")
                args.record = False
                self.assertEqual(parity.run(args), 1)
                self.assertEqual(wine.call_count, 2)
                (root / "War3Patch.mpq").touch()
                with self.assertRaisesRegex(ValueError, "record"):
                    parity.run(args)

    def test_a_failed_build_stops_the_run_and_drops_the_old_report(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            script = root / "probe.j"
            script.write_text('function Probe_Start takes nothing returns nothing\n'
                              '    call PreloadGenEnd("result.txt")\nendfunction\n', encoding="utf-8")
            report = root / "build/parity/probe/comparison.json"
            report.parent.mkdir(parents=True)
            report.write_text("{}", encoding="utf-8")
            args = Mock(probe=script, stock="map.w3m", record=False, imports=[], timeout=180.0)
            with (patch.object(parity.oww, "ROOT", root), patch.object(parity.oww, "data_dir", return_value=root),
                  patch.object(parity.oww, "run_make", return_value=(False, "make build: exit 2")),
                  patch.object(parity, "native") as game):
                with self.assertRaisesRegex(ValueError, "exit 2"):
                    parity.run(args)
            game.assert_not_called()
            self.assertFalse(report.exists())

    def test_imports_go_into_the_generated_map_in_order(self):
        with tempfile.TemporaryDirectory() as tmp:
            work = Path(tmp)
            misc, ui = work / "misc.txt", work / "ui.txt"
            misc.write_text("[Misc]\nFollowRange=200\n", encoding="utf-8")
            ui.write_text("x\n", encoding="utf-8")
            pairs = parity.import_specs([f"war3mapMisc.txt={misc}", f"UI\\x.txt={ui}"])
            self.assertEqual(pairs, [("war3mapMisc.txt", misc.resolve()), ("UI\\x.txt", ui.resolve())])
            calls = []

            def invoke(name, command, timeout):
                calls.append((name, command))
                if name == "parity-extract":
                    return "globals\nendglobals\nfunction main takes nothing returns nothing\nendfunction\n"
                command[-1].write_bytes(name.encode())

            probe = ('// globals\n// endglobals\nfunction Probe_Start takes nothing returns nothing\n'
                     '    call PreloadGenEnd("r.txt")\nendfunction\n')
            with patch.object(parity, "invoke", side_effect=invoke):
                target = parity.prepare(work, work, work / "stock.w3m", probe, pairs)
            self.assertEqual([name for name, _ in calls], ["parity-extract", "parity-map", "parity-import", "parity-import"])
            first, second = calls[2][1], calls[3][1]
            self.assertEqual(first[1:3], ["-imports", target])
            self.assertIn(f"file={misc.resolve()}", first)
            self.assertIn("path=war3mapMisc.txt", first)
            self.assertIn("path=UI\\x.txt", second)
            self.assertEqual(target.read_bytes(), b"parity-import")
            self.assertEqual(sorted(p.name for p in work.glob("import*")), [])

    def test_import_needs_a_path_and_an_existing_file(self):
        with tempfile.TemporaryDirectory() as tmp:
            real = Path(tmp) / "misc.txt"
            real.touch()
            for bad in ("war3mapMisc.txt", f"={real}", f"war3mapMisc.txt={real}.missing"):
                with self.assertRaisesRegex(ValueError, "ARCHIVEPATH=FILE"):
                    parity.import_specs([bad])
            self.assertEqual(parity.import_specs([]), [])

    def test_numeric_fields_ignore_only_extra_zeroes(self):
        retail = ["base p0 max=325.000 life=0.010", "name 1.000"]
        native = ["base p0 max=325.000000 life=0.010000", "name 1.000000"]
        self.assertEqual(parity.changes(retail, native), [])
        self.assertTrue(parity.changes(retail, [native[0].replace("0.010000", "0.010001"), native[1]]))

    def test_only_complete_probe_traces(self):
        row = '\tcall Preload( "PROBE hp 25" )\r\n'
        done = 'call Preload( "PROBE done S end" )\n'
        self.assertEqual(parity.rows('call Preload( "other" )\n' + row * 2 + done), ["hp 25"] * 2)
        for bad in ("", row, done, row + done + row, row + done + done):
            with self.assertRaises(ValueError):
                parity.rows(bad)

    def test_fixture_needs_two_agreeing_retail_runs_and_matches_inputs(self):
        with tempfile.TemporaryDirectory() as tmp:
            fixture = Path(tmp) / "expected.json"
            sample = Mock(side_effect=[["a"], ["b"], ["a"], ["a"]])
            with self.assertRaisesRegex(ValueError, "unstable"):
                parity.reference(fixture, "key", sample)
            self.assertFalse(fixture.exists())
            self.assertEqual(parity.reference(fixture, "key", sample), ["a"])
            self.assertEqual(parity.reference(fixture, "key", None), ["a"])
            with self.assertRaisesRegex(ValueError, "record"):
                parity.reference(fixture, "changed", None)
            self.assertEqual(sample.call_count, 4)
            self.assertEqual(json.loads(fixture.read_text(encoding="utf-8"))["rows"], ["a"])

    def test_diff_keeps_order_and_counts_repeated_differences(self):
        self.assertEqual(parity.changes(["a"], ["a"]), [])
        self.assertTrue(parity.changes(["a", "b"], ["b", "a"]))
        diff = parity.changes(["a", "a", "b"], ["c", "c"])
        self.assertEqual(len(diff), 2)
        self.assertEqual(diff[0]["count"], 2)
        self.assertEqual(diff[0]["retail"], "a")
        self.assertIsNone(diff[1]["oww"])


def issue(number, *labels, body=""):
    return dict(number=number, labels=[dict(name=l) for l in labels], title="test", body=body, assignees=[])


class Queue(unittest.TestCase):
    def test_only_open_candidates_count_as_busy(self):
        groups, busy = queue.plan([dict(issue(12, body="Fixes #2, fixes #3"), pull_request={}),
                                   issue(2, "bug"), issue(3, "enhancement")])
        self.assertEqual(groups, [])
        self.assertEqual(busy, {2: "PR #12"})

    def test_pagination_and_github_failure(self):
        with patch.object(queue.oww, "run_owned") as gh:
            gh.return_value = Mock(returncode=0, stdout='[[{"number":1}],[{"number":2}]]')
            self.assertEqual([x["number"] for x in queue.fetch()], [1, 2])
            self.assertIn("--paginate", gh.call_args.args[0])
            gh.return_value = Mock(returncode=1, stderr="no access")
            with self.assertRaisesRegex(ValueError, "no access"):
                queue.fetch()

    def test_renewal_never_returns_an_issue_that_got_a_pr(self):
        groups, _ = queue.plan([issue(1, "bug", "ui", body="ui.c"), issue(2, "bug", "ui", body="ui.c")])
        with tempfile.TemporaryDirectory() as tmp:
            db = Path(tmp) / "claims"
            self.assertEqual(queue.dispatch(db, groups, "first", "ui", 0)["ids"], [1, 2])
            now, _ = queue.plan([issue(2, "bug", "ui", body="ui.c")])
            self.assertEqual(queue.dispatch(db, now, "first", "ui", 1)["ids"], [2])

    def test_auto_spreads_equal_priority_work(self):
        groups, _ = queue.plan([issue(1, "bug", "ui"), issue(2, "bug", "ui"), issue(3, "bug", "jass")])
        with tempfile.TemporaryDirectory() as tmp:
            db = Path(tmp) / "claims"
            self.assertEqual(queue.dispatch(db, groups, "first", "auto", 0)["lane"], "ui")
            self.assertEqual(queue.dispatch(db, groups, "second", "auto", 1)["lane"], "jass")

    def test_group_shared_probe_without_grouping_every_runner_invocation(self):
        items = [issue(1, "parity", "ai", body="s_ai_cast.c measured with tools/parity/probes/ai.j"),
                 issue(2, "parity", "ai", body="tools/parity/probes/ai.j"),
                 issue(3, "bug", "ui", body="run tools/oww.py"),
                 issue(4, "bug", "ui", body="run tools/oww.py")]
        groups, _ = queue.plan(items)
        self.assertEqual([g["ids"] for g in groups], [[1, 2], [3], [4]])

    def test_group_by_source_and_separate_measurements_and_work_in_progress(self):
        items = [issue(1, "parity", "ai", "gameplay", body="in skills/s_ai_cast.c"),
                 issue(2, "bug", "ai", body="in s_ai_cast.c"),
                 issue(3, "parity", "ai", "needs-measurement", body="in s_ai_cast.c"),
                 issue(4, "bug", "ui"), issue(5, "enhancement"), issue(6, "bug", "jass"),
                 dict(issue(7, "bug"), assignees=[dict(login="dev")]),
                 dict(issue(8, body="Fixes #4. Part of #6. Related to #1."), pull_request={})]
        groups, busy = queue.plan(items)
        self.assertEqual([g["ids"] for g in groups], [[1, 2], [3]])
        self.assertEqual([g["lane"] for g in groups], ["ai", "measure"])
        self.assertEqual(set(busy), {4, 6, 7})

    def test_priority_and_cross_worktree_claims(self):
        groups, _ = queue.plan([issue(1, "bug", "ui"), issue(2, "parity", "priority:high", "jass")])
        with tempfile.TemporaryDirectory() as tmp:
            db = Path(tmp) / "queue.db"

            def pick(owner, lane="auto", now=100):
                return queue.dispatch(db, groups, owner, lane, now)

            self.assertEqual(pick("one")["ids"], [2])
            self.assertEqual(pick("one")["ids"], [2])
            self.assertEqual(pick("two")["ids"], [1])
            self.assertIsNone(pick("three"))
            pick("one", "release")
            self.assertEqual(pick("three", "jass")["ids"], [2])
            self.assertEqual(pick("four", "ui", 100000)["ids"], [1])


if __name__ == "__main__":
    unittest.main()

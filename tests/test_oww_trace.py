#!/usr/bin/env python3
"""tools/oww_trace.py (`tools/oww.py trace`): the gdb command file it writes, the parser of gdb's output against a
fake gdb, and, where gcc and gdb are installed, one real trace of a tiny C program. make test-exit-with-parent runs
this."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import oww  # noqa: E402
import oww_trace  # noqa: E402


def parse_args(*argv: str) -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    oww_trace.add_arguments(parser)
    return parser.parse_args(list(argv))


# What gdb prints for a run with one --at (two hits, then --max), a --break and a --watch.
GDB_OUTPUT = """\
No source file named g_save.c.
Breakpoint 1 (g_save.c:120) pending.
=== starting
OWWTRACE-BEGIN at 0
hero=Paladin hp=650.000000
OWWTRACE-END

OWWTRACE-BEGIN break 0
#0  WriteFooter (f=0x1) at g_save.c:1586
args:
f = 0x1
locals:
payload = 3
OWWTRACE-END

OWWTRACE-BEGIN watch 0
0 -> 1000
Line 48 of "games/warcraft-3/game/tests/t_sacrifice.c" starts at address 0x1 <f+2> and ends at 0x3.
OWWTRACE-END

OWWTRACE-BEGIN at 0
hero=Paladin hp=640.000000
OWWTRACE-END
No symbol "hpp" in current context.
=== 18/18 assertions passed in 2 test(s) ===
[Inferior 1 (process 42) exited normally]

OWWTRACE-EXIT 0
"""

CRASH_OUTPUT = """\
Program received signal SIGSEGV, Segmentation fault.

OWWTRACE-BEGIN crash
#0  0x1 in main (argc=2) at t.c:13
OWWTRACE-END
"""

# A fake gdb: keeps its command file and arguments beside itself and prints OUT, as gdb would.
FAKE_GDB = """#!{python}
import pathlib, shutil, sys
here = pathlib.Path(sys.argv[0]).resolve().parent
args = sys.argv[1:]
shutil.copy(args[args.index("-x") + 1], here / "seen.gdb")
(here / "seen.args").write_text("\\n".join(args[args.index("--args") + 1:]), encoding="utf-8")
sys.stdout.write((here / "out.txt").read_text(encoding="utf-8"))
"""

TINY_C = """\
#include <stdio.h>
struct ent { const char *name; float hp; };
int counter;
static void step(struct ent *e, int i) {
    e->hp -= 1.5f;
    counter += i;
}
int main(int argc, char **argv) {
    struct ent e = { "Paladin", 100.0f };
    for (int i = 0; i < 50; i++)
        step(&e, i);
    printf("=== 1/1 assertions passed in 1 test(s) ===\\n");
    if (argc > 1) { int *volatile p = 0; *p = 1; }
    return 0;
}
"""


class Script(unittest.TestCase):
    def test_probe_with_a_format_prints_it_and_stops_after_max(self):
        plan = oww_trace.plan_of(parse_args("core", "--at", "g_save.c:120", "hero=%s \"hp\"=%f", "ent->name",
                                            "ent->hp", "--max", "4"))
        script = oww_trace.gdb_script(plan)
        self.assertIn("break g_save.c:120\n", script)
        self.assertIn('printf "hero=%s \\"hp\\"=%f", ent->name, ent->hp\n', script)
        self.assertIn("if $oww_n0 >= 4\ndisable $oww_b0\nend\ncontinue\nend\n", script)
        self.assertIn("set breakpoint pending on", script)
        self.assertTrue(script.rstrip().endswith('printf "\\nOWWTRACE-EXIT %d\\n", $_exitcode\nend'))

    def test_probe_without_a_format_outputs_each_expression_by_name(self):
        plan = oww_trace.plan_of(parse_args("core", "--at", "f.c:3 if x > 1", "x", "s.rate%2", "--bt"))
        script = oww_trace.gdb_script(plan)
        self.assertIn("break f.c:3 if x > 1\n", script)
        self.assertIn('printf "x="\noutput x\nprintf " s.rate%%2="\noutput s.rate%2\n', script)
        self.assertIn(f"bt {oww_trace.BT_FRAMES}\n", script)

    def test_break_prints_backtrace_args_and_locals_once(self):
        script = oww_trace.gdb_script(oww_trace.plan_of(parse_args("core", "--break", "g.c:9")))
        self.assertIn("tbreak g.c:9\ncommands\nsilent\n", script)
        self.assertIn("info args\n", script)
        self.assertIn("info locals\n", script)

    def test_watch_is_set_where_watch_from_is_reached(self):
        script = oww_trace.gdb_script(oww_trace.plan_of(parse_args("core", "--watch", "level.time",
                                                                   "--watch-from", "G_Init")))
        start = script.index("tbreak G_Init\nrun\nif $_isvoid($_exitcode)\n")
        self.assertLess(start, script.index("watch -l *$oww_w0p"))
        self.assertIn("set $oww_w0p = &(level.time)", script)
        self.assertIn("OWWTRACE-NEVER G_Init", script)
        self.assertEqual(script.count("\nrun\n"), 1)

    def test_nothing_to_trace_is_refused(self):
        with self.assertRaises(SystemExit):
            oww_trace.plan_of(parse_args("core"))

    def test_a_missing_path_is_named_before_any_build(self):
        plan = oww_trace.plan_of(parse_args("core", "--at", "games/warcraft-3/game/nope.c:3"))
        with self.assertRaises(SystemExit) as raised:
            oww_trace.check_locations(plan)
        self.assertIn("nope.c", str(raised.exception))
        oww_trace.check_locations(oww_trace.plan_of(parse_args("core", "--at", "tools/oww.py:3", "--at", "x.c:1")))


class Parser(unittest.TestCase):
    def test_hits_exit_and_gdb_errors(self):
        result = oww_trace.parse(GDB_OUTPUT)
        self.assertEqual([h[0] for h in result.hits], ["at", "break", "watch", "at"])
        self.assertEqual(result.hits[0][2], "hero=Paladin hp=650.000000")
        self.assertEqual(result.exit, "0")
        self.assertEqual(result.crash, "")
        self.assertEqual(result.complaints, ['No symbol "hpp" in current context.'])
        self.assertEqual(result.unknown, {"g_save.c"})

    def test_crash_has_its_backtrace_and_no_exit(self):
        result = oww_trace.parse(CRASH_OUTPUT)
        self.assertEqual(result.exit, "")
        self.assertIn("main (argc=2) at t.c:13", result.crash)

    def test_report_names_each_hit_its_place_and_what_never_ran(self):
        plan = oww_trace.plan_of(parse_args("core", "--at", "g_save.c:120", "x", "--at", "nope.c:1",
                                            "--break", "g_save.c:1586", "--watch", "level.time", "--max", "2"))
        text = "\n".join(oww_trace.report(plan, oww_trace.parse(GDB_OUTPUT + "No source file named nope.c.\n")))
        self.assertIn("g_save.c:120 #1: hero=Paladin hp=650.000000", text)
        self.assertIn("g_save.c:120 #2: hero=Paladin hp=640.000000", text)
        self.assertIn("g_save.c:120: stopped printing after 2 hits (--max 2)", text)
        self.assertIn("g_save.c:1586: first hit\n#0  WriteFooter", text)
        self.assertIn("level.time #1: 0 -> 1000 at games/warcraft-3/game/tests/t_sacrifice.c:48", text)
        self.assertIn("nope.c:1: never hit (gdb did not find it at the start", text)


@unittest.skipIf(os.name == "nt", "the fake gdb is a script with a #! line")
class FakeGdb(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.tmp, True)
        gdb = self.tmp / "gdb"
        gdb.write_text(FAKE_GDB.format(python=sys.executable), encoding="utf-8", newline="\n")
        gdb.chmod(0o755)
        for patch in (mock.patch.dict(os.environ, {"PATH": f"{self.tmp}{os.pathsep}{os.environ.get('PATH', '')}"}),
                      mock.patch.object(oww, "LOGS", self.tmp / "logs"),
                      mock.patch.object(oww, "run_make", return_value=(True, ""))):
            patch.start()
            self.addCleanup(patch.stop)

    def trace(self, out: str, *argv: str) -> tuple[bool, str]:
        (self.tmp / "out.txt").write_text(out, encoding="utf-8")
        return oww_trace.run(parse_args(*argv))

    def test_runs_the_suite_program_with_its_pattern_and_answers_the_hits(self):
        ok, text = self.trace(GDB_OUTPUT, "wc3-engine", "wc3_save.*", "--at", "g_save.c:120", "hp", "--roc",
                              "--break", "g_save.c:1586", "--watch", "level.time")
        self.assertTrue(ok, text)
        args = (self.tmp / "seen.args").read_text(encoding="utf-8").splitlines()
        self.assertTrue(args[0].endswith(f"build/bin/{oww.ENGINE_TESTS}{oww.EXE}"))
        self.assertEqual(args[1:], ["-data", "build/tests", "+dedicated", "1", "+test", "wc3_save.*"])
        self.assertIn("break g_save.c:120", (self.tmp / "seen.gdb").read_text(encoding="utf-8"))
        self.assertIn("g_save.c:120 #1: hero=Paladin", text)
        self.assertIn("=== 18/18 assertions passed", text)
        self.assertTrue((self.tmp / "logs" / "trace-wc3-engine.log").exists())

    def test_a_crash_fails_and_shows_where(self):
        ok, text = self.trace(CRASH_OUTPUT, "core", "x.*", "--at", "t.c:5")
        self.assertFalse(ok)
        self.assertIn("crashed", text)
        self.assertIn("crash:\n#0  0x1 in main", text)

    def test_a_pattern_that_matches_nothing_fails(self):
        ok, text = self.trace("=== 0/0 assertions passed in 0 test(s) ===\nOWWTRACE-EXIT 0\n", "core", "typo*",
                              "--at", "t.c:5")
        self.assertFalse(ok)
        self.assertIn("no test matches 'typo*'", text)


class NoGdb(unittest.TestCase):
    def test_missing_gdb_says_how_to_get_it(self):
        with mock.patch.object(shutil, "which", return_value=None), self.assertRaises(SystemExit) as raised:
            oww_trace.find_gdb()
        self.assertIn("needs gdb", str(raised.exception))


@unittest.skipUnless(shutil.which("gcc") and shutil.which("gdb"), "needs gcc and gdb")
class RealGdb(unittest.TestCase):
    """One real trace: a format probe, a typeless probe, a watch and a crash on a program built here with -O0 -g."""

    def setUp(self):
        oww.add_tool_dirs()
        self.tmp = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.tmp, True)
        (self.tmp / "t.c").write_text(TINY_C, encoding="utf-8", newline="\n")
        self.exe = self.tmp / f"t{oww.EXE}"
        subprocess.run(["gcc", "-O0", "-g", "-o", str(self.exe), "t.c"], cwd=self.tmp, check=True)

    def trace(self, *argv: str, crash: bool = False) -> tuple[oww_trace.Result, oww_trace.Plan]:
        plan = oww_trace.plan_of(parse_args("core", *argv))
        out, timed_out = oww_trace.run_gdb(shutil.which("gdb"), plan, [str(self.exe), *(["crash"] if crash else [])],
                                           self.tmp, 120)
        self.assertFalse(timed_out)
        return oww_trace.parse(out), plan

    def test_values_at_a_line_bounded_by_max_and_a_watch(self):
        result, plan = self.trace("--at", "t.c:5", "hero=%s hp=%.1f", "e->name", "e->hp", "--at", "t.c:6", "i",
                                  "--watch", "counter", "--max", "3")
        at = [body for kind, index, body in result.hits if kind == "at" and index == 0]
        self.assertEqual(at, ["hero=Paladin hp=100.0", "hero=Paladin hp=98.5", "hero=Paladin hp=97.0"])
        self.assertEqual([b for k, i, b in result.hits if k == "at" and i == 1], ["i=0", "i=1", "i=2"])
        watched = [body.splitlines()[0] for kind, _, body in result.hits if kind == "watch"]
        self.assertEqual(watched, ["0 -> 1", "1 -> 3", "3 -> 6"])
        self.assertEqual(result.exit, "0")
        self.assertIn("counter #1: 0 -> 1 at ", "\n".join(oww_trace.report(plan, result)))

    def test_a_crash_has_its_backtrace(self):
        result, _ = self.trace("--break", "main", crash=True)
        self.assertEqual(result.exit, "")
        self.assertIn("main (", result.crash)
        self.assertEqual([kind for kind, _, _ in result.hits], ["break"])


if __name__ == "__main__":
    unittest.main()

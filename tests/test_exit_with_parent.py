#!/usr/bin/env python3
"""com_exit_with_parent (docs/architecture/runtime.md): a hidden run (vid_hidden 1) and the test program end by
themselves when the process that started them is gone; a run a person plays does not, and `+set` forces either way.

Each run is a dedicated server on a fixture map (no window, so CI needs no display); the cvar's default reads
vid_hidden only, so `+set vid_hidden 1` stands for a hidden window. A helper process starts the game and is then
killed or ends, as a crashed capture script or a closed agent session would. make test-exit-with-parent runs this.
"""
import argparse
import os
from pathlib import Path
import re
import signal
import subprocess
import sys
import tempfile
import time
import unittest

MAP = "Maps/Launch-lobby.w3m"  # a fixture map of build/tests/tests.mpq (test-assets)
READY_S = 120  # seconds a run may take to load the map under CI load
GONE_S = 30    # seconds the game may take to notice and quit; it checks once a second
STAYS_S = 5    # seconds a run told to stay is watched after its parent is gone: five of the game's checks
EXIT_LINE = "com_exit_with_parent: the process that started this one"

# The helper: starts the game with its output in a log, prints the game's pid, then waits for its stdin to close
# (it then ends normally) or to be killed. It never waits for the game, as a crashed script would not.
HELPER = """
import subprocess, sys
log = open(sys.argv[1], "w")
game = subprocess.Popen(sys.argv[2:], stdout=log, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL)
print(game.pid, flush=True)
sys.stdin.read()
"""


def alive(pid: int) -> bool:
    """A zombie no one has reaped yet has ended: on Linux /proc says so; elsewhere init reaps orphans at once."""
    try:
        os.kill(pid, 0)
    except (ProcessLookupError, PermissionError):
        return False
    stat = Path(f"/proc/{pid}/stat")
    try:
        return stat.read_text().rsplit(")", 1)[1].split()[0] != "Z" if stat.exists() else True
    except (OSError, IndexError):
        return False


def wait_for(condition, seconds: float) -> bool:
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        if condition():
            return True
        time.sleep(0.1)
    return condition()


@unittest.skipIf(os.name == "nt", "the parent's end is simulated with POSIX signals; Windows CI runs only make "
                 "test-windows (docs/windows-build.md), where the Windows code is compiled but this suite is not run")
class ExitWithParentTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.home = Path(self.tmp.name)
        # The game's user folder (config, logs) is a scratch one, never the developer's.
        self.env = {**os.environ, "XDG_DATA_HOME": str(self.home), "APPDATA": str(self.home)}
        self.games: list[int] = []

    def tearDown(self):
        for pid in self.games:  # a game this test started never outlives it, whatever failed
            if alive(pid):
                os.kill(pid, signal.SIGKILL)
        self.tmp.cleanup()

    @staticmethod
    def end_helper(helper: subprocess.Popen) -> None:
        if helper.poll() is None:
            helper.kill()
        helper.wait()
        for pipe in (helper.stdin, helper.stdout):
            if not pipe.closed:
                pipe.close()

    def command(self, binary: str, *extra: str) -> list[str]:
        return [binary, "-data", ARGS.data, "+dedicated", "1", "+map", MAP, *extra]

    def start(self, binary: str, *extra: str) -> tuple[subprocess.Popen, int, Path]:
        """The helper and the game it started, once the game is in its main loop."""
        log = self.home / f"game-{len(self.games)}.log"
        helper = subprocess.Popen([sys.executable, "-c", HELPER, str(log), *self.command(binary, *extra)],
                                  stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, env=self.env)
        self.addCleanup(self.end_helper, helper)
        pid = int(helper.stdout.readline())
        self.games.append(pid)
        ready = wait_for(lambda: "OpenWarcraft3 initialized." in log.read_text(errors="replace") or not alive(pid),
                         READY_S)
        self.assertTrue(ready and alive(pid), "the game did not reach its main loop:\n" + log.read_text())
        return helper, pid, log

    def value(self, binary: str, *extra: str) -> str:
        """The cvar as the run that starts with these arguments has it, read from the console's cvarlist. (A bare
        `+com_exit_with_parent` would not print it: a known cvar's `+name` with no value sets it to 1.)"""
        out = subprocess.run(self.command(binary, *extra, "+cvarlist", "+com_frame_limit", "5"),
                             capture_output=True, text=True, timeout=READY_S, env=self.env)
        found = re.search(r'^. com_exit_with_parent +"(\d+)"', out.stdout + out.stderr, re.M)
        self.assertIsNotNone(found, out.stdout + out.stderr)
        return found.group(1)

    def test_defaults(self):
        self.assertEqual(self.value(ARGS.binary), "0", "a visible game must not end with its launcher")
        self.assertEqual(self.value(ARGS.binary, "+set", "vid_hidden", "1"), "1")
        # The documented short form: before vid_hidden was registered it stayed a late command and changed nothing.
        self.assertEqual(self.value(ARGS.binary, "+vid_hidden", "1"), "1")
        self.assertEqual(self.value(ARGS.binary, "+set", "vid_hidden", "1", "+set", "com_exit_with_parent", "0"), "0")
        self.assertEqual(self.value(ARGS.binary, "+set", "com_exit_with_parent", "1"), "1")
        self.assertEqual(self.value(ARGS.tests_binary), "1")

    def test_hidden_run_ends_when_its_parent_is_killed(self):
        helper, pid, log = self.start(ARGS.binary, "+set", "vid_hidden", "1", "+com_frame_limit", "100000000")
        helper.kill()
        helper.wait()
        self.assertTrue(wait_for(lambda: not alive(pid), GONE_S), "the game outlived its killed parent")
        self.assertIn(EXIT_LINE, log.read_text(errors="replace"))

    def test_test_program_ends_when_its_parent_exits(self):
        helper, pid, log = self.start(ARGS.tests_binary, "+com_frame_limit", "100000000")
        helper.stdin.close()  # the helper ends normally, without waiting for the game
        helper.wait(timeout=30)
        self.assertTrue(wait_for(lambda: not alive(pid), GONE_S), "the test program outlived its parent")
        self.assertIn(EXIT_LINE, log.read_text(errors="replace"))

    def test_forced_off_keeps_running(self):
        helper, pid, log = self.start(ARGS.binary, "+set", "vid_hidden", "1", "+set", "com_exit_with_parent", "0",
                                      "+com_frame_limit", "100000000")
        helper.kill()
        helper.wait()
        self.assertFalse(wait_for(lambda: not alive(pid), STAYS_S), "a run told to stay ended with its parent")
        self.assertNotIn(EXIT_LINE, log.read_text(errors="replace"))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", default="build/bin/openwarcraft3")
    parser.add_argument("--tests-binary", default="build/bin/openwarcraft3-tests")
    parser.add_argument("--data", default="build/tests")
    ARGS, rest = parser.parse_known_args()
    ARGS.binary, ARGS.tests_binary, ARGS.data = (str(Path(p).resolve()) for p in (ARGS.binary, ARGS.tests_binary,
                                                                                    ARGS.data))
    unittest.main(argv=[__file__] + rest)

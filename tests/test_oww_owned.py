#!/usr/bin/env python3
"""tools/oww.py run_owned: a child the tool starts, and what that child starts (make's test programs, a game), is
stopped on every way out of the tool: a timeout, an exception, SIGTERM. make test-exit-with-parent runs this."""
import os
from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import time
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import oww  # noqa: E402

# A child that starts a grandchild (as make starts a test program), writes the grandchild's pid, and waits.
FAMILY = """
import subprocess, sys, time
grandchild = subprocess.Popen([sys.executable, "-c", "import time; time.sleep(600)"])
open(sys.argv[1], "w").write(str(grandchild.pid))
time.sleep(600)
"""

# The same, but the grandchild ignores SIGTERM (#422) and writes its own pid once it does: the child dies on SIGTERM
# and leaves it behind in the group, which only a SIGKILL to the group ends.
STUBBORN_FAMILY = """
import subprocess, sys, time
subprocess.Popen([sys.executable, "-c", "import os, signal, sys, time; signal.signal(signal.SIGTERM, signal.SIG_IGN); "
                  "open(sys.argv[1], 'w').write(str(os.getpid())); time.sleep(600)", sys.argv[1]])
time.sleep(600)
"""

# A tool: installs oww's signal handling and runs the family through run_owned until a signal stops it.
TOOL = """
import sys
sys.path.insert(0, sys.argv[2])
import oww
oww.stop_on_signals()
try:
    oww.run_owned([sys.executable, "-c", sys.argv[3], sys.argv[1]])
except oww.Stopped:
    sys.exit(3)
"""


def alive(pid: int) -> bool:
    """A zombie (Z) has ended. An orphaned one is reaped by init while we look: it shows X (being reaped), then its
    /proc entry vanishes or fails to read with ESRCH after kill(0) found it. Each of those is the end too."""
    try:
        os.kill(pid, 0)
        if not Path("/proc").is_dir():  # macOS: no /proc, kill(0) is all there is
            return True
        stat = Path(f"/proc/{pid}/stat").read_text()
    except (ProcessLookupError, FileNotFoundError):
        return False
    return stat.rsplit(")", 1)[1].split()[0] not in ("Z", "X")


def wait_for(condition, seconds: float) -> bool:
    """Whether condition held once within seconds; it is not asked again after it held."""
    end = time.monotonic() + seconds
    while not condition():
        if time.monotonic() >= end:
            return False
        time.sleep(0.05)
    return True


@unittest.skipIf(os.name == "nt", "process groups and SIGTERM are POSIX; on Windows stop_child uses taskkill /T")
class RunOwnedTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.pidfile = Path(self.tmp.name) / "grandchild"
        self.pids: list[int] = []
        self.addCleanup(lambda: [os.kill(pid, signal.SIGKILL) for pid in self.pids if alive(pid)])

    def grandchild(self) -> int:
        self.assertTrue(wait_for(lambda: self.pidfile.exists() and self.pidfile.read_text(), 30),
                        "the family wrote no grandchild pid")
        self.pids.append(int(self.pidfile.read_text()))
        return self.pids[-1]

    def test_timeout_stops_the_whole_family(self):
        with self.assertRaises(subprocess.TimeoutExpired):
            oww.run_owned([sys.executable, "-c", FAMILY, str(self.pidfile)], timeout=3)
        self.assertTrue(wait_for(lambda: not alive(self.grandchild()), 10), "the grandchild outlived the timeout")

    def sigterm_the_tool(self, family: str) -> int:
        """Runs family under TOOL, sends the tool SIGTERM once the grandchild is up; the grandchild's pid."""
        tool = subprocess.Popen([sys.executable, "-c", TOOL, str(self.pidfile), str(oww.ROOT / "tools"), family])
        self.addCleanup(lambda: tool.poll() is None and tool.kill())
        grandchild = self.grandchild()
        tool.send_signal(signal.SIGTERM)
        self.assertEqual(tool.wait(timeout=30), 3, "the tool did not unwind through Stopped")
        return grandchild

    def test_sigterm_to_the_tool_stops_the_whole_family(self):
        grandchild = self.sigterm_the_tool(FAMILY)
        self.assertTrue(wait_for(lambda: not alive(grandchild), 10), "the grandchild outlived the tool")

    def test_a_grandchild_that_ignores_sigterm_is_killed_after_the_grace(self):
        grandchild = self.sigterm_the_tool(STUBBORN_FAMILY)
        self.assertTrue(wait_for(lambda: not alive(grandchild), 10),
                        "the grandchild that ignores SIGTERM outlived the tool")

    def test_output_and_exit_code_as_subprocess_run(self):
        done = oww.run_owned([sys.executable, "-c", "import sys; print('out'); print('err', file=sys.stderr); "
                              "sys.exit(4)"])
        self.assertEqual((done.returncode, done.stdout.strip(), done.stderr.strip()), (4, "out", "err"))


if __name__ == "__main__":
    unittest.main()

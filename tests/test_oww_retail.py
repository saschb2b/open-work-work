#!/usr/bin/env python3
"""tools/oww_retail.py: a retail run under Wine leaves nothing behind (docs/retail-measurement.md). Fake Xvfb, wine
and wineserver stand in for the real ones, so CI needs neither Wine nor game data: the fake Xvfb hands out a display,
the fake game writes its PreloadGenEnd result and starts a detached "explorer.exe" as Wine's desktop process does,
and the fake wineserver -k ends the prefix's processes. make test-oww-retail runs this."""
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import tempfile
import time
import unittest

TOOLS = Path(__file__).resolve().parent.parent / "tools"
sys.path.insert(0, str(TOOLS))
import oww_retail  # noqa: E402

GONE_S = 10  # seconds a stopped process may take to vanish under CI load

# Xvfb: writes display 57 to the -displayfd pipe, then serves until it is killed.
FAKE_XVFB = """
import os, sys, time
fd = int(sys.argv[sys.argv.index("-displayfd") + 1])
os.write(fd, b"57\\n"); os.close(fd)
open(os.environ["FAKE_LOG"] + ".xvfb", "w").write(str(os.getpid()))
while True: time.sleep(1)
"""

# wine: `wineboot -i` makes the prefix; the game notes its DISPLAY, starts a detached desktop process that only
# wineserver -k ends, writes the result FAKE_RESULT names (if any) and runs until it is killed.
FAKE_WINE = """
import os, subprocess, sys, time
prefix = os.environ["WINEPREFIX"]
if sys.argv[1] == "wineboot":
    os.makedirs(os.path.join(prefix, "drive_c"), exist_ok=True); sys.exit(0)
open(os.environ["FAKE_LOG"] + ".display", "w").write(os.environ["DISPLAY"] + " " + os.environ.get("WAYLAND_DISPLAY", "-"))
desk = subprocess.Popen([sys.executable, "-c", "import time; time.sleep(600)"], start_new_session=True)
open(os.path.join(prefix, "pids"), "a").write(f"{desk.pid}\\n")
name = os.environ.get("FAKE_RESULT")
if name:
    out = os.path.join(prefix, "drive_c", "users", "steamuser", "Documents", "Warcraft III", "CustomMapData")
    os.makedirs(out, exist_ok=True)
    open(os.path.join(out, name), "w").write("PR measured 42")
while True: time.sleep(1)
"""

# wineserver -k: ends every process the prefix's game started.
FAKE_WINESERVER = """
import os, signal, sys
pids = os.path.join(os.environ["WINEPREFIX"], "pids")
if sys.argv[1:] == ["-k"] and os.path.exists(pids):
    for pid in open(pids).read().split():
        try: os.kill(int(pid), signal.SIGKILL)
        except ProcessLookupError: pass
    os.remove(pids)
"""

# A tool process: runs oww_retail.run until it is killed.
TOOL = """
import sys
sys.path.insert(0, sys.argv[1])
import oww_retail
from pathlib import Path
oww_retail.RETAIL = Path(sys.argv[2]); oww_retail.RUNS = oww_retail.RETAIL / "runs"
oww_retail.run(sys.argv[3], timeout=600, prefix=sys.argv[4])
"""


def alive(pid: int) -> bool:
    """A zombie has ended; an orphan's /proc entry may vanish while it is read."""
    try:
        os.kill(pid, 0)
        return Path(f"/proc/{pid}/stat").read_text().rsplit(")", 1)[1].split()[0] not in ("Z", "X")
    except (ProcessLookupError, FileNotFoundError):
        return False


def gone(pid: int) -> bool:
    deadline = time.monotonic() + GONE_S
    while time.monotonic() < deadline:
        if not alive(pid):
            return True
        time.sleep(0.05)
    return False


@unittest.skipUnless(sys.platform.startswith("linux"), "retail runs are Linux only")
class RetailRunTest(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp(prefix="oww-retail-"))
        bin_dir, data = self.tmp / "bin", self.tmp / "data"
        bin_dir.mkdir()
        data.mkdir()
        for name in (oww_retail.GAME_EXE, "War3.mpq"):  # oww.data_dir() takes a folder holding War3.mpq
            (data / name).write_text("", encoding="utf-8")
        for name, body in (("Xvfb", FAKE_XVFB), ("wine", FAKE_WINE), ("wineserver", FAKE_WINESERVER)):
            path = bin_dir / name
            path.write_text(f"#!{sys.executable}\n{body}", encoding="utf-8", newline="\n")
            path.chmod(0o755)
        self.map = self.tmp / "probe.w3x"
        self.map.write_text("", encoding="utf-8")
        self.prefix = self.tmp / "wine"
        self.log = str(self.tmp / "fake")
        self.env = {"OWW_XVFB": str(bin_dir / "Xvfb"), "OWW_WINE": str(bin_dir / "wine"), "WC3DATA": str(data),
                    "FAKE_LOG": self.log, "WAYLAND_DISPLAY": "wayland-0"}
        self.saved = {k: os.environ.get(k) for k in [*self.env, "FAKE_RESULT"]}
        os.environ.update(self.env)
        self.retail = (oww_retail.RETAIL, oww_retail.RUNS)
        oww_retail.RETAIL, oww_retail.RUNS = self.tmp / "retail", self.tmp / "retail" / "runs"

    def tearDown(self):
        oww_retail.RETAIL, oww_retail.RUNS = self.retail
        for key, value in self.saved.items():
            os.environ.pop(key, None) if value is None else os.environ.__setitem__(key, value)
        # A failed test leaves no fakes running either.
        xvfb = Path(f"{self.log}.xvfb")
        for pid in [*self.desktop_pids(), *([int(xvfb.read_text())] if xvfb.exists() else [])]:
            try:
                os.kill(pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
        shutil.rmtree(self.tmp, ignore_errors=True)

    def pid(self, what: str) -> int:
        return int(Path(f"{self.log}.{what}").read_text())

    def desktop_pids(self) -> list[int]:
        pids = self.prefix / "pids"
        return [int(p) for p in pids.read_text().split()] if pids.exists() else []

    def assert_nothing_left(self, desktops: list[int]):
        self.assertTrue(gone(self.pid("xvfb")), "the run's Xvfb outlived it")
        for pid in desktops:
            self.assertTrue(gone(pid), "a Wine process of the prefix outlived the run")
        self.assertEqual(list(oww_retail.RUNS.glob("*.json")), [], "the run's record stayed")

    def test_result_is_copied_and_nothing_is_left(self):
        os.environ["FAKE_RESULT"] = "probe.txt"
        desktops = []
        real_wait = oww_retail.wait_for

        def wait_and_note(*args):
            found = real_wait(*args)
            desktops.extend(self.desktop_pids())
            return found
        oww_retail.wait_for = wait_and_note
        try:
            ok, text = oww_retail.run(str(self.map), "probe.txt", timeout=30, prefix=str(self.prefix))
        finally:
            oww_retail.wait_for = real_wait
        self.assertTrue(ok, text)
        self.assertEqual((oww_retail.RETAIL / "probe.txt").read_text(encoding="utf-8"), "PR measured 42")
        self.assertEqual(desktops and len(desktops), 1, "the fake game did not start its desktop process")
        self.assert_nothing_left(desktops)

    def test_game_runs_on_its_own_display_never_wayland(self):
        oww_retail.run(str(self.map), timeout=1, prefix=str(self.prefix))
        self.assertEqual(Path(f"{self.log}.display").read_text(), ":57 -")

    def test_timeout_without_result_stops_everything(self):
        os.environ.pop("FAKE_RESULT", None)
        ok, text = oww_retail.run(str(self.map), "never.txt", timeout=2, prefix=str(self.prefix))
        self.assertFalse(ok, text)
        self.assertIn("no never.txt after 2s", text)
        self.assert_nothing_left([])

    def test_killed_tool_takes_its_xvfb_and_cleanup_takes_the_rest(self):
        tool = subprocess.Popen([sys.executable, "-c", TOOL, str(TOOLS), str(oww_retail.RETAIL), str(self.map),
                                 str(self.prefix)])
        try:
            deadline = time.monotonic() + 30
            while not self.desktop_pids() and time.monotonic() < deadline:
                time.sleep(0.05)
            desktops = self.desktop_pids()
            self.assertTrue(desktops, "the fake game never started")
            xvfb = self.pid("xvfb")
            tool.kill()  # SIGKILL: no finally runs
            tool.wait()
        finally:
            tool.kill()
        self.assertTrue(gone(xvfb), "Xvfb outlived a SIGKILLed tool (PR_SET_PDEATHSIG)")
        self.assertTrue(alive(desktops[0]), "the fake desktop process should stand for what only wineserver ends")
        self.assertEqual(len(oww_retail.leftover_records()), 1)
        ok, text = oww_retail.cleanup_text()
        self.assertIn("stopped what 1 ended runs left", text)
        self.assertTrue(gone(desktops[0]), "cleanup did not end the prefix's Wine processes")
        self.assertEqual(oww_retail.leftover_records(), [])

    def test_cleanup_leaves_a_live_run_alone(self):
        oww_retail.RUNS.mkdir(parents=True)
        record = {"owner": os.getpid(), "owner_start": oww_retail.started_at(os.getpid()), "xvfb": os.getpid(),
                  "xvfb_start": oww_retail.started_at(os.getpid()), "display": ":57", "prefix": str(self.prefix),
                  "wineserver": "wineserver"}
        (oww_retail.RUNS / f"{os.getpid()}.json").write_text(json.dumps(record), encoding="utf-8")
        self.assertEqual(oww_retail.cleanup(), [])
        self.assertTrue((oww_retail.RUNS / f"{os.getpid()}.json").exists())

    def test_one_run_per_prefix(self):
        import fcntl
        self.prefix.mkdir(parents=True)
        with open(self.prefix.parent / f"{self.prefix.name}.lock", "w", encoding="utf-8") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)
            ok, text = oww_retail.run(str(self.map), timeout=1, prefix=str(self.prefix))
        self.assertFalse(ok)
        self.assertIn("another run uses the prefix", text)


class PathsTest(unittest.TestCase):
    def test_windows_path(self):
        self.assertEqual(oww_retail.windows_path(Path("/srv/maps/probe.w3x")), "Z:\\srv\\maps\\probe.w3x")

    def test_newest_proton_wins(self):
        with tempfile.TemporaryDirectory() as home:
            for name in ("GE-Proton9-27", "GE-Proton11-17", "GE-Proton10-3"):
                wine = Path(home, ".local/share/Steam/compatibilitytools.d", name, "files/bin/wine")
                wine.parent.mkdir(parents=True)
                wine.write_text("", encoding="utf-8")
            saved = {k: os.environ.get(k) for k in ("HOME", "OWW_WINE")}
            os.environ["HOME"] = home
            os.environ.pop("OWW_WINE", None)
            try:
                self.assertEqual(oww_retail.find_wine().parents[2].name, "GE-Proton11-17")
            finally:
                for key, value in saved.items():
                    os.environ.pop(key, None) if value is None else os.environ.__setitem__(key, value)


if __name__ == "__main__":
    unittest.main()

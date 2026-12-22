#!/usr/bin/env python3
"""tools/oww_retail.py: a retail run under Wine leaves nothing behind (docs/retail-measurement.md). Fake Xvfb, wine
and wineserver stand in for the real ones, so CI needs neither Wine nor game data: the fake Xvfb hands out a display,
the fake game writes its PreloadGenEnd result and starts a detached "explorer.exe" as Wine's desktop process does,
and the fake wineserver -k ends the prefix's processes; fake unshare and nsenter log what --lan asks of them and run
the rest of their command line, while NamespaceTest uses the real ones where user namespaces are allowed.
make test-oww-retail runs this."""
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

# Xvfb: notes its pid, writes display 57 (58 for a second one) to the -displayfd pipe, then serves until it is killed.
FAKE_XVFB = """
import os, sys, time
log = os.environ["FAKE_LOG"] + ".xvfb"
n = len(open(log).read().split()) if os.path.exists(log) else 0
open(log, "a").write(f"{os.getpid()}\\n")
fd = int(sys.argv[sys.argv.index("-displayfd") + 1])
os.write(fd, f"{57 + n}\\n".encode()); os.close(fd)
while True: time.sleep(1)
"""

# wine: `wineboot -i` makes the prefix; the game notes its DISPLAY, starts a detached desktop process that only
# wineserver -k ends, writes the result FAKE_RESULT names (if any) and runs until it is killed.
FAKE_WINE = """
import os, shutil, subprocess, sys, time
prefix = os.environ["WINEPREFIX"]
if sys.argv[1] == "wineboot":
    for user in ("steamuser", "Public"):
        os.makedirs(os.path.join(prefix, "drive_c", "users", user, "Documents"), exist_ok=True)
    open(os.path.join(prefix, "user.reg"), "w").write("WINE REGISTRY Version 2\\n\\n[Environment] 1\\n\\n")
    sys.exit(0)
shutil.copy(os.path.join(prefix, "user.reg"), os.path.join(prefix, "reg-at-start"))
open(os.path.join(prefix, "display"), "w").write(os.environ["DISPLAY"] + " " + os.environ.get("WAYLAND_DISPLAY", "-"))
open(os.path.join(prefix, "pulse"), "w").write(os.environ.get("PULSE_SINK", "-"))
open(os.path.join(prefix, "argv"), "w").write(" ".join(sys.argv[1:]))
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

# unshare and nsenter: log their options (and nsenter's `sh -c` script, which only `ip` would carry out) under their
# pid, which the command they exec keeps, then run the rest of the command line.
FAKE_NS = """
import os, sys
args = sys.argv[1:]
cut = args.index("--")
rest = args[cut + 1:]
what = rest[2] if rest[0] == "sh" else rest[0]
open(os.environ["FAKE_LOG"] + ".ns", "a").write(f"{os.path.basename(sys.argv[0])} {os.getpid()} {' '.join(args[:cut])} | {what}\\n")
if rest[0] == "sh": sys.exit(0)
os.execvp(rest[0], rest)
"""

# ffmpeg: notes its pid and arguments, waits for the `q` (or end of input) that stops it, then writes its file.
FAKE_FFMPEG = """
import os, sys
open(os.environ["FAKE_LOG"] + ".ffmpeg", "a").write(f"{os.getpid()} {' '.join(sys.argv[1:])}\\n")
sys.stdin.read(1)
open(sys.argv[-1], "w").write("video")
"""

# pw-cli: `ls Node` lists the sinks whose interactive pw-cli still runs, as PipeWire removes a sink made without
# object.linger with its client; interactive, it makes the sink a create-node line names and runs to its end of input.
FAKE_PW_CLI = """
import os, sys
sinks = os.environ["FAKE_LOG"] + ".sinks"
if sys.argv[1:] == ["ls", "Node"]:
    for line in open(sinks).read().splitlines() if os.path.exists(sinks) else []:
        pid, name = line.split()
        state = open(f"/proc/{pid}/stat").read().rsplit(")", 1)[1].split()[0] if os.path.exists(f"/proc/{pid}") else "X"
        if state not in ("Z", "X"): print(f'node.name = "{name}"')
    sys.exit(0)
for line in sys.stdin:
    if "support.null-audio-sink" in line:
        open(sinks, "a").write(f"{os.getpid()} {line.split('node.name=')[1].split()[0]}\\n")
"""

# pw-record: notes its pid and arguments and writes its file at SIGINT.
FAKE_PW_RECORD = """
import os, signal, sys, time
open(os.environ["FAKE_LOG"] + ".record", "a").write(f"{os.getpid()} {' '.join(sys.argv[1:])}\\n")
def done(*_): open(sys.argv[-1], "w").write("RIFF"); sys.exit(0)
signal.signal(signal.SIGINT, done)
while True: time.sleep(1)
"""

# A tool process recording video (argv 5) and sound (argv 6) until it is killed.
TOOL_CAPTURE = """
import sys
sys.path.insert(0, sys.argv[1])
import oww_retail
from pathlib import Path
oww_retail.RETAIL = Path(sys.argv[2]); oww_retail.RUNS = oww_retail.RETAIL / "runs"
oww_retail.run(sys.argv[3], timeout=600, prefix=sys.argv[4], capture=oww_retail.Capture(sys.argv[5], "", 30, sys.argv[6]))
"""

# A tool process: runs oww_retail.run until it is killed (with --lan when a fifth argument says so).
TOOL = """
import sys
sys.path.insert(0, sys.argv[1])
import oww_retail
from pathlib import Path
oww_retail.RETAIL = Path(sys.argv[2]); oww_retail.RUNS = oww_retail.RETAIL / "runs"
oww_retail.run(sys.argv[3], timeout=600, prefix=sys.argv[4], lan=len(sys.argv) > 5)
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
        for name, body in (("Xvfb", FAKE_XVFB), ("wine", FAKE_WINE), ("wineserver", FAKE_WINESERVER),
                           ("unshare", FAKE_NS), ("nsenter", FAKE_NS)):
            path = bin_dir / name
            path.write_text(f"#!{sys.executable}\n{body}", encoding="utf-8", newline="\n")
            path.chmod(0o755)
        self.map = self.tmp / "probe.w3x"
        self.map.write_text("", encoding="utf-8")
        self.prefix = self.tmp / "wine"
        self.guest = self.tmp / "wine-guest"
        self.log = str(self.tmp / "fake")
        self.env = {"OWW_XVFB": str(bin_dir / "Xvfb"), "OWW_WINE": str(bin_dir / "wine"), "WC3DATA": str(data),
                    "FAKE_LOG": self.log, "WAYLAND_DISPLAY": "wayland-0",
                    "OWW_PW_CLI": str(bin_dir / "no-pw-cli"),  # never the host's PipeWire; capture_fakes gives a fake
                    "PATH": f"{bin_dir}{os.pathsep}{os.environ['PATH']}"}
        self.saved = {k: os.environ.get(k) for k in [*self.env, "FAKE_RESULT"]}
        os.environ.update(self.env)
        self.retail = (oww_retail.RETAIL, oww_retail.RUNS)
        oww_retail.RETAIL, oww_retail.RUNS = self.tmp / "retail", self.tmp / "retail" / "runs"

    def tearDown(self):
        oww_retail.RETAIL, oww_retail.RUNS = self.retail
        for key, value in self.saved.items():
            os.environ.pop(key, None) if value is None else os.environ.__setitem__(key, value)
        # A failed test leaves no fakes running either.
        for pid in [*self.desktop_pids(), *self.desktop_pids(self.guest), *self.pids("xvfb"), *self.holders()]:
            try:
                os.kill(pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
        shutil.rmtree(self.tmp, ignore_errors=True)

    def pids(self, what: str) -> list[int]:
        path = Path(f"{self.log}.{what}")
        return [int(p) for p in path.read_text().split()] if path.exists() else []

    def pid(self, what: str) -> int:
        return self.pids(what)[0]

    def ns_lines(self) -> list[str]:
        path = Path(f"{self.log}.ns")
        return path.read_text().splitlines() if path.exists() else []

    def holders(self) -> list[int]:
        """The namespace holders: the `sleep`s the fake unshare became."""
        return [int(line.split()[1]) for line in self.ns_lines() if line.startswith("unshare ")]

    def desktop_pids(self, prefix: Path | None = None) -> list[int]:
        pids = (prefix or self.prefix) / "pids"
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

    def test_game_starts_with_high_models_at_the_size_of_the_screen(self):
        os.environ["FAKE_RESULT"] = "probe.txt"
        ok, text = oww_retail.run(str(self.map), result="probe.txt", timeout=30, prefix=str(self.prefix), size="1280x720")
        self.assertTrue(ok, text)
        reg = (self.prefix / "reg-at-start").read_text(encoding="utf-8")
        for row in ('"modeldetail"=dword:00000002', '"reswidth"=dword:00000500', '"resheight"=dword:000002d0',
                    '"seenintromovie"=dword:00000001'):
            self.assertIn(row, reg)
        self.assertNotIn("detail", text)

    def test_without_a_wineserver_the_run_says_so_and_starts_nothing(self):
        (self.tmp / "bin" / "wineserver").unlink()
        saved = (os.environ["PATH"], oww_retail.WINE_LIB)
        os.environ["PATH"], oww_retail.WINE_LIB = str(self.tmp / "bin"), self.tmp / "no-lib"
        try:
            ok, text = oww_retail.run(str(self.map), timeout=1, prefix=str(self.prefix))
        finally:
            os.environ["PATH"], oww_retail.WINE_LIB = saved
        self.assertFalse(ok)
        self.assertIn("no wineserver", text)
        self.assertEqual(self.pids("xvfb"), [])

    def test_a_run_that_measures_medium_models_keeps_them_and_says_so(self):
        os.environ["FAKE_RESULT"] = "probe.txt"
        oww_retail.run(str(self.map), result="probe.txt", timeout=30, prefix=str(self.prefix))
        reg = self.prefix / "user.reg"
        reg.write_text(reg.read_text(encoding="utf-8").replace('"modeldetail"=dword:00000002', '"modeldetail"=dword:00000001'),
                       encoding="utf-8")
        ok, text = oww_retail.run(str(self.map), result="probe.txt", timeout=30, prefix=str(self.prefix))
        self.assertTrue(ok, text)
        self.assertIn("at Medium detail", text)

    def test_runs_of_one_second_keep_their_shots_apart(self):
        first, second = oww_retail.new_shots(), oww_retail.new_shots()
        self.assertNotEqual(first, second)
        self.assertTrue(first.is_dir() and second.is_dir())

    def test_game_runs_on_its_own_display_never_wayland(self):
        oww_retail.run(str(self.map), timeout=1, prefix=str(self.prefix))
        self.assertEqual((self.prefix / "display").read_text(), ":57 -")
        self.assertEqual(self.ns_lines(), [], "a run without --lan uses no namespace")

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

    def test_lan_runs_a_guest_beside_the_host_and_leaves_nothing(self):
        seen = self.tmp / "driver-env"
        driver = (f"while [ ! -f '{self.prefix}/argv' ] || [ ! -f '{self.guest}/argv' ]; do sleep 0.05; done; "
                  f"env > '{seen}'")
        ok, text = oww_retail.run(str(self.map), timeout=30, prefix=str(self.prefix), driver=driver, lan=True)
        self.assertTrue(ok, text)
        self.assertEqual((self.prefix / "display").read_text(), ":57 -")
        self.assertEqual((self.guest / "display").read_text(), ":58 -", "the guest needs an Xvfb of its own")
        for prefix in (self.prefix, self.guest):
            self.assertNotIn("-loadfile", (prefix / "argv").read_text(), "a LAN game starts at the main menu")
            maps = prefix / "drive_c" / "users" / "steamuser" / "Documents" / "Warcraft III" / "Maps" / "Download"
            self.assertTrue((maps / self.map.name).exists(), f"the map is not in {prefix}'s LAN list")
            self.assertFalse((prefix / "drive_c" / "users" / "Public" / "Documents" / "Warcraft III").exists())
        env = dict(line.split("=", 1) for line in seen.read_text().splitlines() if "=" in line)
        self.assertEqual((env["DISPLAY"], env["OWW_RETAIL_GUEST_DISPLAY"]), (":57", ":58"))
        self.assertEqual((env["WINEPREFIX"], env["OWW_RETAIL_GUEST_PREFIX"]), (str(self.prefix), str(self.guest)))
        lines, holders = self.ns_lines(), self.holders()
        self.assertEqual(len(holders), 2, lines)
        self.assertIn("--map-current-user", lines[0], "Wine must run as the user, not as root, in the namespace")
        nets = [line for line in lines if "ip addr add" in line]
        self.assertTrue(any("10.66.0.1/24" in line and f"peer name oww1 netns {holders[1]}" in line for line in nets))
        self.assertTrue(any("10.66.0.2/24" in line for line in nets), lines)
        games = [line for line in lines if line.endswith("| " + os.environ["OWW_WINE"])]
        self.assertEqual(sorted(line.split()[2] for line in games), sorted(f"--target={pid}" for pid in holders),
                         "each game in a namespace of its own")
        for pid in [*self.pids("xvfb"), *holders]:
            self.assertTrue(gone(pid), f"{pid} outlived the run")
        self.assertEqual(list(oww_retail.RUNS.glob("*.json")), [], "a record stayed")

    def test_a_menu_run_starts_one_game_at_the_main_menu_with_the_map_in_its_list(self):
        os.environ["FAKE_RESULT"] = "probe.txt"
        ok, text = oww_retail.run(str(self.map), "probe.txt", timeout=30, prefix=str(self.prefix), menu=True)
        self.assertTrue(ok, text)
        self.assertNotIn("-loadfile", (self.prefix / "argv").read_text())
        maps = self.prefix / "drive_c" / "users" / "steamuser" / "Documents" / "Warcraft III" / "Maps" / "Download"
        self.assertTrue((maps / self.map.name).exists(), "the map is not in the Custom Game list")
        self.assertEqual(self.ns_lines(), [], "one game needs no namespace")
        self.assertFalse(self.guest.exists(), "a menu run has no guest")
        self.assertTrue(oww_retail.run("", timeout=1, prefix=str(self.prefix), menu=True)[0], "the menu needs no map")

    def test_killed_lan_tool_takes_its_namespaces_and_xvfbs(self):
        tool = subprocess.Popen([sys.executable, "-c", TOOL, str(TOOLS), str(oww_retail.RETAIL), str(self.map),
                                 str(self.prefix), "lan"])
        try:
            deadline = time.monotonic() + 30
            while not self.desktop_pids(self.guest) and time.monotonic() < deadline:
                time.sleep(0.05)
            self.assertTrue(self.desktop_pids(self.guest), "the fake guest never started")
            tool.kill()  # SIGKILL: no finally runs
            tool.wait()
        finally:
            tool.kill()
        for pid in [*self.pids("xvfb"), *self.holders()]:
            self.assertTrue(gone(pid), f"{pid} outlived a SIGKILLed tool (PR_SET_PDEATHSIG)")
        self.assertEqual(len(oww_retail.leftover_records()), 2, "one record for each instance")
        oww_retail.cleanup()
        for pid in [*self.desktop_pids(), *self.desktop_pids(self.guest)]:
            self.assertTrue(gone(pid), "cleanup did not end a prefix's Wine processes")

    def test_a_map_never_lands_outside_the_prefix(self):
        outside = self.tmp / "home-documents"
        outside.mkdir()
        users = self.prefix / "drive_c" / "users"
        (users / "login").mkdir(parents=True)
        (users / "login" / "Documents").symlink_to(outside)  # plain Wine links Documents to the user's own
        self.assertEqual(oww_retail.place_map(self.prefix, self.map), [])
        self.assertEqual(list(outside.iterdir()), [])

    def test_a_run_writes_into_its_prefix_not_the_users_documents(self):
        """Plain Wine links Documents to the user's own, which runs of two prefixes would share as well."""
        own = self.tmp / "home-documents" / "Warcraft III" / "CustomMapData" / "probe.txt"
        own.parent.mkdir(parents=True)
        own.write_text("the user's", encoding="utf-8")
        user = self.prefix / "drive_c" / "users" / "steamuser"
        user.mkdir(parents=True)
        (user / "Documents").symlink_to(self.tmp / "home-documents")
        (self.prefix / "user.reg").write_text("WINE REGISTRY Version 2\n", encoding="utf-8")
        os.environ["FAKE_RESULT"] = "probe.txt"
        ok, text = oww_retail.run(str(self.map), "probe.txt", timeout=30, prefix=str(self.prefix))
        self.assertTrue(ok, text)
        self.assertEqual((oww_retail.RETAIL / "probe.txt").read_text(encoding="utf-8"), "PR measured 42")
        self.assertEqual(own.read_text(encoding="utf-8"), "the user's")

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

    def capture_fakes(self):
        """Fake ffmpeg, pw-cli and pw-record first on PATH; whatever of them a failed test leaves is killed."""
        for name, body in (("ffmpeg", FAKE_FFMPEG), ("pw-cli", FAKE_PW_CLI), ("pw-record", FAKE_PW_RECORD)):
            path = self.tmp / "bin" / name
            path.write_text(f"#!{sys.executable}\n{body}", encoding="utf-8", newline="\n")
            path.chmod(0o755)
        os.environ["OWW_PW_CLI"] = str(self.tmp / "bin" / "pw-cli")
        self.addCleanup(lambda: [os.kill(pid, signal.SIGKILL) for pid in self.recorder_pids() if alive(pid)])

    def capture_lines(self, what: str) -> list[str]:
        path = Path(f"{self.log}.{what}")
        return path.read_text().splitlines() if path.exists() else []

    def recorder_pids(self) -> list[int]:
        """ffmpeg's, pw-record's and the sinks' pw-cli's."""
        return [int(line.split()[0]) for what in ("ffmpeg", "record", "sinks") for line in self.capture_lines(what)]

    def test_capture_records_screen_and_sound_and_removes_the_sink(self):
        self.capture_fakes()
        video, audio = self.tmp / "shots" / "run.mkv", self.tmp / "run.wav"
        cap = oww_retail.Capture(str(video), "320x200+10+20", 25, str(audio))
        ok, text = oww_retail.run(str(self.map), timeout=1, prefix=str(self.prefix), capture=cap)
        self.assertTrue(ok, text)
        self.assertEqual((video.read_text(), audio.read_text()), ("video", "RIFF"), text)
        self.assertIn(f"video {video} (5 bytes)", text)
        self.assertIn("-f x11grab -framerate 25 -video_size 320x200 -i :57+10,20", self.capture_lines("ffmpeg")[0])
        sink = (self.prefix / "pulse").read_text()
        self.assertTrue(sink.startswith("oww-retail-"), "the game's sound must go to the run's own sink")
        self.assertEqual([line.split()[1] for line in self.capture_lines("sinks")], [sink])
        self.assertIn(f"--target {sink} ", self.capture_lines("record")[0])
        for pid in self.recorder_pids():
            self.assertTrue(gone(pid), f"{pid} outlived the run (the sink's pw-cli takes the sink with it)")
        self.assert_nothing_left([])

    def test_without_capture_the_sound_still_goes_to_a_sink_of_its_own(self):
        self.capture_fakes()
        ok, text = oww_retail.run(str(self.map), timeout=1, prefix=str(self.prefix))
        self.assertTrue(ok, text)
        self.assertEqual((self.capture_lines("ffmpeg"), self.capture_lines("record")), ([], []))
        sink = (self.prefix / "pulse").read_text()
        self.assertTrue(sink.startswith("oww-retail-"), "a run must stay silent on the desktop")
        self.assertEqual([line.split()[1] for line in self.capture_lines("sinks")], [sink])
        for pid in self.recorder_pids():
            self.assertTrue(gone(pid), f"{pid} outlived the run (the sink's pw-cli takes the sink with it)")

    def test_without_pipewire_a_run_goes_on_and_says_so(self):
        ok, text = oww_retail.run(str(self.map), timeout=1, prefix=str(self.prefix))
        self.assertTrue(ok, text)
        self.assertEqual((self.prefix / "pulse").read_text(), "-")

    def test_a_bad_crop_stops_the_sink_it_made(self):
        self.capture_fakes()
        cap = oww_retail.Capture(str(self.tmp / "run.mkv"), "half the screen", 30, str(self.tmp / "run.wav"))
        with self.assertRaises(SystemExit) as stop:
            oww_retail.run(str(self.map), timeout=5, prefix=str(self.prefix), capture=cap)
        self.assertIn("--video-crop half the screen", str(stop.exception))
        self.assertEqual(len(self.capture_lines("sinks")), 1, "the sound starts before the video")
        for pid in self.recorder_pids():
            self.assertTrue(gone(pid), f"{pid} outlived the failed run")
        self.assert_nothing_left([])

    def test_killed_tool_takes_its_recorders_and_sink(self):
        self.capture_fakes()
        tool = subprocess.Popen([sys.executable, "-c", TOOL_CAPTURE, str(TOOLS), str(oww_retail.RETAIL), str(self.map),
                                 str(self.prefix), str(self.tmp / "run.mkv"), str(self.tmp / "run.wav")])
        try:
            deadline = time.monotonic() + 30
            # Each fake writes its line once its interpreter is up, so ffmpeg's can come before pw-record's.
            while not (self.desktop_pids() and len(self.recorder_pids()) == 3) and time.monotonic() < deadline:
                time.sleep(0.05)
            self.assertEqual(len(self.recorder_pids()), 3, "ffmpeg, pw-record and the sink's pw-cli")
            tool.kill()  # SIGKILL: no finally runs
            tool.wait()
        finally:
            tool.kill()
        for pid in self.recorder_pids():
            self.assertTrue(gone(pid), f"{pid} outlived a SIGKILLed tool (PR_SET_PDEATHSIG)")
        oww_retail.cleanup()


def namespaces_allowed() -> bool:
    try:
        return subprocess.run(["unshare", "--user", "--map-current-user", "--net", "--", "true"],
                              capture_output=True, timeout=10).returncode == 0 and shutil.which("ip") is not None
    except (OSError, subprocess.TimeoutExpired):
        return False


# Inside the guest's namespace: binds UDP 6112 as 1.29.2's LAN list does, says so, and prints what reaches it.
LISTEN = """
import socket, sys
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.bind(("", 6112)); s.settimeout(10)
print("ready", flush=True); print(s.recvfrom(64)[0].decode(), flush=True)
"""

# Inside the host's namespace: binds its own UDP 6112 too and broadcasts until the listener has its datagram.
SEND = """
import socket, time
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.bind(("", 6112))
s.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
for _ in range(20): s.sendto(b"oww-lan", ("255.255.255.255", 6112)); time.sleep(0.1)
"""


@unittest.skipUnless(sys.platform.startswith("linux") and namespaces_allowed(), "no unprivileged user namespaces")
class NamespaceTest(unittest.TestCase):
    def test_host_broadcast_reaches_the_guest_both_on_6112_as_the_user(self):
        holders = oww_retail.lan_namespaces()
        listen = send = None
        try:
            listen = subprocess.Popen([*oww_retail.in_namespace(holders[1].pid), sys.executable, "-c", LISTEN],
                                      stdout=subprocess.PIPE, text=True)
            self.assertEqual(listen.stdout.readline().strip(), "ready")
            send = subprocess.Popen([*oww_retail.in_namespace(holders[0].pid), sys.executable, "-c", SEND])
            self.assertEqual(listen.stdout.readline().strip(), "oww-lan")
            uid = subprocess.run([*oww_retail.in_namespace(holders[0].pid), "id", "-u"], capture_output=True,
                                 text=True, timeout=10).stdout.strip()
            self.assertEqual(uid, str(os.getuid()), "Wine would look for another user's wineserver")
        finally:
            for child in (listen, send, *holders):
                if child:
                    child.kill()
                    child.wait()
            if listen:
                listen.stdout.close()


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

    def test_wineserver_of_the_same_build_and_ubuntus_off_path(self):
        """Ubuntu's /usr/bin/wine is a script and its wineserver lies in /usr/lib/<machine>-linux-gnu/wine, off PATH."""
        with tempfile.TemporaryDirectory() as tmp:
            saved = (os.environ["PATH"], oww_retail.WINE_LIB)
            usr, lib, build = Path(tmp, "bin"), Path(tmp, "lib", "wine"), Path(tmp, "proton", "bin")
            os.environ["PATH"], oww_retail.WINE_LIB = str(usr), lib
            try:
                for folder in (usr, lib, build):
                    folder.mkdir(parents=True)
                self.assertEqual(oww_retail.find_wineserver(usr / "wine"), "")
                for server in (lib / "wineserver", build / "wineserver"):
                    server.write_text("#!/bin/sh\n", encoding="utf-8")
                    server.chmod(0o755)
                self.assertEqual(oww_retail.find_wineserver(usr / "wine"), str(lib / "wineserver"))
                self.assertEqual(oww_retail.find_wineserver(build / "wine"), str(build / "wineserver"))
            finally:
                os.environ["PATH"], oww_retail.WINE_LIB = saved


if __name__ == "__main__":
    unittest.main()

#!/usr/bin/env python3
"""Retail Warcraft III 1.29.2 under Wine, to measure what retail does (docs/retail-measurement.md).

`tools/oww.py retail MAP --result NAME` runs `Warcraft III.exe -window -graphicsapi OpenGL2 -loadfile MAP` from the
data folder (oww.data_dir()) on an X server of its own (Xvfb, never the desktop) in a Wine prefix of its own
(build/retail/wine unless --prefix), waits for the map's `PreloadGenEnd("NAME")` file in the prefix's CustomMapData
folder, copies it to build/retail/NAME and stops everything it started.

Nothing outlives a run (the leftovers of 2026-12-13: a Wine desktop on the owner's screen, thirteen Xvfb servers
running for hours after the scripts that started them were gone):
- on a normal end, an exception, Ctrl-C, SIGTERM and SIGHUP its `finally` ends the prefix's Wine processes
  (`wineserver -k`, that prefix only), the launcher's process group, the driver and the Xvfb;
- on SIGKILL, where no `finally` runs, the kernel kills the Xvfb, the launcher and the driver with the tool
  (PR_SET_PDEATHSIG); Wine's processes lose their display and end;
- a run keeps a record in build/retail/runs/ while it lasts; every run, `--cleanup` and `doctor` look for records of
  runs that are gone and stop what those still name.

With `--menu` the game starts at the main menu, with MAP in its Maps/Download folder, for what only a lobby can set, such
as a computer's level. With `--lan` a second instance, the guest, runs beside the host in a prefix and on an Xvfb of
its own (see lan_namespaces): both start at the main menu that way, for a LAN game between them.

Every run plays its sound into a PipeWire null sink of its own, so it is silent on the desktop (see start_audio). With
`--video FILE` and `--audio FILE` (a Capture) the run records the host's screen with ffmpeg and that sink's sound;
both stop, and the sink goes, on every way out.

Linux only for now: on Windows `Warcraft III.exe` runs as it is, and macOS has neither Xvfb nor PR_SET_PDEATHSIG.
"""

from __future__ import annotations

import ctypes
from dataclasses import dataclass
import glob
import json
import os
from pathlib import Path
import platform
import re
import select
import shutil
import signal
import subprocess
import sys
import time

import oww
import oww_retail_video

RETAIL = oww.ROOT / "build" / "retail"  # prefix, results and run records; build/ is per checkout, so per session
RUNS = RETAIL / "runs"
GAME_EXE = "Warcraft III.exe"
PROTON_DIRS = ("~/.local/share/Steam/compatibilitytools.d", "~/.steam/root/compatibilitytools.d")
WINE_LIB = Path(f"/usr/lib/{platform.machine()}-linux-gnu/wine")  # Debian's and Ubuntu's loader and wineserver
PR_SET_PDEATHSIG = 1      # prctl option: the signal the kernel sends a process when its parent ends
XVFB_READY_S = 15         # seconds; Xvfb writes its display number within a second, a loaded machine needs more
PREFIX_INIT_S = 300       # seconds; wineboot -i makes a new prefix in about a minute, Proton's first one in three
WINE_STOP_S = 30          # seconds `wineserver -k` may take to end a prefix's processes
POLL_S = 0.5              # seconds between looks at the result file and the children
NS_READY_S = 10           # seconds a namespace holder may take to unshare and become `sleep`; it takes milliseconds
LAN_NET = "10.66.0"       # the veth pair's /24, host .1 and guest .2; the namespaces reach no other network
CAPTURE_FPS = 30          # frames a second of --video unless --video-fps; 1.29.2 animates at up to its frame rate
CAPTURE_READY_S = 10      # seconds the run's null sink may take to appear; PipeWire makes it within milliseconds
CAPTURE_STOP_S = 10       # seconds ffmpeg and pw-record may take to finish their files once asked to stop


def linux() -> bool:
    return sys.platform.startswith("linux")


def natural(name: str) -> list:
    """GE-Proton11-17 sorts after GE-Proton9-27."""
    return [int(part) if part.isdigit() else part for part in re.split(r"(\d+)", name)]


def find_wine() -> Path | None:
    """$OWW_WINE, else the newest Proton build among Steam's compatibility tools (GE-Proton runs 1.29.2's OpenGL2
    mode), else wine on PATH."""
    if os.environ.get("OWW_WINE"):
        return Path(os.environ["OWW_WINE"])
    found = [Path(p) for d in PROTON_DIRS for p in glob.glob(os.path.join(os.path.expanduser(d), "*/files/bin/wine"))]
    if found:
        return max(found, key=lambda p: natural(p.parents[2].name))
    return Path(shutil.which("wine")) if shutil.which("wine") else None


def find_wineserver(wine: Path) -> str:
    """The wineserver of the same build: another build's would not see the prefix's server. Empty when there is none.
    Debian's and Ubuntu's /usr/bin/wine is a script with no wineserver beside it or on PATH."""
    beside, packaged = wine.with_name("wineserver"), WINE_LIB / "wineserver"
    if beside.exists():
        return str(beside)
    return shutil.which("wineserver") or (str(packaged) if packaged.exists() else "")


def windows_path(path: Path) -> str:
    """Wine maps the Unix root to drive Z:."""
    return "Z:" + str(path.resolve()).replace("/", "\\")


def result_files(prefix: Path, name: str) -> list[Path]:
    """CustomMapData/NAME of every user of the prefix: Proton's is steamuser, plain Wine's the login name."""
    users = glob.escape(str(prefix / "drive_c" / "users"))
    return [Path(p) for p in glob.glob(f"{users}/*/Documents/Warcraft III/CustomMapData/{glob.escape(name)}")]


def die_with_tool(tool: int):
    """preexec_fn: the kernel sends the child SIGKILL when the tool ends, also by SIGKILL, where no `finally` runs.
    The tool may already be gone between fork and prctl; the child then ends itself."""
    def arm() -> None:
        ctypes.CDLL(None, use_errno=True).prctl(PR_SET_PDEATHSIG, signal.SIGKILL)
        if os.getppid() != tool:
            os._exit(1)
    return arm


def owned(cmd: list[str], **kwargs) -> subprocess.Popen:
    """A child in a process group of its own (oww.stop_child ends the group) that dies with the tool."""
    return subprocess.Popen(cmd, start_new_session=True, preexec_fn=die_with_tool(os.getpid()), **kwargs)


def start_xvfb(size: str) -> tuple[subprocess.Popen, str]:
    """Xvfb picks a free display itself (-displayfd) and writes its number once it takes clients."""
    read, write = os.pipe()
    try:
        xvfb = owned([os.environ.get("OWW_XVFB", "Xvfb"), "-displayfd", str(write), "-screen", "0", f"{size}x24",
                      "-nolisten", "tcp"], pass_fds=(write,), stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                     stderr=subprocess.DEVNULL)
    except FileNotFoundError:
        os.close(read)
        raise SystemExit("no Xvfb: install it (Debian and Ubuntu: xvfb) or set OWW_XVFB")
    finally:
        os.close(write)
    with os.fdopen(read, encoding="utf-8") as pipe:
        number = pipe.readline().strip() if select.select([pipe], [], [], XVFB_READY_S)[0] else ""
    if not number.isdigit():
        oww.stop_child(xvfb)
        raise SystemExit(f"Xvfb gave no display number within {XVFB_READY_S}s")
    return xvfb, f":{number}"


def new_shots() -> Path:
    """A shots folder of this run's own. Two runs that started in the same second shared one, and the pictures of
    one overwrote the other's."""
    stamp = time.strftime("%Y%m%d-%H%M%S")
    for n in range(1000):
        shots = RETAIL / "shots" / (stamp + f"-{n}" * (n > 0))
        try:
            shots.mkdir(parents=True)
            return shots
        except FileExistsError:
            continue
    raise OSError(f"no free shots folder for {stamp} in {RETAIL}")


def wine_env(prefix: Path, display: str) -> dict[str, str]:
    """Wine on the run's own Xvfb only: without WAYLAND_DISPLAY, so Proton's Wayland driver cannot reach the desktop."""
    env = {k: v for k, v in os.environ.items() if k != "WAYLAND_DISPLAY"}
    env.update(WINEPREFIX=str(prefix), DISPLAY=display, WINEDEBUG="-all")
    return env


def end_wine(wineserver: str, prefix: str) -> None:
    """`wineserver -k` ends every Wine process of this prefix and no other."""
    env = {k: v for k, v in os.environ.items() if k != "WAYLAND_DISPLAY"}
    env["WINEPREFIX"] = prefix
    try:
        subprocess.run([wineserver, "-k"], env=env, capture_output=True, timeout=WINE_STOP_S)
    except (OSError, subprocess.TimeoutExpired) as err:
        print(f"retail: wineserver -k in {prefix}: {err}", file=sys.stderr)


def started_at(pid: int) -> str:
    """The process's start time in clock ticks (/proc/PID/stat field 22): with the pid it names one process, so a
    record never stops a process that took a reused pid. Empty once the process is gone."""
    try:
        stat = Path(f"/proc/{pid}/stat").read_text(encoding="utf-8", errors="replace")
    except OSError:
        return ""
    return stat.rsplit(")", 1)[1].split()[19]


def write_record(xvfb: subprocess.Popen, display: str, prefix: Path, wineserver: str, role: str = "") -> Path:
    RUNS.mkdir(parents=True, exist_ok=True)
    path = RUNS / f"{os.getpid()}{role}.json"
    record = {"owner": os.getpid(), "owner_start": started_at(os.getpid()), "xvfb": xvfb.pid,
              "xvfb_start": started_at(xvfb.pid), "display": display, "prefix": str(prefix), "wineserver": wineserver}
    path.write_text(json.dumps(record), encoding="utf-8", newline="\n")
    return path


def leftover_records() -> list[Path]:
    """Records whose run is gone: its tool's pid ended, or now names another process."""
    gone = []
    for path in sorted(RUNS.glob("*.json")) if RUNS.is_dir() else []:
        try:
            record = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, ValueError):
            gone.append(path)
            continue
        if started_at(record.get("owner", 0)) != record.get("owner_start"):
            gone.append(path)
    return gone


def cleanup() -> list[str]:
    """Stop what ended runs left behind: their prefix's Wine processes and their Xvfb, while it is still that Xvfb."""
    stopped = []
    for path in leftover_records():
        try:
            record = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, ValueError):
            path.unlink(missing_ok=True)
            continue
        end_wine(record["wineserver"], record["prefix"])
        xvfb = record["xvfb"]
        if record["xvfb_start"] and started_at(xvfb) == record["xvfb_start"]:
            os.kill(xvfb, signal.SIGKILL)
        stopped.append(f"run {record['owner']} (Xvfb {record['display']}, prefix {record['prefix']})")
        path.unlink(missing_ok=True)
    return stopped


def cleanup_text() -> tuple[bool, str]:
    if not linux():
        return True, "retail: nothing to clean up (retail runs are Linux only)"
    stopped = cleanup()
    return True, "\n".join([f"retail: stopped what {len(stopped)} ended runs left", *stopped] if stopped else
                           ["retail: no leftovers"])


def doctor_line() -> str:
    if not linux():
        return "retail runs: Linux only"
    wine, xvfb = find_wine(), shutil.which(os.environ.get("OWW_XVFB", "Xvfb"))
    left = len(leftover_records())
    server = "; wineserver MISSING" if wine and not find_wineserver(wine) else ""
    return (f"retail runs: wine {wine or 'MISSING'}{server}; Xvfb {xvfb or 'MISSING'}" +
            (f"; {left} ended runs not cleaned up (tools/oww.py retail --cleanup)" if left else ""))


def in_namespace(pid: int, caps: bool = False) -> list[str]:
    """The command prefix that runs a program in the network namespace `pid` holds, as the user: the user namespace
    maps the uid to itself, so Wine finds its prefix and its wineserver. caps keeps the namespace's capabilities (ip)."""
    return ["nsenter", f"--target={pid}", "--user", "--net", "--preserve-credentials", *(["--keep-caps"] * caps), "--"]


def wait_holder(holder: subprocess.Popen) -> None:
    """A namespace holder is ready once it is `sleep`: unshare execs it only after its namespaces exist."""
    deadline = time.monotonic() + NS_READY_S
    while holder.poll() is None and time.monotonic() < deadline:
        try:
            if Path(f"/proc/{holder.pid}/comm").read_text(encoding="utf-8").strip() == "sleep":
                holder.stderr.close()  # read only for why unshare failed; sleep writes nothing
                return
        except OSError:
            pass
        time.sleep(0.02)
    why = holder.stderr.read().strip() if holder.poll() is not None else f"not ready in {NS_READY_S}s"
    raise SystemExit(f"retail: no network namespace for --lan: {why} (unprivileged user namespaces must be allowed)")


def lan_namespaces() -> list[subprocess.Popen]:
    """A host's and a guest's network namespace in a user namespace of the run's own, joined by a veth pair: 1.29.2's
    LAN list always listens on UDP 6112, so two instances need two network stacks, and the host's broadcasts reach
    the guest. No root: the user namespace gives the capabilities. Each is held by a `sleep` that dies with the tool.
    The Xvfbs stay outside: in a new network namespace the abstract socket of the desktop's :0 is free, so an Xvfb
    there takes display 0 and replaces the desktop's /tmp/.X11-unix/X0 (2026-12-13); Wine inside reaches the run's
    Xvfb through its path socket in /tmp/.X11-unix."""
    pipes = dict(stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
    holders = [owned(["unshare", "--user", "--map-current-user", "--keep-caps", "--net", "--", "sleep", "infinity"],
                     **pipes)]
    try:
        wait_holder(holders[0])
        holders.append(owned([*in_namespace(holders[0].pid, True), "unshare", "--net", "--", "sleep", "infinity"],
                             **pipes))
        wait_holder(holders[1])
        for n, holder in enumerate(holders):
            peer = f" && ip link add oww0 type veth peer name oww1 netns {holders[1].pid}" if n == 0 else ""
            script = (f"ip link set lo up{peer} && ip addr add {LAN_NET}.{n + 1}/24 dev oww{n} && "
                      f"ip link set oww{n} up && ip route add default dev oww{n}")
            done = subprocess.run([*in_namespace(holder.pid, True), "sh", "-c", script], capture_output=True,
                                  text=True, timeout=NS_READY_S)
            if done.returncode:
                raise SystemExit(f"retail: the --lan network failed: {done.stderr.strip()}")
    except BaseException:
        for holder in holders:
            oww.stop_child(holder)
        raise
    return holders


def keep_inside(prefix: Path) -> None:
    """Folders of the prefix's own in place of the links plain Wine makes to the user's Documents, Desktop and so on.
    1.29.2 writes results, logs, crash reports and replays there, and runs of two prefixes would share them."""
    for folder in (prefix / "drive_c" / "users").glob("*/*"):
        if folder.is_symlink() and not folder.resolve().is_relative_to(prefix.resolve()):
            folder.unlink()  # the link alone
            folder.mkdir()


def place_map(prefix: Path, game_map: Path) -> list[str]:
    """MAP into Documents\\Warcraft III\\Maps\\Download of each user of the prefix, where 1.29.2's LAN create list
    shows it; never through a Documents that leads out of the prefix (plain Wine links it to the user's own)."""
    placed = []
    for user in sorted((prefix / "drive_c" / "users").glob("*/Documents")):
        if user.parent.name == "Public" or not user.resolve().is_relative_to(prefix.resolve()):
            continue
        folder = user / "Warcraft III" / "Maps" / "Download"
        folder.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(game_map, folder / game_map.name)
        placed.append(str(folder / game_map.name))
    if not placed:
        print(f"retail: no user Documents folder in {prefix} took {game_map.name}", file=sys.stderr)
    return placed


def wait_for(prefix: Path, result: str, games: list[subprocess.Popen], driver: subprocess.Popen | None,
             timeout: float, each=None) -> tuple[Path | None, str]:
    """The result file once its size holds still for one poll; else why the wait ended. each() runs every poll."""
    deadline, size = time.monotonic() + timeout, -1
    while time.monotonic() < deadline:
        if each:
            each()
        found = result_files(prefix, result) if result else []
        if found:
            now = found[0].stat().st_size
            if now == size:
                return found[0], ""
            size = now
        elif any(game.poll() is not None for game in games):
            ended = next(game for game in games if game.poll() is not None)
            return None, f"the {'guest ' * (ended is not games[0])}game ended (exit {ended.returncode})"
        if driver and driver.poll() is not None:
            return None, f"the {getattr(driver, 'what', 'driver')} ended (exit {driver.returncode})"
        time.sleep(POLL_S)
    return None, f"no {result} after {timeout:.0f}s" if result else f"ran {timeout:.0f}s"


@dataclass
class Capture:
    """What a run records beside the game, the host's only in a --lan run: its screen as video and its sound."""
    video: str = ""          # ffmpeg's output file; the container follows the extension (.mkv survives a kill)
    crop: str = ""           # WxH+X+Y of the run's screen to record; the whole screen when empty
    fps: int = CAPTURE_FPS
    audio: str = ""          # the game's sound as a WAV file


@dataclass
class Recorder:
    """A child a capture started: `what` names it in the run's answer, `out` is the file it writes (none: the sink)."""
    what: str
    proc: subprocess.Popen
    out: Path | None = None


def video_area(size: str, crop: str) -> tuple[str, str]:
    """ffmpeg's -video_size and the display's +X,Y offset: the crop's WxH+X+Y, else the whole screen."""
    found = re.fullmatch(r"(\d+)x(\d+)\+(\d+)\+(\d+)", crop) if crop else None
    if crop and not found:
        raise SystemExit(f"retail: --video-crop {crop}: want WxH+X+Y, for example 400x300+400+0")
    return (f"{found[1]}x{found[2]}", f"+{found[3]},{found[4]}") if found else (size, "+0,0")


def start_video(cap: Capture, display: str, size: str, recorders: list[Recorder]) -> None:
    """ffmpeg records the run's Xvfb (x11grab) until a `q` on its input; odd crops are padded to even sizes, which
    H.264 in 4:2:0 needs."""
    area, offset = video_area(size, cap.crop)
    out = Path(cap.video).resolve()
    out.parent.mkdir(parents=True, exist_ok=True)
    cmd = [os.environ.get("OWW_FFMPEG", "ffmpeg"), "-loglevel", "error", "-y", "-f", "x11grab", "-framerate",
           str(cap.fps), "-video_size", area, "-i", f"{display}{offset}", "-vf", "pad=ceil(iw/2)*2:ceil(ih/2)*2",
           "-c:v", "libx264", "-preset", "ultrafast", "-crf", "18", "-pix_fmt", "yuv420p", str(out)]
    with open(oww.LOGS / "retail-video.log", "w", encoding="utf-8") as log:
        try:
            recorders.append(Recorder("video", owned(cmd, stdin=subprocess.PIPE, stdout=log, stderr=subprocess.STDOUT,
                                                     text=True), out))
        except FileNotFoundError:
            raise SystemExit("retail: --video needs ffmpeg (or OWW_FFMPEG)")


def sink_exists(name: str) -> bool:
    listing = subprocess.run([os.environ.get("OWW_PW_CLI", "pw-cli"), "ls", "Node"], capture_output=True, text=True,
                             timeout=CAPTURE_READY_S).stdout
    return f'node.name = "{name}"' in listing


def start_audio(cap: Capture | None, recorders: list[Recorder]) -> dict[str, str]:
    """A null sink of the run's own, on every run: an interactive pw-cli makes it without object.linger, so PipeWire
    removes it when that client goes, at the end of its input or when the kernel kills it with the tool (SIGKILL). The
    game's Wine is a libpulse client (winepulse) and plays into the sink named by PULSE_SINK, never the desktop's
    speakers, so a run in the background is silent. With --audio, pw-record records that sink. Returns what the game's
    environment needs."""
    record = bool(cap and cap.audio)
    name = f"oww-retail-{os.getpid()}"
    with open(oww.LOGS / "retail-audio.log", "w", encoding="utf-8") as log:
        try:
            cli = owned([os.environ.get("OWW_PW_CLI", "pw-cli")], stdin=subprocess.PIPE, stdout=log,
                        stderr=subprocess.STDOUT, text=True)
        except FileNotFoundError:
            if record:
                raise SystemExit("retail: --audio needs PipeWire's pw-cli and pw-record")
            print("retail: no PipeWire pw-cli, so the game's sound plays on the desktop", file=sys.stderr)
            return {}
        recorders.append(Recorder("sink", cli))
        cli.stdin.write(f"create-node adapter {{ factory.name=support.null-audio-sink node.name={name} "
                        "media.class=Audio/Sink object.linger=false audio.position=[FL FR] }\n")
        cli.stdin.flush()  # the input stays open while the run lasts: pw-cli ends at its end
        deadline = time.monotonic() + CAPTURE_READY_S
        while not sink_exists(name):  # pw-record with no such target would record the default source instead
            if cli.poll() is not None or time.monotonic() > deadline:
                raise SystemExit(f"retail: PipeWire made no sink {name}; see {log.name}")
            time.sleep(0.05)
        if record:
            out = Path(cap.audio).resolve()
            out.parent.mkdir(parents=True, exist_ok=True)
            recorders.append(Recorder("audio", owned([os.environ.get("OWW_PW_RECORD", "pw-record"), "--target", name,
                                                      "-P", "{ stream.capture.sink=true }", str(out)],
                                                     stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT),
                                      out))
    return {"PULSE_SINK": name}


def stop_recorders(recorders: list[Recorder]) -> list[str]:
    """Last started first, so the recorders finish their files before the sink goes: ffmpeg at a `q`, pw-record at
    SIGINT, the sink's pw-cli at the end of its input; whatever does not end in CAPTURE_STOP_S is killed. Answers a
    line for each file."""
    lines = []
    for rec in reversed(recorders):
        early = rec.proc.poll()
        try:
            if early is None and rec.proc.stdin:
                rec.proc.stdin.write("q" if rec.what == "video" else "")
                rec.proc.stdin.close()
            elif early is None:
                rec.proc.send_signal(signal.SIGINT)
            rec.proc.wait(CAPTURE_STOP_S)
        except (OSError, subprocess.TimeoutExpired):
            pass
        oww.stop_child(rec.proc)
        if rec.out:
            size = rec.out.stat().st_size if rec.out.exists() else 0
            log = oww.LOGS / f"retail-{rec.what}.log"
            lines.append(f"retail: {rec.what} {rec.out} ({size} bytes)" + (
                f"; it ended early (exit {early}), see {log}" if early is not None or not size else ""))
    return lines


def run(map_path: str, result: str = "", timeout: float = 120.0, prefix: str = "", size: str = "1024x768",
        fullscreen: bool = False, driver: str = "", game_args: list[str] | None = None,
        out: str = "", clicks: str = "", lan: bool = False, guest_prefix: str = "",
        capture: Capture | None = None, script: str = "", menu: bool = False) -> tuple[bool, str]:
    """One retail run; see the module's text. Answers whether the result came (or the time ran out with no result
    asked for) and what to read. script: an input script (tools/oww_input.py) run like a driver, in fullscreen.
    menu: one game at the main menu with the map in its Maps/Download folder, as each of a LAN pair starts."""
    if not linux():
        return False, "retail: Linux only (on Windows run Warcraft III.exe as it is)"
    if script:
        import oww_input
        try:
            steps = oww_input.parse(script, oww_input.RETAIL)
        except oww_input.ScriptError as err:
            return False, f"retail --do: {err}"
        if driver:
            return False, "retail: --do and --driver both drive the game; pass one"
        fullscreen = True  # in windowed mode 1.29.2 maps the pointer wrongly; fullscreen clicks land 1:1
    import fcntl
    left = cleanup()
    data = oww.data_dir()
    if not (data / GAME_EXE).exists():
        return False, f"retail: no {GAME_EXE} in {data}: retail runs need the 1.29.2 install, not only its MPQs"
    game_map = Path(map_path).resolve() if map_path else None
    menu = menu or lan
    if (game_map and not game_map.exists()) or not (game_map or menu):
        return False, f"retail: no map {game_map}"
    wine = find_wine()
    if not wine:
        return False, "retail: no Wine: install wine or GE-Proton, or set OWW_WINE"
    wineserver = find_wineserver(wine)
    if not wineserver:  # nothing else ends a prefix's processes
        return False, f"retail: no wineserver of {wine}: set OWW_WINE to a wine with its wineserver beside it"
    pfx = Path(prefix).resolve() if prefix else RETAIL / "wine"
    pfxs = [pfx, *([Path(guest_prefix).resolve() if guest_prefix else pfx.with_name(f"{pfx.name}-guest")] * lan)]
    locks = []
    for p in pfxs:
        p.mkdir(parents=True, exist_ok=True)
        locks.append(open(p.parent / f"{p.name}.lock", "w", encoding="utf-8"))
        try:
            fcntl.flock(locks[-1], fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            for lock in locks:
                lock.close()
            return False, f"retail: another run uses the prefix {p}; wait for it or pass --prefix"
    logs = [oww.LOGS / "retail.log", oww.LOGS / "retail-guest.log"][:len(pfxs)]
    logs[0].parent.mkdir(parents=True, exist_ok=True)
    holders, xvfbs, envs, records, games, notes = [], [], [], [], [], []
    recorders: list[Recorder] = []
    drv = clicker = None
    started = time.monotonic()
    try:
        holders = lan_namespaces() if lan else []
        for n, p in enumerate(pfxs):
            xvfb, display = start_xvfb(size)
            xvfbs.append(xvfb)
            records.append(write_record(xvfb, display, p, wineserver, "-guest" * n))
            envs.append(wine_env(p, display))
            if not (p / "drive_c").exists():
                oww.run_owned([str(wine), "wineboot", "-i"], timeout=PREFIX_INIT_S, env=envs[n])
                oww.run_owned([wineserver, "-w"], timeout=PREFIX_INIT_S, env=envs[n])
            keep_inside(p)
            detail = oww_retail_video.prepare(p, size)
            notes += [f"retail: {detail}"] if detail else []
            if menu and game_map:
                place_map(p, game_map)
        for old in result_files(pfx, result) if result else []:
            old.unlink()
        if lan:  # the driver reaches the guest through these
            envs[0].update(OWW_RETAIL_GUEST_DISPLAY=envs[1]["DISPLAY"], OWW_RETAIL_GUEST_PREFIX=str(pfxs[1]))
        sink = start_audio(capture, recorders)  # before the games, whose Wine takes the sink from its environment
        for env in envs:
            env.update(sink)
        if capture and capture.video:
            start_video(capture, envs[0]["DISPLAY"], size, recorders)
        for n, env in enumerate(envs):
            cmd = [*(in_namespace(holders[n].pid) if lan else []), str(wine), GAME_EXE,
                   *([] if fullscreen else ["-window"]), "-graphicsapi", "OpenGL2",
                   *([] if menu else ["-loadfile", windows_path(game_map)]), *(game_args or [])]
            with open(logs[n], "w", encoding="utf-8") as sink:
                games.append(owned(cmd, cwd=data, env=env, stdin=subprocess.DEVNULL, stdout=sink,
                                   stderr=subprocess.STDOUT))
        drv = owned(["/bin/sh", "-c", driver], env=envs[0], stdin=subprocess.DEVNULL) if driver else None
        if script:  # stands for the driver: the run ends when it does
            drv = oww_input.RetailScript(steps, envs[0]["DISPLAY"], size, new_shots())
        if clicks:  # the clicks the map asks for (tools/oww_clicks.py)
            import oww_clicks
            for old in result_files(pfx, clicks):
                old.unlink()
            clicker = oww_clicks.Clicker(envs[0]["DISPLAY"])
            asks = oww_clicks.Requests(lambda: result_files(pfx, clicks), clicker.click)
        found, why = wait_for(pfx, result, games, drv, timeout, asks.poll if clicks else None)
        target = None
        if found:
            target = Path(out).resolve() if out else RETAIL / result
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(found, target)
    finally:
        captured = stop_recorders(recorders)  # first: ffmpeg needs the Xvfb to finish its file
        for p in pfxs[:len(games)]:
            end_wine(wineserver, str(p))
        for game in games:
            oww.stop_child(game)
        if clicker:
            clicker.close()
        if script and drv:  # before the Xvfb goes: the script's last XTest call needs its display
            drv.close()
        for child in (drv if not script else None, *xvfbs, *holders):
            if child:
                oww.stop_child(child)
        for record in records:
            record.unlink(missing_ok=True)
        for lock in locks:
            lock.close()
    head = ([f"retail: stopped what {len(left)} ended runs left"] if left else []) + notes
    if script and drv:
        head += [f"retail: shot {p}" for p in drv.shots] + ([f"retail: FAILED {drv.error}"] if drv.error else [])
    log = " and ".join(map(str, logs))
    if target:
        return True, "\n".join([*head, f"retail: {target} after {time.monotonic() - started:.0f}s; game log {log}",
                                *captured])
    # Without a result to wait for, a run is good when its time ran out or its driver finished cleanly.
    ok = not result and (why.startswith("ran ") or (drv is not None and drv.returncode == 0))
    return ok, "\n".join([*head, f"retail: {why}; game log {log}", *captured])

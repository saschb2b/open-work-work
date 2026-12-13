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

Linux only for now: on Windows `Warcraft III.exe` runs as it is, and macOS has neither Xvfb nor PR_SET_PDEATHSIG.
"""

from __future__ import annotations

import ctypes
import glob
import json
import os
from pathlib import Path
import re
import select
import shutil
import signal
import subprocess
import sys
import time

import oww

RETAIL = oww.ROOT / "build" / "retail"  # prefix, results and run records; build/ is per checkout, so per session
RUNS = RETAIL / "runs"
GAME_EXE = "Warcraft III.exe"
PROTON_DIRS = ("~/.local/share/Steam/compatibilitytools.d", "~/.steam/root/compatibilitytools.d")
PR_SET_PDEATHSIG = 1      # prctl option: the signal the kernel sends a process when its parent ends
XVFB_READY_S = 15         # seconds; Xvfb writes its display number within a second, a loaded machine needs more
PREFIX_INIT_S = 300       # seconds; wineboot -i makes a new prefix in about a minute, Proton's first one in three
WINE_STOP_S = 30          # seconds `wineserver -k` may take to end a prefix's processes
POLL_S = 0.5              # seconds between looks at the result file and the children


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
    """The wineserver of the same build: another build's would not see the prefix's server."""
    beside = wine.with_name("wineserver")
    return str(beside) if beside.exists() else shutil.which("wineserver") or "wineserver"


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


def write_record(xvfb: subprocess.Popen, display: str, prefix: Path, wineserver: str) -> Path:
    RUNS.mkdir(parents=True, exist_ok=True)
    path = RUNS / f"{os.getpid()}.json"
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
    return (f"retail runs: wine {wine or 'MISSING'}; Xvfb {xvfb or 'MISSING'}" +
            (f"; {left} ended runs not cleaned up (tools/oww.py retail --cleanup)" if left else ""))


def wait_for(prefix: Path, result: str, game: subprocess.Popen, driver: subprocess.Popen | None,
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
        elif game.poll() is not None:
            return None, f"the game ended (exit {game.returncode})"
        if driver and driver.poll() is not None:
            return None, f"the driver ended (exit {driver.returncode})"
        time.sleep(POLL_S)
    return None, f"no {result} after {timeout:.0f}s" if result else f"ran {timeout:.0f}s"


def run(map_path: str, result: str = "", timeout: float = 120.0, prefix: str = "", size: str = "1024x768",
        fullscreen: bool = False, driver: str = "", game_args: list[str] | None = None,
        out: str = "", clicks: str = "") -> tuple[bool, str]:
    """One retail run; see the module's text. Answers whether the result came (or the time ran out with no result
    asked for) and what to read."""
    if not linux():
        return False, "retail: Linux only (on Windows run Warcraft III.exe as it is)"
    import fcntl
    left = cleanup()
    data = oww.data_dir()
    if not (data / GAME_EXE).exists():
        return False, f"retail: no {GAME_EXE} in {data}: retail runs need the 1.29.2 install, not only its MPQs"
    game_map = Path(map_path).resolve()
    if not game_map.exists():
        return False, f"retail: no map {game_map}"
    wine = find_wine()
    if not wine:
        return False, "retail: no Wine: install wine or GE-Proton, or set OWW_WINE"
    pfx = Path(prefix).resolve() if prefix else RETAIL / "wine"
    pfx.mkdir(parents=True, exist_ok=True)
    lock = open(pfx.parent / f"{pfx.name}.lock", "w", encoding="utf-8")
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        lock.close()
        return False, f"retail: another run uses the prefix {pfx}; wait for it or pass --prefix"
    wineserver, log = find_wineserver(wine), oww.LOGS / "retail.log"
    log.parent.mkdir(parents=True, exist_ok=True)
    xvfb = game = drv = record = clicker = None
    started = time.monotonic()
    try:
        xvfb, display = start_xvfb(size)
        record = write_record(xvfb, display, pfx, wineserver)
        env = wine_env(pfx, display)
        if not (pfx / "drive_c").exists():
            oww.run_owned([str(wine), "wineboot", "-i"], timeout=PREFIX_INIT_S, env=env)
            oww.run_owned([wineserver, "-w"], timeout=PREFIX_INIT_S, env=env)
        for old in result_files(pfx, result) if result else []:
            old.unlink()
        cmd = [str(wine), GAME_EXE, *([] if fullscreen else ["-window"]), "-graphicsapi", "OpenGL2",
               "-loadfile", windows_path(game_map), *(game_args or [])]
        with open(log, "w", encoding="utf-8") as sink:
            game = owned(cmd, cwd=data, env=env, stdin=subprocess.DEVNULL, stdout=sink, stderr=subprocess.STDOUT)
            drv = owned(["/bin/sh", "-c", driver], env=env, stdin=subprocess.DEVNULL) if driver else None
            if clicks:  # the clicks the map asks for (tools/oww_clicks.py)
                import oww_clicks
                for old in result_files(pfx, clicks):
                    old.unlink()
                clicker = oww_clicks.Clicker(display)
                asks = oww_clicks.Requests(lambda: result_files(pfx, clicks), clicker.click)
            found, why = wait_for(pfx, result, game, drv, timeout, asks.poll if clicks else None)
        target = None
        if found:
            target = Path(out).resolve() if out else RETAIL / result
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(found, target)
    finally:
        if game:
            end_wine(wineserver, str(pfx))
            oww.stop_child(game)
        if clicker:
            clicker.close()
        for child in (drv, xvfb):
            if child:
                oww.stop_child(child)
        if record:
            record.unlink(missing_ok=True)
        lock.close()
    head = [f"retail: stopped what {len(left)} ended runs left"] if left else []
    if target:
        return True, "\n".join([*head, f"retail: {target} after {time.monotonic() - started:.0f}s; game log {log}"])
    # Without a result to wait for, a run is good when its time ran out or its driver finished cleanly.
    ok = not result and (why.startswith("ran ") or (drv is not None and drv.returncode == 0))
    return ok, "\n".join([*head, f"retail: {why}; game log {log}"])

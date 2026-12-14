#!/usr/bin/env python3
"""Client for the live map editor AI bridge (client/cl_editor_bridge.c, docs/editor/ai-bridge.md).

Connects to an already-running Open Work Work map editor (via session.json in its bridge mailbox directory) or
launches a visible/hidden editor window with `ed_bridge` enabled, sends atomic `request.cmd` batches, waits for the
matching `response.json`, and optionally captures the live viewport screenshot. Standard library only.
"""

from __future__ import annotations

import json
import os
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import oww  # noqa: E402


def default_user_dir(home: Path | None = None) -> Path:
    """User data folder matching common/common.c's FS_UserPath (warcraft-3)."""
    if home is not None:
        return Path(home) / "warcraft-3"
    if os.name == "nt":
        base = os.environ.get("APPDATA") or str(Path.home())
        return Path(base) / "warcraft-3"
    if sys.platform == "darwin":
        return Path.home() / "Library" / "Application Support" / "warcraft-3"
    base = os.environ.get("XDG_DATA_HOME") or str(Path.home() / ".local" / "share")
    return Path(base) / "warcraft-3"


def default_bridge_dir(home: Path | None = None) -> Path:
    return default_user_dir(home) / "editor-bridge"


def pid_alive(pid: int) -> bool:
    if pid <= 0:
        return False
    if os.name == "nt":
        try:
            import ctypes
            handle = ctypes.windll.kernel32.OpenProcess(0x1000, False, pid)
            if not handle:
                return False
            ctypes.windll.kernel32.CloseHandle(handle)
            return True
        except Exception:
            return True
    try:
        os.kill(pid, 0)
        return True
    except ProcessLookupError:
        return False
    except PermissionError:
        return True


def find_session(bridge_dir: Path | None = None) -> dict | None:
    """Return parsed session.json when a live editor bridge is active at bridge_dir, else None."""
    bdir = Path(bridge_dir) if bridge_dir else default_bridge_dir()
    sess = bdir / "session.json"
    if not sess.exists():
        return None
    try:
        data = json.loads(sess.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return None
    pid = int(data.get("pid") or 0)
    if pid and not pid_alive(pid):
        return None
    data.setdefault("dir", str(bdir))
    return data


REVIEW_TIMEOUT = 1800.0  # seconds; how long a request held for the user's review (Ask first) is waited for


def send(commands: str | list[str], bridge_dir: Path | None = None,
         timeout: float = 15.0, review_timeout: float = REVIEW_TIMEOUT) -> tuple[bool, list[str], dict]:
    """Atomically send commands to the live editor bridge and wait for the matching response.json. An interim answer
    marked "pending" (the user reviews the request's edits in the Agent panel, docs/editor/agent-review.md) gives
    the user review_timeout to press Accept or Reject before the request times out."""
    bdir = Path(bridge_dir) if bridge_dir else default_bridge_dir()
    if not bdir.exists():
        return False, [f"error: editor bridge directory does not exist: {bdir}"], {}
    body = "\n".join(commands) if isinstance(commands, list) else str(commands)
    req_id = f"req-{os.getpid()}-{time.monotonic_ns()}"
    payload = f"// id:{req_id}\n{body.rstrip()}\n"
    tmp = bdir / "request.cmd.tmp"
    dst = bdir / "request.cmd"
    res = bdir / "response.json"
    tmp.write_text(payload, encoding="utf-8", newline="\n")
    os.replace(tmp, dst)
    deadline = time.monotonic() + timeout
    reviewing = False
    while time.monotonic() < deadline:
        if res.exists():
            try:
                data = json.loads(res.read_text(encoding="utf-8"))
                if data.get("id") == req_id and data.get("pending") and not reviewing:
                    reviewing, deadline = True, time.monotonic() + max(timeout, review_timeout)
                    print("editor: the user reviews this request in the Agent panel (Ask first); waiting for Accept "
                          "or Reject", file=sys.stderr)
                elif data.get("id") == req_id and not data.get("pending"):
                    return bool(data.get("ok")), list(data.get("lines") or []), data
            except (OSError, json.JSONDecodeError):
                pass
        time.sleep(0.02)
    what, limit = ("the user's review", max(timeout, review_timeout)) if reviewing else ("editor bridge", timeout)
    return False, [f"error: timed out after {limit:.1f}s waiting for {what} at {bdir}"], {}


def shot_dir(sess: dict) -> Path | None:
    """Where the editor's `screenshot` writes: screenshots/ under its working folder, which session.json names."""
    return Path(sess["cwd"]) / "screenshots" if sess.get("cwd") else None


def latest_screenshot(shots: Path | None, before: set[Path]) -> Path | None:
    if not shots or not shots.exists():
        return None
    fresh = [p for p in shots.glob("shot*.*") if p not in before]
    if not fresh:
        return None
    return max(fresh, key=lambda p: p.stat().st_mtime_ns)


INTENT_MAX = 63  # characters; the editor keeps a batch's label in 64 bytes (ED_GROUP_LABEL, ed_group.h)


def batched(body: str, intent: str = "") -> str:
    """The request's commands between ed_begin and ed_end, so all its edits are one step of the editor's undo history
    (games/warcraft-3/editor/ed_batch.c, docs/editor/ai-batch.md). An intent names the step ("Undo AI: <intent>") and
    the request's card in the Agent panel (docs/editor/agent-panel.md); a quote or line break in it would end the
    label or the command, so each becomes a ' or a space. An empty request stays empty."""
    if not body.strip():
        return body
    label = " ".join(intent.replace('"', "'").split())[:INTENT_MAX]
    return f'ed_begin "{label}"\n{body.strip()}\ned_end' if label else f"ed_begin\n{body.strip()}\ned_end"


def run_commands(commands: str | list[str], bridge_dir: Path | None = None, capture: bool = False,
                 home: Path | None = None, timeout: float = 15.0,
                 batch: bool = True, intent: str = "") -> tuple[bool, str, Path | None]:
    """Send commands (optionally ending in screenshot) to a live editor and format its reply. With batch (the
    default) the request's edits undo as one step, named after the intent when one is given."""
    bdir = Path(bridge_dir) if bridge_dir else default_bridge_dir(home)
    sess = find_session(bdir)
    if not sess:
        return False, f"no live editor session at {bdir} (start the editor or pass --launch)", None
    shots = shot_dir(sess)
    before = set(shots.glob("shot*.*")) if capture and shots and shots.exists() else set()
    body = "\n".join(commands) if isinstance(commands, list) else str(commands)
    if batch:
        body = batched(body, intent)
    if capture:
        body = f"{body.rstrip()}\nscreenshot\nwait 2" if body.strip() else "screenshot\nwait 2"
    ok, lines, _ = send(body, bdir, timeout=timeout)
    pic = latest_screenshot(shots, before) if capture else None
    text = "\n".join(lines) if lines else ("ok" if ok else "failed")
    if pic:
        text = f"{text}\nscreenshot: {pic}"
    elif capture:
        where = shots or "(session.json names no working folder: an editor older than this tool)"
        text = f"{text}\nscreenshot: none written under {where}"
    return ok, text, pic


def launch(map_path: str = "", roc: bool = False, hidden: bool = False, bridge_dir: Path | None = None,
           home: Path | None = None, timeout: float = 20.0) -> tuple[bool, str, subprocess.Popen | None]:
    """Launch the Open Work Work map editor with ed_bridge enabled and wait until session.json is live."""
    if not oww.BINARY.exists():
        ok, msg = oww.run_make("build")
        if not ok:
            return False, msg, None
    bdir = Path(bridge_dir) if bridge_dir else default_bridge_dir(home)
    bdir.mkdir(parents=True, exist_ok=True)
    sess_file = bdir / "session.json"
    if sess_file.exists():
        existing = find_session(bdir)
        if existing:
            return True, f"editor already live (pid {existing.get('pid')}) at {bdir}", None
        sess_file.unlink(missing_ok=True)
    cmd = [str(oww.BINARY), "-data", str(oww.data_dir()), "-roc" if roc else "-tft", "-editor"]
    if map_path:
        cmd.append(map_path)
    cmd += ["+set", "ed_bridge", str(bdir)]
    if hidden:
        cmd += ["+set", "vid_hidden", "1"]
    else:
        cmd += ["+set", "com_exit_with_parent", "0"]
    env = oww.tool_env()
    if home is not None:
        Path(home).mkdir(parents=True, exist_ok=True)
        env["HOME"] = str(home)
        env["XDG_DATA_HOME"] = str(home)
        env["APPDATA"] = str(home)
    log_path = oww.LOGS / "editor-bridge.log"
    oww.LOGS.mkdir(parents=True, exist_ok=True)
    log_file = log_path.open("wb")
    proc = subprocess.Popen(cmd, stdout=log_file, stderr=subprocess.STDOUT, env=env,
                            start_new_session=os.name != "nt")
    log_file.close()
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if proc.poll() is not None:
            tail = log_path.read_text(encoding="utf-8", errors="replace").splitlines()[-20:]
            return False, f"editor exited ({proc.returncode}):\n" + "\n".join(tail), None
        sess = find_session(bdir)
        if sess and int(sess.get("pid") or 0) == proc.pid:
            return True, f"editor live (pid {proc.pid}) at {bdir}; log {log_path}", proc
        time.sleep(0.05)
    oww.stop_child(proc)
    return False, f"editor did not open bridge at {bdir} within {timeout:.1f}s; log {log_path}", None

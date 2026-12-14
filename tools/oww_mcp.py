#!/usr/bin/env python3
"""Open Work Work's MCP server for agents: tools/oww.py's doctor, build, test and shot as tools.

Each call answers with a few lines of text and, for shot, the picture inline,
so an agent can build, check and look at the game in one round trip. It keeps
no state of its own (logs land in build/logs/, captures in build/shots/), so it
can restart at any time. Python's standard library only (Pillow, when installed,
shrinks the picture). MCP's stdio transport is JSON-RPC 2.0, one message per line.

Registered in the repository's .mcp.json as "open-work-work". The command there is git, with an alias that
starts this file with python3, or python where there is no python3 (Windows): git is the one program every
checkout has on PATH, and it runs the alias from the top of the checkout whatever the client's folder is. To
try it by hand, run `python3 tools/oww_mcp.py` and send a line such as
{"jsonrpc":"2.0","id":1,"method":"tools/list"}.
"""

from __future__ import annotations

import base64
import contextlib
import io
import json
import os
import sys
import traceback

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import oww  # noqa: E402
import oww_editor  # noqa: E402

TOOLS = [
    {
        "name": "doctor",
        "description": "What this machine has: the checkout, the toolchain make runs through, where the game "
                       "data is, which programs are built. Call it first instead of probing.",
        "inputSchema": {"type": "object", "properties": {}},
    },
    {
        "name": "build",
        "description": "Run make and answer with only the complaints (errors, warnings, failing tests, "
                       "new lint findings); the whole output is kept in build/logs/. kind: build (default), "
                       "check (every module through the compiler's front end only: seconds), test (every suite, "
                       "keeps going past failures), lint (ratchet baselines in tests/lint/), release (CI's -O2 "
                       "-Werror build in build/release/, once before pushing). args: any other make arguments "
                       "instead, e.g. [\"check-game\"], [\"test-commands\", \"test-menu\"] or [\"WERROR=1\", "
                       "\"build\"]. linux: run it in CI's Linux image (Docker) instead, for the suites that do not "
                       "run on Windows (test-menu, test-wc3-engine, the renderer suites).",
        "inputSchema": {"type": "object", "properties": {
            "kind": {"type": "string", "enum": sorted(oww.MAKE_TARGETS), "description": "What to run"},
            "args": {"type": "array", "items": {"type": "string"},
                     "description": "Make targets and VAR=VALUE settings; with kind they are added to it"},
            "linux": {"type": "boolean", "description": "Run in CI's Linux image, in a build tree of its own"},
        }},
    },
    {
        "name": "test",
        "description": "Build one suite of make test-<suite> and run it. With a pattern, build only that suite's "
                       "program and run its matching tests: the quick loop while writing one test. Answers with "
                       "the failing assertions (file:line) and the summary line.",
        "inputSchema": {"type": "object", "required": ["suite"], "properties": {
            "suite": {"type": "string", "description": "commands, core, menu, server-net, wc3-engine, ... "
                                                       "(a pattern needs one of: " + ", ".join(sorted(oww.TEST_PROGRAMS)) + ")"},
            "pattern": {"type": "string", "description": "Tests to run, e.g. editor.* or wc3_save.rejects*"},
            "roc": {"type": "boolean", "description": "Engine tests in Reign of Chaos data instead of TFT"},
        }},
    },
    {
        "name": "shot",
        "description": "Start the game with the developer's own Warcraft III data ($WC3DATA or .wc3data), "
                       "capture one frame with the engine's screenshot command, quit, and answer with the log "
                       "lines worth reading plus the picture. The window is hidden and edge scrolling is off. "
                       "Builds first when the binary is missing. 60 frames are about one second.",
        "inputSchema": {"type": "object", "properties": {
            "start": {"type": "string", "description": "menu (default), a menu_<scene> command "
                                                       "(menu_options, menu_single_player_campaign, ...) or a map "
                                                       "path such as Maps/(4)LostTemple.w3m or Maps/Campaign/Human01.w3m"},
            "roc": {"type": "boolean", "description": "Reign of Chaos instead of The Frozen Throne"},
            "frame": {"type": "integer", "description": "Frame to capture (menu 360, map 900)"},
            "size": {"type": "string", "enum": oww.VIDEO_MODES, "description": "Window size (1920x1080)"},
            "args": {"type": "array", "items": {"type": "string"},
                     "description": "Extra engine arguments, e.g. [\"+set\", \"r_render_scale\", \"75\"]"},
            "picture": {"type": "boolean", "description": "Include the picture (true)"},
            "hidden": {"type": "boolean", "description": "Hidden window (default true)"},
            "do": {"type": "string", "description": "Input script instead of one frame, e.g. \"wait 2; click 640 "
                                                    "400; key Escape; shot a\" (docs/running-the-game.md#input-scripts)"},
        }},
    },
    {
        "name": "editor_launch",
        "description": "Open the Open Work Work map editor with its live AI bridge enabled (or confirm an already "
                       "running editor session). Use visible (hidden=false) so the user can co-build live with you "
                       "in the same window and undo any step with Ctrl+Z.",
        "inputSchema": {"type": "object", "properties": {
            "map": {"type": "string", "description": "Optional game map path to open (e.g. Maps\\MyMap.w3x)"},
            "roc": {"type": "boolean", "description": "Reign of Chaos instead of The Frozen Throne"},
            "hidden": {"type": "boolean", "description": "Hidden window (default false: visible for co-building)"},
            "bridge": {"type": "string", "description": "Custom bridge directory (default: user editor-bridge)"},
        }},
    },
    {
        "name": "editor_run",
        "description": "Send one or more AI map-building or inspection commands to the live Open Work Work map editor "
                       "(ed_info, ed_state, ed_list, ed_terrain_query, ed_terrain, ed_spawn, ed_doodad, ed_region, "
                       "ed_cam_add, ed_move_obj, ed_delete_obj, ed_unit_prop, ed_obj_list/new/get/set/reset/delete, "
                       "ed_trig_list/new/code, ed_validate, ed_camera, ed_undo, ed_redo, ed_save, ed_saveas, "
                       "ed_newmap, ed_changes, ed_expect). Every edit goes into the real undo history; a whole call is "
                       "one undo step unless batch=false. The user edits the same map meanwhile: ed_changes <rev> "
                       "lists what changed since a revision, ed_expect <rev> first in a call stops it if the map moved "
                       "on, and #N (ref=#N in ed_list) names a placed record by creation number instead of an index. "
                       "Give intent, a few words saying what the call does for the user (\"Shop area\"): the user "
                       "watches each call as a card in the editor's Agent panel and undoes it as \"Undo AI: <intent>\". "
                       "ed_undo does not take back the user's own edits unless its last word is force. "
                       "Set screenshot=true to inspect the live viewport inline.",
        "inputSchema": {"type": "object", "required": ["commands"], "properties": {
            "commands": {"type": "array", "items": {"type": "string"},
                         "description": "Ordered editor console commands to execute in the live editor"},
            "screenshot": {"type": "boolean", "description": "Capture and return the live editor viewport image"},
            "batch": {"type": "boolean", "description": "The call's edits one undo step (default true)"},
            "intent": {"type": "string", "description": "What the call does, in a few words (at most 63 characters): "
                                                         "names its undo step and its Agent panel card"},
            "bridge": {"type": "string", "description": "Custom bridge directory (default: user editor-bridge)"},
            "timeout": {"type": "number", "description": "Seconds to wait for the response (default 15)"},
        }},
    },
]


def picture_content(path, width=1280):
    data = path.read_bytes()
    with contextlib.suppress(Exception):
        from PIL import Image  # optional
        image = Image.open(io.BytesIO(data))
        if image.width > width:
            image = image.resize((width, round(image.height * width / image.width)))
        buf = io.BytesIO()
        image.convert("RGB").save(buf, "JPEG", quality=85)
        data = buf.getvalue()
    return {"type": "image", "data": base64.b64encode(data).decode(), "mimeType": "image/jpeg"}


def call(name, args):
    # oww reports bad input with SystemExit; turn it into a tool error instead of quitting.
    try:
        with contextlib.redirect_stdout(sys.stderr):
            if name in ("doctor", "build", "test"):
                more = [str(arg) for arg in args.get("args") or []]
                make = oww.run_linux if args.get("linux") else oww.run_make
                ok, text = (oww.doctor() if name == "doctor" else
                            oww.run_test(args.get("suite", ""), args.get("pattern", ""), bool(args.get("roc")))
                            if name == "test" else
                            make(*([args["kind"], *more] if args.get("kind") else more or ["build"])))
                return [{"type": "text", "text": text}], not ok
            if name == "shot":
                picture, text = oww.shot(args.get("start", "menu"), bool(args.get("roc")), int(args.get("frame") or 0),
                                         args.get("size", "1920x1080"), list(args.get("args") or []), args.get("hidden"),
                                         do=args.get("do", ""))
                content = [{"type": "text", "text": text}]
                if picture and args.get("picture", True):
                    content.append(picture_content(picture))
                return content, picture is None
            if name == "editor_launch":
                bdir = oww.Path(args["bridge"]) if args.get("bridge") else None
                ok, text, _ = oww_editor.launch(args.get("map", ""), bool(args.get("roc")),
                                                bool(args.get("hidden", False)), bdir)
                return [{"type": "text", "text": text}], not ok
            if name == "editor_run":
                bdir = oww.Path(args["bridge"]) if args.get("bridge") else None
                cmds = [str(c) for c in (args.get("commands") or [])]
                ok, text, pic = oww_editor.run_commands(cmds, bdir, capture=bool(args.get("screenshot")),
                                                        timeout=float(args.get("timeout") or 15.0),
                                                        batch=bool(args.get("batch", True)),
                                                        intent=str(args.get("intent") or ""))
                content = [{"type": "text", "text": text}]
                if pic:
                    content.append(picture_content(pic))
                return content, not ok
    except SystemExit as exc:
        return [{"type": "text", "text": str(exc)}], True
    return [{"type": "text", "text": f"unknown tool {name}"}], True


def answer(msg):
    method, params = msg.get("method"), msg.get("params") or {}
    if method == "initialize":
        return {"protocolVersion": params.get("protocolVersion", "2025-06-18"), "capabilities": {"tools": {}},
                "serverInfo": {"name": "open-work-work", "version": "1"}}
    if method == "tools/list":
        return {"tools": TOOLS}
    if method == "tools/call":
        try:
            content, is_error = call(params.get("name"), params.get("arguments") or {})
        except Exception:  # report, don't die: the agent keeps its session
            content, is_error = [{"type": "text", "text": traceback.format_exc()}], True
        return {"content": content, "isError": is_error}
    if method == "ping":
        return {}
    raise LookupError(method)


def main():
    oww.add_tool_dirs()
    oww.stop_on_signals()  # the agent's session closing stops a running shot or test with this server
    for line in sys.stdin:
        if not line.strip():
            continue
        msg = json.loads(line)
        if "id" not in msg:  # notification (e.g. notifications/initialized)
            continue
        try:
            reply = {"jsonrpc": "2.0", "id": msg["id"], "result": answer(msg)}
        except LookupError as exc:
            reply = {"jsonrpc": "2.0", "id": msg["id"], "error": {"code": -32601, "message": f"no method {exc}"}}
        sys.stdout.write(json.dumps(reply) + "\n")
        sys.stdout.flush()


if __name__ == "__main__":
    main()

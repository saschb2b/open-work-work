#!/usr/bin/env python3
"""Open Work Work's MCP server for agents: tools/oww.py's build and shot as tools.

Each call answers with a few lines of text and, for shot, the picture inline,
so an agent can build, check and look at the game in one round trip. It keeps
no state of its own (captures land in build/shots/), so it can restart at any
time. Python's standard library only (Pillow, when installed, shrinks the
picture). MCP's stdio transport is JSON-RPC 2.0, one message per line.

Registered in the repository's .mcp.json as "open-work-work"; to try it by
hand, run `python3 tools/oww_mcp.py` and send a line such as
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

TOOLS = [
    {
        "name": "build",
        "description": "Run make and answer with only the complaints (errors, warnings, failing tests, "
                       "new lint findings). kind: build (default), test (whole suite, keeps going past "
                       "failures), lint (ratchet baselines in tests/lint/), release (BUILD=release FFMPEG=1).",
        "inputSchema": {"type": "object", "properties": {
            "kind": {"type": "string", "enum": sorted(oww.MAKE_TARGETS), "description": "What to run"},
        }},
    },
    {
        "name": "shot",
        "description": "Start the game with the developer's own Warcraft III data ($WC3DATA or .wc3data), "
                       "capture one frame with the engine's screenshot command, quit, and answer with the log "
                       "lines worth reading plus the picture. Menus run hidden; maps open a small visible window "
                       "(a hidden window draws a black world, see TODO.md). Builds first when the binary is "
                       "missing. 60 frames are about one second.",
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
            "hidden": {"type": "boolean", "description": "Force a hidden window (default: menus hidden, maps visible)"},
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
            if name == "build":
                ok, text = oww.run_make(args.get("kind", "build"))
                return [{"type": "text", "text": text}], not ok
            if name == "shot":
                picture, text = oww.shot(args.get("start", "menu"), bool(args.get("roc")), int(args.get("frame") or 0),
                                         args.get("size", "1920x1080"), list(args.get("args") or []), args.get("hidden"))
                content = [{"type": "text", "text": text}]
                if picture and args.get("picture", True):
                    content.append(picture_content(picture))
                return content, picture is None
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

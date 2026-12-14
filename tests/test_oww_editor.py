#!/usr/bin/env python3
"""Unit tests for tools/oww_editor.py, the live editor bridge client behind tools/oww.py editor."""

from __future__ import annotations

import json
import os
import sys
import tempfile
import threading
import time
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))

import oww_editor  # noqa: E402


class FakeBridge:
    """Simulates client/cl_editor_bridge.c in a temporary directory for deterministic unit tests."""

    def __init__(self, bdir: Path, responder):
        self.bdir = bdir
        self.responder = responder
        self.stop = threading.Event()
        self.thread = threading.Thread(target=self._loop, daemon=True)

    def start(self):
        self.bdir.mkdir(parents=True, exist_ok=True)
        (self.bdir / "session.json").write_text(
            json.dumps({"pid": os.getpid(), "api": 6, "dir": str(self.bdir)}) + "\n",
            encoding="utf-8",
            newline="\n",
        )
        self.thread.start()

    def close(self):
        self.stop.set()
        self.thread.join(timeout=2.0)
        (self.bdir / "session.json").unlink(missing_ok=True)

    def _loop(self):
        req = self.bdir / "request.cmd"
        res = self.bdir / "response.json"
        tmp = self.bdir / "response.json.tmp"
        while not self.stop.is_set():
            if req.exists():
                raw = req.read_text(encoding="utf-8")
                req.unlink(missing_ok=True)
                lines = raw.splitlines()
                req_id = lines[0][6:].strip() if lines and lines[0].startswith("// id:") else ""
                body = lines[1:] if lines and lines[0].startswith("// id:") else lines
                ok, out_lines = self.responder(body)
                tmp.write_text(
                    json.dumps({"id": req_id, "ok": ok, "lines": out_lines}) + "\n",
                    encoding="utf-8",
                    newline="\n",
                )
                os.replace(tmp, res)
            time.sleep(0.01)


class EditorBridgeClientTest(unittest.TestCase):
    def test_find_session_detects_live_and_rejects_dead_pid(self):
        with tempfile.TemporaryDirectory() as td:
            bdir = Path(td) / "bridge"
            self.assertIsNone(oww_editor.find_session(bdir))
            bdir.mkdir()
            (bdir / "session.json").write_text(json.dumps({"pid": os.getpid(), "api": 6}), encoding="utf-8")
            sess = oww_editor.find_session(bdir)
            self.assertIsNotNone(sess)
            self.assertEqual(sess["api"], 6)
            (bdir / "session.json").write_text(json.dumps({"pid": 99999999, "api": 6}), encoding="utf-8")
            self.assertIsNone(oww_editor.find_session(bdir))

    def test_shot_is_found_under_the_working_folder_session_json_names(self):
        with tempfile.TemporaryDirectory() as td:
            bdir, cwd = Path(td) / "bridge", Path(td) / "cwd"

            def responder(cmds):
                if "screenshot" in cmds:
                    (cwd / "screenshots").mkdir(parents=True, exist_ok=True)
                    (cwd / "screenshots" / "shot0000.jpg").write_bytes(b"jpg")
                return True, ["ok"]

            fake = FakeBridge(bdir, responder)
            fake.start()
            try:
                (bdir / "session.json").write_text(json.dumps({"pid": os.getpid(), "api": 6, "cwd": str(cwd)}),
                                                   encoding="utf-8")
                ok, text, pic = oww_editor.run_commands(["ed_info"], bdir, capture=True, home=Path(td) / "home",
                                                        timeout=3.0)
                self.assertTrue(ok)
                self.assertEqual(pic, cwd / "screenshots" / "shot0000.jpg")
                self.assertIn("screenshot: ", text)
                (bdir / "session.json").write_text(json.dumps({"pid": os.getpid(), "api": 6}), encoding="utf-8")
                ok, text, pic = oww_editor.run_commands(["ed_info"], bdir, capture=True, timeout=3.0)
                self.assertIsNone(pic)
                self.assertIn("names no working folder", text)
            finally:
                fake.close()

    def test_send_and_run_commands_roundtrip(self):
        with tempfile.TemporaryDirectory() as td:
            bdir = Path(td) / "bridge"
            seen = []

            def responder(cmds):
                seen.append(cmds)
                if any("bad" in c for c in cmds):
                    return False, ["error: bad command"]
                return True, ["info map=\"Maps\\Test.w3x\"", "spawned unit 0 id=hfoo"]

            fake = FakeBridge(bdir, responder)
            fake.start()
            try:
                ok, lines, data = oww_editor.send(["ed_info", "ed_spawn hfoo 0 0 0"], bdir, timeout=3.0)
                self.assertTrue(ok)
                self.assertEqual(len(lines), 2)
                self.assertIn("id", data)

                ok, text, _ = oww_editor.run_commands(["ed_info"], bdir, timeout=3.0)
                self.assertTrue(ok)
                self.assertIn("info map=", text)

                ok, text, _ = oww_editor.run_commands(["ed_bad"], bdir, timeout=3.0)
                self.assertFalse(ok)
                self.assertIn("error: bad command", text)
            finally:
                fake.close()

    def test_requests_are_one_undo_step_unless_asked_not_to(self):
        with tempfile.TemporaryDirectory() as td:
            bdir = Path(td) / "bridge"
            seen = []
            fake = FakeBridge(bdir, lambda cmds: (seen.append(cmds), (True, ["ok"]))[1])
            fake.start()
            try:
                ok, _, _ = oww_editor.run_commands(["ed_doodad LTlt 0 0", "ed_doodad LTlt 64 0"], bdir, timeout=3.0)
                self.assertTrue(ok)
                self.assertEqual(seen[-1], ["ed_begin", "ed_doodad LTlt 0 0", "ed_doodad LTlt 64 0", "ed_end"])
                ok, _, _ = oww_editor.run_commands(["ed_info"], bdir, timeout=3.0, batch=False)
                self.assertTrue(ok)
                self.assertEqual(seen[-1], ["ed_info"])
            finally:
                fake.close()
        self.assertEqual(oww_editor.batched("  "), "  ")

    def test_intent_names_the_request_in_ed_begin(self):
        """The intent names the batch (the Edit menu's "Undo AI: <intent>") and the Agent panel's card
        (docs/editor/agent-panel.md); a quote or line break in it cannot end the label or the command."""
        with tempfile.TemporaryDirectory() as td:
            bdir = Path(td) / "bridge"
            seen = []
            fake = FakeBridge(bdir, lambda cmds: (seen.append(cmds), (True, ["ok"]))[1])
            fake.start()
            try:
                ok, _, _ = oww_editor.run_commands(["ed_doodad LTlt 0 0"], bdir, timeout=3.0, intent="Shop area")
                self.assertTrue(ok)
                self.assertEqual(seen[-1], ['ed_begin "Shop area"', "ed_doodad LTlt 0 0", "ed_end"])
                ok, _, _ = oww_editor.run_commands(["ed_info"], bdir, timeout=3.0, intent='Say "hi"\nnow')
                self.assertTrue(ok)
                self.assertEqual(seen[-1], ["ed_begin \"Say 'hi' now\"", "ed_info", "ed_end"])
                oww_editor.run_commands(["ed_info"], bdir, timeout=3.0, intent="ignored", batch=False)
                self.assertEqual(seen[-1], ["ed_info"])
            finally:
                fake.close()
        self.assertEqual(oww_editor.batched("ed_info", "x" * 100), f'ed_begin "{"x" * 63}"\ned_info\ned_end')

    def test_a_request_held_for_review_is_waited_for_past_the_timeout(self):
        """Ask first (docs/editor/agent-review.md): the host answers pending while the user reviews, then finally."""
        with tempfile.TemporaryDirectory() as td:
            bdir = Path(td) / "bridge"
            bdir.mkdir()

            def host(final: bool):
                req, res = bdir / "request.cmd", bdir / "response.json"
                while not req.exists():
                    time.sleep(0.01)
                req_id = req.read_text(encoding="utf-8").splitlines()[0][6:].strip()
                req.unlink()
                res.write_text(json.dumps({"id": req_id, "ok": True, "pending": "review", "lines": []}),
                               encoding="utf-8")
                time.sleep(0.6)  # longer than the request's timeout: only the review's keeps the client waiting
                if final:
                    res.write_text(json.dumps({"id": req_id, "ok": False, "lines": ["error: review: rejected"]}),
                                   encoding="utf-8")

            for final, review, want in ((True, 5.0, "rejected"), (False, 0.3, "the user's review")):
                t = threading.Thread(target=host, args=(final,), daemon=True)
                t.start()
                ok, lines, _ = oww_editor.send(["ed_doodad XNon 0 0"], bdir, timeout=0.3, review_timeout=review)
                t.join(timeout=3.0)
                self.assertFalse(ok)
                self.assertIn(want, lines[0])


if __name__ == "__main__":
    unittest.main()

"""tools/lan_pair.py's control of a local game: command files and how a native instance starts (no game is run)."""
import argparse
import os
import sys
import tempfile
import threading
import time
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import lan_pair  # noqa: E402
import oww  # noqa: E402


def instance(run_dir: Path) -> lan_pair.Instance:
    return lan_pair.Instance("Host", "native", run_dir, argparse.Namespace(slow_guest=0))


class CommandFile(unittest.TestCase):
    def test_waits_until_the_game_took_the_last_file(self):
        """The game deletes the file after running it; replacing an unread one dropped its commands."""
        with tempfile.TemporaryDirectory() as tmp:
            host = instance(Path(tmp))
            host.command("menu_lan_pick \"Maps\\Download\\A.w3m\"")
            taken = []
            def game_reads():
                time.sleep(0.6)
                taken.append((host.dir / "cmd").read_text(encoding="utf-8"))
                os.remove(host.dir / "cmd")
            reader = threading.Thread(target=game_reads)
            reader.start()
            host.command("click PlayButton")
            reader.join()
            self.assertEqual(taken, ["menu_lan_pick \"Maps\\Download\\A.w3m\"\n"])
            self.assertEqual((host.dir / "cmd").read_bytes(), b"click PlayButton\n")

    def test_replaces_an_unread_file_after_the_timeout(self):
        with tempfile.TemporaryDirectory() as tmp:
            host = instance(Path(tmp))
            host.command("quit")
            started = time.time()
            host.command("quit", seconds=0.3)
            self.assertGreaterEqual(time.time() - started, 0.3)
            self.assertEqual((host.dir / "cmd").read_bytes(), b"quit\n")


class NativeStart(unittest.TestCase):
    def test_built_program_starts_with_its_dlls_on_path(self):
        """Windows has no RPATH: without build/lib on PATH the game exited at once and logged nothing."""
        with tempfile.TemporaryDirectory() as tmp, \
                mock.patch.object(lan_pair.subprocess, "Popen") as popen, \
                mock.patch.object(oww, "data_dir", return_value=Path(tmp)):
            host = instance(Path(tmp))
            host.start()
            env = popen.call_args.kwargs["env"]
            self.assertIn(str(ROOT / "build" / "lib"), env["PATH"].split(os.pathsep))
            self.assertEqual(env["OWW_UI_TEST"], "1")
            popen.call_args.kwargs["stdout"].close()


if __name__ == "__main__":
    unittest.main()

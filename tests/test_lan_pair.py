"""tools/lan_pair.py's control of a local game: command files and how a native instance starts (no game is run)."""
import argparse
import os
import struct
import sys
import tempfile
import threading
import time
import unittest
import zlib
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import lan_pair  # noqa: E402
import oww  # noqa: E402


def instance(run_dir: Path, keep: bool = False) -> lan_pair.Instance:
    return lan_pair.Instance("Host", "native", run_dir, argparse.Namespace(slow_guest=0, keep=keep))


class GameStatus(unittest.TestCase):
    def test_reads_the_newest_status_answer(self):
        """--pause reads the game time and the pause from `status` (g_cmd_status.c), which the host's game prints
        for whichever player asked; only an answer after the ask counts."""
        with tempfile.TemporaryDirectory() as tmp:
            host = instance(Path(tmp))
            guest = lan_pair.Instance("Guest1", "native", Path(tmp), argparse.Namespace(slow_guest=0, keep=False))
            old = "STATUS map=Maps\\A.w3m t=12.3 player=1 ui=game control=1 paused=0 result=-1 score=0\n"
            (host.dir / "log.txt").write_text(old, encoding="utf-8", newline="\n")
            def game_answers():
                time.sleep(0.6)
                os.remove(guest.dir / "cmd")
                with open(host.dir / "log.txt", "a", encoding="utf-8", newline="\n") as log:
                    log.write(old.replace("t=12.3", "t=45.6").replace("paused=0", "paused=1"))
            thread = threading.Thread(target=game_answers)
            thread.start()
            self.assertEqual(lan_pair.game_status(host, guest), (45.6, True))
            thread.join()


class SaveGame(unittest.TestCase):
    def test_host_saves_and_both_take_a_burst_of_screenshots(self):
        """--save: the host's command file saves before its burst, the guest's is the burst alone; the save is looked
        for in the host's multiplayer saves folder and only the screenshots taken since are kept."""
        with tempfile.TemporaryDirectory() as tmp:
            run = Path(tmp)
            host = instance(run)
            guest = lan_pair.Instance("Guest1", "native", run, argparse.Namespace(slow_guest=0, keep=False))
            for inst in (host, guest):
                (inst.dir / "screenshots").mkdir()
                (inst.dir / "screenshots" / "shot0000.jpg").write_bytes(b"before")
            saves = host.dir / "home" / "warcraft-3" / "saves" / "multiplayer"
            saves.mkdir(parents=True)
            (saves / "lanpair-save.sav").write_bytes(b"save")

            def games_take_shots(seconds):
                for inst in (host, guest):
                    (inst.dir / "screenshots" / "shot0001.jpg").write_bytes(b"box")
            results = []
            with mock.patch.object(lan_pair.time, "sleep", side_effect=games_take_shots):
                lan_pair.save_game(host, guest, run, lambda label, ok: results.append(ok) or ok)
            self.assertEqual(results, [True])
            host_cmd = (host.dir / "cmd").read_text(encoding="utf-8").splitlines()
            guest_cmd = (guest.dir / "cmd").read_text(encoding="utf-8").splitlines()
            self.assertEqual(host_cmd[0], "cmd menu_save_named lanpair-save")
            self.assertEqual(host_cmd[1:], guest_cmd)
            self.assertEqual(guest_cmd[:2], ["wait", "screenshot"])
            self.assertEqual(len(guest_cmd), 2 * lan_pair.SAVE_BURST)
            self.assertEqual(sorted(p.name for p in run.glob("*-saving-*.jpg")),
                             ["Guest1-saving-00.jpg", "Host-saving-00.jpg"])
            self.assertEqual((run / "Guest1-saving-00.jpg").read_bytes(), b"box")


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

    def test_games_end_with_the_run_unless_kept(self):
        """A run that died (SIGKILL, a closed session) left its visible games running with no one to stop them."""
        with tempfile.TemporaryDirectory() as tmp, \
                mock.patch.object(lan_pair.subprocess, "Popen") as popen, \
                mock.patch.object(oww, "data_dir", return_value=Path(tmp)):
            for keep, wanted in ((False, "1"), (True, None)):
                instance(Path(tmp), keep).start()
                cmd = popen.call_args.args[0]
                popen.call_args.kwargs["stdout"].close()
                found = cmd[cmd.index("com_exit_with_parent") + 1] if "com_exit_with_parent" in cmd else None
                self.assertEqual(found, wanted)


class ReplayEvents(unittest.TestCase):
    def test_sorts_each_records_bytes_to_its_perspectives_player(self):
        """--chat checks the wire through the host's replay: header (common/replay.c), then raw deflate records."""
        def text(s: str) -> bytes:
            return s.encode() + b"\0"
        head = struct.pack("<9i", 0x52574F, 1, 48, 0, 0, 0, 0, 0, 0) + text("Maps\\A.w3m") + text("A")
        head += struct.pack("<i", 1) + struct.pack("<5i", 1, 2, 0, 0, 0) + text("Host")
        head += struct.pack("<i", 2) + struct.pack("<i", 0) + text("Host") + struct.pack("<i", 2) + text("Guest2")
        records = b""
        for kind, persp, data in ((lan_pair.REPLAY_EVENTS, 1, b"to-guest"), (5, 0, b"snapshot"),
                                  (lan_pair.REPLAY_EVENTS, 0, b"to-host"), (lan_pair.REPLAY_EVENTS, 1, b"+more")):
            records += struct.pack("<BBBBI", kind, persp, 0, 0, len(data)) + data
        deflate = zlib.compressobj(wbits=-15)
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "LastReplay.owr"
            path.write_bytes(head.ljust(lan_pair.REPLAY_HEADER, b"\0") + deflate.compress(records) + deflate.flush())
            self.assertEqual(lan_pair.replay_events(path), {"Host": b"to-host", "Guest2": b"to-guest+more"})


if __name__ == "__main__":
    unittest.main()

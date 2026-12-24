"""tools/lan_pair.py's control of a local game: command files and how a native instance starts (no game is run)."""
import argparse
import itertools
import os
import socket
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
import lan_ally_plans  # noqa: E402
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


class MachineView(unittest.TestCase):
    def test_reads_the_askers_camera_and_selection(self):
        """--coop-campaign reads each machine's own camera and selection from `status` (g_cmd_status.c, #1318); only
        an answer after the ask counts, and a machine with nothing selected reads an empty set."""
        with tempfile.TemporaryDirectory() as tmp:
            host = instance(Path(tmp))
            guest = lan_pair.Instance("Guest1", "native", Path(tmp), argparse.Namespace(slow_guest=0, keep=False))
            line = "STATUS map=x t=1.0 player=1 ui=game control=1 paused=0 result=-1 score=0 "
            (host.dir / "log.txt").write_text(line + "camera=0,0 selected=- observer=0\n", encoding="utf-8", newline="\n")
            def game_answers():
                time.sleep(0.6)
                with open(host.dir / "log.txt", "a", encoding="utf-8", newline="\n") as log:
                    log.write(line + "camera=-1536,2048 selected=402,77 observer=0\n")
            thread = threading.Thread(target=game_answers)
            thread.start()
            self.assertEqual(lan_pair.machine_view(host, guest), (-1536, 2048, {402, 77}))
            thread.join()


@unittest.skipUnless(sys.platform.startswith("linux"), "reads the stopped state from /proc")
class StallHost(unittest.TestCase):
    def run_stall(self, guest_line: str) -> tuple[list[bool], str]:
        """--slow-host against a made-up host (a sleeping child) and a guest on its loading screen that logs
        guest_line while the host is frozen. Returns the checks and the host's state during the stall."""
        with tempfile.TemporaryDirectory() as tmp:
            host = instance(Path(tmp))
            guest = lan_pair.Instance("Guest1", "native", Path(tmp), argparse.Namespace(slow_guest=0, keep=False))
            (guest.dir / "log.txt").write_text("UI_SetScreen: game-setup -> (null)\n", encoding="utf-8")
            host.proc = lan_pair.subprocess.Popen([sys.executable, "-c", "import time; time.sleep(30)"])
            seen = []

            def stalled(seconds):
                # SIGSTOP lands asynchronously: wait (leaving it waitable) until the kernel reports the child stopped.
                os.waitid(os.P_PID, host.proc.pid, os.WSTOPPED | os.WNOWAIT)
                seen.append(Path(f"/proc/{host.proc.pid}/stat").read_text().split()[2])
                with open(guest.dir / "log.txt", "a", encoding="utf-8") as log:
                    log.write(guest_line)
            results = []
            try:
                with mock.patch.object(lan_pair.time, "sleep", side_effect=stalled):
                    lan_pair.stall_host(host, [guest], 15, lambda label, ok: results.append(ok) or ok)
                os.waitid(os.P_PID, host.proc.pid, os.WCONTINUED | os.WNOWAIT)  # SIGCONT lands asynchronously too
                running = Path(f"/proc/{host.proc.pid}/stat").read_text().split()[2]
            finally:
                host.proc.kill()
                host.proc.wait()
            return results, seen[0] + ("T" if running == "T" else "-")

    def test_the_host_is_frozen_and_the_guest_waits(self):
        """T: stopped during the stall; -: running again (R or S) after it."""
        self.assertEqual(self.run_stall("CL_SendBegin: sending begin\n"), ([True, True], "T-"))

    def test_a_guest_that_timed_out_fails(self):
        results, _ = self.run_stall("CL_Disconnect: Connection to host timed out.\n")
        self.assertEqual(results, [True, False])


class SaveGame(unittest.TestCase):
    def run_save(self, run: Path, host_keeps_guest_save: bool = False):
        """save_game against two made-up games: each takes the command file it is handed, takes a screenshot on every
        sleep and saves when told; the guest gets the host's save as a copy. Returns the checks, the command files."""
        host = instance(run)
        guest = lan_pair.Instance("Guest1", "native", run, argparse.Namespace(slow_guest=0, keep=False))
        folders = {}
        for inst in (host, guest):
            (inst.dir / "screenshots").mkdir()
            (inst.dir / "screenshots" / "shot0000.jpg").write_bytes(b"before")
            folders[inst.name] = inst.dir / "home" / "warcraft-3" / "saves" / "multiplayer"
            folders[inst.name].mkdir(parents=True)
        taken = {host.name: [], guest.name: []}

        def games_run(seconds):
            for inst in (host, guest):
                cmd = inst.dir / "cmd"
                if cmd.exists():
                    taken[inst.name].append(cmd.read_text(encoding="utf-8").splitlines())
                    cmd.unlink()
                (inst.dir / "screenshots" / "shot0001.jpg").write_bytes(b"box")
                for lines in taken[inst.name]:
                    if lines[0].startswith("cmd menu_save_named "):
                        (folders[inst.name] / f"{lines[0].split()[-1]}.sav").write_bytes(b"save")
            if (folders[host.name] / "lanpair-save.sav").exists():
                (folders[guest.name] / "lanpair-save.sav").write_bytes(b"save")
            if host_keeps_guest_save and (folders[guest.name] / "lanpair-guest.sav").exists():
                (folders[host.name] / "lanpair-guest.sav").write_bytes(b"save")
        results = []
        with mock.patch.object(lan_pair.time, "sleep", side_effect=games_run):
            lan_pair.save_game(host, guest, run, lambda label, ok: results.append(ok) or ok)
        return results, taken

    def test_host_saves_both_machines_keep_it_and_the_guests_stays_its_own(self):
        """--save: the host's command file saves before its burst, the guest's is the burst alone; the host's save is
        looked for on both machines, then the guest's own on the guest's alone; only the screenshots taken since are
        kept."""
        with tempfile.TemporaryDirectory() as tmp:
            run = Path(tmp)
            results, taken = self.run_save(run)
            self.assertEqual(results, [True, True, True])
            host_cmd, guest_cmd = taken["Host"][0], taken["Guest1"][0]
            self.assertEqual(host_cmd[0], "cmd menu_save_named lanpair-save")
            self.assertEqual(host_cmd[1:], guest_cmd)
            self.assertEqual(guest_cmd[:2], ["wait", "screenshot"])
            self.assertEqual(len(guest_cmd), 2 * lan_pair.SAVE_BURST)
            self.assertEqual(taken["Guest1"][1], ["cmd menu_save_named lanpair-guest"])
            self.assertEqual(sorted(p.name for p in run.glob("*-saving-*.jpg")),
                             ["Guest1-saving-00.jpg", "Host-saving-00.jpg"])
            self.assertEqual((run / "Guest1-saving-00.jpg").read_bytes(), b"box")

    def test_a_guests_save_left_on_the_host_fails(self):
        with tempfile.TemporaryDirectory() as tmp:
            results, _ = self.run_save(Path(tmp), host_keeps_guest_save=True)
            self.assertEqual(results, [True, True, False])


class ReplayToGuest(unittest.TestCase):
    def run_replay(self, run: Path, guest_bytes: bytes, guest_flags: int = lan_pair.REPLAY_FLAG_GUEST | 1):
        """replay_to_guest against two made-up games: the host's log has the offer, the guest's its own recording
        saved and the received replay; each home holds a LastReplay.owr, the guest's its autosaved recording with
        `guest_flags`. Only Yes on the guest replaces its named file."""
        host = instance(run)
        guest = lan_pair.Instance("Guest1", "native", run, argparse.Namespace(slow_guest=0, keep=False))
        (host.dir / "log.txt").write_text("SV_SendStorage: offering LastReplay (4 bytes, 12 packed) to Guest1\n",
                                          encoding="utf-8", newline="\n")
        (guest.dir / "log.txt").write_text("Replay: saved /h/replays/LastReplay.owr (3 s)\n"
                                           "CL_SaveTransfer: received /h/replays/LastReplay.owr (4 bytes, 12 packed, "
                                           "crc 0)\n", encoding="utf-8", newline="\n")
        for inst, data in ((host, b"game"), (guest, guest_bytes)):
            (inst.dir / "home" / "warcraft-3" / "replays").mkdir(parents=True)
            (inst.dir / "home" / "warcraft-3" / "replays" / "LastReplay.owr").write_bytes(data)
        own = guest.dir / "home/warcraft-3/replays/Autosaved/Multiplayer/Replay_2026_12_13_0901.owr"
        own.parent.mkdir(parents=True)
        own.write_bytes(struct.pack("<4I", 0x5052574F, 2, 1, guest_flags))
        taken = {host.name: [], guest.name: []}

        def game_runs(seconds):
            for inst in (host, guest):
                cmd = inst.dir / "cmd"
                if not cmd.exists():
                    continue
                taken[inst.name].append(cmd.read_text(encoding="utf-8").splitlines())
                cmd.unlink()
                if taken[inst.name][-1] == ["click_at 548 429"]:
                    (guest.dir / "home/warcraft-3/replays/GuestOnly.owr").write_bytes(guest_bytes)
        results = []
        with mock.patch.object(lan_pair.time, "sleep", side_effect=game_runs):
            lan_pair.replay_to_guest(host, guest, lambda label, ok: results.append(ok) or ok)
        game_runs(0)  # the last file: the log already answered, so no sleep followed it
        return results, taken

    def test_the_guest_holds_the_hosts_replay(self):
        """--replay: both players end their game to the score screen, and the guest's file must be the host's."""
        with tempfile.TemporaryDirectory() as tmp:
            results, taken = self.run_replay(Path(tmp), b"game")
            self.assertEqual(results, [True, True, True, True, True, True, True])
            self.assertEqual(taken["Host"], [["cmd gameresult_quit"]])
            self.assertEqual(taken["Guest1"][0], ["cmd gameresult_quit"])

    def test_another_replay_on_the_guest_fails(self):
        with tempfile.TemporaryDirectory() as tmp:
            results, _ = self.run_replay(Path(tmp), b"older")
            self.assertEqual(results, [True, True, True, False])

    def test_a_guest_copy_of_the_hosts_replay_is_not_its_own(self):
        """The autosaved file must be the guest's own recording (REPLAY_FLAG_GUEST), not a host's replay."""
        with tempfile.TemporaryDirectory() as tmp:
            results, _ = self.run_replay(Path(tmp), b"game", guest_flags=1)
            self.assertEqual(results[:3], [True, False, True])


class ObserveLate(unittest.TestCase):
    def run_late(self, host_seats: bool, delay_minutes: int = 0, shown_at: float = 0.0, game_time: int = 4200):
        """observe_late against two made-up games on a made-up clock: the watcher takes each command file, answers a
        click in its log, and on Join the host logs the seat (when host_seats) and the observer's begin. Every wait is
        on a log line, so a refusal fails its check when the clock passes the wait, not after real seconds."""
        clock = [1000.0]
        begun = []
        with tempfile.TemporaryDirectory() as tmp:
            run = Path(tmp)
            host = instance(run)
            late = lan_pair.Instance("Watcher", "native", run, argparse.Namespace(slow_guest=0, keep=False))
            for inst in (host, late):
                (inst.dir / "log.txt").write_text("", encoding="utf-8")
            (late.dir / "log.txt").write_text("UI_SetScreen: (null) -> main\n", encoding="utf-8")

            def log(inst, line):
                with open(inst.dir / "log.txt", "a", encoding="utf-8", newline="\n") as out:
                    out.write(line + "\n")

            def games_run(seconds):
                clock[0] += seconds
                if begun and shown_at and clock[0] - begun[0] >= shown_at:
                    log(late, f"CL_ParseFrame: first snapshot, frame 42 at game time {game_time} ms")
                    begun.clear()
                cmd = late.dir / "cmd"
                if not cmd.exists():
                    return
                lines = cmd.read_text(encoding="utf-8").splitlines()
                cmd.unlink()
                for line in lines:
                    if line.startswith("click "):
                        log(late, f"UICLICK ok name={line.split()[1]} ")
                    if line == "click LocalAreaNetworkButton":
                        log(late, "LAN_LoadGames: 1 games")
                    if line == "click JoinButton":
                        log(late, "CL_Connect: joining the game to watch it at 127.0.0.1:6112")
                        if host_seats:
                            log(host, "SV_DirectConnect: Watcher joins as an observer on player 2 from 127.0.0.1:1")
                            log(host, 'G_ClientBegin: edict=3 player=2 team=2 observer=1 name="Watcher"')
                            log(late, "CL_SendBegin: sending begin")
                            if delay_minutes:
                                log(host, f"SV_Delay: Watcher watches player 2's seat {delay_minutes * 60} s behind "
                                          "the game from game time 4000 ms")
                                begun.append(clock[0])
            results = []
            with mock.patch.object(lan_pair.time, "sleep", side_effect=games_run), \
                    mock.patch.object(lan_pair.time, "time", side_effect=lambda: clock[0]), \
                    mock.patch.object(lan_pair.Instance, "start") as start, \
                    mock.patch.object(lan_pair, "controls_units", return_value=False):
                lan_pair.observe_late(host, late, run, lambda label, ok: results.append(ok) or ok, delay_minutes)
            start.assert_called_once()
            return results

    def test_the_watcher_joins_the_running_game_as_an_observer(self):
        """--observe-late: main menu, the row listed, asked to watch, seated, began as an observer, no unit to order."""
        self.assertEqual(self.run_late(host_seats=True), [True] * 7)

    def test_a_host_that_does_not_seat_it_fails(self):
        self.assertEqual(self.run_late(host_seats=False), [True, True, True, False, False, False, True])

    def test_a_delayed_observer_sees_the_game_of_its_begin_a_minute_later(self):
        """--observe-delay 1: seated with the delay, nothing for a minute, then the game time of its begin."""
        self.assertEqual(self.run_late(True, delay_minutes=1, shown_at=61), [True] * 11)

    def test_a_snapshot_before_the_delay_or_of_another_time_fails(self):
        self.assertEqual(self.run_late(True, delay_minutes=1, shown_at=10), [True] * 7 + [False, True, True, True])
        self.assertEqual(self.run_late(True, delay_minutes=1, shown_at=61, game_time=60000),
                         [True] * 9 + [False, True])


class OtherTeam(unittest.TestCase):
    def test_the_guest_leaves_its_team_without_joining_the_hosts(self):
        """A 1v1 on a four-team map: the guest on team 2 moved onto the host's team 1, and Start was refused."""
        self.assertEqual(lan_pair.other_team("1", "0", 4), "2")
        self.assertEqual(lan_pair.other_team("2", "0", 4), "1")
        self.assertEqual(lan_pair.other_team("1", "0", 2), "0")  # two teams: the host's is the only other
        self.assertEqual(lan_pair.other_team("0", "0", 0), "1")  # no team count yet: as before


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

    def test_hidden_windows_and_a_port_of_its_own(self):
        """--ally-plans: a client tells its pointer only while its window has the input focus, which hidden ones do not
        take from each other, and a port of its own keeps the guests out of another run's game on the same network."""
        def options(**wanted: str) -> list[str]:
            return [word for cvar, value in wanted.items() for word in ("+set", cvar, value)]
        args = argparse.Namespace(keep=False, hidden=True, port=20123, ally_plans=True, coop_campaign=False)
        for name, shown in (("Host", {}), ("Guest1", lan_ally_plans.NOTHING)):
            self.assertEqual(lan_pair.engine_options(args, name), options(vid_hidden="1", game_port="20123", **shown))
        # A hidden game ends with its parent unless told otherwise, and --keep's outlives the run.
        args = argparse.Namespace(keep=True, hidden=True, port=0, ally_plans=False)
        self.assertEqual(lan_pair.engine_options(args, "Host"), options(vid_hidden="1", com_exit_with_parent="0"))
        self.assertEqual(lan_pair.engine_options(argparse.Namespace(keep=True), "Host"), [])

    def test_a_port_that_is_held_is_passed_over(self):
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as other:
            other.bind(("", 0))
            held = other.getsockname()[1]
            with mock.patch.object(lan_pair.random, "randrange", side_effect=itertools.chain([held], range(20000, 32000))):
                self.assertIn(lan_pair.free_port(), set(range(20000, 32000)) - {held})


class ClosedReplay(unittest.TestCase):
    def test_the_host_leaves_the_game_first(self):
        """The game writes LastReplay.owr.part and closes it as LastReplay.owr only when it ends."""
        for closes in (True, False):
            with self.subTest(closes=closes), tempfile.TemporaryDirectory() as tmp:
                host, results = instance(Path(tmp)), []
                replay = host.dir / "home" / "warcraft-3" / "replays" / "LastReplay.owr"
                replay.parent.mkdir(parents=True)
                with mock.patch.object(host, "stop", side_effect=replay.touch if closes else None):
                    found = lan_pair.closed_replay(host, lambda label, ok: results.append(ok) or ok)
                self.assertEqual((found, results), (replay if closes else None, [closes]))


class ReplayEvents(unittest.TestCase):
    RECORDS = ((lan_pair.REPLAY_EVENTS, 1, 0, b"to-guest"), (5, 0, 1, b"snapshot"), (lan_pair.REPLAY_EVENTS, 0, 0, b"to-host"),
               (lan_pair.REPLAY_EVENTS, 1, 0, b"+more"))  # kind, perspective, view, payload

    def replay(self, tmp: str, version: int) -> Path:
        """A replay as the game writes it (common/replay.c): the header, then raw deflate records."""
        def text(s: str) -> bytes:
            return s.encode() + b"\0"
        head = b"OWRP" + struct.pack("<8i", version, 82, 1, 0, 0, 0, 0, 0) + text("Maps\\A.w3m") + text("A")
        head += struct.pack("<i", 1) + struct.pack("<5i", 1, 2, 0, 0, 0) + text("Host")
        head += struct.pack("<i", 2) + struct.pack("<2i", 0, 0) + text("Host") + struct.pack("<2i", 2, 1) + text("Guest2")
        records = b"".join(struct.pack("<BBBBI", kind, persp, view, 0, len(data)) + data
                           for kind, persp, view, data in self.RECORDS)
        deflate, path = zlib.compressobj(wbits=-15), Path(tmp) / "LastReplay.owr"
        path.write_bytes(head.ljust(lan_pair.REPLAY_HEADER, b"\0") + deflate.compress(records) + deflate.flush())
        return path

    def test_sorts_each_records_bytes_to_its_perspectives_player(self):
        """--chat checks the wire through the host's replay. A perspective's flags stand before its name since format 3:
        read as the name, they left --chat and --projector with records of nobody they knew."""
        with tempfile.TemporaryDirectory() as tmp:
            path = self.replay(tmp, 4)
            self.assertEqual(lan_pair.replay_events(path), {"Host": b"to-host", "Guest2": b"to-guest+more"})
            self.assertEqual([record for record in lan_pair.replay_records(path) if record[1] == 5], [("Host", 5, 1, b"snapshot")])

    def test_refuses_a_format_it_does_not_know(self):
        """Another format's header would be read wrong and its records as nobody's, as the game itself refuses one."""
        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaisesRegex(ValueError, "LastReplay.owr is replay format 5, this tool reads 4"):
                lan_pair.replay_records(self.replay(tmp, 5))


class CoopUnits(unittest.TestCase):
    LOG = ("UNIT 40 hfoo player=0 x=100 y=5 hp=420/420\nUNITS 1\nnoise\n"
           "UNIT 40 hfoo player=0 x=900 y=5 hp=420/420\nUNIT 41 ogru player=1 x=7 y=7 hp=700/700\n"
           "UNIT 42 Hart player=0 x=-300 y=-20 hp=650/650\nUNIT 43 hbar player=0 x=0 y=0 hp=1500/1500\nUNITS 4\n")

    def test_reads_the_newest_answer_for_the_player(self):
        """--coop-campaign compares `units` answers before and after the orders: only the newest counts, and only
        the campaign player's units."""
        self.assertEqual(lan_pair.player_units(self.LOG, 0),
                         {40: ("hfoo", 900, 5), 42: ("Hart", -300, -20), 43: ("hbar", 0, 0)})
        self.assertEqual(lan_pair.player_units("UNITS 0\n", 0), {})
        self.assertEqual(lan_pair.player_units("", 0), {})

    def test_orders_the_hero_and_a_footman_never_a_building(self):
        self.assertEqual(lan_pair.coop_units(lan_pair.player_units(self.LOG, 0)), [42, 40])


if __name__ == "__main__":
    unittest.main()

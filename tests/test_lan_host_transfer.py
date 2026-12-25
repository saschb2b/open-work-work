"""tools/lan_host_transfer.py, the --host-transfer run of tools/lan_pair.py, against made-up games (no game is run): what
it takes for a game that went on, and that it sees one that did not, or not as it was."""
import re
import sys
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import lan_host_transfer as transfer  # noqa: E402

UNITS = {3: "ogre", 4: "opeo", 9: "ngol"}


class Clock:
    """The tool's `time`: a pause is over at once."""
    now = 0.0

    def time(self) -> float:
        self.now += 0.01
        return self.now

    def sleep(self, seconds: float) -> None:
        self.now += seconds


class Game:
    """The made-up game of four machines: who hosts it, its units, and each player's control group 1. `quit` is what
    happens when the host leaves, `kill` when its program is killed."""

    def __init__(self, run: Path):
        self.host, self.seconds = None, 28.0
        self.units, self.groups = dict(UNITS), {}
        self.machines = [Machine(name, run, self) for name in ("Host", "Guest1", "Guest2", "Guest3")]
        self.host = self.machines[0]

    def goes_on(self, new: "Machine", others: list["Machine"], lost: int = 0) -> None:
        start = round(self.seconds * 1000) - lost
        new.text += (f"SV_TakeOver: player {self.machines.index(new)} goes on with the game from {start} ms\n"
                     f"SV_TakeOver: the game goes on, {lost} ms of play lost\n")
        for other in others:
            other.text += "CL_Connect: rejoining the game at 192.168.1.5:27910\n"
        self.host, self.seconds = new, start / 1000

    def status(self, server: "Machine", _asker: "Machine") -> tuple[float, bool] | None:
        self.seconds += 1
        return (self.seconds, False) if server is self.host else None

    def view(self, server: "Machine", asker: "Machine") -> tuple[int, int, set[int]] | None:
        return (0, 0, self.groups.get(asker.name, {4})) if server is self.host else None


class Machine:
    def __init__(self, name: str, run: Path, game: Game):
        self.name, self.game, self.text, self.killed = name, game, "UI_SetScreen: (null) -> main\n", False
        self.folder = run / name
        self.folder.mkdir()
        self.quit = self.dies = lambda: None

    def command(self, *lines: str) -> None:
        if "cmd units" in lines and self.game.host:
            self.game.host.text += "".join(f"UNIT {number} {code} player=1 x=0 y=0 hp=100\n"
                                           for number, code in self.game.units.items()) + f"UNITS {len(self.game.units)}\n"
        if "cmd menu_quit_game" in lines:
            self.quit()
        if "screenshot" in lines:
            (self.folder / f"shot{len(self.shots()):04d}.jpg").write_bytes(b"\xff\xd9")

    def shots(self) -> list[Path]:
        return sorted(self.folder.glob("shot*.jpg"))

    def log(self) -> str:
        return self.text

    def wait(self, pattern: str, _seconds: float, count: int = 1) -> bool:
        return len(re.findall(pattern, self.text)) >= count

    def kill(self) -> None:
        self.killed = True
        self.dies()


class Moves(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        for patch in (mock.patch.object(transfer, "time", Clock()), mock.patch.object(transfer, "print", create=True)):
            patch.start()
            self.addCleanup(patch.stop)
        self.run_dir, self.checks = Path(folder.name), {}
        self.game = Game(self.run_dir)
        self.host, self.first, self.second, self.third = self.game.machines
        pair = SimpleNamespace(game_status=self.game.status, machine_view=self.game.view, controls_units=lambda *_: True)
        self.transfer = transfer.Transfer(pair, self.run_dir, self.check)

    def check(self, label: str, ok: bool) -> bool:
        self.checks[label] = ok
        return ok

    def failed(self) -> list[str]:
        return [label for label, ok in self.checks.items() if not ok]

    def leaves(self, then) -> list[str]:
        """The host quits and `then` happens to the game: the checks that failed."""
        def quit_game():
            self.host.text += "SV_Handover: the host leaves at 28000 ms, Guest1 takes over\nUI_SetScreen: (null) -> lan\n"
            then()
        self.host.quit = quit_game
        self.transfer.leaves(self.host, self.first, [self.second, self.third])
        return self.failed()

    def test_a_game_goes_on_when_its_host_leaves(self):
        self.assertEqual(self.leaves(lambda: self.game.goes_on(self.first, [self.second, self.third])), [])
        self.assertIn("the 3 units are the same", self.checks)
        self.assertEqual({p.name for p in self.run_dir.glob("*.jpg")},
                         {f"{m.name}-{step}.jpg" for m in self.game.machines for step in ("leaves", "goes-on")})

    def test_a_unit_that_is_gone_or_another_one_fails(self):
        for changed in ({3: "ogre", 4: "opeo"}, {3: "ogre", 4: "opeo", 9: "ugol"}):
            def goes_on(units=changed):
                self.game.goes_on(self.first, [self.second, self.third])
                self.game.units = units
            self.game.host, self.game.units, self.checks = self.host, dict(UNITS), {}
            self.assertEqual(self.leaves(goes_on), ["the 3 units are the same"])

    def test_an_empty_control_group_fails(self):
        def goes_on():
            self.game.goes_on(self.first, [self.second, self.third])
            self.game.groups["Guest2"] = set()
        self.assertEqual(self.leaves(goes_on), ["Guest2's control group still holds its 1 units"])

    def test_a_game_that_ends_with_its_host_fails(self):
        self.assertEqual(self.leaves(lambda: None), ["Guest1 goes on with the game"])

    def test_a_guest_who_stays_behind_fails(self):
        self.assertEqual(self.leaves(lambda: self.game.goes_on(self.first, [self.third])), ["Guest2 followed"])

    def crashes(self, copies: str, lost: int) -> list[str]:
        self.game.host = self.first
        self.first.text += copies
        self.third.text += "CL_Connect: rejoining the game at 192.168.1.4:27910\n"  # the move before
        self.first.dies = lambda: self.game.goes_on(self.second, [self.third], lost)
        self.game.seconds += 100
        self.transfer.crashes(self.first, self.second, [self.third])
        self.assertTrue(self.first.killed)
        return self.failed()

    BOTH = "SV_Handover: Guest2 holds a copy of the game\nSV_Handover: Guest3 holds a copy of the game\n"

    def test_a_game_goes_on_from_its_last_copy_when_its_host_is_killed(self):
        self.assertEqual(self.crashes(self.BOTH, 20000), [])

    def test_a_missing_or_an_old_copy_fails(self):
        one = self.BOTH.splitlines(keepends=True)[0]
        self.assertEqual(self.crashes(one, 20000), ["Guest3 holds a copy of the game"])
        self.checks = {}
        self.assertEqual([label.split(",")[1] for label in self.crashes(self.BOTH, 90000)], [" 90.0 s before its host was gone"])

    def fails(self, loading: str) -> list[str]:
        """Guest2 quits, Guest1 logs `loading` and is killed, and Guest3 goes on."""
        self.game.host = self.second

        def quit_game():
            self.second.text += "SV_Handover: the host leaves at 28000 ms, Guest1 takes over\n"
            self.first.text += loading

        def dies():
            self.second.text += "SV_Handover: Guest1 did not take over\n"
            self.game.goes_on(self.third, [])
        self.second.quit, self.first.dies = quit_game, dies
        self.transfer.fails(self.second, self.first, self.third)
        self.assertTrue(self.first.killed)
        return self.failed()

    def test_a_next_host_that_is_killed_while_it_loads_is_passed_over(self):
        self.assertEqual(self.fails("CL_Disconnect: Starting a local game.\n"), [])

    def test_a_next_host_that_had_loaded_before_fails(self):
        loaded = "CL_Disconnect: Starting a local game.\nSV_TakeOver: player 1 goes on with the game from 28000 ms\n"
        self.assertEqual(self.fails(loaded), ["Guest1 was killed while it loaded the game"])


class Units(unittest.TestCase):
    def test_reads_the_last_whole_answer(self):
        with tempfile.TemporaryDirectory() as tmp, mock.patch.object(transfer, "time", Clock()):
            game = Game(Path(tmp))
            game.host.text += "UNIT 7 hfoo player=0 x=0 y=0 hp=1\nUNITS 1\nSV: a line between\n"
            self.assertEqual(transfer.units(game.host, game.machines[1]), UNITS)
            deaf = Machine("Deaf", Path(tmp), SimpleNamespace(host=None))
            self.assertEqual(transfer.units(game.host, deaf), {})


class Run(unittest.TestCase):
    def test_the_old_hosts_program_frees_its_port_before_a_player_rejoins(self):
        """On one computer it holds the known server port, on which the LAN list looks for games."""
        steps = []
        host, *guests = (SimpleNamespace(name=n, stop=lambda n=n: steps.append(f"stop {n}")) for n in ("Host", "Guest1", "Guest2", "Guest3"))
        names = ("leaves", "crashes", "comes_back", "fails")
        with mock.patch.multiple(transfer.Transfer, **{name: mock.DEFAULT for name in names}) as moves:
            for name in names:
                moves[name].side_effect = lambda *machines, name=name: steps.append(f"{name} {machines[0].name} {machines[1].name}")
            transfer.run(None, host, guests, None, None)
        self.assertEqual(steps, ["leaves Host Guest1", "stop Host", "crashes Guest1 Guest2", "comes_back Guest2 Guest1", "fails Guest2 Guest1"])


if __name__ == "__main__":
    unittest.main()

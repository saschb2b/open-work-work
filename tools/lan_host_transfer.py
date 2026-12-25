"""A LAN game goes on without its host (docs/architecture/host-migration.md): tools/lan_pair.py --host-transfer.

The host and three native guests play one game, and one after another:

1. The host quits from its game menu. Guest1 goes on with the game of that moment, and the others follow it there.
2. Guest1, the host now, is killed (SIGKILL: no goodbye). Guest2 goes on from the copy it held, and Guest3 follows.
3. Guest1 is started again and rejoins from the LAN list.
4. Guest2 quits, and Guest1, whose turn it is, is killed while it loads. Guest3 goes on alone.

After each move everyone left must be in the game, its clock must go on from the copy, the units must be the same under
the same numbers, and each player must find its control group again and control its units. The host prints what this asks
for only with sv_cheats, and whoever hosts next has its own, so every instance runs with it (OPTIONS).

The pictures are <run>/<name>-<step>.jpg: "leaves" while the game passes on, "goes-on" and "crash" after a move.
"""

from __future__ import annotations

import re
import shutil
import time
from dataclasses import dataclass, field

GUESTS = 3
OPTIONS = ["+set", "sv_cheats", "1"]  # of every instance

FIRST_COPY = 60  # s; the first copy is made 30 s after a game began or went on (HANDOVER_FIRST_COPY_MSEC)
MOVE = 90  # s until the game runs on: 10 s to notice a lost host, 8 s for each machine passed over, and the load
COPY_AGE = 75  # s; a lost host's game goes back to its last copy, made every 60 s (sv_host_copy_seconds)


@dataclass
class Moment:
    """The game as its host had it before it was gone."""
    time: float
    units: dict[int, str]  # every unit's type by its number
    groups: dict[str, set[int]] = field(default_factory=dict)  # the units in each player's control group 1


def units(server, asker) -> dict[int, str]:
    """Every unit of the game, asked through `asker` and read in the log of the machine that hosts it. The owner is left
    out: a player's town turns neutral once it has left."""
    done = server.log().count("\nUNITS ")
    asker.command("cmd units")
    end = time.time() + 15
    while server.log().count("\nUNITS ") <= done and time.time() < end:
        time.sleep(0.5)
    blocks = server.log().split("\nUNITS ")
    if len(blocks) - 1 <= done:
        return {}
    return {int(n): code for n, code in re.findall(r"^UNIT (\d+) (\S{4}) player=", blocks[-2], re.M)}


class Transfer:
    def __init__(self, pair, run_dir, check):
        self.pair = pair  # tools/lan_pair.py, for its questions to a game; it may run as __main__
        self.run_dir, self.check = run_dir, check

    def shoot(self, instances, step: str) -> None:
        """All of them at once: what they show while the game passes on lasts for seconds, a screenshot takes three."""
        for inst in instances:
            inst.command("screenshot")
        time.sleep(3)
        for inst in instances:
            target = self.run_dir / f"{inst.name}-{step}.jpg"
            if inst.shots():
                shutil.copy(inst.shots()[-1], target)
            print(f"     screenshot {inst.name}: {target if inst.shots() else 'none'}", flush=True)

    def remember(self, server, players) -> Moment:
        """What must be the same after the next move. Each player's control group 1 holds its idle workers."""
        groups = {}
        for player in players:
            player.command("cmd idleworker")
            time.sleep(1)
            player.command("group assign 1")
            view = self.pair.machine_view(server, player)
            groups[player.name] = view[2] if view else set()
        status = self.pair.game_status(server, server)
        return Moment(status[0] if status else -1.0, units(server, server), groups)

    def taken(self, new, before: Moment, count: int = 1) -> bool:
        """`new` goes on with the game, from the moment it says it does."""
        ok = new.wait(r"SV_TakeOver: the game goes on, \d+ ms of play lost", MOVE, count=count)
        if not self.check(f"{new.name} goes on with the game", ok):
            return False
        start = int(re.findall(r"SV_TakeOver: player \d+ goes on with the game from (\d+) ms", new.log())[-1]) / 1000
        lost = int(re.findall(r"SV_TakeOver: the game goes on, (\d+) ms of play lost", new.log())[-1]) / 1000
        return self.check(f"from {start:.1f} s of play, {lost:.1f} s before its host was gone",
                          lost <= COPY_AGE and start <= before.time + COPY_AGE and start + lost >= before.time - 1)

    def plays_on(self, new, players, before: Moment) -> None:
        """Everyone left is in the game that `new` hosts now."""
        for player in players:
            first = self.pair.game_status(new, player)
            time.sleep(2)
            later = self.pair.game_status(new, player)
            self.check(f"{player.name} is in {new.name}'s game, and it runs",
                       bool(first and later and not later[1] and later[0] > first[0]))
            player.command("group 1")
            view = self.pair.machine_view(new, player)
            group = before.groups.get(player.name)
            if group is not None:  # a machine started again has none
                self.check(f"{player.name}'s control group still holds its {len(group)} units",
                           bool(group and view and view[2] == group))
            self.check(f"{player.name} controls its units", self.pair.controls_units(new, player))
        now = units(new, new)
        self.check(f"the {len(before.units)} units are the same", bool(now) and now == before.units)

    def goes_on(self, new, others, before: Moment, step: str, moves: int, left=()) -> None:
        """`new` has the game, and `others` followed it, each for the `moves`th time. The pictures come first, while
        everybody still reads who hosts the game now."""
        taken = self.taken(new, before)
        for other in others if taken else []:
            self.check(f"{other.name} followed", other.wait(r"CL_Connect: rejoining the game at", MOVE, count=moves))
        time.sleep(3)
        self.shoot([*left, new, *others], step)
        if taken:
            self.plays_on(new, [new, *others], before)

    def quits(self, old, turn) -> None:
        """`old` leaves from its game menu, and it is `turn`'s turn to go on with the game."""
        old.command("cmd menu_quit_game")
        self.check(f"{old.name} leaves, and it is {turn.name}'s turn",
                   old.wait(rf"SV_Handover: the host leaves at \d+ ms, {re.escape(turn.name)} takes over", 20))

    def leaves(self, old, new, others) -> None:
        """`old` quits, `new` goes on with the game of that moment, and `others` follow it."""
        before = self.remember(old, [new, *others])
        self.quits(old, new)
        self.shoot([old, new, *others], "leaves")
        self.goes_on(new, others, before, "goes-on", moves=1, left=[old])
        self.check(f"{old.name} is back in the menu", old.wait(r"UI_SetScreen: \(null\) -> (?:lan|main)", 30, count=2))

    def crashes(self, old, new, others) -> None:
        """`old` is killed once every keeper holds a copy of its game, and `new` goes on."""
        for keeper in [new, *others]:
            self.check(f"{keeper.name} holds a copy of the game",
                       old.wait(rf"SV_Handover: {re.escape(keeper.name)} holds a copy of the game", FIRST_COPY))
        before = self.remember(old, [new, *others])
        old.kill()
        self.goes_on(new, others, before, "crash", moves=2)

    def comes_back(self, server, guest) -> None:
        """A host that crashed is a player like any other whose machine did: its slot waits for it."""
        guest.start(fresh=False)
        self.check(f"{guest.name} restarted at the main menu", guest.wait(r"UI_SetScreen: \(null\) -> main", 90))
        guest.click("LocalAreaNetworkButton")
        time.sleep(4)
        guest.command("menu_lan_select 0")
        guest.click("JoinButton")
        self.check(f"{guest.name} rejoined from the LAN list", guest.wait(r"CL_Connect: rejoining the game at", 20))
        self.check(f"{server.name} took {guest.name} back into its slot",
                   server.wait(rf"SV_Rejoin: player \d+ \({re.escape(guest.name)}\) rejoined", 60))

    def fails(self, old, failing, new) -> None:
        """`old` leaves, and the next host in turn is killed as soon as it begins to load the game."""
        before = self.remember(old, [new])
        self.quits(old, failing)
        end = time.time() + 20
        while "CL_Disconnect: Starting a local game." not in failing.log() and time.time() < end:
            time.sleep(0.02)
        failing.kill()
        self.check(f"{failing.name} was killed while it loaded the game",
                   "SV_TakeOver: player" not in failing.log())
        self.check(f"{old.name} passed it over",
                   old.wait(rf"SV_Handover: {re.escape(failing.name)} did not take over", 30))
        if self.taken(new, before):
            self.plays_on(new, [new], before)
            self.shoot([new], "alone")


def run(pair, host, guests, run_dir, check) -> None:
    first, second, third = guests[:GUESTS]
    transfer = Transfer(pair, run_dir, check)
    transfer.leaves(host, first, [second, third])
    host.stop()  # its program held the known server port, which only the machine that hosts the game has on a LAN
    transfer.crashes(first, second, [third])
    transfer.comes_back(second, first)
    transfer.fails(second, first, third)

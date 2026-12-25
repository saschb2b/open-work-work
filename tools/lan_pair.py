#!/usr/bin/env python3
"""Cross-OS LAN game test: one host and any number of guests, each native, under Wine, or on another machine.

  tools/lan_pair.py --guest native
  tools/lan_pair.py --guest wine --guest ssh:deck@192.168.1.43 --map ~/Downloads/SomeMap.w3x

The host (this machine, native build) puts --map into its user Maps/Download folder, opens a LAN lobby on it through
the real menus (LAN, Create, the map picked by path with menu_lan_pick, Play). Every guest finds the game in its LAN browser and joins; guests
never have the map, so each downloads it from the host. The run then checks that the host's Start stays disabled
until every guest has the map, starts the game, checks that every lobby counts 5..1 (a "-countdown" screenshot from
each mid-count), waits until every player has spawned, and saves a screenshot from
each instance under build/lan/<time>/. Every instance gets a fresh, private user folder (config, maps, saves), so
your own settings are never touched.

With --rejoin the first guest's game is then killed (SIGKILL: no disconnect, like a crash or a dead PC). The run
checks that the host holds its slot while the game goes on, restarts the guest with the same user folder, rejoins
through the LAN list (LAN, Join) and checks that the guest is back in its own slot and controls its own units again
(a host cheat, "unit health", answers only for a selected unit the guest may control). See docs/architecture/
network.md, "LAN rejoin".

With --observe-late the host checks Full Observers and Join In Progress, and once the game runs a third instance
(Watcher, native, never in the lobby) joins it from the LAN list as an observer: the host seats it on an empty map
player, it enters as an observer and orders nothing (docs/games/warcraft-3/observers.md, "Joining a game in progress").
With --observe-delay MINUTES the host also picks that Observer Delay, and the run checks that the observer's first
snapshot comes that long after its begin and names the host's game time of its begin ("Broadcast delay").

With --ally-plans two allies make one plan after another in front of each other and of an enemy, and the run checks what
each of the three was shown of it (tools/lan_ally_plans.py, docs/games/warcraft-3/ally-plans.md).

With --host-transfer the host leaves, the next host crashes and the one after it leaves while its successor crashes in
turn, and the run checks that the game goes on each time (tools/lan_host_transfer.py, docs/architecture/host-migration.md).

Instances are driven through com_cmdfile (menu clicks need OWW_UI_TEST=1) and checked through their logs.
  native            build/bin/openwarcraft3 with the data in .wc3data / $WC3DATA
  wine              a Windows build (--win-dir, default ~/Games/open-work-work-win) run by --wine
                    (default: GE-Proton's wine from Steam's compatibilitytools.d) in --wine-prefix
  ssh:USER@HOST     a Linux build on another machine (--ssh-bin, --ssh-data), started with systemd-run --user so it
                    survives the SSH session; its display is the user's Wayland session (wayland-0)
"""

from __future__ import annotations

import argparse
import glob
import os
import random
import re
import shlex
import shutil
import signal
import socket
import struct
import subprocess
import sys
import time
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import lan_ally_plans  # noqa: E402
import lan_host_transfer  # noqa: E402
import oww  # noqa: E402

ROOT = oww.ROOT
WINDOW = ["+set", "vid_mode", "4", "+set", "vid_native", "0", "+set", "vid_fullscreen", "0",
          "+set", "com_maxfps", "30", "+set", "cl_camera_edge_scroll", "0", "+set", "cl_confine_cursor", "0"]


def default_wine() -> str:
    found = sorted(glob.glob(os.path.expanduser("~/.local/share/Steam/compatibilitytools.d/*/files/bin/wine")))
    return found[-1] if found else "wine"


def free_port() -> int:
    """A UDP port for the LAN games of one run: nothing holds it now, and it lies below the ports a system hands out by
    itself, so nothing takes it before the host opens its lobby."""
    while True:
        port = random.randrange(20000, 32000)
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
            try:
                probe.bind(("", port))
            except OSError:
                continue
        return port


def engine_options(args: argparse.Namespace, name: str) -> list[str]:
    """What --hidden, --port, --ally-plans and --host-transfer add to the command line of the instance `name`."""
    engine = []
    if getattr(args, "hidden", False):
        engine += ["+set", "vid_hidden", "1"]
        if args.keep:  # a hidden run ends with its parent by default, a kept one outlives this tool
            engine += ["+set", "com_exit_with_parent", "0"]
    if getattr(args, "port", 0):
        engine += ["+set", "game_port", str(args.port)]
    if getattr(args, "ally_plans", False):
        for cvar, value in lan_ally_plans.start_options(name, args.coop_campaign).items():
            engine += ["+set", cvar, value]
    if getattr(args, "host_transfer", False):
        engine += lan_host_transfer.OPTIONS
    return engine


class Instance:
    def __init__(self, name: str, kind: str, run_dir: Path, args: argparse.Namespace):
        self.name, self.kind, self.args = name, kind, args
        self.dir = run_dir / name
        self.dir.mkdir(parents=True, exist_ok=True)
        self.remote = kind.split(":", 1)[1] if kind.startswith("ssh:") else ""
        self.rdir = f"Games/oww-lan-{name}" if self.remote else ""

    # -- process
    def start(self, data_maps: Path | None = None, fresh: bool = True, extra: list[str] | None = None) -> None:
        """fresh=False keeps the user folder (rejoin tokens, downloaded maps) of an earlier start."""
        # --from-campaign plays Reign of Chaos, whose campaign screen's Human campaign opens with Human01
        roc = getattr(self.args, "from_campaign", False)
        engine = [*([] if roc else ["-tft"]), *WINDOW, *engine_options(self.args, self.name), "+set", "name", self.name,
                  *(extra or [])]
        if not fresh and (self.dir / "log.txt").exists():
            os.replace(self.dir / "log.txt", self.dir / f"log-{int(time.time())}.txt")
        if self.name != "Host" and self.args.slow_guest:
            engine += ["+set", "cl_loading_wait", "1"]  # finished loading, waits for continue_loading
        if self.kind == "native":
            home = self.dir / "home"
            (home / "warcraft-3/Maps/Download").mkdir(parents=True, exist_ok=True)
            if data_maps:
                shutil.copy(data_maps, home / "warcraft-3/Maps/Download" / data_maps.name)
            # tool_env: on Windows the engine's DLLs (build/lib) and MSYS2's are found through PATH only.
            env = {**oww.tool_env(), "XDG_DATA_HOME": str(home), "APPDATA": str(home), "OWW_UI_TEST": "1"}
            # The run's games end with it, even if it dies with no chance to stop them; --keep leaves them running.
            owned = [] if self.args.keep else ["+set", "com_exit_with_parent", "1"]
            cmd = [str(oww.BINARY), "-data", str(oww.data_dir()), *engine, *owned,
                   "+set", "com_cmdfile", str(self.dir / "cmd")]
            self.proc = subprocess.Popen(cmd, cwd=self.dir, env=env, stdout=open(self.dir / "log.txt", "w"),
                                         stderr=subprocess.STDOUT, start_new_session=True)
        elif self.kind == "wine":
            prefix = Path(self.args.wine_prefix).expanduser()
            for roaming in prefix.glob("drive_c/users/*/AppData/Roaming/warcraft-3") if fresh else []:
                shutil.rmtree(roaming)  # a fresh user folder: no maps, no config from earlier runs
            env = {**os.environ, "WINEPREFIX": str(prefix), "WINEDEBUG": "-all", "OWW_UI_TEST": "1"}
            exe = Path(self.args.win_dir).expanduser() / "openwarcraft3.exe"
            cmd = [self.args.wine, str(exe), "-data", "Z:" + str(oww.data_dir()).replace("/", "\\"), *engine,
                   "+set", "com_cmdfile", "Z:" + str(self.dir / "cmd").replace("/", "\\")]
            self.proc = subprocess.Popen(cmd, cwd=self.dir, env=env, stdout=open(self.dir / "log.txt", "w"),
                                         stderr=subprocess.STDOUT, start_new_session=True)
        else:
            g = f"$HOME/{self.rdir}"
            engine_args = " ".join(shlex.quote(a) for a in engine)
            wipe = f"rm -rf {g}; " if fresh else f"mv {g}/log.txt {g}/log-$(date +%s).txt 2>/dev/null; "
            script = (f"systemctl --user stop oww-lan-{self.name} 2>/dev/null; {wipe}mkdir -p {g}/xdg; "
                      f"systemd-run --user --unit=oww-lan-{self.name} --collect -p WorkingDirectory={g} "
                      f"-E XDG_DATA_HOME={g}/xdg -E XDG_RUNTIME_DIR=/run/user/$(id -u) -E WAYLAND_DISPLAY=wayland-0 "
                      f"-E SDL_VIDEODRIVER=wayland -E OWW_UI_TEST=1 sh -c "
                      + shlex.quote(f"exec {self.args.ssh_bin} -data {self.args.ssh_data} {engine_args} "
                                    f"+set com_cmdfile {g}/cmd > {g}/log.txt 2>&1"))
            self.ssh(script)

    def end(self, hard: bool) -> None:
        """Signal the local game's process group (SIGKILL when hard, else SIGTERM). Windows has neither process
        groups nor those signals; TerminateProcess (Popen.kill) ends the game as abruptly, sending nothing."""
        if os.name == "nt":
            self.proc.kill()
        else:
            os.killpg(self.proc.pid, signal.SIGKILL if hard else signal.SIGTERM)

    def kill(self) -> None:
        """End the game the way a crash does: SIGKILL, so it sends nothing to the host."""
        if self.remote:
            self.ssh(f"systemctl --user kill -s SIGKILL oww-lan-{self.name}; sleep 1; "
                     f"systemctl --user stop oww-lan-{self.name} 2>/dev/null; true")
        elif getattr(self, "proc", None) and self.proc.poll() is None:
            self.end(hard=True)
            self.proc.wait(timeout=10)
        if self.kind == "wine":
            subprocess.run([str(Path(self.args.wine).with_name("wineserver")), "-k"],
                           env={**os.environ, "WINEPREFIX": str(Path(self.args.wine_prefix).expanduser())},
                           capture_output=True)

    def stop(self) -> None:
        try:
            self.command("quit", seconds=3)  # a game that already ended never takes the last file
        except Exception:
            pass
        time.sleep(2)
        if self.remote:
            self.ssh(f"systemctl --user stop oww-lan-{self.name} 2>/dev/null; true")
        elif getattr(self, "proc", None) and self.proc.poll() is None:
            self.end(hard=False)
            try:
                self.proc.wait(timeout=10)
            except subprocess.TimeoutExpired:  # a game stuck in its shutdown still ends with the run
                self.end(hard=True)
                self.proc.wait(timeout=10)
        if self.kind == "wine":
            subprocess.run([str(Path(self.args.wine).with_name("wineserver")), "-k"],
                           env={**os.environ, "WINEPREFIX": str(Path(self.args.wine_prefix).expanduser())},
                           capture_output=True)

    # -- control
    def ssh(self, script: str, input_text: str | None = None) -> str:
        return subprocess.run(["ssh", "-o", "BatchMode=yes", self.remote, script], input=input_text, text=True,
                              capture_output=True, timeout=60).stdout

    def command(self, *lines: str, seconds: float = 30) -> None:
        """Hand the game a command file once it has taken the last one (it deletes the file after running it).
        Replacing a file it has not read yet drops those commands: a map list loading for over a second once let
        `click PlayButton` replace `menu_lan_pick`, and the host started the wrong map."""
        text = "\n".join(lines) + "\n"
        if self.remote:
            cmd = f"$HOME/{self.rdir}/cmd"
            self.ssh(f"n=0; while [ -e {cmd} ] && [ $n -lt {int(seconds * 5)} ]; do sleep 0.2; n=$((n+1)); done; "
                     f"cat > {cmd}.tmp && mv {cmd}.tmp {cmd}", text)
            return
        end = time.time() + seconds
        while (self.dir / "cmd").exists() and time.time() < end:
            time.sleep(0.2)
        if (self.dir / "cmd").exists():
            print(f"     ({self.name} has not run its last commands in {seconds:.0f}s; replacing them)", flush=True)
        (self.dir / "cmd.tmp").write_text(text, encoding="utf-8", newline="\n")
        os.replace(self.dir / "cmd.tmp", self.dir / "cmd")

    def log(self) -> str:
        if self.remote:
            return self.ssh(f"cat $HOME/{self.rdir}/log.txt 2>/dev/null")
        return (self.dir / "log.txt").read_text(errors="replace") if (self.dir / "log.txt").exists() else ""

    def click(self, frame: str, seconds: float = 20) -> bool:
        """Click a frame by name, retrying while the menu is still animating in (input-refused, not-laid-out)."""
        done = len(re.findall(rf"UICLICK ok name={re.escape(frame)} ", self.log()))
        end = time.time() + seconds
        while time.time() < end:
            self.command(f"click {frame}")
            time.sleep(1.5)
            if len(re.findall(rf"UICLICK ok name={re.escape(frame)} ", self.log())) > done:
                return True
        return False

    def wait(self, pattern: str, seconds: float, count: int = 1) -> bool:
        end = time.time() + seconds
        while time.time() < end:
            if len(re.findall(pattern, self.log(), re.M)) >= count:
                return True
            time.sleep(1)
        return False

    def shots(self) -> list[Path]:
        """This native instance's screenshots, oldest first."""
        return sorted((self.dir / "screenshots").glob("shot*.jpg"))

    def screenshot(self, out: Path, suffix: str = "") -> Path | None:
        self.command("screenshot")
        time.sleep(3)
        target = out / f"{self.name}{suffix}.jpg"
        if self.remote:
            subprocess.run(["scp", "-q", f"{self.remote}:{self.rdir}/screenshots/shot0000.jpg", str(target)])
        else:
            shots = self.shots()
            if shots:
                shutil.copy(shots[-1], target)
        return target if target.exists() else None


def controls_units(host: Instance, guest: Instance) -> bool:
    """The guest selects one of its idle workers and asks the host to heal what it selected; the host answers (in its
    own log) only for selected units this player may control."""
    done = host.log().count("WC3: health updated for ")
    guest.command("cmd idleworker")
    time.sleep(1)
    guest.command("cmd unit health")
    end = time.time() + 15
    while time.time() < end:
        if host.log().count("WC3: health updated for ") > done:
            return True
        time.sleep(1)
    return False


LOBBY_PICK_SEAT = 0x20  # common/shared.h: the slot's team is a force whose slots the player moves between


def shoot_pair(host: Instance, guest: Instance, suffix: str, what: str) -> None:
    """Both lobbies, redrawn after a move: the seats and each player's controls before Start."""
    time.sleep(1)
    for inst in (host, guest):
        print(f"     screenshot {inst.name} {what}: {inst.screenshot(inst.dir.parent, suffix) or 'none'}")


def shoot_team_popup(guest: Instance, slot: str) -> None:
    """The guest's team popup, open over its lobby (the button's click), then closed again by a second click."""
    guest.command(f"menu_game_setup_slot_team_menu {slot}")
    time.sleep(1)
    print(f"     screenshot {guest.name}'s team popup: {guest.screenshot(guest.dir.parent, '-popup') or 'none'}")
    guest.command(f"menu_game_setup_slot_team_menu {slot}")


def move_within_force(host: Instance, guest: Instance, slot: str, team: str, check) -> None:
    """The guest picks its own force in its team popup and moves to that force's next open slot (issue #1204)."""
    guest.command(f"menu_game_setup_slot_team {slot} {team}")
    if check(f"the host sees {guest.name} move to the next open slot of force {int(team) + 1}",
             host.wait(rf'client lobby slot (?!{slot}\b)\d+: occupied=1 .* team={team} .*name="{guest.name}"', 15)):
        shoot_pair(host, guest, "-moved", "after the move")


def other_team(own: str, host_team: str, teams: int) -> str:
    """The team the guest moves to: neither its own nor the host's, or the host refuses Start with every player on
    one team (a 1v1 moved the guest onto the host's team); a map of two teams leaves only the host's."""
    free = [str(t) for t in range(max(teams, 2)) if str(t) not in (own, host_team)]
    return free[0] if free else ("1" if own == "0" else "0")


def pick_own_slot(host: Instance, guest: Instance, check) -> None:
    """The guest picks Orc, then a team, on its own slot, and the host's lobby shows each (issue #572): another team
    on a free map; on a map's custom forces (WarChasers) its own force, which moves it to the force's next open slot
    (issue #1204). One pick at a time: a pick carries the slot's other choices as the guest last saw them."""
    own = re.findall(rf'client lobby slot (\d+) local: .* team=(\d+) .*picks=(0x[0-9a-f]+) name="{guest.name}"',
                     guest.log())
    if not check(f"{guest.name} sees its own slot", bool(own)):
        return
    slot, team, picks = own[-1]
    guest.command(f"menu_game_setup_slot_race {slot} 2")
    check(f"the host sees {guest.name} pick Orc",
          host.wait(rf'client lobby slot {slot}: .* race=orc .*name="{guest.name}"', 15))
    guest.wait(rf'client lobby slot {slot} local: .* race=orc ', 15)
    if int(picks, 16) & LOBBY_PICK_SEAT:
        shoot_team_popup(guest, slot)
        move_within_force(host, guest, slot, team, check)
        return
    host_team = re.findall(r'client lobby slot \d+ local: .* team=(\d+) ', host.log())
    teams = re.findall(r"CL_ParseLobbySetup: .* teams=(\d+)", guest.log())
    guest.command(f"menu_game_setup_slot_team {slot} "
                  f"{other_team(team, host_team[-1] if host_team else '0', int(teams[-1]) if teams else 0)}")
    check(f"the host sees {guest.name} move from team {int(team) + 1}",
          host.wait(rf'client lobby slot {slot}: .* race=orc team=(?!{team}\b)\d+ .*name="{guest.name}"', 15))


def move_force(host: Instance, guest: Instance, check) -> None:
    """On a map with custom forces the guest picks the other force in its team popup and moves to its first open slot
    (issue #634), then picks that force again and moves to its next open slot (issue #1204)."""
    own = re.findall(rf'client lobby slot (\d+) local: .* team=(\d+) .*name="{guest.name}"', guest.log())
    if not check(f"{guest.name} sees its own slot", bool(own)):
        return
    slot, team = own[-1]
    other = "1" if team == "0" else "0"
    shoot_team_popup(guest, slot)
    guest.command(f"menu_game_setup_slot_team {slot} {other}")
    moved = rf'client lobby slot (?!{slot}\b)(\d+): occupied=1 .* team={other} .*name="{guest.name}"'
    if not check(f"the host sees {guest.name} move from force {int(team) + 1} to another force's slot",
                 host.wait(moved, 15)):
        return
    guest.wait(rf'client lobby slot \d+ local: .* team={other} .*name="{guest.name}"', 15)
    shoot_pair(host, guest, "-crossed", "after the move to the other force")
    move_within_force(host, guest, re.findall(moved, host.log())[-1], other, check)


def watch_own_slot(host: Instance, guest: Instance, check) -> None:
    """Under Full Observers the guest picks Observer in its team popup (issue #556) and the host's lobby shows it;
    the host seats a computer in the next open row, so two players play while the guest watches."""
    own = re.findall(rf'client lobby slot (\d+) local: .*name="{guest.name}"', guest.log())
    if not check(f"{guest.name} sees its own slot", bool(own)):
        return
    slot = own[-1]
    guest.command(f"menu_game_setup_slot_team {slot} 255")
    check(f"the host sees {guest.name} watch",
          host.wait(rf'client lobby slot {slot}: .* team=255 .*name="{guest.name}"', 15))
    seat_computer(host, check)


def seat_computer(host: Instance, check) -> None:
    """The host seats a computer in the last open player row, so the game goes on without the guest."""
    open_rows = re.findall(r'client lobby slot (\d+): .* type=open race=\S+ team=(?!255\b)\d+ ', host.log())
    if check("the host has an open player row for a computer", bool(open_rows)):
        host.command(f"menu_game_setup_slot_type {open_rows[-1]} 2")
        check("the host seats a computer", host.wait(rf'client lobby slot {open_rows[-1]}: .* type=computer ', 15))


def defeat_and_watch(host: Instance, guest: Instance, run_dir: Path, check) -> None:
    """Under Observers on Defeat the guest destroys its own town hall (the kill cheat), and Blizzard.j's melee check
    defeats it while the host and a computer play on; its dialog offers Continue Observing, and pressed, the guest
    watches every player's sight with the bar of whatever it selects (issue #556)."""
    begun = re.search(rf'G_ClientBegin: edict=\d+ player=(\d+) .* observer=0 name="{re.escape(guest.name)}"',
                      host.log())
    if not check(f"{guest.name} entered as a player", bool(begun)):
        return
    player = begun.group(1)
    guest.command("cmd roster")
    time.sleep(2)
    halls = dict.fromkeys(re.findall(rf"ROSTER (\d+) \w{{4}} player={player} \S+ kind=structure ", host.log()))
    if not check(f"the roster lists {guest.name}'s town hall", bool(halls)):
        return
    for hall in halls:
        guest.command(f"cmd select {hall}", "cmd kill")
    if not check(f"{guest.name} was defeated", host.wait(rf"WC3: player {player} removed: defeat", 30)):
        return
    time.sleep(3)
    print(f"     screenshot {guest.name} defeated: {guest.screenshot(run_dir, '-defeated') or 'none'}")
    guest.command("cmd status")  # lists the script dialog's buttons (DIALOG id button text) in the host's log
    time.sleep(2)
    # The hotkey letter is coloured: "Continue |CFFFFFFFFO|Rbserving".
    keep = [b for b in re.findall(r"DIALOG (\d+) (\d+) (.*)", host.log())
            if "Observing" in re.sub(r"\|[cC][0-9a-fA-F]{8}|\|[rR]", "", b[2])]
    if check("the defeat dialog offers Continue Observing", bool(keep)):
        # A script dialog is a server-authored window, which `click` (menu frames by name) cannot reach, and the
        # `jassdialog` command answers the server but leaves the client's window open. The first button sits on the
        # window's centre column, 300 of 720 pixels down (vid_mode 4).
        guest.command("click_at 640 300")
        time.sleep(2)
        mark = len(host.log())
        guest.command("cmd status")
        time.sleep(2)
        check("Continue Observing closed the dialog", "DIALOG " not in host.log()[mark:])
        check(f"{guest.name} observes", bool(re.search(r"STATUS .* observer=1\b", host.log()[mark:])))
        print(f"     screenshot {guest.name} observing: {guest.screenshot(run_dir, '-observing') or 'none'}")
    guest.command("cmd roster")
    time.sleep(2)
    units = re.findall(r"ROSTER (\d+) \w{4} player=0 \S+ kind=unit ", host.log())
    if check("the roster lists a unit of the host", bool(units)):
        guest.command(f"cmd select {units[-1]}", "cmd camera selected")  # the host's base, which an observer sees
        time.sleep(2)
        print(f"     screenshot {guest.name} with a unit of the host selected: "
              f"{guest.screenshot(run_dir, '-selected') or 'none'}")


def watch_to_the_end(host: Instance, guest: Instance, run_dir: Path, check) -> None:
    """The watching guest spawned as an observer and orders nothing; the host's defeat (the lose cheat) ends the melee
    game, whose MeleeRemoveObservers shows the guest Game over (issue #556)."""
    name = re.escape(guest.name)
    check(f"{guest.name} entered as an observer", bool(re.search(rf'G_ClientBegin: .* observer=1 name="{name}"',
                                                                  host.log())))
    check(f"{guest.name} has no unit to order", not controls_units(host, guest))
    print(f"     screenshot {guest.name} watching: {guest.screenshot(run_dir, '-watching') or 'none'}")
    # Each board by its key (issue #1262), the way a player presses it: the open board's key closes it again.
    for key, tab in (("s", "stats"), ("a", "army"), ("c", "cinema"), ("c", "close")):
        guest.command(f"key_press {key} 1", f"key_press {key} 0")
        time.sleep(2)
        print(f"     screenshot {guest.name} {tab}: {guest.screenshot(run_dir, '-' + tab) or 'none'}")
    # The roster cheat lists the host's units (in the host's log, where the server runs); selecting one shows its
    # owner's gold, lumber, food and name in the observer's resource bar.
    guest.command("cmd roster")
    time.sleep(2)
    units = re.findall(r"ROSTER (\d+) \w{4} player=0 \S+ kind=unit ", host.log())
    if check("the roster lists a unit of the host", bool(units)):
        guest.command(f"cmd select {units[-1]}")
        time.sleep(2)
        print(f"     screenshot {guest.name} with a unit of the host selected: "
              f"{guest.screenshot(run_dir, '-selected') or 'none'}")
    host.command("cmd lose")
    time.sleep(6)
    print(f"     screenshot {guest.name} at the end: {guest.screenshot(run_dir, '-end') or 'none'}")
    print(f"     screenshot {host.name} at the end: {host.screenshot(run_dir, '-end') or 'none'}")


OBSERVER_DELAY_ROWS = {0: 0, 1: 1, 2: 2, 5: 3}  # --observe-delay minutes -> Observer Delay popup row


def observe_late(host: Instance, late: Instance, run_dir: Path, check, delay_minutes: int = 0) -> None:
    """--observe-late (issue #557): the host checked Join In Progress, so a player who was never in the lobby joins
    the running game from the LAN list. The host seats it on an empty map player; it enters as an observer, sees the
    game (its screenshot) and orders nothing. Under the host's Observer Delay (issue #1261) its first snapshot comes
    that long after its begin and shows the game as it was then: its game time is the host's at the begin."""
    name = re.escape(late.name)
    late.start()
    check(f"{late.name} at the main menu", late.wait(r"UI_SetScreen: \(null\) -> main", 90))
    late.click("LocalAreaNetworkButton")
    # Discovery: a fixed wait once selected before the row was listed, and Join said no game was chosen.
    check(f"{late.name}'s LAN list shows the running game", late.wait(r"LAN_LoadGames: 1 games", 30))
    late.command("menu_lan_select 0")
    print(f"     screenshot {late.name}'s LAN list: {late.screenshot(run_dir, '-lan-list') or 'none'}")
    late.click("JoinButton")
    check(f"{late.name} asked to watch it", late.wait(r"CL_Connect: joining the game to watch it at", 20))
    check(f"the host seated {late.name} as an observer",
          host.wait(rf"SV_DirectConnect: {name} joins as an observer on player \d+", 30))
    check(f"{late.name} entered as an observer", host.wait(rf'G_ClientBegin: .* observer=1 name="{name}"', 180))
    check(f"{late.name} entered the game", late.wait(r"CL_SendBegin: sending begin", 60))
    if delay_minutes:
        observe_delayed(host, late, delay_minutes * 60, check)
    check(f"{late.name} has no unit to order", not controls_units(host, late))
    print(f"     screenshot {late.name} watching: {late.screenshot(run_dir, '-watching') or 'none'}")


def observe_delayed(host: Instance, late: Instance, seconds: int, check) -> None:
    """The delayed observer's first snapshot: none before `seconds` of real time since its begin, then one whose game
    time is the host's at the begin (within a second's frames), so it shows the game as it was `seconds` ago."""
    begun = time.time()
    seated = re.search(rf"SV_Delay: {re.escape(late.name)} watches player \d+'s seat {seconds} s behind the game "
                       r"from game time (\d+) ms", host.log())
    if not check(f"the host delays {late.name} by {seconds} s", seated is not None):
        return
    first = r"CL_ParseFrame: first snapshot, frame -?\d+ at game time (\d+) ms"
    check(f"{late.name} sees nothing before the delay", not late.wait(first, max(seconds - 5, 1)))
    shown = late.wait(first, 30) and re.search(first, late.log())
    if not check(f"{late.name}'s first snapshot came after {time.time() - begun:.0f} s", bool(shown)):
        return
    check(f"its game time {shown.group(1)} ms is the host's at the begin, {seated.group(1)} ms",
          abs(int(shown.group(1)) - int(seated.group(1))) <= 1000)


def replay_to_guest(host: Instance, guest: Instance, check) -> None:
    """Both players end their game with the result dialog's Quit (gameresult_quit), which shows each of them the score
    screen (the last of them ends the replay, issue #1049); the host then sends the LastReplay.owr it recorded to the
    guest, which keeps it as its own, as 1.29.2's guest wrote its own (issue #948). The offer first closes the guest's
    own recording of its perspective (issue #637), which the guest's Automatically Save Replays keeps in
    Autosaved/Multiplayer."""
    for inst in (host, guest):
        inst.command("cmd gameresult_quit")
    if not check("the host offered its replay to the guest",
                 host.wait(rf"SV_SendStorage: offering LastReplay \(.*\) to {re.escape(guest.name)}", 30)):
        return
    own = guest.wait(r"Replay: saved .*LastReplay\.owr", 30)
    copies = sorted((guest.dir / "home").glob("**/replays/Autosaved/Multiplayer/*.owr"))
    check(f"{guest.name} recorded its own perspective ({copies[-1] if copies else 'no autosaved copy'})",
          bool(own and copies) and replay_flags(copies[-1]) & REPLAY_FLAG_GUEST != 0)
    if not check(f"{guest.name} received the replay", guest.wait(r"CL_SaveTransfer: received .*LastReplay\.owr", 30)):
        return
    mine = sorted((host.dir / "home").glob("**/replays/LastReplay.owr"))
    theirs = sorted((guest.dir / "home").glob("**/replays/LastReplay.owr"))
    if not check(f"{guest.name}'s LastReplay.owr is the host's ({mine[0].stat().st_size if mine else 0} bytes)",
                 bool(mine and theirs) and mine[0].read_bytes() == theirs[0].read_bytes()):
        return
    # Only the guest owns this older replay. No name from the host should replace it on arrival.
    older = theirs[0].with_name("GuestOnly.owr")
    older.write_bytes(b"previous game")
    time.sleep(2)
    print(f"     guest score: {guest.screenshot(guest.dir.parent, '-score')}")
    guest.command("click_at 653 666")
    time.sleep(2)
    print(f"     guest panel: {guest.screenshot(guest.dir.parent, '-panel')}")
    # The list's first row (y 262) is the Autosaved folder the guest's own recording made; GuestOnly is the next.
    guest.command("click_at 490 286", "wait 5", "click_at 492 475")
    time.sleep(2)
    print(f"     guest overwrite: {guest.screenshot(guest.dir.parent, '-overwrite')}")
    check("the guest waits for confirmation", older.read_bytes() == b"previous game")
    guest.command("click_at 548 429")
    time.sleep(2)
    print(f"     guest saved: {guest.screenshot(guest.dir.parent, '-saved')}")
    check("the guest saved its own named copy", older.read_bytes() == mine[0].read_bytes())
    check("the host has no copy under the guest's name", not mine[0].with_name(older.name).exists())


def check_projector(host: Instance, guest: Instance, run_dir: Path, check) -> None:
    """A ninth machine watches a full eight-player game, with no command to turn the director on."""
    check("the projector has an observer seat", host.wait(r'G_ClientBegin: .* observer=1 name="Projector"', 5))
    time.sleep(9)
    print(f"     screenshot next shot: {guest.screenshot(run_dir, '-next') or 'none'}")
    guest.command("cmd tournament stats")
    time.sleep(2)
    print(f"     screenshot all players: {guest.screenshot(run_dir, '-stats') or 'none'}")
    host.stop()
    replays = sorted((host.dir / "home").glob("**/replays/LastReplay.owr"))
    if not check("the host closed the game's replay", bool(replays)):
        return
    sent = replay_events(replays[0])
    for label in (b"LIVE   /", b"tournament vision"):
        recipients = {name for name, events in sent.items() if label in events}
        check(f"only the projector received {label.decode()}", recipients == {guest.name})


REPLAY_VERSION = 4  # BZ_REPLAY_VERSION, the header and the records replay_records reads
REPLAY_HEADER = 8192  # bytes; BZ_REPLAY_HEADER_SIZE, where the raw-deflate stream of records starts
REPLAY_EVENTS = 4  # REPLAY_REC_EVENTS: what the server sent a perspective's client, snapshots excluded
REPLAY_FLAG_GUEST = 2  # recorded by a guest's client: its own perspective, fog only


def replay_flags(path: Path) -> int:
    """A replay header's flags (common/replay.h): the fourth little-endian long, after magic, version and protocol."""
    data = path.read_bytes()
    return struct.unpack_from("<I", data, 12)[0] if len(data) >= 16 else 0


def replay_records(path: Path) -> list[tuple[str, int, int, bytes]]:
    """A replay's records of its players (common/replay.h): the player's name, the record's kind and view, its bytes.
    Another format is refused, as the game does: its header read wrong gives every record to nobody."""
    data = path.read_bytes()
    version = struct.unpack_from("<I", data, 4)[0]
    if version != REPLAY_VERSION:
        raise ValueError(f"{path} is replay format {version}, this tool reads {REPLAY_VERSION}")
    at = 4 * 9  # magic, version, protocol, flags, start, duration, ticks, the date's two halves

    def long() -> int:
        nonlocal at
        at += 4
        return struct.unpack_from("<i", data, at - 4)[0]

    def text() -> str:
        nonlocal at
        end = data.index(b"\0", at)
        value, at = data[at:end].decode("utf-8", "replace"), end + 1
        return value

    text(), text()  # the map and its lobby name
    for _ in range(long()):  # the lobby rows: type, race, team, colour, map player, name
        [long() for _ in range(5)], text()
    names = [(long(), long(), text())[2] for _ in range(long())]  # each perspective's player, flags and name
    stream = zlib.decompressobj(-15).decompress(data[REPLAY_HEADER:])
    records, at = [], 0
    while at + 8 <= len(stream):
        kind, persp, view, _reserved, size = struct.unpack_from("<BBBBI", stream, at)
        if persp < len(names):
            records.append((names[persp], kind, view, stream[at + 8:at + 8 + size]))
        at += 8 + size
    return records


def replay_events(path: Path) -> dict[str, bytes]:
    """What the server sent each player's client, by player name: the EVENTS records of a replay, which the host records
    from its netchan tap before a message leaves, so a line missing here never went out."""
    sent: dict[str, bytes] = {}
    for name, kind, _, data in replay_records(path):
        sent[name] = sent.get(name, b"") + (data if kind == REPLAY_EVENTS else b"")
    return sent


def row_team(inst: Instance, row: str) -> int | None:
    """The team inst's lobby last showed for row `row`, or None."""
    found = re.findall(rf'client lobby slot {row}(?: local)?: .* team=(\d+) ', inst.log())
    return int(found[-1]) if found else None


def step_team(inst: Instance, row: str, want: int | None) -> bool:
    """Pick team `want` in row's team popup on inst and wait until inst's newest line for the row shows it (an older
    line of another team in the log once ended the wait at once)."""
    team = row_team(inst, row)
    if team is not None and want is not None and team != want:
        inst.command(f"menu_game_setup_slot_team {row} {want}")
        end = time.time() + 10
        while row_team(inst, row) == team and time.time() < end:
            time.sleep(0.5)
    return want is not None and row_team(inst, row) == want


def closed_replay(host: Instance, check) -> Path | None:
    """The host leaves the game, which closes LastReplay.owr.part as LastReplay.owr: that file."""
    host.stop()
    replays = sorted((host.dir / "home").glob("**/replays/LastReplay.owr"))
    return replays[0] if check("the host closed the game's replay", bool(replays)) else None


def team_up(host: Instance, ally: Instance, enemy: Instance, check) -> None:
    """A 2v2 for --chat and --ally-plans: the ally picks the host's team in its team popup, and the host seats a
    computer in the last open row and puts it on the enemy's team."""
    rows = {inst.name: re.findall(rf'client lobby slot (\d+)(?: local)?: .*name="{inst.name}"', host.log())
            for inst in (host, ally, enemy)}
    if not check("the host's lobby shows the three players", all(rows.values())):
        return
    mine = row_team(host, rows[host.name][-1])
    step_team(ally, rows[ally.name][-1], mine)
    check(f"the host sees {ally.name} join its team",
          host.wait(rf'client lobby slot {rows[ally.name][-1]}: .* team={mine} .*name="{ally.name}"', 15))
    open_rows = re.findall(r'client lobby slot (\d+): .* type=open ', host.log())
    if not check("the host has an open row for a computer", bool(open_rows)):
        return
    row = open_rows[-1]
    host.command(f"menu_game_setup_slot_type {row} 2")
    check("the host seats a computer", host.wait(rf'client lobby slot {row}: .* type=computer ', 15))
    check(f"the computer joined {enemy.name}'s team", step_team(host, row, row_team(host, rows[enemy.name][-1])))
    time.sleep(2)  # a late step would show here: the 2v2 must hold until Start
    teams = [row_team(host, r) for r in (rows[host.name][-1], rows[ally.name][-1], rows[enemy.name][-1], row)]
    check(f"the lobby holds the 2v2 (teams {teams})", teams[0] == teams[1] and teams[2] == teams[3] != teams[0])


def chat_to_targets(host: Instance, ally: Instance, enemy: Instance, run_dir: Path, check) -> None:
    """In the 2v2 the host chats with Enter's say (its allies, by default in a team game), with Shift+Enter's say_all
    (everyone) and, after chatto, privately to the enemy (issue #571). Then the host ends the game, and its replay,
    the server's record of what it sent each client, says which client was ever sent which line."""
    enemy_player = re.findall(rf'G_ClientBegin: .* player=(\d+) .* name="{re.escape(enemy.name)}"', host.log())
    if not check(f"{enemy.name} has a player number", bool(enemy_player)):
        return
    host.command("cmd say lanpair-allies", "cmd say_all lanpair-everyone",
                 f"cmd chatto player {enemy_player[-1]}", "cmd say lanpair-private")
    time.sleep(4)
    for inst in (host, ally, enemy):
        print(f"     screenshot {inst.name} after the chat: {inst.screenshot(run_dir, '-chat') or 'none'}")
    # F12 (the Chat button's log command) opens the Messaging dialog: Send to Player checked, the enemy in its popup.
    host.command("cmd log")
    time.sleep(2)
    print(f"     screenshot {host.name}'s Messaging dialog: {host.screenshot(run_dir, '-messaging') or 'none'}")
    # Its controls at 1280x720: the popup opens and closes, Send to Everyone runs chatto all, OK closes; Enter's next
    # line then reaches everyone.
    host.command("click_at 715 193")
    time.sleep(1)
    print(f"     screenshot {host.name}'s player popup: {host.screenshot(run_dir, '-messaging-popup') or 'none'}")
    host.command("click_at 715 193", "click_at 461 271")
    time.sleep(1)
    print(f"     screenshot {host.name} picked Everyone: {host.screenshot(run_dir, '-messaging-everyone') or 'none'}")
    host.command("click_at 640 564", "cmd say lanpair-dialog")
    time.sleep(3)
    replay = closed_replay(host, check)
    if not replay:
        return
    sent = replay_events(replay)
    lines = {"lanpair-allies": {host.name, ally.name}, "lanpair-everyone": {host.name, ally.name, enemy.name},
             "lanpair-private": {host.name, enemy.name}, "lanpair-dialog": {host.name, ally.name, enemy.name}}
    for line, recipients in lines.items():
        for inst in (host, ally, enemy):
            got = line.encode() in sent.get(inst.name, b"")
            check(f"{inst.name}'s client was {'' if inst.name in recipients else 'never '}sent {line}",
                  got == (inst.name in recipients))


def rejoin(host: Instance, guest: Instance, run_dir: Path, check, drop_map: str = "") -> None:
    """Kill the guest's game mid-game, restart it with the same user folder and rejoin through the LAN list. With
    drop_map the guest's downloaded copy of that map is deleted first, so the rejoin has to fetch it again."""
    player = re.findall(rf'G_ClientBegin: .* player=(\d+) .* name="{re.escape(guest.name)}"', host.log())
    check(f"{guest.name} controls its units before the crash", controls_units(host, guest))
    guest.kill()
    t_kill = time.time()
    check(f"host holds {guest.name}'s slot after the crash",
          host.wait(rf"SV_Rejoin: player \d+ \({re.escape(guest.name)}\) lost connection", 45))
    print(f"     the host noticed after {time.time() - t_kill:.0f} s")
    first = game_status(host, host)
    print(f"     screenshot {host.name} while {guest.name} is away: {host.screenshot(run_dir, '-while-away') or 'none'}")
    if drop_map:
        if guest.kind != "native":
            print("     (--rejoin-without-map needs a native guest; the map stays)")
        else:
            (guest.dir / "home/warcraft-3/Maps/Download" / drop_map).unlink(missing_ok=True)
    guest.start(fresh=False)
    check(f"{guest.name} restarted at the main menu", guest.wait(r"UI_SetScreen: \(null\) -> main", 90))
    later = game_status(host, host)
    if host.args.rejoin_pause:
        check("the game stayed paused until rejoin", bool(first and first[1] and later == first))
    else:
        check("the game ran while the guest was away", bool(first and later and not later[1] and later[0] > first[0]))
    guest.click("LocalAreaNetworkButton")
    time.sleep(4)
    guest.command("menu_lan_select 0")
    guest.click("JoinButton")
    check(f"{guest.name} rejoined from the LAN list", guest.wait(r"CL_Connect: rejoining the game at", 20))
    if drop_map and guest.kind == "native":
        check(f"{guest.name} fetched the map again before rejoining",
              guest.wait(r"CL_MapTransfer: received ", 120) and "is not here; downloading it" in guest.log())
    rejoined(host, guest, player, later, run_dir, check)


def rejoin_button(host: Instance, guest: Instance, run_dir: Path, check) -> None:
    """The guest's connection drops mid-game (issue #1237): the host is frozen (SIGSTOP) past the guest's 10 s
    timeout, as a network gone for a while, and runs on afterwards. The guest lands on the disconnect notice with
    Rejoin, the host holds its slot once it hears the guest left, and Rejoin takes the guest back into it."""
    player = re.findall(rf'G_ClientBegin: .* player=(\d+) .* name="{re.escape(guest.name)}"', host.log())
    check(f"{guest.name} controls its units before the drop", controls_units(host, guest))
    os.kill(host.proc.pid, signal.SIGSTOP)
    try:
        check(f"{guest.name} lost the frozen host", guest.wait(r"CL_Disconnect: Connection to host timed out", 30))
    finally:
        os.kill(host.proc.pid, signal.SIGCONT)
    check(f"host holds {guest.name}'s slot after the drop",
          host.wait(rf"SV_Rejoin: player \d+ \({re.escape(guest.name)}\) lost connection", 45))
    later = game_status(host, host)
    time.sleep(2)  # the notice's glue transition
    print(f"     screenshot {guest.name}'s disconnect notice: {guest.screenshot(run_dir, '-disconnect-notice') or 'none'}")
    check(f"{guest.name}'s notice offers Rejoin", guest.click("DialogButtonYes"))
    check(f"{guest.name} rejoined from the notice", guest.wait(r"CL_Connect: rejoining the game at", 20))
    rejoined(host, guest, player, later, run_dir, check)


def rejoined(host: Instance, guest: Instance, player: list[str], later, run_dir: Path, check) -> None:
    """After a rejoin's connect: the guest is back in its own slot, the game runs and the guest controls its units."""
    check(f"host took {guest.name} back into its slot",
          host.wait(rf"SV_Rejoin: player \d+ \({re.escape(guest.name)}\) rejoined", 120))
    check(f"{guest.name} entered the game again", guest.wait(r"CL_SendBegin: sending begin", 60))
    again = re.findall(rf'G_ClientBegin: .* player=(\d+) .* name="{re.escape(guest.name)}"', host.log())
    check(f"{guest.name} is back as player {player[0] if player else '?'}",
          bool(player) and len(again) >= 2 and again[-1] == player[0])
    time.sleep(5)
    after = game_status(host, host)
    check("the game runs after rejoin", bool(after and not after[1] and later and after[0] > later[0]))
    check(f"{guest.name} controls its units again", controls_units(host, guest))
    for inst in (host, guest):
        print(f"     screenshot {inst.name} after the rejoin: {inst.screenshot(run_dir, '-after-rejoin') or 'none'}")


STATUS = re.compile(r"STATUS map=\S+ t=([\d.]+) player=\d+ ui=\w+ control=\d+ paused=(\d)")


def game_status(host: Instance, asker: Instance) -> tuple[float, bool] | None:
    """Ask the game for `status` through `asker`'s client and read the answer, (time, paused), in the host's log,
    where the game prints it."""
    done = len(STATUS.findall(host.log()))
    asker.command("cmd status")
    end = time.time() + 15
    while time.time() < end:
        found = STATUS.findall(host.log())
        if len(found) > done:
            return float(found[-1][0]), found[-1][1] == "1"
        time.sleep(0.5)
    return None


MACHINE_VIEW = re.compile(r"STATUS .* camera=(-?\d+),(-?\d+) selected=(\S+)")


def machine_view(host: Instance, asker: Instance) -> tuple[int, int, set[int]] | None:
    """`asker`'s own camera point and selected unit numbers, from `status` in the host's log: on a shared seat each
    machine has its own (g_views.c)."""
    done = len(MACHINE_VIEW.findall(host.log()))
    asker.command("cmd status")
    if not wait_until(lambda: len(MACHINE_VIEW.findall(host.log())) > done, 15):
        return None
    x, y, picked = MACHINE_VIEW.findall(host.log())[-1]
    return int(x), int(y), set() if picked == "-" else {int(n) for n in picked.split(",")}


def pause_and_resume(host: Instance, guest: Instance, run_dir: Path, check) -> None:
    """The guest pauses from its game menu, the game time stops for everyone, the host resumes and it runs again
    (issue #554)."""
    guest.command("cmd menu_pause_game")
    time.sleep(2)
    first = game_status(host, guest)
    if not check(f"{guest.name} paused the game", bool(first and first[1])):
        return
    for inst in (host, guest):
        shot = inst.screenshot(run_dir, "-paused")
        print(f"     screenshot {inst.name} paused: {shot or 'none'}")
    later = game_status(host, host)
    check("the game time stood still while paused", bool(later and later[1] and later[0] == first[0]))
    host.command("cmd menu_resume_game")
    time.sleep(3)
    after = game_status(host, guest)
    check(f"the host resumed {guest.name}'s pause", bool(after and not after[1] and after[0] > first[0]))
    shot = guest.screenshot(run_dir, "-resumed")
    print(f"     screenshot {guest.name} resumed: {shot or 'none'}")


SAVE_BURST = 40  # screenshots per instance, a client frame apart: the box lasts about one 100 ms server frame
SAVE_COPY_SECONDS = 180  # s; a save copied to another machine (tens of MB in pieces of the map transfer) has arrived


def stall_host(host: Instance, guests: list[Instance], seconds: float, check) -> None:
    """A host whose map load takes longer than the guests' 10 s in-game timeout (issues #695, #883): once every guest
    is on its loading screen the host's game is frozen (SIGSTOP) for `seconds`, so it sends nothing, as a host busy
    in its own load. The guests must wait on their loading screens instead of leaving the game."""
    for guest in guests:
        check(f"{guest.name} is on its loading screen", guest.wait(r"UI_SetScreen: game-setup -> \(null\)", 60))
    os.kill(host.proc.pid, signal.SIGSTOP)
    try:
        time.sleep(seconds)
    finally:
        os.kill(host.proc.pid, signal.SIGCONT)
    for guest in guests:
        check(f"{guest.name} waited {seconds:.0f}s for the silent host", "timed out" not in guest.log())


def mp_save(inst: Instance, name: str) -> Path | None:
    """The multiplayer save `name` in this native instance's user folder, if it is there."""
    found = list((inst.dir / "home").glob(f"**/saves/multiplayer/{name}.sav"))
    return found[0] if found else None


def wait_until(probe, seconds: float):
    """probe()'s first truthy answer within `seconds`, else its last."""
    deadline = time.time() + seconds
    while not (found := probe()) and time.time() < deadline:
        time.sleep(1)
    return found


def save_game(host: Instance, guest: Instance, run_dir: Path, check) -> None:
    """The host saves from its game menu's panel (issue #554): every screen shows the "Saving Game..." box for a
    moment, white on the host's and green on the guest's, and the save lands in both machines' multiplayer saves
    folders, as 1.29.2 wrote the host's on each. Then the guest saves, and that one stays on the guest's machine.
    Each instance takes a burst of screenshots around the host's save; the run keeps them as <name>-saving-<n>.jpg."""
    burst = [line for _ in range(SAVE_BURST) for line in ("wait", "screenshot")]
    before = {inst.name: len(inst.shots()) for inst in (host, guest)}
    guest.command(*burst)
    host.command("cmd menu_save_named lanpair-save", *burst)
    time.sleep(8)
    saved = mp_save(host, "lanpair-save")
    check("the host's save is in its multiplayer saves folder", bool(saved))
    for inst in (host, guest):
        for n, shot in enumerate(inst.shots()[before[inst.name]:]):
            shutil.copy(shot, run_dir / f"{inst.name}-saving-{n:02d}.jpg")
        print(f"     screenshots {inst.name} saving: {run_dir}/{inst.name}-saving-*.jpg")
    if not saved:
        return
    # a copy is written as a .part file and renamed once whole, so the name appears with every byte in
    copy = wait_until(lambda: mp_save(guest, "lanpair-save"), SAVE_COPY_SECONDS)
    check(f"{guest.name} received the host's save, byte for byte",
          bool(copy) and copy.read_bytes() == saved.read_bytes())
    guest.command("cmd menu_save_named lanpair-guest")
    own = wait_until(lambda: mp_save(guest, "lanpair-guest"), SAVE_COPY_SECONDS)
    check(f"{guest.name}'s own save is on its machine alone", bool(own) and not mp_save(host, "lanpair-guest"))


def load_game(host: Instance, guest: Instance, run_dir: Path, check) -> None:
    """Both leave the saved game for the main menu. The host opens LAN, Load Game and hosts the lobby of the save it
    wrote (issue #554 part 3): the saved players' rows, fixed, the host in its own. The guest joins through the LAN
    list into its saved player's row, the host starts, and both are back in the saved game with nobody gone (a melee
    save fails to load until issue #816 is fixed). Screenshots: the host's "-lan", "-load-screen" and "-load-lobby",
    and each instance "-loaded"."""
    if not mp_save(host, "lanpair-save"):
        return
    spawned, begun = host.log().count("G_ClientBegin: "), guest.log().count("CL_SendBegin: sending begin")
    joined, mapped = len(re.findall(rf'name="{guest.name}"', host.log())), host.log().count(f"{guest.name} has the map.")
    for inst in (guest, host):
        inst.command("disconnect")
    check("both back at the main menu", all(inst.wait(r"UI_SetScreen: .* -> main$", 60, count=2) for inst in (host, guest)))
    check("the host opened LAN", host.click("LocalAreaNetworkButton"))
    print(f"     screenshot Host's LAN screen: {host.screenshot(run_dir, '-lan') or 'none'}")
    check("the host opened Load Game", host.click("LoadButton"))
    host.command("menu_lan_load_select 0")
    time.sleep(1)
    print(f"     screenshot Host's Load Game: {host.screenshot(run_dir, '-load-screen') or 'none'}")
    host.click("OKButton")
    if not check("the host's lobby loads lanpair-save", host.wait(r"lobby_load: the lobby loads lanpair-save", 20)):
        return
    guest.click("LocalAreaNetworkButton")
    time.sleep(4)
    guest.command("menu_lan_select 0")
    guest.click("JoinButton")
    check(f"{guest.name} joined the loaded game's lobby", host.wait(rf'name="{guest.name}"', 30, count=joined + 1))
    check(f"{guest.name} has the map", host.wait(rf"{guest.name} has the map\.", 60, count=mapped + 1))
    print(f"     screenshot Host's load lobby: {host.screenshot(run_dir, '-load-lobby') or 'none'}")
    host.click("StartGameButton")
    check("both players spawned in the loaded game", host.wait(r"G_ClientBegin: ", 120, count=spawned + 2))
    check(f"{guest.name} entered the loaded game", guest.wait(r"CL_SendBegin: sending begin", 60, count=begun + 1))
    time.sleep(8)
    check("the save loaded and nobody left", "load: failed to read" not in host.log() and
          "has left the game." not in host.log() and "has left the game." not in guest.log())
    for inst in (host, guest):
        print(f"     screenshot {inst.name} loaded: {inst.screenshot(run_dir, '-loaded') or 'none'}")


COOP_UNIT_TYPES = ("Hart", "hfoo", "hpea", "hkni", "hrif", "Hpal", "Huth")  # Human01's own units, a hero first
COOP_NEXT_MISSION = "Maps\\Campaign\\Human02.w3m"  # what Human01's victory leads to; in War3.mpq, so no download


def player_units(log: str, player: int) -> dict[int, tuple[str, int, int]]:
    """The units of `player` in the newest `units` answer (UNIT <number> <code> player=<p> x= y= ..., then UNITS
    <count>), keyed by entity number: (code, x, y)."""
    blocks = log.split("\nUNITS ")
    if len(blocks) < 2:
        return {}
    last = blocks[-2].rsplit("UNITS ", 1)[-1]  # the lines after the answer before it
    found = re.findall(r"^UNIT (\d+) (\S{4}) player=(\d+) x=(-?\d+) y=(-?\d+) ", last, re.M)
    return {int(n): (code, int(x), int(y)) for n, code, p, x, y in found if int(p) == player}


def coop_units(units: dict[int, tuple[str, int, int]], count: int = 2) -> list[int]:
    """`count` of the campaign player's own units to order, of COOP_UNIT_TYPES, in that order."""
    order = sorted((COOP_UNIT_TYPES.index(c), n) for n, (c, _, _) in units.items() if c in COOP_UNIT_TYPES)
    return [n for _, n in order[:count]]


def coop_rejoin(host: Instance, guest: Instance, player: int, units, run_dir: Path, check) -> None:
    """With --rejoin (#1321): the guest's game is killed mid-mission. The host plays on without holding anything,
    the guest restarts with the same user folder, rejoins through the LAN list onto the host's player and orders one of
    its units again."""
    gone = host.log().count(f"SV_Rejoin: {guest.name} left player {player} to the host")
    shared = host.log().count(f"SV_Rejoin: {guest.name} plays player {player} with the host")
    guest.kill()
    check(f"the host noticed {guest.name} left and keeps its token",
          host.wait(rf"SV_Rejoin: {re.escape(guest.name)} left player {player} to the host", 45, count=gone + 1))
    log = host.log()
    check("the host neither holds nor gives up the player", "lost connection" not in log and "did not come back" not in log)
    first = game_status(host, host)
    guest.start(fresh=False)
    check(f"{guest.name} restarted at the main menu", guest.wait(r"UI_SetScreen: \(null\) -> main", 90))
    later = game_status(host, host)
    check("the game ran while the guest was away", bool(first and later and not later[1] and later[0] > first[0]))
    guest.click("LocalAreaNetworkButton")
    time.sleep(4)
    guest.command("menu_lan_select 0")
    guest.click("JoinButton")
    check(f"{guest.name} rejoined from the LAN list", guest.wait(r"CL_Connect: rejoining the game at", 20))
    check(f"{guest.name} plays the host's player again",
          host.wait(rf"SV_Rejoin: {re.escape(guest.name)} plays player {player} with the host", 120, count=shared + 1))
    check(f"{guest.name} entered the game again", guest.wait(r"CL_SendBegin: sending begin", 60))
    time.sleep(5)
    before = units()
    picked = coop_units(before, 1)
    if check("the player has a unit to order after the rejoin", len(picked) == 1):
        code, x, y = before[picked[0]]
        guest.command(f"cmd select {picked[0]}", f"cmd smartpoint {x + 384} {y}")
        time.sleep(8)
        after = units()
        check(f"{guest.name}'s order moved the player's {code} ({picked[0]}) after the rejoin",
              picked[0] in after and after[picked[0]][1] - x > 128)
    for inst in (host, guest):
        print(f"     screenshot {inst.name} after the rejoin: {inst.screenshot(run_dir, '-coop-rejoin') or 'none'}")


def host_from_campaign(host: Instance, run_dir: Path, check) -> bool:
    """--from-campaign (#1320), in Reign of Chaos: the host opens Single Player, Campaign, the Human campaign, sets the
    mission screen's play pop-up to Local Area Network and clicks the first mission, which opens its LAN lobby on
    Human01 with the campaign session in the lobby's options."""
    host.command("menu_game")
    time.sleep(3)
    host.command("menu_single_player_campaign")
    time.sleep(2)
    host.command("menu_single_player_campaign_human", "menu_single_player_play 1")
    time.sleep(3)
    print(f"     screenshot host's campaign screen: {host.screenshot(run_dir, '-campaign') or 'none'}")
    host.command("menu_single_player_mission_select 0")
    return check("host lobby on Maps\\Campaign\\Human01.w3m from the campaign screen",
                 host.wait(re.escape('map="Maps\\Campaign\\Human01.w3m"'), 20))


def coop_campaign(host: Instance, guest: Instance, player: int, run_dir: Path, check) -> None:
    """Both machines play the one campaign player, map player `player` (docs/games/warcraft-3/coop-campaign.md):
    the host skips the intro
    cinematic, each machine selects one of the player's units and orders it 384 units east, and the host's `units`
    shows both moved. Each machine then pans elsewhere, and `status` from each shows its own camera and selection
    (#1318), and each says a line, which names the person who typed it (#1322). With --rejoin the guest's game is then
    killed and rejoins the mission (#1321). The host then changes level to Human02: the guest follows onto the same player and orders a unit there
    (#1319). Then the guest leaves, and the host's player stays in the game. First of all only the host's Escape skips
    the intro (#2137): the guest's leaves it running and shows the guest that only the host can skip."""

    def ui() -> str:
        answers = host.log().count("\nSTATUS ")
        host.command("cmd status")
        wait_until(lambda: host.log().count("\nSTATUS ") > answers, 15)
        found = re.findall(r"^STATUS .* ui=(\w+) ", host.log(), re.M)
        return found[-1] if found else "none"

    guest.command("cmd button CmdCancel")
    time.sleep(2)
    print(f"     screenshot {guest.name} skip refused: {guest.screenshot(run_dir, '-skip-refused') or 'none'}")
    print(f"     screenshot {host.name} meanwhile: {host.screenshot(run_dir, '-skip-refused') or 'none'}")
    check(f"{guest.name}'s Escape leaves the intro cinematic running", ui() == "cinematic")
    host.command("cmd button CmdCancel")
    time.sleep(3)
    check(f"{host.name}'s Escape skips it", ui() == "game")
    host.command("cmd cinematic stop")
    time.sleep(6)
    if host.args.from_campaign:  # the mission plays as the host's campaign (#1320): progress on a win, Difficulty row
        host.command("cmd status")
        check("the mission hosted from the campaign screen is a campaign session",
              host.wait(r"STATUS map=\S*Human01\.w3m .* campaign=1 ", 15))

    def units() -> dict[int, tuple[str, int, int]]:
        answers = host.log().count("\nUNITS ")
        host.command("cmd units")
        wait_until(lambda: host.log().count("\nUNITS ") > answers, 15)
        return player_units(host.log(), player)

    before = units()
    picked = coop_units(before)
    if not check("the campaign player has two units to order", len(picked) == 2):
        return
    for inst, number in zip((guest, host), picked):
        _, x, y = before[number]
        inst.command(f"cmd select {number}", f"cmd smartpoint {x + 384} {y}")
        time.sleep(2)
    time.sleep(6)
    after = units()
    for inst, number in zip((guest, host), picked):
        code, x, _ = before[number]
        check(f"{inst.name}'s order moved the player's {code} ({number})",
              number in after and after[number][1] - x > 128)
    # Each machine keeps its own camera and selection (#1318): the guest looks at its unit, the host 1024 west of its.
    goals = {}
    for inst, number, dx in ((guest, picked[0], 0), (host, picked[1], -1024)):
        _, x, y = after.get(number, before[number])
        goals[inst.name] = (x + dx, y)
        inst.command(f"cmd camera move {x + dx} {y}")
    time.sleep(3)
    for inst, mine, other in ((guest, picked[0], picked[1]), (host, picked[1], picked[0])):
        view = machine_view(host, inst)
        print(f"     {inst.name}'s view: {view}")
        check(f"{inst.name} keeps its own selection ({mine}, not {other})",
              view is not None and mine in view[2] and other not in view[2])
        gx, gy = goals[inst.name]
        check(f"{inst.name} keeps its own camera ({gx}, {gy})",
              view is not None and abs(view[0] - gx) <= 64 and abs(view[1] - gy) <= 64)
    # Chat (#1322): a line typed on either machine names the person at it, the guest's too, in the player's colour;
    # the screenshots show both lines on both machines.
    guest.command("cmd say lanpair-guest-line")
    host.command("cmd say lanpair-host-line")
    time.sleep(2)
    for inst in (host, guest):
        print(f"     screenshot {inst.name} co-op: {inst.screenshot(run_dir, '-coop') or 'none'}")
    if host.args.ally_plans:
        step = lan_ally_plans.run_coop(host, guest, {guest.name: picked[0], host.name: picked[1]}, goals[guest.name],
                                       run_dir, check)
    if host.args.rejoin:
        coop_rejoin(host, guest, player, units, run_dir, check)
    # The next mission (#1319): the host changes level, as a campaign's ChangeLevel does, and the guest follows it onto
    # the one player the next map gives the host.
    spawned, begun = host.log().count("G_ClientBegin: "), guest.log().count("CL_SendBegin: sending begin")
    host.command(f"map {COOP_NEXT_MISSION}")
    if not check("both machines began the next mission", host.wait(r"G_ClientBegin: ", 180, count=spawned + 2)):
        return
    check(f"{guest.name} followed the host into it", guest.wait(r"CL_SendBegin: sending begin", 60, count=begun + 1))
    seats = re.findall(r"^G_ClientBegin: edict=\d+ player=(\d+)", host.log(), re.M)[-2:]
    if not check(f"both began on one player ({', '.join(seats)})", len(set(seats)) == 1):
        return
    player = int(seats[-1])  # units() reads it
    host.command("cmd cinematic stop")
    time.sleep(6)
    before = units()
    picked = coop_units(before, 1)
    if check("the next mission's player has a unit to order", len(picked) == 1):
        code, x, y = before[picked[0]]
        guest.command(f"cmd select {picked[0]}", f"cmd smartpoint {x + 384} {y}")
        time.sleep(8)
        after = units()
        check(f"{guest.name}'s order moved the player's {code} ({picked[0]}) in the next mission",
              picked[0] in after and after[picked[0]][1] - x > 128)
        if host.args.ally_plans:  # both machines' choices came along, and both select the one unit
            _, x, y = after.get(picked[0], before[picked[0]])
            lan_ally_plans.run_coop(host, guest, dict.fromkeys((guest.name, host.name), picked[0]), (x, y), run_dir,
                                    check, step)
    for inst in (host, guest):
        print(f"     screenshot {inst.name} next mission: {inst.screenshot(run_dir, '-next') or 'none'}")
    guest.stop()
    time.sleep(4)
    log = host.log()
    check("the guest leaving neither holds nor removes the player",
          f"SV_Rejoin: player {player}" not in log and "lost connection" not in log)
    check("the host still plays the player", len(units()) >= len(before) - 1)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--guest", action="append", default=[], help="native, wine or ssh:USER@HOST (repeatable)")
    ap.add_argument("--map", help="map the host serves (default (4)LostTemple, with --forces TFT's "
                                  "(10)ExtremeCandyWar2004, two forces of five players); it is renamed so no guest "
                                  "already has it")
    ap.add_argument("--wine", default=default_wine())
    ap.add_argument("--wine-prefix", default="~/Games/open-work-work-win/prefix")
    ap.add_argument("--win-dir", default="~/Games/open-work-work-win")
    ap.add_argument("--ssh-bin", default="~/Games/open-work-work/bin/openwarcraft3")
    ap.add_argument("--ssh-data", default="~/Games/wc3-legacy")
    ap.add_argument("--keep", action="store_true", help="leave the game running at the end")
    ap.add_argument("--slow-guest", type=float, default=0, metavar="SECONDS",
                    help="guests hold their finished loading screen this long; the host must wait for them")
    ap.add_argument("--slow-host", type=float, default=0, metavar="SECONDS",
                    help="freeze the host (SIGSTOP) this long while the guests load, as a host still loading a "
                         "large map; the guests must wait for it (issue #695). Not on Windows")
    ap.add_argument("--rejoin", action="store_true",
                    help="kill the first guest mid-game, restart it and rejoin through the LAN list")
    ap.add_argument("--rejoin-pause", action="store_true",
                    help="run --rejoin with sv_rejoin_pause enabled and check that game time stops until the guest returns")
    ap.add_argument("--rejoin-without-map", action="store_true",
                    help="with --rejoin: delete the native guest's downloaded map first, so the rejoin fetches it")
    ap.add_argument("--rejoin-button", action="store_true",
                    help="freeze the host past the first guest's timeout mid-game; the guest rejoins with the "
                         "disconnect notice's Rejoin (issue #1237). Not on Windows")
    ap.add_argument("--observer", action="store_true",
                    help="Full Observers: the first guest watches the host and a computer, and the host's defeat "
                         "ends the game, which shows the guest Game over")
    ap.add_argument("--observe-late", action="store_true",
                    help="Full Observers with Join In Progress: once the game runs, a third player (Watcher, native) "
                         "joins it from the LAN list as an observer, sees it and orders nothing")
    ap.add_argument("--observe-delay", type=int, choices=sorted(OBSERVER_DELAY_ROWS), default=0, metavar="MINUTES",
                    help="with --observe-late: the host's Observer Delay (0, 1, 2 or 5 minutes); the observer's first "
                         "snapshot comes that long after its begin and shows the host's game time of then")
    ap.add_argument("--projector", action="store_true",
                    help="fill eight seats first, then join as Projector and check the recorded observer feed")
    ap.add_argument("--on-defeat", action="store_true",
                    help="Observers on Defeat: the first guest plays the host and a computer, destroys its own town "
                         "hall, and watches once Continue Observing is pressed")
    ap.add_argument("--chat", action="store_true",
                    help="a 2v2 (the host and the first guest against the second and a computer): the host chats to "
                         "its allies, to everyone and to the second guest alone, opens the Messaging dialog (F12), "
                         "and its replay shows which client was sent which line")
    ap.add_argument("--pause", action="store_true",
                    help="the first guest pauses from its game menu, the host resumes, and the game time stops "
                         "in between")
    ap.add_argument("--save", action="store_true",
                    help="the host saves from its game menu: the save lands in its multiplayer saves folder, and a "
                         "burst of screenshots from each instance shows the Saving Game... box (native guest)")
    ap.add_argument("--keys", action="store_true",
                    help="the first guest (native) plays with Custom Keyboard Shortcuts on and its own "
                         "CustomKeys.txt: the host's game must read it for that guest's player (issue #724)")
    ap.add_argument("--load", action="store_true",
                    help="after --save, both leave for the main menu, the host loads the save from LAN, Load Game, "
                         "the first guest joins its saved row, and both are back in the saved game")
    ap.add_argument("--host-blue", action="store_true",
                    help="the host takes blue, the colour of the first open slot, before the guests join; the first "
                         "guest must join on red, the first free colour")
    ap.add_argument("--replay", action="store_true",
                    help="the host ends the game to the score screen, which ends the replay; the first guest (native) "
                         "must then hold the host's LastReplay.owr as its own (issue #948)")
    ap.add_argument("--forces", action="store_true",
                    help="a map with custom forces: the first guest picks the other force in its team popup and "
                         "moves to its first open slot, then that force again and moves to its next open slot")
    ap.add_argument("--from-campaign", action="store_true",
                    help="with --coop-campaign: the host opens the lobby from the campaign screen (Single Player, "
                         "Campaign, Human, the play pop-up on Local Area Network, the first mission, #1320) instead "
                         "of LAN, Create, and the mission must play as the host's campaign; both play Reign of Chaos")
    ap.add_argument("--coop-campaign", action="store_true",
                    help="co-op campaign (issue #558): the host serves Human01 (taken from the data unless --map), "
                         "the first guest joins its Share Units row, both order the one campaign player's units, "
                         "the host changes level to Human02 and the guest follows, then the guest leaves and the "
                         "host plays on")
    ap.add_argument("--ally-plans", action="store_true",
                    help="--chat's 2v2 with Ally Plans (tools/lan_ally_plans.py): the first guest makes one plan after "
                         "another and the host, who turned nothing on, must be shown each, then the other way round; "
                         "the one who plans has the options off and must be shown nothing, as must the enemy, and "
                         "once the one who plans opts out of being seen its ally must be shown nothing either. With "
                         "--coop-campaign the two machines of the campaign player show each other theirs. Windows "
                         "are hidden and the port is its own")
    ap.add_argument("--host-transfer", action="store_true",
                    help="the game goes on without its host (tools/lan_host_transfer.py): the host quits, the first "
                         "guest that hosts next is killed, comes back and is killed again when it would host once more. "
                         "Three native guests; windows are hidden and the port is its own")
    ap.add_argument("--hidden", action="store_true",
                    help="hidden windows: the desktop stays as it is, and no instance takes the input focus from "
                         "another, without which a client tells nobody where its pointer is")
    ap.add_argument("--port", type=int, default=0, metavar="N",
                    help="game_port of every instance (default the game's own), so that two runs on one network do "
                         "not find each other's games")
    args = ap.parse_args()
    if args.observe_delay and not args.observe_late:
        ap.error("--observe-delay is the Observer Delay of --observe-late")
    args.save = args.save or args.load
    if (args.slow_host or args.rejoin_button) and not hasattr(signal, "SIGSTOP"):
        ap.error("--slow-host and --rejoin-button freeze the host with SIGSTOP, which Windows does not have")
    maps = Path(oww.data_dir()) / "Maps"
    # WarChasers has custom forces too, but its second force is one computer: a guest moves only within its own
    # force there, which the default run's pick_own_slot checks with --map "(4)WarChasers.w3m".
    forces_map = maps / "FrozenThrone" / "Scenario" / "(10)ExtremeCandyWar2004.w3x"
    if args.rejoin_pause:
        args.rejoin = True
    if args.from_campaign:
        args.coop_campaign = True
    plans_team = args.ally_plans and not args.coop_campaign
    if plans_team and (args.map or args.chat):
        ap.error("--ally-plans plays a 2v2 of its own on (4)LostTemple: it takes no --map and no --chat")
    if args.projector:
        args.observer = True
        args.map = args.map or str(maps / "(8)GardenOfWar.w3m")
    args.map = args.map or str(forces_map if args.forces else maps / "(4)LostTemple.w3m")
    if not args.guest:
        args.guest = ["native"]
    if args.chat or plans_team:
        args.guest += ["native"] * max(0, 2 - len(args.guest))
    if args.host_transfer:
        args.guest = ["native"] * lan_host_transfer.GUESTS
    if args.ally_plans or args.host_transfer:
        args.hidden, args.port = True, args.port or free_port()

    run_dir = ROOT / "build" / "lan" / time.strftime("%Y%m%d-%H%M%S")
    run_dir.mkdir(parents=True, exist_ok=True)
    if args.coop_campaign and args.map == str(maps / "(4)LostTemple.w3m"):  # no --map: the first mission
        args.map = str(run_dir / "Human01.w3m")
        with open(args.map, "wb") as out:
            subprocess.run([str(oww.MPQTOOL), "-data", str(oww.data_dir()), "cat", "Maps\\Campaign\\Human01.w3m"],
                           stdout=out, check=True, env=oww.tool_env())  # War3Local.mpq holds the missions
    source = Path(args.map).expanduser()
    lan_map = run_dir / f"LAN-{source.stem.replace('(', '').replace(')', '')}{source.suffix}"
    shutil.copy(source, lan_map)
    host = Instance("Host", "native", run_dir, args)
    guests = [Instance("Projector" if args.projector and not i else f"Guest{i + 1}", kind, run_dir, args)
              for i, kind in enumerate(args.guest)]
    late = [Instance("Watcher", "native", run_dir, args)] if args.observe_late else []
    results: list[tuple[str, bool]] = []

    def check(label: str, ok: bool) -> bool:
        results.append((label, ok))
        print(f"{'ok  ' if ok else 'FAIL'} {label}", flush=True)
        return ok

    try:
        cheats = args.rejoin or args.rejoin_without_map or args.rejoin_button or args.observer or args.on_defeat or \
            args.pause or late or args.coop_campaign or args.ally_plans
        extra = ["+set", "sv_cheats", "1"] if cheats else []
        if args.rejoin_pause:
            extra += ["+set", "sv_rejoin_pause", "1"]
        host.start(lan_map, extra=extra)
        check("host at the main menu", host.wait(r"UI_SetScreen: \(null\) -> main", 60))
        if args.from_campaign:
            if not host_from_campaign(host, run_dir, check):
                return 1
        else:
            check("host opened LAN, Create", host.click("LocalAreaNetworkButton") and host.click("CreateButton"))
        if args.observer:  # the create screen's Advanced Options, Observers popup row 0: Full Observers
            host.command("menu_lan_advanced 1", "menu_advanced_observers 0", "menu_lan_advanced 0")
        if late:  # Full Observers, then Join In Progress under it (a click: the command reads the checkbox it toggled)
            host.command("menu_lan_advanced 1", "menu_advanced_observers 0")
            check("host checked Join In Progress", host.click("JoinInProgressCheckBox"))
            if args.observe_delay:
                host.command(f"menu_advanced_delay {OBSERVER_DELAY_ROWS[args.observe_delay]}")
                print(f"     screenshot host's Advanced Options: {host.screenshot(run_dir, '-advanced') or 'none'}")
            host.command("menu_lan_advanced 0")
        if args.on_defeat:  # row 1: Observers on Defeat
            host.command("menu_lan_advanced 1", "menu_advanced_observers 1", "menu_lan_advanced 0")
        # Pick the map by path: rows depend on the data folder's own Maps folders, and one sorting ahead of
        # Download (an install's "compat") once made the tool open the wrong folder and wait at a disabled Play.
        if not args.from_campaign:
            host.command(f'menu_lan_pick "Maps\\Download\\{lan_map.name}"', "menu_lan_refresh")
            time.sleep(1)
            host.click("PlayButton")
            if not check(f"host lobby on Maps\\Download\\{lan_map.name}",
                         host.wait(re.escape(f'map="Maps\\Download\\{lan_map.name}"'), 20)):
                return 1
        if args.host_blue:  # the host's colour button steps red to blue, the open slot's colour (issue #635)
            host.command("menu_game_setup_slot_color_next 0")
            check("the host took blue", host.wait(r'client lobby slot 0 local: .* color=1 .*name="Host"', 15))
        if args.projector:
            for slot in range(1, 8):
                host.command(f"menu_game_setup_slot_type {slot} 2")
                if not check(f"computer in seat {slot}", host.wait(rf'client lobby slot {slot}: .* type=computer ', 15)):
                    return 1
        for i, guest in enumerate(guests):
            keys = args.keys and not i and guest.kind == "native"
            if keys:  # the guest's home, as <home>/CustomKeyBindings/CustomKeys.txt (custom-keys.md)
                path = guest.dir / "home/warcraft-3/CustomKeyBindings/CustomKeys.txt"
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text("[hpea]\r\nHotkey=Z\r\n[CmdStop]\r\nButtonpos=3,2\r\n")
            replay = args.replay and not i and guest.kind == "native"  # keeps its own recording beside the host's
            guest.start(extra=(["+set", "cl_custom_keys", "1"] if keys else []) +
                        (["+set", "sv_replay_autosave", "1"] if replay else []))
        for guest in guests:
            check(f"{guest.name} ({guest.kind}) at the main menu", guest.wait(r"UI_SetScreen: \(null\) -> main", 90))
            guest.click("LocalAreaNetworkButton")
        time.sleep(4)
        # Discovery leaves the row unselected. Choose it before the screenshot and Join, as in 1.29.2.
        for guest in guests:
            guest.command("menu_lan_select 0")
        if guests:
            print(f"     screenshot {guests[0].name}'s LAN list: {guests[0].screenshot(run_dir, '-lan-list') or 'none'}")
        for guest in guests:
            guest.click("JoinButton")
            check(f"{guest.name} found the game and joined", host.wait(rf'name="{guest.name}"', 30))
        if args.host_blue and guests:
            check(f"{guests[0].name} joined on red, the first free colour",
                  host.wait(rf'client lobby slot \d+: occupied=1 .* color=0 .*name="{guests[0].name}"', 15))
        pending = [g.name for g in guests if f"{g.name} has the map." not in host.log()]
        if pending:
            host.command("click StartGameButton")
            time.sleep(2)
            check(f"Start disabled while {', '.join(pending)} had no map",
                  "UICLICK fail name=StartGameButton reason=disabled" in host.log())
        else:
            print("     (every download finished before Start could be tried; the gate was not exercised)")
        for guest in guests:
            check(f"{guest.name} downloaded the map", host.wait(rf"{guest.name} has the map\.", 180))
        time.sleep(1)  # the setup after "mapready" reaches the guests: their lobby shows the map without a rejoin (#1203)
        for inst in [host, *guests]:
            print(f"     screenshot {inst.name}'s lobby with the map: {inst.screenshot(run_dir, '-lobby') or 'none'}")
        if args.chat or plans_team:
            team_up(host, guests[0], guests[1], check)
        elif args.on_defeat and guests:
            seat_computer(host, check)
        elif args.coop_campaign and guests:  # a mission's computers fill every other row: the guest is on Share Units
            row = re.findall(r"client lobby slot \d+ local: occupied=1 \S+ map_player=(\d+) ", host.log())
            coop_player = int(row[-1]) if row else -1  # Human01's user is map player 1, not 0
            seat = (rf"client lobby slot \d+: occupied=1 \S+ map_player={coop_player} .* team=254 "
                    rf'.*name="{guests[0].name}"')
            check(f"{guests[0].name} sits on the row that shares the host's player", host.wait(seat, 15))
        elif guests and not args.projector:
            (watch_own_slot if args.observer else move_force if args.forces else pick_own_slot)(host, guests[0], check)
        host.click("StartGameButton")
        # Start counts down first, as retail 1.29.2 does (issue #517): the server sends the same 5..1 to every lobby.
        if check("the host's lobby counts down", host.wait(r"starting=1 countdown=4\b", 10)):
            for inst in [host, *guests]:  # all at once: the count lasts six seconds, a screenshot three
                inst.command("screenshot")
            time.sleep(3)
            for inst in [host, *guests]:
                shots = sorted((inst.dir / "screenshots").glob("shot*.jpg")) if not inst.remote else []
                if shots:
                    shutil.copy(shots[-1], run_dir / f"{inst.name}-countdown.jpg")
                    print(f"     screenshot {inst.name} counting down: {run_dir / f'{inst.name}-countdown.jpg'}")
        for inst in [host, *guests]:
            check(f"{inst.name} counted 5, 4, 3, 2, 1", all(inst.wait(rf"starting=1 countdown={n}\b", 10)
                                                            for n in range(5, 0, -1)))
        if args.slow_host:
            stall_host(host, guests, args.slow_host, check)
        if args.slow_guest:
            for guest in guests:
                check(f"{guest.name} loaded and holds its loading screen",
                      guest.wait(r"Loading: ready, waiting for acknowledgement", 120))
            time.sleep(args.slow_guest)
            check("the host waits for the slow guests", "every player has loaded" not in host.log())
            shot = host.screenshot(run_dir, "-waiting")
            print(f"     screenshot Host while waiting: {shot or 'none'}")
            for guest in guests:
                guest.command("continue_loading")
            check("the game starts once everyone has loaded", host.wait(r"every player has loaded", 60))
        check("every player spawned", host.wait(r"G_ClientBegin: ", 90, count=1 + len(guests)))
        for guest in guests:
            check(f"{guest.name} entered the game", guest.wait(r"CL_SendBegin: sending begin", 60))
        if args.keys and guests:
            check(f"the host's game has {guests[0].name}'s CustomKeys.txt",
                  host.wait(r"CustomKeys\.txt: player \d+, 2 keys", 10))
            check("only that guest sent one (the host's option is off)", host.log().count("CustomKeys.txt: player ") == 1)
            guests[0].command("cmd idleworker")  # its file's [CmdStop] Buttonpos=3,2: Stop in the card's last cell
            time.sleep(2)
            print(f"     screenshot {guests[0].name}'s card: {guests[0].screenshot(run_dir, '-keys-card') or 'none'}")
        time.sleep(8)
        for inst in [host, *guests]:
            shot = inst.screenshot(run_dir)
            print(f"     screenshot {inst.name}: {shot or 'none'}")
        if args.pause and guests:
            pause_and_resume(host, guests[0], run_dir, check)
        if args.save and guests:
            save_game(host, guests[0], run_dir, check)
        if args.load and guests and guests[0].kind == "native":
            load_game(host, guests[0], run_dir, check)
        if args.coop_campaign and guests:
            coop_campaign(host, guests[0], coop_player, run_dir, check)
        if args.projector and guests:
            check_projector(host, guests[0], run_dir, check)
        elif args.observer and guests:
            watch_to_the_end(host, guests[0], run_dir, check)
        if args.on_defeat and guests:
            defeat_and_watch(host, guests[0], run_dir, check)
        if args.replay and guests and guests[0].kind == "native":
            replay_to_guest(host, guests[0], check)
        if plans_team:
            lan_ally_plans.run(host, guests[0], guests[1], run_dir, check)
            replay = None if args.keep else closed_replay(host, check)
            if replay:
                lan_ally_plans.check_replay(replay_records(replay), host, guests[0], guests[1], check)
        if args.chat:
            chat_to_targets(host, guests[0], guests[1], run_dir, check)
        if (args.rejoin or args.rejoin_without_map) and not args.coop_campaign:  # coop_campaign rejoins on its own
            rejoin(host, guests[0], run_dir, check, lan_map.name if args.rejoin_without_map else "")
        if args.rejoin_button:
            rejoin_button(host, guests[0], run_dir, check)
        if args.host_transfer:
            lan_host_transfer.run(sys.modules[__name__], host, guests, run_dir, check)
        if late:
            observe_late(host, late[0], run_dir, check, args.observe_delay)
    finally:
        if not args.keep:
            for inst in [*late, *guests, host]:
                inst.stop()
    failed = [label for label, ok in results if not ok]
    print(f"{len(results) - len(failed)}/{len(results)} checks passed; logs in {run_dir}")
    return 1 if failed else 0


if __name__ == "__main__":
    oww.stop_on_signals()  # SIGTERM and SIGHUP unwind through main's finally, which stops every instance
    try:
        sys.exit(main())
    except (KeyboardInterrupt, oww.Stopped):
        print("stopped; the instances were stopped")
        sys.exit(130)

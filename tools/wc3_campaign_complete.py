#!/usr/bin/env python3
"""Play retail Warcraft III campaign missions to their end, headless, and record per mission: finished or blocker.

Each mission runs in a game process of its own (hidden window, fast-forward, sv_cheats 1) that the driver steers
through com_cmdfile. It skips cinematics, answers script dialogs, passes the score screen, keeps the player's units
invulnerable with instant kill, and works through the mission's plan (tools/wc3_campaign_plans.json; without one it
destroys every enemy player's structures, then its units). A mission is finished when the player's result is victory
and the game moves on: the next map is loaded, or the campaign leaves for the menu. The missions of one campaign run
in order in one scratch home, so its game cache carries Heroes and items from mission to mission as in a campaign.
See docs/games/warcraft-3/campaign-completion.md.
"""

from __future__ import annotations

import argparse
import concurrent.futures
import fnmatch
import json
import os
import re
import subprocess
import sys
import shutil
import threading
import time
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # -I leaves the script's folder off sys.path
import oww  # noqa: E402
import wc3_map_audit as audit  # noqa: E402  (mpqtool reads, nested map members, map titles)

ROOT = Path(__file__).resolve().parents[1]
PLANS = Path(__file__).resolve().with_name("wc3_campaign_plans.json")
# (edition, archives tried in order, folder): 1.29 keeps the campaign maps in the Local archives, older installs
# in War3.mpq and Frozen Throne/War3x.mpq.
SOURCES = (
    ("RoC", ("War3.mpq", "War3Local.mpq"), "Maps/Campaign"),
    ("TFT", ("War3x.mpq", "War3xLocal.mpq", "Frozen Throne/War3x.mpq"), "Maps/FrozenThrone/Campaign"),
)
CAMPAIGN_RE = re.compile(r"^(Prologue|Human|Undead|Orc|NightElf)(X?)", re.I)
NEXT_RE = re.compile(r'\b(?:SetNextLevelBJ|ChangeLevel)\s*\(\s*"([^"]+)"', re.I)
RECT_RE = re.compile(r"set\s+(gg_rct_\w+)\s*=\s*Rect\(\s*([-\d.]+)\s*,\s*([-\d.]+)\s*,\s*([-\d.]+)\s*,\s*([-\d.]+)\s*\)")
FIELD_RE = re.compile(r"(\w+)=(\S*)")
MENU_RE = re.compile(r"^CL_Disconnect: Game ended\.")  # SESSION_MENU: the campaign's end returns to the menu
REMOVED_RE = re.compile(r"^WC3: player (\d+) removed: victory")  # RemovePlayer, even when the menu follows at once
PLAYER_NEUTRAL = 12  # PLAYER_NEUTRAL_AGGRESSIVE and above are no player's army: creeps, critters, shops
SKIP_CINEMATIC_AFTER = 2.0  # simulation seconds a cinematic plays before the driver presses Escape
SKIP_CINEMATIC_EVERY = 6.0  # simulation seconds between Escapes while the same cinematic goes on
CMD_TIMEOUT = 30.0  # wall seconds the game gets to take a command file; it reads one every frame
ARMY_MAX = 24  # units the driver orders at once: enough to clear a base quickly, few enough for one command file
LIVE: set[Game] = set()  # running games, stopped by main on every way out (the workers' finally may not run)
STOPPING = threading.Event()  # set by main on Ctrl-C/SIGTERM: workers start no further mission
ZONE_RE = re.compile(r"_\d+$")  # OrcX01_02: a zone of OrcX01, entered through SaveAndChangeLevel


class Blocked(Exception):
    """A plan step found the mission broken (a chapter lost what the previous one handed over)."""


def zone_of(path: str) -> str:
    """The mission a map belongs to: OrcX01_03 and OrcX01 are both OrcX01."""
    return ZONE_RE.sub("", Path(path.replace("\\", "/")).stem).lower()


def mission_campaign(filename: str) -> str:
    """Prologue, Human ... NightElf for Reign of Chaos, HumanX ... OrcX for The Frozen Throne; credits stand alone."""
    match = CAMPAIGN_RE.match(filename)
    return (match.group(1) + match.group(2).upper()) if match else Path(filename).stem


def campaign_order(names: list[str], edges: dict[str, str]) -> list[str]:
    """A campaign's maps in play order: from each map no other map leads to, follow its next level; maps that no
    chain reaches (zones entered by SaveAndChangeLevel, secret maps) keep their name order at the end."""
    lower = {name.lower(): name for name in names}
    targets = {lower[Path(n).name.lower()] for n in edges.values() if Path(n).name.lower() in lower}
    order: list[str] = []
    for start in sorted(names, key=str.casefold):
        if start in targets:
            continue
        name: str | None = start
        while name and name not in order:
            order.append(name)
            following = edges.get(name)
            name = lower.get(Path(following.replace("\\", "/")).name.lower()) if following else None
    return order + [name for name in sorted(names, key=str.casefold) if name not in order]


def next_level(script: str) -> str:
    """The map the mission's own script names as the next level, '' when none (the campaign's end, a zone map)."""
    found = NEXT_RE.findall(script)
    return found[0].replace("\\\\", "\\").replace("\\", "/") if found else ""  # a JASS literal escapes \ as \\


def parse_rects(script: str) -> dict[str, tuple[float, float, float, float]]:
    return {name: tuple(float(v) for v in values) for name, *values in RECT_RE.findall(script)}


def parse_wts(text: str) -> dict[str, str]:
    """war3map.wts: `STRING n`, then the text between braces; keyed by n without leading zeros, as TRIGSTR_066
    names string 66."""
    return {str(int(n)): body.strip() for n, body in
            re.findall(r"STRING\s+(\d+)[^{]*\{\r?\n(.*?)\r?\n\}", text, re.S)}


def parse_fields(line: str) -> dict[str, str]:
    return dict(FIELD_RE.findall(line))


def plain_text(text: str) -> str:
    """A button's label without colour codes (|cAARRGGBB ... |r, either case) or hotkey marks."""
    return re.sub(r"\|c[0-9a-f]{8}|\|r|&", "", text, flags=re.I).strip()


@dataclass
class Unit:
    number: int
    code: str
    player: int
    rel: str
    kind: str
    x: float
    y: float
    hidden: bool
    inv: bool
    items: tuple[str, ...] = ()  # carried items' rawcodes, slot order


def parse_roster(lines: list[str]) -> list[Unit]:
    units = []
    for line in lines:
        parts = line.split()
        if len(parts) < 3 or parts[0] != "ROSTER":
            continue
        f = parse_fields(line)
        units.append(Unit(int(parts[1]), parts[2], int(f.get("player", "0")), f.get("rel", ""), f.get("kind", ""),
                          float(f.get("x", "0")), float(f.get("y", "0")), f.get("hidden") == "1", f.get("inv") == "1",
                          tuple(code for code in f.get("items", "").split(",") if code)))
    return units


def pick_target(units: list[Unit], step: dict[str, Any], skip: set[int]) -> list[Unit]:
    """The enemy units a destroy step still has to kill, structures or units as it asks, or the destructables of its
    rawcodes (a prison gate)."""
    kind = step.get("kind", "structures")
    players = set(step.get("players", []))
    codes = set(step.get("rawcodes", []))
    found = []
    for unit in units:
        if unit.hidden or unit.inv or unit.number in skip:
            continue
        if kind == "destructables":
            if unit.kind == "destructable" and unit.code in codes:
                found.append(unit)
            continue
        if unit.rel != "enemy":
            continue
        if players and unit.player not in players:
            continue
        if not players and unit.player >= PLAYER_NEUTRAL:
            continue
        if codes and unit.code not in codes:
            continue
        if kind == "structures" and unit.kind != "structure":
            continue
        if kind == "units" and unit.kind == "structure":
            continue
        found.append(unit)
    return found


def nearest(units: list[Unit], x: float, y: float) -> Unit:
    return min(units, key=lambda u: (u.x - x) ** 2 + (u.y - y) ** 2)


class Game:
    """One running game: its merged output kept line by line, and the com_cmdfile channel into it."""

    def __init__(self, cmd: list[str], env: dict[str, str], log_path: Path, cmdfile: Path):
        self.cmdfile = cmdfile
        cmdfile.parent.mkdir(parents=True, exist_ok=True)
        cmdfile.unlink(missing_ok=True)
        self.lines: list[str] = []
        self.lock = threading.Lock()
        self.log = open(log_path, "w", encoding="utf-8", newline="\n", buffering=1)  # readable while it runs
        self.log.write(" ".join(cmd) + "\n")
        self.proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                                     encoding="utf-8", errors="replace", env=env,
                                     start_new_session=os.name != "nt")
        self.reader = threading.Thread(target=self._read, daemon=True)
        self.reader.start()
        LIVE.add(self)

    def _read(self) -> None:
        assert self.proc.stdout
        for line in self.proc.stdout:
            line = line.rstrip("\n")
            with self.lock:
                self.lines.append(line)
            self.log.write(line + "\n")

    def alive(self) -> bool:
        return self.proc.poll() is None

    def mark(self) -> int:
        with self.lock:
            return len(self.lines)

    def since(self, mark: int) -> list[str]:
        with self.lock:
            return self.lines[mark:]

    def send(self, *commands: str) -> bool:
        """Hands the game one command file and waits until it has taken it (the game deletes it)."""
        tmp = self.cmdfile.with_suffix(".tmp")
        tmp.write_text("\n".join(commands) + "\n", encoding="utf-8", newline="\n")
        os.replace(tmp, self.cmdfile)
        deadline = time.monotonic() + CMD_TIMEOUT
        while self.cmdfile.exists():
            if not self.alive() or time.monotonic() > deadline:
                self.cmdfile.unlink(missing_ok=True)
                return False
            time.sleep(0.01)
        return True

    def query(self, command: str, done: str, timeout: float = 10.0) -> list[str] | None:
        """Sends one command and returns the lines it printed up to and including the first that starts with
        `done`; None when no such line came (no map running: loading, the menu, a dead process)."""
        mark = self.mark()
        if not self.send(command):
            return None
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            lines = self.since(mark)
            for index, line in enumerate(lines):
                if line.startswith(done):
                    return lines[:index + 1]
            if not self.alive():
                return None
            time.sleep(0.02)
        return None

    def status(self) -> tuple[dict[str, str], list[tuple[str, str, str]]] | None:
        mark = self.mark()
        lines = self.query("status", "STATUS ", timeout=3.0)
        if not lines:
            return None
        status = parse_fields(lines[-1])
        time.sleep(0.05)  # the DIALOG lines follow the STATUS line from the same command
        after = self.since(mark)
        after = after[after.index(lines[-1]) + 1:] if lines[-1] in after else []
        dialogs = []
        for line in after:
            parts = line.split(" ", 3)
            if parts[0] == "DIALOG" and len(parts) == 4:
                dialogs.append((parts[1], parts[2], parts[3]))
        return status, dialogs

    def quests(self) -> list[str]:
        """The quest log as 'done|open required|optional title' lines; `quest list` has no end line of its own,
        so a status follows it in the same command file."""
        mark = self.mark()
        if not self.send("quest list", "status"):
            return []
        deadline = time.monotonic() + 3.0
        while time.monotonic() < deadline and not any(line.startswith("STATUS ") for line in self.since(mark)):
            time.sleep(0.02)
        found = []
        for line in self.since(mark):
            if line.startswith("WC3: quest ") and " title=" in line:
                f = parse_fields(line.split(" title=")[0])
                found.append(f"{'done' if f.get('completed') == '1' else 'open'} "
                             f"{'required' if f.get('required') == '1' else 'optional'} "
                             f"{plain_text(line.split(' title=', 1)[1])}")
        return found

    def roster(self, rel: str) -> list[Unit]:
        lines = self.query(f"roster {rel}", "ROSTER_END", timeout=5.0) or []
        return parse_roster(lines)

    def stop(self) -> None:
        LIVE.discard(self)
        oww.stop_child(self.proc)
        self.reader.join(timeout=5)
        self.log.close()
        self.cmdfile.unlink(missing_ok=True)


@dataclass
class Run:
    """What one mission's run did, for the report."""
    mission: str
    title: str = ""
    result: str = "blocker"
    detail: str = ""
    ending: str = ""  # "own": the mission's own victory; "win": the scripted win after the plan fell short
    fallback: str = ""  # why the plan fell short when the scripted win was used
    sim: float = 0.0
    wall: float = 0.0
    next_map: str = ""
    cinematics_skipped: int = 0
    dialogs: list[str] = field(default_factory=list)
    quests: list[str] = field(default_factory=list)  # the quest log at the victory (Game.quests)
    zones: list[str] = field(default_factory=list)  # zone maps entered through SaveAndChangeLevel, in order
    attacks: int = 0
    direct_kills: int = 0
    steps_done: int = 0
    steps: int = 0
    log: str = ""


class Driver:
    """Plays one mission: status every tick, then whatever the moment needs (Escape, a dialog, the score screen,
    the plan's next order)."""

    def __init__(self, game: Game, run: Run, plan: dict[str, Any], rects: dict[str, tuple], args: argparse.Namespace):
        self.game, self.run, self.args, self.rects = game, run, args, rects
        self.steps = plan.get("steps") or [{"destroy": "structures"}, {"destroy": "units"}]
        self.patience = float(plan.get("patience", args.patience))
        self.idle_limit = float(plan.get("idle_limit", args.idle_limit))
        self.strings: dict[str, str] = {}  # the map's war3map.wts, for TRIGSTR_ quest titles
        self.run.steps = len(self.steps)
        self.step = 0
        self.step_started = 0.0
        self.cine_since: float | None = None
        self.cine_escape = -1e9
        self.victory_at: float | None = None
        self.win_at = 0.0  # simulation time the scripted win was sent
        self.assigned: dict[int, float] = {}  # goto: -1 -> simulation time the move was last ordered
        self.attacks: dict[int, tuple[int, float]] = {}  # target entity -> (attacker, simulation time ordered)
        self.unkillable: set[int] = set()
        self.clicked: set[str] = set()
        self.map = ""
        self.last_t = 0.0
        self.cheats_at = -1e9
        self.no_answer_since: float | None = None
        self.answered = 0  # output line count at the last answered status
        self.player = "0"  # the local player's number, from status

    def finish(self, result: str, detail: str) -> bool:
        self.run.result, self.run.detail = result, detail
        return True

    def give_up(self, reason: str) -> bool:
        """The plan cannot reach the mission's own victory: with --scripted-win the `win` cheat ends it instead (the
        map's Victory Cheat trigger runs its own victory actions, as retail's cheat does), so the hand-over to the
        next mission is still checked; without, or a second time, the reason is the blocker."""
        if not self.args.scripted_win or self.run.fallback or self.victory_at is not None:
            return self.finish("blocker", reason)
        self.run.fallback, self.win_at = reason, self.last_t
        self.game.send("win")
        return False

    def tick(self) -> bool:
        """One look at the game and one answer; True when the run is over."""
        mark = self.game.mark()  # before the command: what the game prints right after its answer counts as well
        answer = self.game.status()
        if answer is None:
            return self.no_answer()
        status, dialogs = answer
        self.removed(self.game.since(self.answered))  # a victory and ChangeLevel in one frame: credits, interludes
        self.player = status.get("player", self.player)  # after: the next map may seat the player elsewhere
        self.no_answer_since, self.answered = None, mark
        t = float(status.get("t", "0"))
        self.last_t = self.run.sim = max(self.run.sim, t)
        current = status.get("map", "").replace("\\", "/")
        if not self.map:
            self.map = current
        elif current.lower() != self.map.lower() and zone_of(current) == zone_of(self.map) and self.victory_at is None:
            # SaveAndChangeLevel between the zones of one mission (OrcX01 and OrcX01_02 ...): still the mission
            self.run.zones.append(Path(current).name)
            self.map, self.step_started, self.cheats_at = current, t, -1e9
            self.assigned.clear()
            self.attacks.clear()
            return False
        elif current.lower() != self.map.lower():
            self.run.next_map = current
            expected = self.run.next_map.lower().endswith(Path(self.args.expect_next).name.lower()) \
                if self.args.expect_next else True
            if self.victory_at is None:
                return self.finish("blocker", f"map changed to {current} without a victory")
            return self.finish("finished", f"victory; next map {current} loaded" +
                               ("" if expected else f" (the script names {self.args.expect_next})"))
        result = int(status.get("result", "-1"))
        if result == 1:
            return self.finish("blocker", f"defeat at {t:.0f} s during step {self.step + 1}: {self.describe()}")
        if result == 0 and self.victory_at is None:
            self.victory_at = t
            self.run.ending = "win" if self.run.fallback else "own"
            self.run.quests = [re.sub(r"TRIGSTR_0*(\d+)", lambda m: self.strings.get(m.group(1), m.group(0)), q)
                               for q in self.game.quests()]
        if self.run.fallback and self.victory_at is None and t - self.win_at > self.args.victory_wait:
            return self.finish("blocker", f"the scripted win at {self.win_at:.0f} s did not end the mission "
                                          f"(plan fell short: {self.run.fallback})")
        if status.get("score") == "1":
            self.game.send("scorescreen_continue")
            return False
        if dialogs:
            self.answer(dialogs, result)
            return False
        if status.get("ui") == "cinematic":
            self.cine_since = t if self.cine_since is None else self.cine_since
            if t - self.cine_since >= SKIP_CINEMATIC_AFTER and t - self.cine_escape >= SKIP_CINEMATIC_EVERY:
                self.game.send("cinematic stop")
                self.cine_escape = t
                self.run.cinematics_skipped += 1
            return False
        self.cine_since = None
        if self.victory_at is not None:
            if t - self.victory_at > self.args.victory_wait:
                return self.finish("blocker", f"victory at {self.victory_at:.0f} s but the game did not move on")
            return False
        if status.get("control") != "1":
            return False
        if self.step >= len(self.steps):
            if t - self.step_started > self.idle_limit and not self.run.fallback:
                return self.give_up(f"plan done at {self.step_started:.0f} s, no victory after "
                                    f"{self.idle_limit:.0f} s more")
            return False
        if t - self.cheats_at >= 10.0:  # new units need god too, and a script's FogEnable(true) undoes fog off
            self.game.send("fog off", "god all on", "instant kill on")
            self.cheats_at = t
        if self.advance(t):
            self.step += 1
            self.run.steps_done = self.step
            self.step_started = t
            self.assigned.clear()
            self.attacks.clear()
        return False

    def removed(self, lines: list[str]) -> None:
        """The game's own line for this player's victory: a credits map or an interlude wins and leaves in one frame,
        before any look could see result=0."""
        if self.victory_at is None and any((m := REMOVED_RE.match(line)) and m.group(1) == self.player
                                           for line in lines):
            self.victory_at, self.run.ending = self.last_t, "win" if self.run.fallback else "own"

    def no_answer(self) -> bool:
        if not self.game.alive():
            code = self.game.proc.returncode
            if self.victory_at is not None and code == 0:
                return self.finish("finished", "victory; the game ended")
            return self.finish("blocker", f"game exited with code {code}" + crash_hint(self.game.since(0)))
        self.no_answer_since = self.no_answer_since or time.monotonic()
        if time.monotonic() - self.no_answer_since <= self.args.menu_wait:
            return False  # loading the next map, or a long frame
        lines = self.game.since(self.answered)
        self.removed(lines)
        if self.victory_at is not None and any(MENU_RE.search(line) for line in lines):
            return self.finish("finished", "victory; the campaign returned to the menu")
        return self.finish("blocker", f"the game stopped answering at {self.last_t:.0f} s" +
                           (" after the victory" if self.victory_at is not None else ""))

    def answer(self, dialogs: list[tuple[str, str, str]], result: int) -> None:
        """Victory dialogs get Continue; any other script dialog its first button that is no quit."""
        choice = None
        for dialog, button, text in dialogs:
            plain = plain_text(text).lower()
            if result == 0 and "continue" in plain:
                choice = (dialog, button, text)
                break
            if choice is None and "quit" not in plain:
                choice = (dialog, button, text)
        choice = choice or dialogs[0]
        key = f"{choice[0]}/{choice[1]}"
        if key in self.clicked:
            return
        self.clicked.add(key)
        self.run.dialogs.append(plain_text(choice[2]))
        self.game.send(f"jassdialog {choice[0]} {choice[1]}")

    def describe(self) -> str:
        if self.step >= len(self.steps):
            return "plan done"
        return json.dumps(self.steps[self.step], sort_keys=True)

    def army(self) -> list[Unit]:
        """The player's visible Heroes first, then its other units: what the plan orders around."""
        own = [u for u in self.game.roster("own") if not u.hidden and u.kind != "structure"]
        return sorted(own, key=lambda u: u.kind != "hero")[:ARMY_MAX]

    def advance(self, t: float) -> bool:
        """Works on the current step; True when it is done."""
        step = self.steps[self.step]
        if "wait" in step:
            return t - self.step_started >= float(step["wait"])
        if "command" in step:
            commands = step["command"] if isinstance(step["command"], list) else [step["command"]]
            self.game.send(*commands)
            return True
        if "goto" in step:
            return self.goto(step, t)
        if "destroy" in step:
            return self.destroy({**step, "kind": step["destroy"]}, t)
        if "give" in step:
            return self.give(step, t)
        if "expect" in step:
            return self.expect(step, t)
        raise SystemExit(f"{self.run.mission}: unknown plan step {step}")

    def carrier(self, code: str, hidden: bool = False) -> Unit | None:
        """The first unit of a rawcode, any owner, shown unless `hidden`: the stash a chapter fills (it must be
        shown to be selected) or the next one restores (only its items count)."""
        return next((u for u in self.game.roster("") if u.code == code and (hidden or not u.hidden)), None)

    def give(self, step: dict[str, Any], t: float) -> bool:
        """Puts items into a unit through the `give item` cheat, which takes the normal pickup path; waits while
        the unit is not shown yet (Rexxar's stash appears after the Meet Thrall scene)."""
        unit = self.carrier(step["give"])
        if not unit and t - self.step_started > float(step.get("timeout", 300)):
            raise TimeoutError(f"no shown {step['give']} to give items to in {step.get('timeout', 300)} s")
        if not unit:
            return False
        self.game.send(f"select {unit.number}", *[f"give item {code}" for code in step["items"]])
        return True

    def expect(self, step: dict[str, Any], t: float) -> bool:
        """A unit must carry these items, as a chapter that restores them from the game cache should; when it does
        not within the step's timeout, that is the mission's blocker, not something a scripted win may cover."""
        unit = self.carrier(step["expect"], hidden=True)
        held = list(unit.items) if unit else []
        if unit and all(held.count(code) >= step["items"].count(code) for code in step["items"]):
            return True
        if t - self.step_started > float(step.get("timeout", 120)):
            found = f"{step['expect']} carries {','.join(held) or 'nothing'}" if unit else f"no {step['expect']}"
            raise Blocked(f"{found}; expected {','.join(step['items'])}")
        return False

    def goto(self, step: dict[str, Any], t: float) -> bool:
        if "rect" in step:
            box = self.rects.get(step["rect"])
            if not box:
                raise SystemExit(f"{self.run.mission}: no {step['rect']} in the map script")
        else:
            x, y, r = float(step["x"]), float(step["y"]), float(step.get("radius", 200))
            box = (x - r, y - r, x + r, y + r)
        army = self.army()
        # `unit`: only that rawcode counts, for a region event that wants one Hero (Rexxar, not his pet)
        inside = [u for u in army if box[0] <= u.x <= box[2] and box[1] <= u.y <= box[3] and
                  step.get("unit", u.code) == u.code]
        if inside and (step.get("all") is not True or len(inside) == len(army)):
            return True
        if army and t - self.assigned.get(-1, -1e9) >= 10.0:  # the order again, in case a script stopped it
            cx, cy = (box[0] + box[2]) / 2, (box[1] + box[3]) / 2
            self.game.send("select " + " ".join(str(u.number) for u in army[:12]), f"smartpoint {cx:.0f} {cy:.0f}")
            self.assigned[-1] = t
        if t - self.step_started > float(step.get("timeout", 600)):
            raise TimeoutError(f"goto {step} not reached in {step.get('timeout', 600)} s")
        return False

    def destroy(self, step: dict[str, Any], t: float) -> bool:
        """Every unit of the army attacks its own nearest target; a target still standing after `patience`
        simulated seconds (out of reach, on an island, behind a gate) is killed directly and counted."""
        gates = step["kind"] == "destructables"  # `unit kill` takes units only: a gate is attacked or skipped
        rel = "destructable " + " ".join(step.get("rawcodes", [])) if gates else "enemy"
        targets = pick_target(self.game.roster(rel), step, self.unkillable)
        if not targets:
            return True
        alive = {u.number for u in targets}
        commands: list[str] = []
        for number, (_, at) in list(self.attacks.items()):
            if number not in alive:
                del self.attacks[number]
            elif t - at > step.get("patience", self.patience):
                if step.get("direct", not gates):
                    commands.append(f"unit kill {number}")  # never select-then-kill: see unit kill N
                    self.run.direct_kills += 1
                self.unkillable.add(number)
                del self.attacks[number]
        army = self.army()
        busy = {unit for unit, _ in self.attacks.values()}
        free = [u for u in army if u.number not in busy]
        open_targets = [u for u in targets if u.number not in self.attacks and u.number not in self.unkillable]
        if not army and not self.attacks and not gates:
            for unit in open_targets[:20]:  # nobody to send: the player has no units left to order
                commands.append(f"unit kill {unit.number}")
                self.run.direct_kills += 1
                self.unkillable.add(unit.number)
        for unit in free:
            if not open_targets:
                break
            target = nearest(open_targets, unit.x, unit.y)
            open_targets.remove(target)
            commands += [f"select {unit.number}", f"smart {target.number}"]
            self.attacks[target.number] = (unit.number, t)
            self.run.attacks += 1
        if commands:
            self.game.send(*commands)
        return False


def crash_hint(lines: list[str]) -> str:
    for line in reversed(lines[-200:]):
        if re.search(r"signal|segmentation|assert|fatal|JASS runtime error", line, re.I):
            return f" ({line.strip()[:160]})"
    return ""


def game_command(args: argparse.Namespace, mission: dict[str, str], cmdfile: Path) -> list[str]:
    return [
        str(args.binary), "-data", str(args.data),
        *(["-tft"] if mission["edition"] == "TFT" else []),
        "+set", "vid_hidden", "1", "+set", "cl_camera_edge_scroll", "0", "+set", "sv_cheats", "1",
        "+set", "com_fast_forward", "1", "+set", "game_port", str(mission["port"]),
        "+set", "wc3_campaign_difficulty", str(args.difficulty), "+set", "com_cmdfile", str(cmdfile),
        *[word for pair in args.set for word in ("+set", *pair.split("=", 1))],
        "+map", mission["path"], "+com_frame_limit", str(int(args.sim_limit * 10) + 3000),
    ]


def play(mission: dict[str, str], plan: dict[str, Any], home: Path, args: argparse.Namespace) -> Run:
    run = Run(mission["filename"], title=mission.get("title", ""))
    logs = args.output_dir / "logs"
    logs.mkdir(parents=True, exist_ok=True)
    log_path = logs / f"{Path(mission['filename']).stem}.log"
    run.log = str(log_path)
    env = oww.tool_env()
    env["XDG_DATA_HOME"] = env["APPDATA"] = str(home)
    cmdfile = args.output_dir / "cmd" / f"{Path(mission['filename']).stem}.cmd"
    started = time.monotonic()
    game = Game(game_command(args, mission, cmdfile), env, log_path, cmdfile)
    sub = argparse.Namespace(**vars(args), expect_next=mission.get("next", ""))
    driver = Driver(game, run, plan, mission.get("rects", {}), sub)
    driver.strings = mission.get("strings", {})
    try:
        reached = False
        while time.monotonic() - started < args.timeout and not STOPPING.is_set():
            if not reached:
                if not game.alive():
                    driver.finish("blocker", f"game exited with code {game.proc.returncode} before the map ran"
                                  + crash_hint(game.since(0)))
                    break
                if game.status() is None:
                    time.sleep(1.0)
                    continue
                reached = True
                game.send("fog off", "god all on", "instant kill on")
            try:
                if driver.tick():
                    break
            except TimeoutError as error:
                reason, driver.step = f"{error} (step {driver.step + 1})", len(driver.steps)  # the plan is over
                if driver.give_up(reason):
                    break
            except Blocked as error:
                driver.finish("blocker", f"{error} (step {driver.step + 1})")
                break
            if driver.last_t > args.sim_limit and not run.fallback:
                if driver.give_up(f"no end after {args.sim_limit:.0f} simulated seconds; at step "
                                  f"{driver.step + 1}: {driver.describe()}"):
                    break
            time.sleep(args.tick)
        else:
            driver.finish("blocker", f"wall timeout {args.timeout:.0f} s at {driver.last_t:.0f} simulated s; step "
                          f"{driver.step + 1}: {driver.describe()}")
    finally:
        game.stop()
    run.wall = time.monotonic() - started
    return run


def enumerate_missions(data: Path, mpqtool: Path) -> list[dict[str, str]]:
    """Every campaign map of both editions from the first archive of each that holds the campaign folder."""
    missions = []
    for edition, archives, folder in SOURCES:
        for name in archives:
            archive = data / name
            if not archive.is_file():
                continue
            try:
                listing = audit.run_mpqtool(mpqtool, archive, "ls", folder).decode(errors="replace")
            except RuntimeError:
                continue
            names = [line.strip().replace("\\", "/").rstrip("/") for line in listing.splitlines()]
            names = [n for n in names if n.lower().endswith((".w3m", ".w3x"))]
            if names:
                missions += [{"archive": str(archive), "edition": edition, "filename": n, "path": f"{folder}/{n}"}
                             for n in names]
                break
    return missions


def annotate(missions: list[dict[str, Any]], mpqtool: Path) -> None:
    """Adds each map's title, next level and rects from its own files."""
    for mission in missions:
        try:
            script = audit.read_map_member(mission, mpqtool, "war3map.j").decode(errors="replace")
        except RuntimeError:
            script = audit.read_map_member(mission, mpqtool, "scripts\\war3map.j").decode(errors="replace")
        mission["next"] = next_level(script)
        mission["rects"] = parse_rects(script)
        try:
            mission["strings"] = parse_wts(audit.read_map_member(mission, mpqtool, "war3map.wts").decode("utf-8", "replace"))
        except RuntimeError:
            mission["strings"] = {}  # a map without a string table writes its texts into the script
        try:
            mission["title"] = audit.map_name(mission, mpqtool)
        except (RuntimeError, ValueError):
            mission["title"] = Path(mission["filename"]).stem


def chains(missions: list[dict[str, Any]], patterns: list[str]) -> list[list[dict[str, Any]]]:
    """The selected missions grouped by campaign, each group in play order. Zone maps are left out: they are played
    inside their mission's run (zone_rows)."""
    groups: dict[str, list[dict[str, Any]]] = {}
    for mission in missions:
        if not ZONE_RE.search(Path(mission["filename"]).stem):
            groups.setdefault(mission_campaign(mission["filename"]), []).append(mission)
    result = []
    for name, group in groups.items():
        by_name = {m["filename"]: m for m in group}
        order = campaign_order(list(by_name), {m["filename"]: m["next"] for m in group if m["next"]})
        chosen = [by_name[n] for n in order
                  if not patterns or any(fnmatch.fnmatch(n.lower(), p.lower()) for p in patterns)]
        if chosen:
            result.append(chosen)
    return result


def zone_rows(missions: list[dict[str, Any]], runs: list[Run]) -> list[Run]:
    """One report row per zone map of a mission that ran: whether the driver entered it during that run."""
    rows = []
    for mission in missions:
        name = mission["filename"]
        parent = next((r for r in runs if zone_of(r.mission) == zone_of(name)), None)
        if ZONE_RE.search(Path(name).stem) and parent:
            entered = any(z.lower() == name.lower() for z in parent.zones)
            rows.append(Run(name, mission.get("title", ""), "zone",
                            f"zone of {parent.mission}: " + ("entered" if entered else "not entered by the driver")))
    return rows


def outcome(run: Run) -> str:
    """finished, finished (scripted win) or blocker: what the report's Result column says."""
    return "finished (scripted win)" if run.result == "finished" and run.ending == "win" else run.result


def render_markdown(runs: list[Run]) -> str:
    done = sum(r.result == "finished" for r in runs)
    own = sum(r.result == "finished" and r.ending == "own" for r in runs)
    missions = sum(r.result != "zone" for r in runs)
    lines = [f"# Campaign completion: {done} of {missions} missions finished, {own} by their own victory", "",
             "| Mission | Map | Result | Simulated | Detail |", "| --- | --- | --- | --- | --- |"]
    for r in runs:
        notes = [f"plan fell short: {r.fallback}"] if r.fallback and r.result == "finished" else []
        if r.direct_kills:
            notes.append(f"{r.direct_kills} direct kills")
        if r.cinematics_skipped:
            notes.append(f"{r.cinematics_skipped} cinematic skips")
        if r.dialogs:
            notes.append("dialogs: " + ", ".join(r.dialogs))
        if r.zones:
            notes.append("zones: " + ", ".join(Path(z).stem for z in r.zones))
        if r.quests:
            closed = sum(q.startswith("done") for q in r.quests)
            notes.append(f"quests done {closed}/{len(r.quests)}" +
                         "".join(f", open: {q.split(' ', 2)[2]}" for q in r.quests if q.startswith("open")))
        detail = r.detail + (f" ({'; '.join(notes)})" if notes else "")
        lines.append(f"| {r.title or r.mission} | `{r.mission}` | {outcome(r)} | {r.sim / 60:.1f} min | "
                     f"{detail.replace('|', '/')} |")
    return "\n".join(lines) + "\n"


def run_chain(chain: list[dict[str, Any]], plans: dict[str, Any], args: argparse.Namespace, port: int) -> list[Run]:
    runs = []
    # The campaign's home stays after the run (its Campaigns.w3v is what a hand-over failure is read from); a new
    # run starts it empty.
    home = args.output_dir / "home" / Path(chain[0]["filename"]).stem
    shutil.rmtree(home, ignore_errors=True)
    home.mkdir(parents=True)
    for mission in chain:
        if STOPPING.is_set():
            break
        mission["port"] = str(port)
        run = play(mission, plans.get(mission["filename"], {}), home, args)
        print(f"{run.mission}: {outcome(run)} - {run.detail} [{run.sim / 60:.1f} sim min, {run.wall:.0f} s]",
              flush=True)
        runs.append(run)
    return runs


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--data", type=Path, default=None, help="Warcraft III folder (default: $WC3DATA/.wc3data)")
    parser.add_argument("--binary", type=Path, default=oww.BINARY)
    parser.add_argument("--mpqtool", type=Path, default=ROOT / "build" / "bin" / f"mpqtool{oww.EXE}")
    parser.add_argument("--map", action="append", default=[], help="mission filename glob (repeatable)")
    parser.add_argument("--plans", type=Path, default=PLANS)
    parser.add_argument("--jobs", type=int, default=1, help="campaigns played at once (at most 2)")
    parser.add_argument("--difficulty", type=int, default=1, help="0 Easy, 1 Normal, 2 Hard")
    parser.add_argument("--timeout", type=float, default=1800.0, help="wall seconds per mission")
    parser.add_argument("--sim-limit", type=float, default=5400.0, help="simulated seconds per mission")
    parser.add_argument("--idle-limit", type=float, default=300.0,
                        help="simulated seconds to wait for the victory once the plan is done")
    parser.add_argument("--victory-wait", type=float, default=300.0,
                        help="simulated seconds from the victory to the next map")
    parser.add_argument("--menu-wait", type=float, default=60.0,
                        help="wall seconds without a map after a victory that count as the menu")
    parser.add_argument("--no-scripted-win", dest="scripted_win", action="store_false",
                        help="a plan that falls short is the blocker, instead of ending the mission with `win`")
    parser.add_argument("--patience", type=float, default=45.0,
                        help="simulated seconds an attack may take before the target is killed directly")
    parser.add_argument("--tick", type=float, default=0.25, help="wall seconds between looks at the game")
    parser.add_argument("--output-dir", type=Path, default=ROOT / "build" / "wc3-campaign-complete")
    parser.add_argument("--port-base", type=int, default=28500)
    parser.add_argument("--set", action="append", default=[], metavar="CVAR=VALUE",
                        help="a cvar for every game, e.g. wc3_game_result_debug=1 (repeatable)")
    args = parser.parse_args(argv)
    oww.stop_on_signals()
    args.data = args.data or oww.data_dir()
    args.output_dir = args.output_dir.resolve()  # the game resolves com_cmdfile against its own folder
    args.jobs = max(1, min(args.jobs, 2))
    for tool in (args.binary, args.mpqtool):
        if not tool.is_file():
            raise SystemExit(f"{tool} is not built: tools/oww.py build")
    plans = json.loads(args.plans.read_text(encoding="utf-8")) if args.plans.is_file() else {}
    missions = enumerate_missions(args.data, args.mpqtool)
    if not missions:
        raise SystemExit(f"no campaign maps in {args.data}")
    annotate(missions, args.mpqtool)
    groups = chains(missions, args.map)
    args.output_dir.mkdir(parents=True, exist_ok=True)
    runs: list[Run] = []
    pool = concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs)
    try:
        futures = [pool.submit(run_chain, chain, plans, args, args.port_base + i) for i, chain in enumerate(groups)]
        for future in futures:
            runs += future.result()
    finally:
        STOPPING.set()
        for game in list(LIVE):
            oww.stop_child(game.proc)
        pool.shutdown(wait=False, cancel_futures=True)
    runs += zone_rows(missions, runs)
    (args.output_dir / "report.json").write_text(json.dumps([vars(r) for r in runs], indent=2) + "\n",
                                                 encoding="utf-8", newline="\n")
    (args.output_dir / "report.md").write_text(render_markdown(runs), encoding="utf-8", newline="\n")
    played = [r for r in runs if r.result != "zone"]
    done = sum(r.result == "finished" for r in played)
    print(f"{done}/{len(played)} missions finished; report {args.output_dir / 'report.md'}")
    return 0 if done == len(played) else 1


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""tools/oww.py match MAP A B: two computers against each other, without a window, and how often each wins
(docs/games/warcraft-3/match-runner.md, #2139).

  tools/oww.py match "Maps/FrozenThrone/(2)EchoIsles.w3x" human orc --games 10
  tools/oww.py match "Maps/(2)PlunderIsle.w3m" undead:insane undead:normal --minutes 40
  tools/oww.py match MAP human human --import "Scripts/human.ai=build/mine/human.ai"

Plays the release build (build/release/bin, `tools/oww.py build release`) as a dedicated server with
-com_fast_forward, several games at once, each in a user folder of its own. The two sides are computer slots of a
lobby game. Each game has a seed of its own (`wc3_seed`), which start locations and dice follow, and every other seed
swaps the slots: `--seed N --games 1` plays one game again. A side wins as in any melee game, when the other has no
building left. A game nobody has won after --minutes is undecided, and the total score says who was ahead.
tools/parity/match_watch.j, added to a private copy of the map, writes down each side's economy every minute.

Prints a line per game, the wins of each side and how likely such a result is between equal sides, and keeps everything
in build/match/<name>/: results.json and each game's log. Exits 1 when a game crashed or ran out of wall time.
"""
from __future__ import annotations

import json
import math
import os
import re
import shutil
import subprocess
import time
from pathlib import Path

import oww
import oww_parity
from oww_tick import RELEASE_BINARY

RACES = {"random": 0, "human": 1, "orc": 2, "undead": 3, "elf": 4}  # playerRace_t
LEVELS = {"easy": 0, "normal": 1, "insane": 2, "hard": 3, "master": 4}  # wc3AiDifficulty_t
COMPUTER = 2  # lobbySlotType_t, a computer slot
OPTIONS = 0x648  # lobby options of a new Custom Game in 1.29.2: default visibility, locked teams, speed
TICKS_A_MINUTE = 600  # server frames of 100 ms, which +com_frame_limit counts
WATCH = Path(__file__).resolve().parent / "parity" / "match_watch.j"
ROW = re.compile(r'"MATCH (.*?)"')
MINUTE = re.compile(r"minute (\d+) player (\d+) (.*)")
END = re.compile(r"end (\d+) player (\d+) (victory|defeat)")


def side(text: str) -> dict:
    """"undead:normal" as a lobby slot's race and level; the level is insane without one."""
    race, _, level = text.partition(":")
    if race not in RACES or (level or "insane") not in LEVELS:
        raise ValueError(f"{text!r}: need RACE[:LEVEL], one of {' '.join(RACES)} and {' '.join(LEVELS)}")
    return {"name": f"{race}:{level or 'insane'}", "race": RACES[race], "level": LEVELS[level or "insane"]}


def lobby(map_path: str, sides: list[dict], order: list[int]) -> str:
    """The console commands that open the lobby, seat the sides (slot n gets sides[order[n]]) and start the game."""
    lines = [f'lobby_start_local "{map_path}"', f"lobby_config {len(order)} {len(order)} Match", f"lobby_options {OPTIONS:#x}"]
    for slot, which in enumerate(order):
        lines.append(f"lobby_slot {slot} 1 {slot} {COMPUTER} {sides[which]['race']} {slot} {slot} {sides[which]['level']} "
                     f"100 {'AB'[which]}")
    return "\n".join([*lines, f'map "{map_path}"']) + "\n"


def report(text: str, order: list[int]) -> dict:
    """What match.txt says of one game: the winner ("A", "B" or None), the second it ended, each side's minutes."""
    minutes, winner, ended = {"A": [], "B": []}, None, None
    for row in ROW.findall(text):
        if m := MINUTE.fullmatch(row):
            words = m[3].split()
            minutes["AB"[order[int(m[2])]]].append({"minute": int(m[1]), **dict(zip(words[::2], map(int, words[1::2])))})
        elif m := END.fullmatch(row):
            slot = int(m[2])
            winner, ended = "AB"[order[slot if m[3] == "victory" else 1 - slot]], int(m[1])
    return {"winner": winner, "seconds": ended, "minutes": minutes}


def ahead(game: dict) -> str:
    """Who led by total score at the last minute written, for a game nobody won."""
    last = [game["minutes"][s][-1]["score"] if game["minutes"][s] else 0 for s in "AB"]
    return f"{'A' if last[0] > last[1] else 'B' if last[1] > last[0] else 'nobody'} ahead {last[0]}:{last[1]}"


def chance(wins: int, losses: int) -> float:
    """The sign test: how often two equal sides give a result at least this uneven."""
    n, k = wins + losses, max(wins, losses)
    return min(1.0, 2 * sum(math.comb(n, i) for i in range(k, n + 1)) / 2 ** n) if n else 1.0


class Game:
    """One dedicated server and its scratch folder."""

    def __init__(self, number: int, setup: dict):
        self.number, self.setup, self.seed = number, setup, setup["seed"] + number - 1
        self.order = [1, 0] if self.seed % 2 else [0, 1]
        self.home = setup["out"] / f"home-{number}"
        self.log = setup["out"] / f"game-{number}.log"
        shutil.rmtree(self.home, ignore_errors=True)
        maps = self.home / "warcraft-3" / "Maps"
        maps.mkdir(parents=True)
        shutil.copy(setup["target"], maps)
        path = f"Maps/{setup['target'].name}"
        (self.home / "start.cfg").write_text(lobby(path, setup["sides"], self.order), encoding="utf-8", newline="\n")
        env = {**oww.tool_env(), "XDG_DATA_HOME": str(self.home), "APPDATA": str(self.home), "RECOMPLAUNCHER_DATA": ""}
        # A dedicated server loads +map before the lobby opens, and that load goes back to Test Map's one seed unless
        # wc3_test_fixedseed is 0: eight games of eight seeds were two games.
        argv = [setup["binary"], "-data", setup["data"], "-tft", "+set", "dedicated", "1", "-com_fast_forward",
                "+set", "wc3_seed", self.seed, "+set", "wc3_test_fixedseed", "0",
                "+set", "com_cmdfile", self.home / "commands.cfg",
                "+exec", self.home / "start.cfg", "+map", path, "+com_frame_limit", int(setup["minutes"] * TICKS_A_MINUTE)]
        self.started = time.monotonic()
        with open(self.log, "wb") as out:
            self.proc = subprocess.Popen([str(a) for a in argv], stdout=out, stderr=subprocess.STDOUT, env=env,
                                         cwd=self.home, start_new_session=os.name != "nt")

    def watched(self) -> str:
        try:
            return (self.home / "warcraft-3" / "CustomMapData" / "match.txt").read_text(encoding="utf-8")
        except OSError:  # not there before the first minute, and on Windows not while the game writes it
            return ""

    def poll(self) -> dict | None:
        """The game's result once its server has ended. A decided game is told to quit."""
        seconds = time.monotonic() - self.started
        if self.proc.poll() is None:
            if seconds > self.setup["timeout"]:
                oww.stop_child(self.proc)
            elif '"MATCH end' in self.watched():
                pending = self.home / "quit.tmp"
                pending.write_text("quit\n", encoding="utf-8", newline="\n")
                pending.replace(self.home / "commands.cfg")
            return None
        result = {"game": self.number, "seed": self.seed, "slots": ["AB"[i] for i in self.order],
                  "exit": self.proc.returncode, "wall": round(seconds, 1), "log": str(self.log),
                  **report(self.watched(), self.order)}
        shutil.rmtree(self.home, ignore_errors=True)
        return result


def line(game: dict) -> str:
    head = f"game {game['game']} (seed {game['seed']}, {game['slots'][0]} in slot 0): "
    if game["exit"]:
        return head + f"exit {game['exit']} in minute {len(game['minutes']['A']) + 1}, see " \
                      f"{oww.display_path(Path(game['log']))}"
    if game["winner"]:
        return head + f"{game['winner']} wins after {game['seconds'] // 60}:{game['seconds'] % 60:02d}"
    return head + f"undecided, {ahead(game)}"


def play(setup: dict, games: int, jobs: int) -> list[dict]:
    running, results, numbers = [], [], iter(range(1, games + 1))
    try:
        while True:
            while len(running) < jobs and (n := next(numbers, None)):
                running.append(Game(n, setup))
            if not running:
                return sorted(results, key=lambda r: r["game"])
            time.sleep(0.5)
            for game in list(running):
                if result := game.poll():
                    running.remove(game)
                    results.append(result)
                    print(line(result), flush=True)
    finally:
        for game in running:
            oww.stop_child(game.proc)


def summary(sides: list[dict], games: list[dict]) -> str:
    won = [sum(g["winner"] == s and not g["exit"] for g in games) for s in "AB"]
    broken = sum(1 for g in games if g["exit"])
    text = f"A {sides[0]['name']} {won[0]}, B {sides[1]['name']} {won[1]}, undecided {len(games) - sum(won) - broken}"
    text += f", broken {broken}" if broken else ""
    return f"{text}, of {len(games)}; equal sides differ this much in {chance(*won):.0%} of such series"


def run(args) -> int:
    sides = [side(args.a), side(args.b)]
    if args.games < 1 or args.minutes <= 0:
        raise ValueError("need at least one game and some minutes")
    binary = oww.BINARY if args.debug else RELEASE_BINARY
    if not binary.exists():
        raise ValueError(f"{binary} is not built: tools/oww.py {'build' if args.debug else 'build release'}")
    data = oww.data_dir().resolve()
    stock = (data / args.map).resolve()
    if not stock.is_file() or stock.suffix.lower() not in (".w3m", ".w3x"):
        raise ValueError(f"{args.map}: no map of the data folder, nor a file")
    name = args.name or "-".join([re.sub(r"[^A-Za-z0-9]+", "-", stock.stem).strip("-"),
                                  *(s["name"].replace(":", "-") for s in sides)])
    out = oww.ROOT / "build" / "match" / name
    shutil.rmtree(out, ignore_errors=True)
    out.mkdir(parents=True)
    target = oww_parity.prepare(out, data, stock, WATCH.read_text(encoding="utf-8"), oww_parity.import_specs(args.imports),
                                melee=True)
    setup = dict(binary=binary, data=data, target=target, sides=sides, out=out, minutes=args.minutes, timeout=args.timeout,
                 seed=int(time.time()) if args.seed is None else args.seed)
    games = play(setup, args.games, args.jobs or max(1, (os.cpu_count() or 2) // 2))
    results = out / "results.json"
    results.write_text(json.dumps({"map": args.map, "sides": [s["name"] for s in sides], "minutes": args.minutes,
                                   "imports": args.imports, "games": games}, indent=1) + "\n", encoding="utf-8", newline="\n")
    print(summary(sides, games), "", oww.display_path(results))
    return int(any(g["exit"] for g in games))

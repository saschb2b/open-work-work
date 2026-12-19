#!/usr/bin/env python3
"""One input script for both engines (docs/running-the-game.md#input-scripts):

  tools/oww.py shot START --do "wait 2; console greedisgood 500; click 640 400; shot a"
  tools/oww.py retail MAP --do "wait 30; console greedisgood 500; click 640 400; shot a"

A script is statements split by `;` or line breaks; `#` starts a comment that runs to the end of its line. Times are
seconds (`wait 1.5`) or frames with an `f` (`wait 90f`), at 60 frames a second on both engines. Coordinates are pixels
of the picture `shot` takes: the window of `oww.py shot --size` (1920x1080 unless given), the screen of
`oww.py retail --size` (1024x768 unless given), top left 0 0. Give both runs the same size for one scene on both.

Our engine runs the script as console commands (frame-exact): the input steps are the scripted-input commands of
client/cl_editor_input.c (ed_click, ed_key, ed_type, ...), which the game registers under OWW_UI_TEST=1. Each input
step takes a frame of its own (a click two), on top of the waits. Steps that need the game's answer (uiwait, uiclick,
waitlog, mark) cut the script into batches; the run sends each through com_cmdfile once the game has `echo`ed the end
of the one before. Retail runs the same verbs as XTest input on its own Xvfb (tools/oww_clicks.py), inside
`tools/oww.py retail`, and takes its shots with ffmpeg; its waits count wall-clock time from the game's start, so the
first wait there covers the map's loading (about 20 s), where our engine starts the script once the start is shown.
"""

from __future__ import annotations

from dataclasses import dataclass
import os
from pathlib import Path
import re
import subprocess
import threading
import time

FPS = 60                  # frames a second: `oww.py shot` caps the game at it (com_maxfps), retail waits convert by it
DRAG_STEPS = 4            # pointer moves between a drag's press and release; a box select needs motion in between
MARK = "OWW_INPUT"        # the line the game echoes at the end of each batch
START_S = 180             # seconds a start (a map's loading, a menu) may take before the script's first batch has run
QUIT_S = 10.0             # seconds the game may take to quit after the script's last batch; it takes a frame or two
POLL_S = 0.05             # seconds between looks at the game's log
UIWAIT_S = 20             # seconds uiwait waits by default
UICLICK_S = 10            # seconds uiclick tries again while a screen transition refuses input (half a second each)
SHOT_NAME = re.compile(r"[A-Za-z0-9_.-]+")
OURS, RETAIL = "ours", "retail"
# key name -> (SDL's name, ed_key takes it; X's keysym name, XTest presses it). Letters and digits are their own.
KEYS = {"escape": ("Escape", "Escape"), "return": ("Return", "Return"), "enter": ("Return", "Return"),
        "tab": ("Tab", "Tab"), "space": ("Space", "space"), "backspace": ("Backspace", "BackSpace"),
        "delete": ("Delete", "Delete"), "insert": ("Insert", "Insert"), "home": ("Home", "Home"),
        "end": ("End", "End"), "pageup": ("PageUp", "Prior"), "pagedown": ("PageDown", "Next"),
        "up": ("Up", "Up"), "down": ("Down", "Down"), "left": ("Left", "Left"), "right": ("Right", "Right"),
        **{f"f{n}": (f"F{n}", f"F{n}") for n in range(1, 13)},
        # The number pad. Its digits need NumLock, which starts off on both: `key numlock` first.
        **{f"kp{n}": (f"Keypad {n}", f"KP_{n}") for n in range(10)}, "numlock": ("Numlock", "Num_Lock"),
        **{c: (c, c) for c in "abcdefghijklmnopqrstuvwxyz0123456789"}}
MODS = {"ctrl": "Control_L", "shift": "Shift_L", "alt": "Alt_L"}
# verb -> (arguments, engines, help). Arguments: int ints, wait one time, key one combination, name one shot name,
# text the rest of the statement, uiwait a frame name and optional seconds, waitlog seconds and a regex.
VERBS = {
    "wait": ("time", (OURS, RETAIL), "wait S | wait Nf: seconds, or frames at 60 a second"),
    "click": (2, (OURS, RETAIL), "click X Y: left click"),
    "rclick": (2, (OURS, RETAIL), "rclick X Y: right click (an order in the game)"),
    "dclick": (2, (OURS, RETAIL), "dclick X Y: double click"),
    "move": (2, (OURS, RETAIL), "move X Y: the pointer there, no click"),
    "drag": (4, (OURS, RETAIL), "drag X1 Y1 X2 Y2: left button held from one point to the other (box select)"),
    "key": ("key", (OURS, RETAIL), "key K: one key or combination: Escape, Return, F9, a, ctrl+a, shift+Tab"),
    "type": ("text", (OURS, RETAIL), "type TEXT: text into the focused field"),
    "console": ("text", (OURS, RETAIL), "console TEXT: a chat line, as a player types it (cheats: greedisgood 500)"),
    "shot": ("name", (OURS, RETAIL), "shot NAME: the frame as NAME.jpg (ours) or NAME.png (retail)"),
    "cmd": ("text", (OURS,), "cmd TEXT: an engine console command (ours only)"),
    "uiclick": ("name", (OURS,), "uiclick FRAME: click a menu frame by name; fails unless the game answers ok"),
    "uiwait": ("uiwait", (OURS,), "uiwait FRAME [S]: until the frame is visible, enabled, interactive and hit"),
    "mark": (0, (OURS,), "mark: waitlog looks only at log lines after this"),
    "waitlog": ("waitlog", (OURS,), "waitlog S REGEX: until a log line after the last mark matches"),
}


class ScriptError(ValueError):
    """A statement the script cannot run: names its line and why."""


@dataclass
class Step:
    line: int    # the statement's line in the script, from 1
    text: str    # the statement as written, for messages
    verb: str
    args: tuple


def frames(token: str) -> int:
    """`1.5` seconds or `90f` frames, as frames; at least one."""
    try:
        n = int(token[:-1]) if token.endswith("f") else round(float(token) * FPS)
    except ValueError:
        raise ValueError(f"{token} is no time (seconds like 1.5, or frames like 90f)")
    if n < 1:
        raise ValueError(f"{token} is under one frame")
    return n


def combo(token: str) -> tuple[list[str], str]:
    """ctrl+shift+a as (["ctrl", "shift"], "a"), each checked against MODS and KEYS."""
    *mods, key = token.lower().split("+")
    bad = [m for m in mods if m not in MODS] + ([key] if key not in KEYS else [])
    if bad or not key:
        raise ValueError(f"{token}: {', '.join(bad) or 'no key'} unknown; keys: {', '.join(KEYS)}; "
                         f"modifiers: {', '.join(MODS)}")
    return mods, key


def parse_step(line: int, text: str, engine: str) -> Step:
    verb, _, rest = text.partition(" ")
    rest = rest.strip()
    if verb not in VERBS:
        raise ScriptError(f"line {line}: {text}: no verb {verb}; verbs: {', '.join(VERBS)}")
    spec, engines, usage = VERBS[verb]
    if engine not in engines:
        raise ScriptError(f"line {line}: {text}: {verb} runs on our engine only")
    words = rest.split()
    try:
        if isinstance(spec, int):
            if len(words) != spec or not all(w.isdigit() for w in words):
                raise ValueError("wrong arguments")
            args = tuple(int(w) for w in words)
        elif spec in ("time", "key", "name"):
            if len(words) != 1:
                raise ValueError("wrong arguments")
            if spec == "name" and not SHOT_NAME.fullmatch(words[0]):
                raise ValueError(f"{words[0]} is no name (letters, digits, _ . -)")
            args = (frames(words[0]),) if spec == "time" else (combo(words[0]),) if spec == "key" else (words[0],)
        elif spec == "text":
            if not rest or '"' in rest:
                raise ValueError("no text" if not rest else 'the text holds a "')
            args = (rest,)
        elif spec == "uiwait":
            if len(words) not in (1, 2):
                raise ValueError("wrong arguments")
            args = (words[0], float(words[1]) if len(words) == 2 else UIWAIT_S)
        else:  # waitlog
            seconds, _, regex = rest.partition(" ")
            args = (float(seconds), re.compile(regex.strip()))
            if not regex.strip():
                raise ValueError("no regex")
    except (ValueError, re.error) as err:
        raise ScriptError(f"line {line}: {text}: {err} (usage: {usage})")
    return Step(line, text, verb, args)


def parse(script: str, engine: str) -> list[Step]:
    """The script's steps for one engine; ScriptError for the first statement that cannot run there."""
    steps, names = [], set()
    for n, line in enumerate(script.splitlines(), 1):
        for part in line.split(";"):
            text = " ".join(part.split())
            if text.startswith("#"):
                break
            if text:
                steps.append(parse_step(n, text, engine))
                if steps[-1].verb == "shot" and steps[-1].args[0] in names:
                    raise ScriptError(f"line {n}: {text}: a second shot named {steps[-1].args[0]}")
                names.add(steps[-1].args[0] if steps[-1].verb == "shot" else None)
    return steps


def read_script(do: str = "", do_file: str = "") -> str:
    """--do, then --do-file's text: `retail MAP --do "wait 25" --do-file scene.txt` covers retail's load first."""
    return "\n".join(part for part in (do, Path(do_file).read_text(encoding="utf-8") if do_file else "") if part)


# Our engine ------------------------------------------------------------------------------------------------------

ASKS = ("uiclick", "uiwait", "mark", "waitlog")  # steps that need the game's answer


def console_lines(step: Step) -> list[str]:
    """What one step is as console commands of our engine."""
    v, a = step.verb, step.args
    if v == "wait":
        return [f"wait {a[0]}"]
    if v in ("click", "rclick"):
        return [f"ed_click {a[0]} {a[1]} {'left' if v == 'click' else 'right'}"]
    if v == "dclick":
        return [f"ed_dblclick {a[0]} {a[1]} left"]
    if v == "move":
        return [f"ed_move {a[0]} {a[1]}"]
    if v == "drag":
        x1, y1, x2, y2 = a
        path = [f"ed_move {x1 + (x2 - x1) * i // DRAG_STEPS} {y1 + (y2 - y1) * i // DRAG_STEPS}"
                for i in range(1, DRAG_STEPS + 1)]
        return [f"ed_move {x1} {y1}", "ed_press left", *path, "ed_release left"]
    if v == "key":
        mods, key = a[0]
        return ["ed_key " + "+".join([*mods, KEYS[key][0]])]
    if v == "type":
        return [f'ed_type "{a[0]}"']
    if v == "console":
        return [f"say {a[0]}"]
    if v == "shot":
        return ["screenshot", "wait 1"]  # the next drawn frame; a second screenshot in that frame would replace it
    return [a[0]]  # cmd


def plan(steps: list[Step]) -> list:
    """Batches of console lines (lists) between the steps that need the game's answer (Steps)."""
    out: list = [[]]
    for step in steps:
        if step.verb in ASKS:
            out += [step, []]
        else:
            out[-1] += console_lines(step)
    return out


def bounds(steps: list[Step]) -> tuple[int, float]:
    """+com_frame_limit and the wall-clock timeout of a run: its waits and input frames, the start, the asks' time."""
    waited = sum(s.args[0] for s in steps if s.verb == "wait") + 3 * len(steps)
    asked = sum(s.args[1] if s.verb == "uiwait" else s.args[0] if s.verb == "waitlog" else
                UICLICK_S if s.verb == "uiclick" else 0 for s in steps)
    seconds = START_S + asked + waited / FPS
    return waited + int(seconds * FPS), 2 * seconds + 60


def ready(lines: list[str], name: str) -> bool:
    """A frame named exactly NAME is visible, enabled, interactive and hit at its centre, the checks `click` makes;
    only the fields before text="..." count, so a label cannot fake them."""
    for line in lines:
        if line.startswith("UIFRAME "):
            fields = dict(w.split("=", 1) for w in line.split(' text="')[0].split()[1:] if "=" in w)
            if fields.get("name") == name and all(fields.get(k) == "1" for k in ("visible", "enabled", "interactive",
                                                                                  "hit")):
                return True
    return False


class Game:
    """Our engine started with the script's first batch, fed the next ones through com_cmdfile."""

    def __init__(self, cmd: list[str], cwd: Path, env: dict, log: Path, first: list[str]):
        self.cwd, self.log, self.sent = cwd, log, 0
        self.cmdfile = cwd / "input.cmd"
        batch = cwd / "input-0.cfg"
        batch.write_text("\n".join([*first, f"echo {MARK} 0"]) + "\n", encoding="utf-8", newline="\n")
        self.sink = open(log, "w", encoding="utf-8")
        self.proc = subprocess.Popen([*cmd, "+set", "com_cmdfile", str(self.cmdfile), "+exec", str(batch)], cwd=cwd,
                                     env=env, stdin=subprocess.DEVNULL, stdout=self.sink, stderr=subprocess.STDOUT,
                                     start_new_session=os.name != "nt")

    def text(self) -> str:
        return self.log.read_text(encoding="utf-8", errors="replace")

    def send(self, lines: list[str]) -> None:
        """A batch through com_cmdfile, written under another name and renamed in, so it is never read half-written;
        the game deleted the one before when it read it."""
        self.sent += 1
        tmp = self.cmdfile.with_suffix(".tmp")
        tmp.write_text("\n".join([*lines, f"echo {MARK} {self.sent}"]) + "\n", encoding="utf-8", newline="\n")
        os.replace(tmp, self.cmdfile)

    def answer(self, deadline: float) -> list[str]:
        """The log lines of the last batch sent, once the game echoed its end."""
        mark = re.compile(rf"^{MARK} {self.sent}$", re.M)
        while time.monotonic() < deadline:
            text = self.text()
            found = mark.search(text)
            if found:
                before = re.search(rf"^{MARK} {self.sent - 1}$", text, re.M) if self.sent else None
                return text[before.end() if before else 0:found.start()].splitlines()
            if self.proc.poll() is not None:
                raise ScriptError(f"the game ended (exit {self.proc.returncode})")
            time.sleep(POLL_S)
        raise ScriptError("the game did not get there in time")

    def close(self) -> None:
        import oww
        oww.stop_child(self.proc)
        self.sink.close()


def ask(game: Game, step: Step, marked: list[int], deadline: float) -> None:
    """One step that needs the game's answer; ScriptError when it fails."""
    v, a = step.verb, step.args
    if v == "mark":
        marked[0] = len(game.text())
    elif v == "waitlog":
        until = min(deadline, time.monotonic() + a[0])
        while not any(a[1].search(line) for line in game.text()[marked[0]:].splitlines()):
            if time.monotonic() > until:
                raise ScriptError(f"no log line matching {a[1].pattern} after {a[0]:g}s")
            time.sleep(POLL_S * 5)
    elif v == "uiclick":
        until = min(deadline, time.monotonic() + UICLICK_S)
        while True:
            game.send([f"click {a[0]}"])
            lines = game.answer(deadline)
            if any('Unknown command "click' in line for line in lines):
                raise ScriptError("the game has no click command: it needs OWW_UI_TEST=1")
            said = [line for line in lines if line.startswith("UICLICK")]
            if any(line.startswith("UICLICK ok") for line in said):
                return
            # A screen still sliding in refuses input (menu_uidump.c): that answer is "not yet", the others "no".
            if not said or "reason=input-refused" not in said[0] or time.monotonic() > until:
                raise ScriptError(said[0] if said else "the game gave no UICLICK answer")
            time.sleep(POLL_S * 5)
    else:  # uiwait
        until = min(deadline, time.monotonic() + a[1])
        while True:
            game.send([f"uidump {a[0]}"])
            if ready(game.answer(deadline), a[0]):
                return
            if time.monotonic() > until:
                raise ScriptError(f"{a[0]} not visible, enabled, interactive and hit after {a[1]:g}s")
            time.sleep(POLL_S * 5)


def run_ours(steps: list[Step], cmd: list[str], cwd: Path, env: dict, log: Path) -> tuple[list[Path], str, int]:
    """Runs the script on our engine (cmd starts the game at its START, without +com_frame_limit) and names the
    shots. Answers the shots, the first failure ("" when none) and the game's exit status."""
    limit, timeout = bounds(steps)
    batches = plan(steps)
    deadline = time.monotonic() + timeout
    game = Game([*cmd, "+com_frame_limit", str(limit)], cwd, env, log, batches[0])
    error, marked = "", [0]
    try:
        game.answer(time.monotonic() + START_S + timeout / 2)
        for item in batches[1:]:
            if isinstance(item, Step):
                try:
                    ask(game, item, marked, deadline)
                except ScriptError as err:
                    raise ScriptError(f"line {item.line}: {item.text}: {err}")
            elif item:
                game.send(item)
                game.answer(deadline)
        game.send(["wait 2", "quit"])
        game.proc.wait(max(1.0, min(QUIT_S, deadline - time.monotonic())))
    except ScriptError as err:
        error = str(err)
    except subprocess.TimeoutExpired:  # an editor before #1781 had no quit: say so, not only that it timed out
        error = ("the program has no quit command (Unknown command \"quit\"; a --base build before #1781?)"
                 if 'Unknown command "quit"' in game.text() else "the game did not quit after the script")
    finally:
        game.close()
    names = [s.args[0] for s in steps if s.verb == "shot"]
    written = sorted((cwd / "screenshots").glob("shot*.jpg"))
    shots = []
    for name, path in zip(names, written):
        shots.append(path.rename(cwd / f"{name}.jpg"))
    if not error and len(written) != len(names):
        error = f"the script asked for {len(names)} shots, the game wrote {len(written)}"
    return shots, error, game.proc.returncode


def shot(script: str, cmd: list[str], out: Path, env: dict, label: str) -> tuple[Path | None, str]:
    """`tools/oww.py shot START --do SCRIPT`: answers the last shot and the lines to read (every shot's path)."""
    import oww
    try:
        steps = parse(script, OURS)
        if not any(s.verb == "shot" for s in steps):
            raise ScriptError("the script takes no shot; end it with `shot NAME`")
    except ScriptError as err:
        return None, f"shot --do: {err}"
    started = time.time()
    shots, error, code = run_ours(steps, cmd, out, {**env, "OWW_UI_TEST": "1"}, out / "log.txt")
    log = (out / "log.txt").read_text(encoding="utf-8", errors="replace").splitlines()
    keep = [line for line in log if oww.LOG_KEEP.search(line) and not oww.NOISE.search(line)][:40]
    head = f"{label}, {len(steps)} steps: exit {code} in {time.time() - started:.0f}s; {len(shots)} shots"
    lines = [head, *(f"shot {p}" for p in shots), *([f"FAILED {error}"] if error else []), f"log {out / 'log.txt'}"]
    return (shots[-1] if shots and not error else None), "\n".join([*lines, *keep])


# Retail -----------------------------------------------------------------------------------------------------------

def run_retail(steps: list[Step], x, display: str, size: str, out: Path, stop: threading.Event,
               shots: list[Path]) -> None:
    """Runs the script as XTest input (x: an oww_clicks.Clicker on the run's display); each shot joins shots."""
    import oww

    def pause(seconds: float) -> None:
        if stop.wait(seconds):
            raise ScriptError("the run stopped")

    def keys(mods: list[str], key: str) -> None:
        for m in mods:
            x.key(MODS[m], True)
        x.key(KEYS[key][1], True)
        x.key(KEYS[key][1], False)
        for m in reversed(mods):
            x.key(MODS[m], False)

    for step in steps:
        v, a = step.verb, step.args
        if v == "wait":
            pause(a[0] / FPS)
        elif v in ("click", "rclick"):
            x.click(1 if v == "click" else 3, a[0], a[1])
        elif v == "dclick":
            x.click(1, a[0], a[1]), x.click(1, a[0], a[1])
        elif v == "move":
            x.move(a[0], a[1])
        elif v == "drag":
            x.move(a[0], a[1]), x.button(1, True)
            for i in range(1, DRAG_STEPS + 1):
                pause(1 / FPS * 3)
                x.move(a[0] + (a[2] - a[0]) * i // DRAG_STEPS, a[1] + (a[3] - a[1]) * i // DRAG_STEPS)
            x.button(1, False)
        elif v == "key":
            keys(*a[0])
        elif v == "type":
            x.type(a[0])
        elif v == "console":  # 1.29.2's chat: Return opens the line, Return sends it
            keys([], "return"), pause(0.3), x.type(a[0]), pause(0.2), keys([], "return")
        elif v == "shot":
            path = out / f"{a[0]}.png"
            out.mkdir(parents=True, exist_ok=True)
            done = oww.run_owned([os.environ.get("OWW_FFMPEG", "ffmpeg"), "-loglevel", "error", "-y", "-f", "x11grab",
                                  "-video_size", size, "-i", display, "-frames:v", "1", str(path)], timeout=30)
            if done.returncode or not path.exists():
                raise ScriptError(f"line {step.line}: {step.text}: ffmpeg wrote no {path}: {done.stderr.strip()}")
            shots.append(path)


class RetailScript:
    """A retail run's script on a thread of its own, polled like the --driver process it stands for (poll(),
    returncode, what); close() stops it at its next wait."""
    what = "script"

    def __init__(self, steps: list[Step], display: str, size: str, out: Path):
        import oww_clicks
        self.x, self.stop = oww_clicks.Clicker(display), threading.Event()
        self.shots: list[Path] = []
        self.error, self.returncode = "", None
        self.thread = threading.Thread(target=self.run, args=(steps, display, size, out), daemon=True)
        self.thread.start()

    def run(self, steps, display, size, out) -> None:
        try:
            run_retail(steps, self.x, display, size, out, self.stop, self.shots)
            code = 0
        except (ScriptError, RuntimeError, OSError, subprocess.TimeoutExpired) as err:
            self.error, code = str(err), 1
        self.returncode = code

    def poll(self):
        return self.returncode

    def close(self) -> None:
        self.stop.set()
        self.thread.join(10)
        self.x.close()

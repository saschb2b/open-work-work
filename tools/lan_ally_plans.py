"""What Ally Plans shows real clients over UDP (docs/games/warcraft-3/ally-plans.md): tools/lan_pair.py --ally-plans.

A 2v2 on (4)LostTemple. The host and Guest1 are allies, Guest2 and a computer are their enemies. One ally makes one plan
after another (POINTERS, PLANS) and the other must be shown each, though nobody turned anything on: only the one who
plans has the options off. It must be shown nothing itself, and neither must the enemy, who has them on all the time.
At the end the one who plans opts out of being seen and in again, while it watches the other's plan. Then the two allies
swap, because the host's own client is on loopback and Guest1's behind UDP.

A client says what it was sent with the console command `peers` (client/cl_peers.c), asked in the frame its screenshot is
taken in, so every picture comes with its numbers. The pictures are <run>/<name>-<NN>-<step>.jpg. In the watcher's the
other's colour must be where its pointer, its ring or its cross is, and nowhere there once it shows none (with Pillow).
"""

from __future__ import annotations

import os
import re
import shutil
import signal
import time
from dataclasses import dataclass, replace
from pathlib import Path

try:
    from PIL import Image
except ImportError:  # the pictures are taken all the same, and the run says that nothing looks at them
    Image = None

# The options as cvars, named here alone: what a machine is shown of its allies, and whether they are shown its plans.
# All are on from the start.
CURSORS, ORDERS, SELECTIONS = {"cl_ally_cursors": "1"}, {"cl_ally_orders": "1"}, {"cl_ally_selections": "1"}
EVERYTHING = CURSORS | ORDERS | SELECTIONS
NOTHING = dict.fromkeys(EVERYTHING, "0")
SHARED, KEPT = {"cl_share_plans": "1"}, {"cl_share_plans": "0"}

STEADY = 10  # pictures in a row in which a plan must look the same, a third of a second
SECTIONS = 10  # a second while there is anything to show: the game's own clock, also on a machine too busy to keep time
REST_SECONDS = 4  # s a pointer rests before it fades; one that aims an order or holds a structure never does
WORLD_NEAR = 400  # world units; a pixel of the minimap is about a hundred of them wide
BUILD_GRID = 64  # world units; a structure in hand is at most this far from the pointer, on each axis
HUES = {0: 0, 1: 159}  # of 256, by player colour: the red and the blue of the two allies; a campaign's player is blue too
PAINT = 20  # pixels of the ally's colour a plan has at least: the minimap's cross has 32, a hand 130 and more
PLACES = ((-3900, -1800), (-4300, 600))  # open ground on (4)LostTemple for each direction, far from every start
FIELD = {  # what the one who plans gets there: rawcodes, and how far from the middle of the picture
    "army": (("hfoo", -60, 60), ("hfoo", 40, 60), ("hfoo", 140, 60)),
    "mage": (("Hamg", -200, 60),),
    "house": (("hhou", -150, 400),),
    "worker": (("hpea", 1400, 0),),  # so far off that an ordered structure stays a plan for the pictures
}


def start_options(name: str, coop: bool) -> dict[str, str]:
    """What an instance is told on its command line: Guest1 plans first, so it has the options off. The others are told
    nothing, as a player who never opened the page; so are two machines on one player."""
    return NOTHING if name == "Guest1" and not coop else {}


def turn(options: dict[str, str]) -> list[str]:
    """The console lines that set these options in a running game."""
    return [f"set {cvar} {value}" for cvar, value in options.items()]


# -- what a client was sent

HEAD = re.compile(r"PEERS frames=(\d+) reports=(\d+) own=(\d),(-?\d+),(-?\d+) pointers=(\d+) ghosts=(\d+) marks=(\d+)\n")
POINTER = re.compile(r"PEER id=(\d+) color=(\d+) alpha=(\d+) use=(\d+) at=(-?\d+),(-?\d+) drawn=(-?\d+),(-?\d+),(\d+) "
                     r"px=(-?\d+),(-?\d+) model=(.*?) icon=(.*?) area=(.*?) radius=(\d+) name=(.*)\n")
GHOST = re.compile(r"PEER_GHOST color=(\d+) alpha=(\d+) at=(-?\d+),(-?\d+) model=(.*)\n")
MARK = re.compile(r"PEER_MARK color=(\d+) entity=(\d+)\n")


@dataclass
class Pointer:
    """Another player's pointer: where the newest sample has it, and where and how strong it is drawn on its way there."""
    id: int
    color: int
    use: int  # 0 plain, 1 aims at a target, 2 holds an item
    at: tuple[int, int]
    drawn: tuple[int, int]
    strength: int  # 0..255
    pixel: tuple[int, int]
    hand: str  # its model, the order's icon and the area's texture, "-" for none
    icon: str
    area: str
    radius: int
    name: str


@dataclass
class Answer:
    """What a client says of itself, and the newest section it was sent."""
    frames: int  # with a section, since the client started
    reports: int  # of its own pointer
    own: tuple[int, int] | None  # where it last reported it, None off the world
    pointers: list[Pointer]
    ghosts: list[tuple[int, int, str]]  # each structure's place and model
    marks: set[int]  # the selected entities


def stem(asset: str) -> str:
    return asset.replace("/", "\\").rsplit("\\", 1)[-1].rsplit(".", 1)[0]


def apart(a: tuple[int, int], b: tuple[int, int]) -> int:
    """The distance on the axis they differ most on."""
    return max(abs(a[0] - b[0]), abs(a[1] - b[1]))


def read_answers(text: str) -> list[Answer]:
    """Every whole answer of `peers` in a log. The last may still be on its way, and another thread's line may stand
    between two of its own."""
    found = []
    for part in re.split(r"(?=PEERS frames=)", text)[1:]:
        head = HEAD.match(part)
        if not head:
            continue
        frames, reports, on, x, y, *counts = (int(n) for n in head.groups())
        pointers = []
        for m in POINTER.finditer(part):
            number, color, _, use, x1, y1, x2, y2, strength, px, py = (int(n) for n in m.groups()[:11])
            pointers.append(Pointer(number, color, use, (x1, y1), (x2, y2), strength, (px, py), stem(m[12]), stem(m[13]),
                                    stem(m[14]), int(m[15]), m[16]))
        ghosts = [(int(m[3]), int(m[4]), stem(m[5])) for m in GHOST.finditer(part)]
        marks = [int(m[2]) for m in MARK.finditer(part)]
        if [len(pointers), len(ghosts), len(marks)] == counts:
            found.append(Answer(frames, reports, (x, y) if on else None, pointers, ghosts, set(marks)))
    return found


def describe(answer: Answer) -> str:
    """What a player sees of the others, in a few words."""
    parts = [f"{p.name}'s pointer at {p.pixel[0]},{p.pixel[1]} px" + (f" with {p.icon}" if p.icon != "-" else "")
             + (f" over {p.radius} units" if p.radius else "") + (" holding an item" if p.use == 2 else "")
             + (f" at {p.strength * 100 // 255} %" if p.strength < 255 else "") for p in answer.pointers]
    parts += [f"{model} at {x},{y}" for x, y, model in answer.ghosts]
    return ", ".join(parts + ([f"{len(answer.marks)} selected"] if answer.marks else [])) or "nothing"


def strength(answer: Answer) -> int:
    """How strong the one other player's pointer is drawn, 0 when there is none."""
    return answer.pointers[0].strength if answer.pointers else 0


def poll(probe, seconds: float):
    """probe()'s first truthy answer within `seconds`, else its last."""
    end = time.monotonic() + seconds
    while not (found := probe()) and time.monotonic() < end:
        time.sleep(0.1)
    return found


def ask(inst, *lines: str, answers: int = 1, each: tuple[str, ...] = ("wait 1",), then: tuple[str, ...] = ()) -> list[Answer]:
    """inst runs `lines` and says `answers` times what it was sent, in each picture unless `each`, which it runs between
    two answers, waits longer; `then` it runs in the last one's picture. Empty when it does not answer."""
    before = len(inst.log())
    inst.command(*lines, *["peers", *each] * (answers - 1), "peers", *then)
    poll(lambda: len(read_answers(inst.log()[before:])) >= answers, 15)
    return read_answers(inst.log()[before:])


def look(inst, target: Path, answers: int = 1) -> list[Answer]:
    """As ask, with a screenshot of the last picture in `target`."""
    if inst.remote:  # its screenshots are on another machine
        inst.screenshot(target.parent, target.stem.removeprefix(inst.name))
        return ask(inst, answers=answers)
    taken = len(inst.shots())
    got = ask(inst, answers=answers, then=("screenshot",))
    # A JPEG ends in these two bytes; the game may still be writing the file.
    if poll(lambda: len(inst.shots()) > taken and inst.shots()[-1].read_bytes()[-2:] == b"\xff\xd9", 10):
        shutil.copy(inst.shots()[-1], target)
    return got


Box = tuple[int, int, int, int]  # left, top, right and bottom in a picture


def around(pixel: tuple[int, int]) -> Box:
    """Where a pointer is drawn that points there. Its name is below."""
    return pixel[0] - 20, pixel[1] - 20, pixel[0] + 28, pixel[1] + 28


def paint(picture: Path, clean: Path, box: Box, hue: int) -> int:
    """How many pixels of the box have that hue, light or dark, and have it not in `clean`, a picture of the same ground."""
    found = []
    for path in (picture, clean):
        with Image.open(path) as image:
            data = image.convert("RGB").crop(box).convert("HSV").tobytes()
        found.append([abs((h - hue + 128) % 256 - 128) <= 11 and s > 150 and v > 100
                      for h, s, v in zip(data[0::3], data[1::3], data[2::3])])
    return sum(now and not before for now, before in zip(*found))


# -- the plans

@dataclass(frozen=True)
class Step:
    """One plan: what the player does, and all that its ally must be shown then."""
    name: str  # of the pictures
    what: str
    does: tuple[str, ...] = ()  # console lines; {army}, {mage}, {house} and {worker} are entity numbers
    pixel: tuple[int, int] | None = None  # the pointer's place in the picture: both look at the same ground
    world: tuple[int, int] | None = None  # or on the map, within WORLD_NEAR
    pointer: bool = True
    hand: bool = True  # a structure in hand stands for the pointer's
    use: int = 0
    icon: str = "-"
    area: str = "-"
    radius: int = 0
    ghosts: int = 0
    marks: str = ""  # whose units are selected: a key of FIELD
    drawn: tuple[Box, ...] = ()  # where else than at its hand the ally's colour is in the picture


ASIDE = "ed_move 640 690"  # the watcher's own pointer, on the HUD, where nobody takes it for the other's
CANCEL = ("ed_key Escape", "wait 3")
SPELL = ("cmd select {mage}", "wait 3", "cmd button AHbz", "ed_move 900 420")
POINTERS = (  # `give unit` selects what it gives, here the worker, whose ring is far outside the picture
    Step("world", "pointer over the world", ("ed_move 900 420",), pixel=(900, 420), marks="worker"),
    Step("minimap", "pointer over the minimap", ("ed_move 254 628",), world=(-82, -175), marks="worker",
         drawn=((242, 616, 266, 640),)),  # its cross
    Step("hud", "pointer nowhere while it is over the HUD", ("ed_move 640 640",), pointer=False, marks="worker"),
)
PLANS = (
    Step("units", "three selected units", ("cmd select {army}", "ed_move 900 420"), pixel=(900, 420), marks="army"),
    Step("structure", "selected structure", ("cmd select {house}", "ed_move 760 180"), pixel=(760, 180), marks="house",
         drawn=((490, 60, 660, 190),)),  # its ring
    Step("attack", "armed Attack", ("cmd select {army}", "wait 3", "cmd button CmdAttack", "ed_move 860 250"),
         pixel=(860, 250), use=1, icon="BTNAttack", marks="army"),
    Step("spell", "armed Blizzard with its area", (*CANCEL, *SPELL), pixel=(900, 420), use=1, icon="BTNBlizzard",
         area="SpellAreaOfEffect", radius=200, marks="mage"),
    Step("cancelled", "pointer once the spell is cancelled", CANCEL, pixel=(900, 420), marks="mage"),
    Step("item", "aimed Wand of Negation", ("cmd inventory 0", "ed_move 760 180"), pixel=(760, 180), use=1,
         icon="BTNWandSkull", area="SpellAreaOfEffect", radius=200, marks="mage"),
    Step("carried", "item, taken off its slot", (*CANCEL, "ed_click 798 605 right", "wait 5", "ed_move 900 420"),
         pixel=(900, 420), use=2, icon="BTNWandSkull", marks="mage"),
    Step("build", "structure in hand", (*CANCEL, "cmd select {worker}", "wait 3", "cmd button AHbu", "wait 5",
                                        "cmd button hbar", "ed_move 700 440"),
         pixel=(700, 440), hand=False, ghosts=1, marks="worker"),
    Step("build-minimap", "structure in hand nowhere while it is over the minimap", ("ed_move 254 628",),  # it is not built there
         pointer=False, marks="worker"),
    Step("queue", "two sites ordered with Shift and a third in hand",  # letting go of Shift empties the hand
         ("ed_keydown shift", "ed_click 600 440", "wait 10", "ed_click 850 440", "wait 10", "ed_move 1040 250"),
         pixel=(1040, 250), hand=False, ghosts=3, marks="worker"),
    Step("sites", "two sites with its hand free again", ("ed_keyup shift", "wait 3", *CANCEL, "ed_move 720 200"),
         pixel=(720, 200), ghosts=2, marks="worker"),
    Step("stopped", "pointer and no site once the worker is stopped", ("cmd button CmdStop",), pixel=(720, 200), marks="worker"),
    Step("chat", "pointer while it types a chat line", ("ed_key Return", "wait 5", "ed_type here", "ed_move 860 250"),
         pixel=(860, 250), marks="worker"),
    Step("menu", "pointer nowhere while its game menu is open", (*CANCEL, "cmd menu"), pointer=False, marks="worker"),
    Step("closed", "pointer with the menu closed again", (*CANCEL, "ed_move 900 420"), pixel=(900, 420), marks="worker"),
)
BLIZZARD = replace(next(step for step in PLANS if step.name == "spell"), does=())  # armed already


class Stage:
    """One direction of the run: `planner` plans with the options off, `watcher` has them on, and so has `enemy`, if any."""

    def __init__(self, run_dir: Path, check, host, planner, watcher, enemy, place: tuple[int, int], number: int = 1):
        self.run_dir, self.check, self.host = run_dir, check, host
        self.planner, self.watcher, self.enemy = planner, watcher, enemy
        self.place, self.number = place, number  # of the next step
        self.units: dict[str, list[int]] = {}
        self.sent = 0.0  # when the planner's last lines went out
        self.seen = 0  # sections the watcher had been sent when it first was shown the last step whole
        self.shown_before = -1  # sections the planner was sent before this direction
        self.mutual = False  # the planner watches too
        self.clean: Path | None = None  # the watcher's picture of the place without the planner's pointer
        self.color = 0  # the planner's, as the watcher sees it

    def give(self, code: str, dx: int, dy: int) -> int:
        """A unit or structure of the planner's, that far from the place; its entity number, 0 for none."""
        said = rf"WC3: spawned unit {code} \(entity (\d+)\) for player "
        done = len(re.findall(said, self.host.log()))
        self.planner.command(f"cmd give unit {code} {self.place[0] + dx} {self.place[1] + dy}")
        poll(lambda: len(re.findall(said, self.host.log())) > done, 15)
        found = re.findall(said, self.host.log())
        return int(found[-1]) if len(found) > done else 0

    def set_up(self) -> bool:
        """The units, one camera for all three with the whole map in sight, and the options off at the one who plans."""
        for inst in (self.planner, self.watcher, self.enemy):
            inst.command("cmd fog off", f"cmd camera move {self.place[0]} {self.place[1]}")
        self.planner.command(*turn(NOTHING), "cmd god all on", "cmd give gold 5000", "cmd give lumber 5000")
        self.watcher.command(ASIDE)
        self.units = {key: [self.give(*unit) for unit in units] for key, units in FIELD.items()}
        shown = ask(self.planner)
        self.shown_before = shown[-1].frames if shown else -1
        return self.check(f"{self.planner.name} has units to plan with", bool(shown) and all(map(all, self.units.values())))

    def picture(self, inst, step: str) -> Path:
        return self.run_dir / f"{inst.name}-{self.number:02d}-{step}.jpg"

    def differs(self, step: Step, got: Answer, own: Answer, strength: bool = True) -> str:
        """The first thing the watcher is shown that is not the step's; "" when all of it is."""
        pairs = [("pointers", len(got.pointers), int(step.pointer))]
        if step.pointer and got.pointers:
            pointer = got.pointers[0]
            pairs += [("name", pointer.name, self.planner.name), ("place", pointer.at, own.own),
                      ("order", pointer.icon, step.icon), ("area", (pointer.area, pointer.radius), (step.area, step.radius)),
                      ("a hand", pointer.hand != "-", step.hand), ("use", pointer.use, step.use)]
            for what, has, wanted, near in (("pixel", pointer.pixel, step.pixel, 2),
                                            ("world point", pointer.at, step.world, WORLD_NEAR)):
                if wanted and apart(has, wanted) > near:
                    pairs.append((what, has, wanted))
            if not step.hand:  # what it holds stands on the building grid
                under = any(apart(pointer.at, (x, y)) <= BUILD_GRID for x, y, _ in got.ghosts)
                pairs.append(("a structure at the pointer", under, True))
            if strength:
                pairs.append(("strength", pointer.strength, 255))
        pairs += [("structures", len(got.ghosts), step.ghosts),
                  ("selected", sorted(got.marks), sorted(self.units.get(step.marks, ())))]
        return next((f"{what}: {has} instead of {wanted}" for what, has, wanted in pairs if has != wanted), "")

    def others(self, step: str) -> None:
        """The planner's and the enemy's screens now: neither was sent a section, unless the planner watches too, and nobody
        asked the enemy for its pointer. Two machines on one player both watch, and no enemy is among them."""
        if not self.enemy:
            return
        mine = look(self.planner, self.picture(self.planner, step))
        theirs = look(self.enemy, self.picture(self.enemy, step))
        ok = bool(mine and theirs) and (theirs[-1].frames, theirs[-1].reports) == (0, 0)
        who = f"{self.enemy.name}, an enemy, is"
        if not self.mutual:
            ok = ok and mine[-1].frames == self.shown_before
            who = f"{self.planner.name}, who has them off, and {self.enemy.name}, an enemy, are"
        seen = "; ".join(f"{inst.name}: {describe(got[-1]) if got else 'no answer'}"
                         for inst, got in ((self.planner, mine), (self.enemy, theirs)))
        self.check(f"   {who} sent nothing" + ("" if ok else f" ({seen})"), ok)

    def tell(self, lines: tuple[str, ...]) -> None:
        """The planner runs `lines`, with its units' numbers in them."""
        numbers = {key: " ".join(map(str, units)) for key, units in self.units.items()}
        self.sent = time.monotonic()
        if lines:
            self.planner.command(*(line.format(**numbers) for line in lines))

    def show(self, step: Step, seconds: float = 8) -> bool:
        """The planner makes the step's plan. The watcher must be shown it, whole and the same in STEADY pictures in a
        row, and nobody else anything."""
        own: list[Answer] = []
        trouble = ""

        def shown() -> bool:
            nonlocal own, trouble
            own, got = ask(self.planner), ask(self.watcher)
            trouble = self.differs(step, got[-1], own[-1]) if own and got else "no answer"
            self.seen = got[-1].frames if got else self.seen
            return not trouble

        self.tell(step.does)
        ask(self.planner)  # it answers once it has done all of it, which can take a busy machine seconds
        poll(shown, seconds)
        after = time.monotonic() - self.sent
        got = look(self.watcher, self.picture(self.watcher, step.name), STEADY)
        if not trouble:  # it can fade meanwhile, so its strength does not count
            wrong = [text for answer in got if (text := self.differs(step, answer, own[-1], strength=False))]
            trouble = f"in {len(wrong)} of the next {len(got)} pictures {wrong[0]}" if wrong else "" if got else "no answer"
        if not trouble:
            self.color = got[-1].pointers[0].color if got[-1].pointers else self.color
            trouble = self.undrawn(step)
        ok = self.check(f"{self.number:02d} {step.name}: {self.watcher.name} is shown {self.planner.name}'s {step.what}"
                        + (f" ({trouble})" if trouble else f", {after:.1f} s after"), not trouble)
        print(f"     {self.watcher.name}: {describe(got[-1]) if got else 'no answer'}", flush=True)
        self.others(step.name)
        self.number += 1
        return ok

    def begin(self, marks: str) -> None:
        """The first step, with the planner's pointer off the ground. What later pictures have in its colour and this one has
        not is its plan."""
        self.clean = self.picture(self.watcher, "clean")
        blind = "that takes Pillow" if not Image else "they are on another machine" if self.watcher.remote else ""
        if blind:
            print(f"     nothing looks at {self.watcher.name}'s pictures: {blind}", flush=True)
        self.show(Step("clean", "selection alone before its pointer is on the ground", (ASIDE,), pointer=False, marks=marks))

    def painted(self, step: str, box: Box) -> int:
        """Pixels of the planner's colour in that box of the watcher's picture of the step, -1 when nothing looks at it."""
        if not Image or self.watcher.remote or not self.clean:
            return -1
        picture = self.picture(self.watcher, step)
        return paint(picture, self.clean, box, HUES[self.color]) if picture.exists() and self.clean.exists() else 0

    def undrawn(self, step: Step) -> str:
        """What the picture lacks of a plan that the watcher's client was sent: an ally's hand, its ring round a structure and
        its cross on the minimap are in its colour. "" when all of it is there."""
        if self.color not in HUES:
            return f"nobody knows the hue of color {self.color}"
        boxes = [*step.drawn, *([around(step.pixel)] if step.pixel and step.pointer and step.hand else [])]
        return next((f"not drawn at {box[0]},{box[1]}" for box in boxes if 0 <= self.painted(step.name, box) < PAINT), "")

    def dark(self) -> bool:
        """Whether the watcher is shown nothing at all now."""
        got = ask(self.watcher)
        return bool(got) and describe(got[-1]) == "nothing"

    def rest(self) -> None:
        """A pointer that rests is full for four seconds and then fades to nothing within one; it only ever grows weaker.
        The picture kept of it is the one in which it is nearest to half."""
        self.show(Step("rest", "pointer at rest", ("ed_move 760 180",), pixel=(760, 180), marks="worker"))
        taken = len(self.watcher.shots())
        got: list[Answer] = []

        def gone() -> bool:
            got.extend(ask(self.watcher, answers=5, each=("screenshot", "wait 3"), then=("screenshot", "wait 3")))
            return bool(got) and not strength(got[-1])

        poll(gone, REST_SECONDS + 10)
        faded, pictures = [strength(answer) for answer in got], self.watcher.shots()[taken:]
        if pictures and any(0 < one < 255 for one in faded):
            nearest = min(range(min(len(pictures), len(faded))), key=lambda n: abs(faded[n] - 128))
            shutil.copy(pictures[nearest], self.picture(self.watcher, "fading"))
        full = max((answer.frames for answer in got if strength(answer) == 255), default=self.seen)
        end = next((answer.frames for answer in got if not strength(answer)), 0)
        held, going = (full - self.seen) / SECTIONS, (end - full) / SECTIONS
        parts = ", ".join(map(str, dict.fromkeys(faded))) or "-"
        self.check(f"{self.number:02d} fading: full for {held:.1f} s at rest, then strength {parts} of 255 within {going:.1f} s",
                   faded == sorted(faded, reverse=True) and len(set(faded)) > 2 and end > 0
                   and abs(held - REST_SECONDS) <= 1 and going <= 1.5)
        self.number += 1

    def glide(self) -> None:
        """A pointer that moves evenly on its player's screen comes in ten samples a second and is drawn on its way
        between them: a new sample finds it short of it, and it moves on in the pictures until it is there. How many that
        takes is up to the machines: a busy one draws hardly one for each sample, and some before its game runs on."""
        self.tell(("ed_move 400 240", "wait 30", *(line for x in range(400, 880, 8) for line in (f"ed_move {x} 240", "wait 1"))))
        got = [answer.pointers[0] for answer in ask(self.watcher, "wait 30", answers=70) if answer.pointers]
        pairs = list(zip(got, got[1:]))
        short = [b.drawn != b.at for a, b in pairs if a.at != b.at]
        moves = [a.drawn != b.drawn for a, b in pairs if a.at == b.at and a.drawn != a.at]
        widest = max((apart(a.pixel, b.pixel) for a, b in pairs), default=0)
        self.check(f"   a moving pointer glides: {sum(short)} of {len(short)} new samples found it on its way, and it moved on "
                   f"in {sum(moves)} of {len(moves)} pictures between them, up to {widest} px a picture, 8 px on its own screen",
                   len(short) > 3 and sum(short) >= 0.8 * len(short) and 2 * sum(moves) >= len(moves))

    def stays(self, what: str) -> None:
        """Past the time a pointer at rest takes to fade, this one is as strong as before."""
        got: list[Answer] = []

        def late() -> bool:
            got[:] = ask(self.watcher)
            return bool(got) and got[-1].frames >= self.seen + (REST_SECONDS + 2) * SECTIONS

        waited = poll(late, 60)  # by the game's own clock, which a busy machine cannot keep up with
        self.check(f"   {what} does not fade: {strength(got[-1]) * 100 // 255 if got else 0} % after {REST_SECONDS + 2} s at rest",
                   bool(waited) and strength(got[-1]) == 255)

    def paused(self) -> bool:
        done = self.host.log().count(" paused=")
        self.host.command("cmd status")
        poll(lambda: self.host.log().count(" paused=") > done, 15)
        return re.findall(r" paused=(\d)", self.host.log())[-1:] == ["1"]

    def pause(self) -> None:
        """Players stop the game to show each other something: there the pointer moves on and never grows old."""
        self.planner.command("cmd menu_pause_game")
        self.check(f"{self.planner.name} paused the game", poll(self.paused, 10))
        self.show(Step("paused", "pointer, moved in the paused game", ("ed_move 860 250",), pixel=(860, 250), marks="worker"))
        self.stays("a pointer in a paused game")
        self.planner.command("cmd menu_resume_game")
        self.check(f"{self.planner.name} resumed it", poll(lambda: not self.paused(), 10))

    def in_the_middle(self) -> None:
        """The watcher turns the options on in the running game while a spell is armed already, and sees it at once. While
        they are off it is sent nothing, whatever the other does. Each of them alone shows its part of the plan alone."""
        self.watcher.command(*turn(NOTHING))
        time.sleep(1)
        off = ask(self.watcher)
        self.tell(SPELL)
        ask(self.planner)  # it has armed it when it answers
        time.sleep(1)
        still = look(self.watcher, self.picture(self.watcher, "off"))
        self.check(f"{self.number:02d} off: {self.watcher.name} turned them off and is sent nothing",
                   bool(off and still) and still[-1].frames == off[-1].frames and describe(still[-1]) == "nothing"
                   and self.painted("off", around(BLIZZARD.pixel)) < 1)
        self.number += 1
        got = ask(self.watcher, *turn(EVERYTHING), answers=30)  # one a picture, thirty a second
        first = next((n for n, answer in enumerate(got) if answer.marks and any(p.icon != "-" for p in answer.pointers)), None)
        self.check(f"   {self.watcher.name} turned them on with a spell armed already, and is shown it within a second "
                   f"({first} pictures)", first is not None)
        self.show(replace(BLIZZARD, name="late", what="Blizzard, armed while the options were off"))
        for box, name, what, part in (
                (CURSORS, "only-cursor", "pointer without its order", {"icon": "-", "area": "-", "radius": 0, "marks": ""}),
                (ORDERS, "only-order", "Blizzard without its selection", {"marks": ""}),
                (SELECTIONS, "only-selection", "selected unit without its pointer", {"pointer": False})):
            self.watcher.command(*turn(NOTHING | box))
            self.show(replace(BLIZZARD, name=name, what=what, **part))
        self.watcher.command(*turn(EVERYTHING))

    def opt_out(self) -> None:
        """In the running game the one who plans opts out of being seen, with the spell still armed and its caster selected,
        and in again. Seeing is another choice: it watches too now, and is shown the other's plan in every picture."""
        back = Stage(self.run_dir, self.check, self.host, self.watcher, self.planner, None, self.place, self.number)
        self.planner.command(*turn(EVERYTHING))
        back.units = {"own": [back.give("hfoo", -350, -150)]}
        attack = Step("back", "armed Attack while it plans itself", ("cmd button CmdAttack", "ed_move 420 200"),
                      pixel=(420, 200), use=1, icon="BTNAttack", marks="own")
        back.show(attack)
        self.number, self.mutual, before = back.number, True, len(self.planner.log())
        self.show(replace(BLIZZARD, name="both", what="Blizzard while it watches as well"))
        self.tell((*turn(KEPT), *("peers", "wait 1") * 30))
        poll(self.dark, 5)
        after = time.monotonic() - self.sent
        got = look(self.watcher, self.picture(self.watcher, "opted-out"), STEADY)
        left = next((text for answer in got if (text := describe(answer)) != "nothing"), "" if got else "no answer")
        if not left and self.painted("opted-out", around(BLIZZARD.pixel)) > 0:
            left = "it is still drawn"
        self.check(f"{self.number:02d} opted-out: {self.watcher.name} is shown nothing any more, {after:.1f} s after "
                   f"{self.planner.name} opted out" + (f" ({left})" if left else ""), not left and after < 3)
        self.others("opted-out")
        self.number += 1
        self.show(replace(BLIZZARD, name="opted-in", what="Blizzard again once it opts in and moves",
                          does=(*turn(SHARED), "ed_move 960 300"), pixel=(960, 300)))
        own, seen = ask(self.watcher), read_answers(self.planner.log()[before:])
        wrong = [text for answer in seen if (text := back.differs(attack, answer, own[-1], strength=False))] if own else ["no answer"]
        self.check(f"   {self.planner.name} was shown {self.watcher.name}'s armed Attack in all {len(seen)} pictures of it"
                   + (f" (not in {len(wrong)}: {wrong[0]})" if wrong else ""), len(seen) > 30 and not wrong)
        self.planner.command(*turn(NOTHING))
        self.watcher.command(*CANCEL, ASIDE)

    def play(self) -> int:
        """Every plan; the number of the next step."""
        if not self.set_up():
            return self.number
        self.begin("worker")
        for step in POINTERS:
            self.show(step)
        self.glide()
        self.rest()
        self.tell(("cmd select {mage}", "wait 3", "cmd give ability AHbz", "cmd give item wneg", "wait 3"))
        for step in PLANS:
            self.show(step)
            if step.name == "attack":
                self.stays("a pointer that aims an order")
        self.pause()
        self.in_the_middle()
        self.opt_out()
        self.tell(CANCEL)
        return self.number

    def aims(self) -> bool | None:
        """Whether the watcher is shown the planner's pointer with an order now; None when it does not answer."""
        got = ask(self.watcher)
        return any(p.icon != "-" for p in got[-1].pointers) if got else None

    def hang(self) -> None:
        """The planner's game hangs with a spell armed (SIGSTOP, which Windows does not have) and tells nothing any more. Its
        order goes within seconds, long before the host gives the client up, and is back when the game runs on. The selection
        stays, as that is the host's to know."""
        if self.planner.kind != "native" or not hasattr(signal, "SIGSTOP"):
            return
        os.kill(self.planner.proc.pid, signal.SIGSTOP)
        self.sent = time.monotonic()
        try:
            gone = poll(lambda: self.aims() is False, 9)
            after = time.monotonic() - self.sent
            got = look(self.watcher, self.picture(self.watcher, "hung"))
        finally:
            os.kill(self.planner.proc.pid, signal.SIGCONT)
        self.check(f"{self.number:02d} hung: {self.planner.name}'s game hangs with a spell armed, and {after:.1f} s later "
                   f"{self.watcher.name} is shown {describe(got[-1]) if got else 'no answer'}",
                   bool(gone and got) and not got[-1].pointers and len(got[-1].marks) == 1)
        self.check(f"   {self.planner.name}'s game runs on and the spell is shown again", bool(poll(self.aims, 8)))
        self.number += 1

    def leave(self, number: int) -> None:
        """The planner's game hangs with a spell armed, runs on and is ended so. Then nothing of it stays on the watcher's
        screen."""
        self.number = number
        self.watcher.command(f"cmd camera move {self.place[0]} {self.place[1]}", *turn(EVERYTHING), ASIDE)
        self.tell(SPELL)
        armed = poll(self.aims, 8)
        self.hang()
        self.planner.command("quit")
        poll(self.dark, 8)
        got = look(self.watcher, self.picture(self.watcher, "left"))
        self.check(f"{self.number:02d} left: {self.planner.name} left with a spell armed and nothing of it stays",
                   bool(armed and got) and describe(got[-1]) == "nothing" and self.painted("left", around(BLIZZARD.pixel)) < 1)


def run(host, ally, enemy, run_dir: Path, check) -> None:
    """Both directions: Guest1 plans and the host, which was told nothing of the options, watches, then the other way
    round. With --keep the game goes on as it is then, otherwise Guest1 hangs for a while and leaves it first."""
    first = Stage(run_dir, check, host, ally, host, enemy, PLACES[0])
    number = first.play()
    ally.command(*turn(EVERYTHING))  # off since its start (start_options)
    number = Stage(run_dir, check, host, host, ally, enemy, PLACES[1], number).play()
    if not host.args.keep:
        first.leave(number)


def run_coop(host, guest, units: dict[str, int], place: tuple[int, int], run_dir: Path, check, number: int = 1) -> int:
    """--coop-campaign: two machines on one player, both with the options on, look at one place. Each is shown the other's
    pointer, order and selection under the other's name. `units` has the one each selects, by its name; returns the
    number of the next step."""
    for inst in (host, guest):
        inst.command(f"cmd camera move {place[0]} {place[1]}", f"cmd select {units[inst.name]}")
    for planner, watcher, pixel in ((guest, host, (860, 250)), (host, guest, (420, 200))):
        stage = Stage(run_dir, check, host, planner, watcher, None, place, number)
        stage.units = {"own": [units[planner.name]]}
        stage.begin("own")
        move = f"ed_move {pixel[0]} {pixel[1]}"
        stage.show(Step("co-op-pointer", "pointer and its selected unit", (move,), pixel=pixel, marks="own"))
        stage.show(Step("co-op-order", "armed Attack", ("cmd button CmdAttack",), pixel=pixel, use=1, icon="BTNAttack",
                        marks="own"))
        stage.tell(CANCEL)
        number = stage.number
    return number


REPLAY_FRAMES = (5, 6)  # common/replay.h: REPLAY_REC_FRAME and REPLAY_REC_KEYFRAME, with the datagram its client was sent
FRAME_HEAD = 13  # bytes before that datagram: svc_frame, the frame's number, its time and its delta base
PEERS_FLAG = 0x1000  # common/game_datagram.h: BZ_GAME_DATAGRAM_PEERS, in the datagram's first two bytes


def check_replay(records, host, ally, enemy, check) -> None:
    """The host's replay is the server's own record of what it sent each client: sections to both allies, who watched one
    after the other, and to the enemy none in the whole game. `records` is lan_pair.replay_records'."""
    frames = {inst.name: [0, 0] for inst in (host, ally, enemy)}  # all of them, and those with a section
    for name, kind, view, data in records:
        if kind in REPLAY_FRAMES and view == 0 and name in frames:
            frames[name][0] += 1
            frames[name][1] += bool(int.from_bytes(data[FRAME_HEAD:FRAME_HEAD + 2], "little") & PEERS_FLAG)
    for inst in (host, ally):
        check(f"the replay: {inst.name} was sent {frames[inst.name][1]} sections in {frames[inst.name][0]} frames",
              0 < frames[inst.name][1] < frames[inst.name][0])
    check(f"the replay: {enemy.name} was sent {frames[enemy.name][1]} sections in {frames[enemy.name][0]} frames",
          frames[enemy.name][0] > 0 and not frames[enemy.name][1])

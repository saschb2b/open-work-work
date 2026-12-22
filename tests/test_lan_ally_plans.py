"""tools/lan_ally_plans.py, the Ally Plans run of tools/lan_pair.py, against made-up clients (no game is run)."""
import argparse
import itertools
import signal
import struct
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import lan_ally_plans as plans  # noqa: E402

# What `peers` prints, as tests/test_net_peers.c (peers_prints_what_the_client_was_sent) has it from the client.
ANSWER = ("PEERS frames=12 reports=3 own=1,320,-240 pointers=2 ghosts=1 marks=2\n"
          "PEER id=5 color=3 alpha=200 use=1 at=1000,-500 drawn=990,-500,180 px=640,405 model=UI\\Cursor\\HumanCursor.mdx "
          "icon=ReplaceableTextures\\CommandButtons\\BTNAttack.blp area=Splats/SpellAreaOfEffect.blp radius=250 name=Jaina P.\n"
          "PEER id=6 color=4 alpha=255 use=0 at=0,0 drawn=0,0,255 px=-1,-1 model=- icon=- area=- radius=0 name=\n"
          "PEER_GHOST color=3 alpha=128 at=128,-64 model=Buildings\\Human\\Farm\\Farm.mdx\n"
          "PEER_MARK color=4 entity=12\n"
          "PEER_MARK color=4 entity=15\n")


class ReadAnswers(unittest.TestCase):
    def test_reads_every_record(self):
        jaina = plans.Pointer(5, 3, 1, (1000, -500), (990, -500), 180, (640, 405), "HumanCursor", "BTNAttack",
                              "SpellAreaOfEffect", 250, "Jaina P.")
        plain = plans.Pointer(6, 4, 0, (0, 0), (0, 0), 255, (-1, -1), "-", "-", "-", 0, "")
        self.assertEqual(plans.read_answers("noise\n" + ANSWER + "noise\n"),
                         [plans.Answer(12, 3, (320, -240), [jaina, plain], [(128, -64, "Farm")], {12, 15})])
        nothing = "PEERS frames=0 reports=0 own=0,0,0 pointers=0 ghosts=0 marks=0\n"
        self.assertEqual(plans.read_answers(nothing + nothing), [plans.Answer(0, 0, None, [], [], set())] * 2)

    def test_an_answer_still_on_its_way_does_not_count(self):
        """The log is read while the game writes it: half an answer would read as an ally that shows less."""
        for end in range(1, len(ANSWER)):
            self.assertEqual(len(plans.read_answers(ANSWER + ANSWER[:end])), 1, ANSWER[:end])

    def test_a_line_of_another_thread_between_them_does_not_hide_a_record(self):
        self.assertEqual(plans.read_answers(ANSWER.replace("\n", "\nSV: another thread's line\n")), plans.read_answers(ANSWER))


class StartOptions(unittest.TestCase):
    def test_only_the_one_who_plans_first_is_told_of_them(self):
        """The others start as a player who never opened the options, two machines on one player as well."""
        self.assertEqual([plans.start_options(name, False) for name in ("Host", "Guest1", "Guest2")], [{}, plans.NOTHING, {}])
        self.assertEqual(plans.start_options("Guest1", True), {})
        self.assertEqual(plans.turn({"a": "1", "b": "0"}), ["set a 1", "set b 0"])


class Client:
    """A made-up game: it logs what `sees` returns to every `peers` it is told, and takes the pictures it is told."""
    remote = ""
    kind = "wine"  # a game that is not native is never made to hang

    def __init__(self, name: str, run: Path, sees):
        self.name, self.sees, self.text, self.told, self.folder = name, sees, "", [], run / name
        self.args = argparse.Namespace(keep=False)
        self.folder.mkdir()

    def command(self, *lines: str) -> None:
        for line in lines:
            self.told.append(line)
            if line == "peers":
                self.text += self.sees()
            if line == "screenshot":
                taken_at = b"answer %d" % self.told.count("peers")
                (self.folder / f"shot{len(self.shots()):04d}.jpg").write_bytes(taken_at + b"\xff\xd9")

    def log(self) -> str:
        return self.text

    def shots(self) -> list[Path]:
        return sorted(self.folder.glob("shot*.jpg"))


def says(frames: int = 0, reports: int = 0, own: str = "0,0,0", records: tuple[str, ...] = ()) -> str:
    counts = [sum(line.startswith(kind) for line in records) for kind in ("PEER ", "PEER_GHOST", "PEER_MARK")]
    return "\n".join((f"PEERS frames={frames} reports={reports} own={own} pointers={counts[0]} ghosts={counts[1]} "
                      f"marks={counts[2]}", *records)) + "\n"


class Ally(Client):
    """A made-up game that shows its player the other ally's plan as the real one does: the pointer, the order and the
    selection the other was told last, as far as this one has the options on and the other shares its plans."""
    ARMED = {"AHbz": "icon=BTNBlizzard.blp area=SpellAreaOfEffect.blp radius=200",
             "CmdAttack": "icon=BTNAttack.blp area=- radius=0"}

    def __init__(self, name: str, run: Path):
        super().__init__(name, run, self.shown)
        self.host = self.other = self
        self.sections = 0

    def command(self, *lines: str) -> None:
        for line in lines:
            super().command(line)
            if line.startswith("cmd give unit "):  # which selects what it gives
                number = 50 + len(self.told)
                self.host.text += f"WC3: spawned unit {line.split()[3]} (entity {number}) for player 0\n"
                self.told.append(f"cmd select {number}")

    def last(self, start: str, default: str) -> str:
        """What the last line it was told that starts so goes on with."""
        return next((line.removeprefix(start) for line in reversed(self.told) if line.startswith(start)), default)

    def shares(self) -> bool:
        return self.last("set cl_share_plans ", "1") == "1"

    def shown(self) -> str:
        cursor, order, selection = (self.last(f"set {cvar} ", "1") == "1" for cvar in plans.EVERYTHING)  # on from the start
        x, y = self.other.last("ed_move ", "640 690").split()
        keys = [line.split()[-1] for line in self.other.told if line.startswith(("cmd button ", "ed_key "))]
        armed = self.ARMED.get(keys[-1], "") if keys else ""
        records = []
        if (cursor or order and armed) and int(y) < 500:  # further down is the HUD
            records.append(f"PEER id=2 color=1 alpha=255 use={int(armed != '')} at=0,0 drawn=0,0,255 px={x},{y} model=Hand.mdx "
                           f"{armed if order and armed else 'icon=- area=- radius=0'} name={self.other.name}")
        if selection:
            records.append(f"PEER_MARK color=1 entity={self.other.last('cmd select ', '0')}")
        if not self.other.shares():
            records = []
        self.sections += bool(records)
        return says(self.sections, 1, "1,0,0", tuple(records))


POINTER = ("PEER id=2 color=1 alpha=255 use=1 at=-3900,-1800 drawn=-3900,-1800,255 px=901,420 model=Hand.mdx "
           "icon=BTNBlizzard.blp area=SpellAreaOfEffect.blp radius=200 name=Guest1")
MARK = "PEER_MARK color=1 entity=31"
SPELL = next(step for step in plans.PLANS if step.name == "spell")


class Stage(unittest.TestCase):
    """The host watches Guest1 arm Blizzard, with its archmage (entity 31) selected."""

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.run_dir, self.results = Path(folder.name), []
        self.shown = {"Host": lambda: says(9, 0, records=(POINTER, MARK)), "Guest1": lambda: says(4, 7, "1,-3900,-1800"),
                      "Guest2": says}
        clock = mock.patch.object(plans.time, "monotonic", side_effect=itertools.count())  # a second each time it is read
        for patch in (clock, mock.patch.object(plans.time, "sleep"), mock.patch("builtins.print"),
                      mock.patch.object(plans, "Image", None)):  # these clients' pictures are none
            patch.start()
            self.addCleanup(patch.stop)

    def stage(self) -> plans.Stage:
        host, ally, enemy = (Client(name, self.run_dir, self.shown[name]) for name in ("Host", "Guest1", "Guest2"))
        stage = plans.Stage(self.run_dir, self.check, host, ally, host, enemy, (0, 0))
        stage.units, stage.shown_before = {"mage": [31]}, 4
        return stage

    def allies(self) -> tuple[Ally, Ally]:
        host, guest = Ally("Host", self.run_dir), Ally("Guest1", self.run_dir)
        host.other, guest.other, guest.host = guest, host, host
        return host, guest

    def armed(self) -> plans.Stage:
        """Guest1, who has the options off, has Blizzard armed, and the host is shown it."""
        host, guest = self.allies()
        stage = plans.Stage(self.run_dir, self.check, host, guest, host, Client("Guest2", self.run_dir, says), (0, 0))
        stage.units, stage.shown_before = {"mage": [31]}, 0
        guest.command(*plans.turn(plans.NOTHING))
        host.command(plans.ASIDE)
        stage.tell(plans.SPELL)
        return stage

    def failed(self) -> list[str]:
        """The checks that did not pass, by the name of their step or by their first words."""
        return [label.split(":")[0].strip()[:28] for label, ok in self.results if not ok]

    def check(self, label: str, ok: bool) -> bool:
        self.results.append((label, ok))
        return ok

    def outcome(self) -> list[bool]:
        return [ok for _, ok in self.results]

    def test_the_one_who_watches_is_not_told_to(self):
        """That a player sees the others' plans without having turned anything on is for the run to prove."""
        host, guest = self.allies()
        stage = plans.Stage(self.run_dir, self.check, host, guest, host, Client("Guest2", self.run_dir, says), (0, 0))
        self.assertTrue(stage.set_up(), self.results)
        self.assertEqual([line for line in host.told if line.startswith("set ")], [])
        self.assertEqual([line for line in guest.told if line.startswith("set ")], plans.turn(plans.NOTHING))

    def test_a_plan_shown_to_the_ally_alone_passes(self):
        stage = self.stage()
        self.assertTrue(stage.show(SPELL, 0))
        self.assertEqual(self.outcome(), [True, True])
        self.assertIn("cmd select 31", stage.planner.told)
        self.assertEqual({path.name for path in self.run_dir.glob("*.jpg")},
                         {"Host-01-spell.jpg", "Guest1-01-spell.jpg", "Guest2-01-spell.jpg"})
        self.assertEqual(stage.number, 2)

    def test_anything_for_the_enemy_or_the_one_who_plans_fails(self):
        """The enemy has the options on too: neither a section nor a question for its own pointer may ever reach it. The
        one who plans was sent four sections before, when it watched, and no more since."""
        for name, answer in (("Guest2", says(1, 0)), ("Guest2", says(0, 1)), ("Guest1", says(5, 7, "1,-3900,-1800"))):
            with self.subTest(name=name, answer=answer), tempfile.TemporaryDirectory() as run:
                self.run_dir, self.results = Path(run), []
                with mock.patch.dict(self.shown, {name: lambda: answer}):
                    self.stage().show(SPELL, 0)
                self.assertEqual(self.outcome(), [True, False])

    def test_the_first_difference_is_named(self):
        for old, new, says_so in (("px=901,420", "px=930,420", "pixel: (930, 420) instead of (900, 420)"),
                                  ("at=-3900,-1800", "at=-3800,-1800", "place: (-3800, -1800) instead of (-3900, -1800)"),
                                  ("BTNBlizzard", "BTNAttack", "order: BTNAttack instead of BTNBlizzard"),
                                  ("radius=200", "radius=0", "area: ('SpellAreaOfEffect', 0) instead of"),
                                  ("model=Hand.mdx", "model=-", "a hand: False instead of True"),
                                  ("use=1", "use=0", "use: 0 instead of 1"),
                                  ("-1800,255", "-1800,90", "strength: 90 instead of 255"),
                                  ("name=Guest1", "name=Guest2", "name: Guest2 instead of Guest1")):
            with self.subTest(new=new), tempfile.TemporaryDirectory() as run:
                self.run_dir, self.results = Path(run), []
                self.shown["Host"] = lambda: says(9, 0, records=(POINTER.replace(old, new), MARK))
                self.assertFalse(self.stage().show(SPELL, 0))
                self.assertIn(says_so, self.results[0][0])

    def test_a_missing_or_foreign_record_fails(self):
        ghost = "PEER_GHOST color=1 alpha=128 at=0,0 model=Farm.mdx"
        for records, says_so in (((MARK,), "pointers: 0"), ((POINTER,), "selected: []"), ((POINTER, POINTER, MARK), "pointers: 2"),
                                 ((POINTER, MARK.replace("31", "32")), "selected: [32]"), ((POINTER, ghost, MARK), "structures: 1")):
            with self.subTest(says_so=says_so), tempfile.TemporaryDirectory() as run:
                self.run_dir, self.results = Path(run), []
                self.shown["Host"] = lambda: says(9, 0, records=records)
                self.assertFalse(self.stage().show(SPELL, 0))
                self.assertIn(says_so, self.results[0][0])

    def test_a_plan_that_flickers_fails(self):
        """Whole when it is first asked for and gone in a later picture: no single answer would tell."""
        asked = []

        def blinks() -> str:
            asked.append(1)
            return says(9, 0, records=() if len(asked) == 5 else (POINTER, MARK))
        self.shown["Host"] = blinks
        self.assertFalse(self.stage().show(SPELL, 0))
        self.assertIn(f"in 1 of the next {plans.STEADY} pictures pointers: 0 instead of 1", self.results[0][0])

    def test_a_structure_in_hand_stands_for_the_pointer(self):
        """Its place is the building grid's, near the pointer on the ground."""
        build = next(step for step in plans.PLANS if step.name == "build")
        held = POINTER.replace("model=Hand.mdx", "model=-").replace("use=1", "use=0").replace("px=901,420", "px=700,440")
        held = held.replace("BTNBlizzard.blp", "-").replace("SpellAreaOfEffect.blp radius=200", "- radius=0")
        for x, ok in ((-3840, True), (-3700, False)):
            with self.subTest(x=x), tempfile.TemporaryDirectory() as run:
                self.run_dir, self.results = Path(run), []
                ghost = f"PEER_GHOST color=1 alpha=128 at={x},-1792 model=Barracks.mdx"
                self.shown["Host"] = lambda: says(9, 0, records=(held, ghost, MARK))
                stage = self.stage()
                stage.units["worker"] = [31]
                self.assertEqual(stage.show(build, 0), ok, self.results)

    def test_a_pointer_at_rest_only_grows_weaker_and_ends(self):
        """The sections are the clock, ten a second. The picture kept of it is the one in which it is nearest to half."""
        rests = POINTER.replace("use=1", "use=0").replace("px=901,420", "px=760,180").replace("BTNBlizzard.blp", "-")
        rests = rests.replace("SpellAreaOfEffect.blp radius=200", "- radius=0")
        full = ((9, 255), (28, 255), (48, 255))
        for case, shown, ok in (("fades", (*full, (50, 190), (53, 120), (56, 40), (59, 0)), True),
                                ("grows stronger again", (*full, (50, 120), (53, 190), (56, 40), (59, 0)), False),
                                ("is gone at once", (*full, (50, 0)), False),
                                ("never ends", full, False),
                                ("fades too early", ((9, 255), (20, 255), (23, 120), (26, 0)), False),
                                ("fades too slowly", (*full, (55, 190), (65, 120), (75, 0)), False)):
            with self.subTest(case), tempfile.TemporaryDirectory() as run:
                self.run_dir, self.results = Path(run), []
                stage = self.stage()
                stage.units["worker"] = [31]

                def sees(watcher: Client = stage.watcher) -> str:
                    at = min(max(watcher.told.count("peers") - 1 - (1 + plans.STEADY), 0), len(shown) - 1)  # after show's own
                    frames, strength = shown[at]
                    return says(frames, 0, records=(*((rests.replace("-1800,255 ", f"-1800,{strength} "),) if strength else ()), MARK))
                stage.watcher.sees = sees
                stage.rest()
                self.assertEqual(self.outcome(), [True, True, ok], self.results)
                if ok:
                    fifth = b"answer %d\xff\xd9" % (1 + plans.STEADY + 5)
                    self.assertEqual((self.run_dir / "Host-02-fading.jpg").read_bytes(), fifth)

    def test_a_pointer_that_aims_an_order_stays(self):
        """Asked for once the game has gone on for longer than a rest: a machine that stands still proves nothing."""
        for case, shown, ok in (("stays", ((9, 255), (40, 255), (70, 255)), True), ("fades", ((9, 255), (70, 90)), False),
                                ("stands still", ((9, 255),), False)):
            with self.subTest(case), tempfile.TemporaryDirectory() as run:
                self.run_dir, self.results = Path(run), []
                stage = self.stage()
                stage.seen = 9

                def sees(watcher: Client = stage.watcher) -> str:
                    frames, strength = shown[min(watcher.told.count("peers"), len(shown)) - 1]
                    return says(frames, 0, records=(POINTER.replace("-1800,255 ", f"-1800,{strength} "), MARK))
                stage.watcher.sees = sees
                stage.stays("it")
                self.assertEqual(self.outcome(), [ok], self.results)

    def test_a_pointer_that_moves_is_drawn_between_its_samples(self):
        """How far it is drawn behind its sample in the pictures from one sample to the next. A busy machine draws hardly
        one for each, and one that plans on a busy machine moves in steps that are over before the next."""
        for case, behind, ok in (("glides", (24, 16, 8), True), ("jumps", (0, 0, 0), False), ("hangs behind", (24, 24, 24), False),
                                 ("a picture for each sample", (24,), True), ("waits for the next", (24, 12, 0, 0, 0), True),
                                 ("stands still", (0,) * 100, False)):
            with self.subTest(case), tempfile.TemporaryDirectory() as run:
                self.run_dir, self.results = Path(run), []
                stage = self.stage()

                def sees(watcher: Client = stage.watcher) -> str:
                    n = watcher.told.count("peers") - 1
                    sample = n // len(behind) * 24
                    drawn = sample - behind[n % len(behind)]
                    return says(9, 0, records=(POINTER.replace("at=-3900", f"at={sample}").replace("drawn=-3900", f"drawn={drawn}"),))
                stage.watcher.sees = sees
                stage.glide()
                self.assertEqual(self.outcome(), [ok], self.results)

    def test_an_ally_that_leaves_takes_its_plan_along(self):
        for stays in (False, True):
            with self.subTest(stays=stays), tempfile.TemporaryDirectory() as run:
                self.run_dir, self.results = Path(run), []
                stage = self.stage()
                stage.watcher.sees = lambda: says(9, 0, records=(POINTER, MARK) if stays or "quit" not in stage.planner.told else ())
                with mock.patch.object(plans, "poll", side_effect=lambda probe, seconds: probe()):
                    stage.leave(9)
                self.assertEqual(self.outcome(), [not stays])

    @unittest.skipUnless(hasattr(signal, "SIGSTOP"), "Windows cannot stop a process")
    def test_an_ally_whose_game_hangs_aims_at_nothing(self):
        """Its order must go while it is stopped and its selection stay, and the order be back once it runs on."""
        aims, rests, gone = says(9, 0, records=(POINTER, MARK)), says(9, 0, records=(MARK,)), says(9)
        for case, stopped, later, ok in (("goes", rests, aims, [True, True]), ("hangs there", aims, aims, [False, True]),
                                         ("selects nothing", gone, aims, [False, True]), ("stays away", rests, rests, [True, False])):
            with self.subTest(case), tempfile.TemporaryDirectory() as run:
                self.run_dir, self.results, signals = Path(run), [], []
                stage = self.stage()
                stage.planner.kind, stage.planner.proc = "native", argparse.Namespace(pid=7)
                stage.watcher.sees = lambda signals=signals, said=(aims, stopped, later): said[len(signals)]
                with mock.patch.object(plans.os, "kill", side_effect=lambda *call, signals=signals: signals.append(call)):
                    stage.hang()
                self.assertEqual(signals, [(7, signal.SIGSTOP), (7, signal.SIGCONT)])
                self.assertEqual(self.outcome(), ok, self.results)

    def test_a_plan_that_is_sent_but_not_drawn_fails(self):
        """The picture must have the ally's colour where its hand is, and the clean one is what it is held against."""
        for pixels, ok in ((plans.PAINT, True), (plans.PAINT - 1, False)):
            with self.subTest(pixels=pixels), tempfile.TemporaryDirectory() as run:
                self.run_dir, self.results = Path(run), []
                stage = self.stage()
                stage.clean = self.run_dir / "clean.jpg"
                stage.clean.touch()
                with mock.patch.object(plans, "Image", True), mock.patch.object(plans, "paint", return_value=pixels) as paint:
                    self.assertEqual(stage.show(SPELL, 0), ok)
                paint.assert_called_once_with(self.run_dir / "Host-01-spell.jpg", stage.clean, (880, 400, 928, 448), 159)
                self.assertEqual("not drawn at 880,400" in self.results[0][0], not ok)

    def test_a_ring_and_a_cross_are_looked_for_as_well(self):
        stage = self.stage()
        stage.clean = self.run_dir / "clean.jpg"
        stage.clean.touch()
        (self.run_dir / "Host-01-structure.jpg").touch()
        house, cross = (next(step for step in plans.POINTERS + plans.PLANS if step.name == name) for name in ("structure", "minimap"))
        self.assertEqual(stage.undrawn(house), "")  # nothing looks at a picture without Pillow
        with mock.patch.object(plans, "Image", True), mock.patch.object(plans, "paint", return_value=99) as paint:
            self.assertEqual(stage.undrawn(cross), "not drawn at 242,616")  # there is no picture of it
            stage.color = 1
            self.assertEqual(stage.undrawn(house), "")
            self.assertEqual([call.args[2] for call in paint.call_args_list], [(490, 60, 660, 190), (740, 160, 788, 208)])
            stage.color = 7
            self.assertEqual(stage.undrawn(house), "nobody knows the hue of color 7")

    def test_the_options_turned_on_in_a_running_game(self):
        """All of them off, then on while a spell is armed, then each alone: every part is there with its own only."""
        stage = self.armed()
        stage.in_the_middle()
        self.assertEqual((len(self.results), self.failed()), (10, []), self.results)
        self.assertEqual([path.stem[8:] for path in sorted(self.run_dir.glob("Host-*.jpg"))],
                         ["off", "late", "only-cursor", "only-order", "only-selection"])

    def test_options_that_do_not_do_what_they_say_fail(self):
        def leaky(host: Ally) -> str:  # sections come all the same, with nothing in them
            host.sections += 1
            return host.shown()

        def slow(host: Ally) -> str:  # an order armed before is there only after a while
            since = itertools.takewhile(lambda line: line != "set cl_ally_orders 1", reversed(host.told))
            return host.shown() if list(since).count("peers") > 30 else says(host.sections)

        def greedy(host: Ally) -> str:  # the selection is there without its option
            shown = host.shown()
            return shown.replace(" marks=0\n", " marks=1\n") + MARK + "\n" if " marks=0\n" in shown else shown
        for sees, wrong in ((leaky, ["01 off"]), (slow, ["Host turned them on with a s"]),
                            (greedy, ["01 off", "03 only-cursor", "04 only-order"])):
            with self.subTest(sees.__name__), tempfile.TemporaryDirectory() as run:
                self.run_dir, self.results = Path(run), []
                plans.time.monotonic.side_effect = itertools.count(step=0.01)
                stage = self.armed()
                stage.watcher.sees = lambda sees=sees, host=stage.watcher: sees(host)
                stage.in_the_middle()
                self.assertEqual(self.failed(), wrong, self.results)

    def test_an_ally_opts_out_of_being_seen_and_in_again(self):
        """It watches too: nothing of its own plan is shown then, and the other's plan is shown to it all the time."""
        def ignored(guest: Ally) -> None:
            guest.shares = lambda: True

        def forgotten(guest: Ally) -> None:
            guest.shares = lambda: "set cl_share_plans 0" not in guest.told

        def mutual(guest: Ally) -> None:
            guest.sees = lambda: guest.shown() if Ally.shares(guest) else says(9, 1, "1,0,0")
        for change, wrong in ((None, []), (ignored, ["03 opted-out"]), (forgotten, ["04 opted-in"]),
                              (mutual, ["Guest1 was shown Host's arme"])):
            with self.subTest(change and change.__name__), tempfile.TemporaryDirectory() as run:
                self.run_dir, self.results = Path(run), []
                stage = self.armed()
                plans.time.monotonic.side_effect = itertools.count(step=0.1)  # it must be gone within three seconds
                if change:
                    change(stage.planner)
                stage.opt_out()
                self.assertEqual((len(self.results), self.failed()), (8, wrong), self.results)

    def test_a_plan_still_drawn_when_nothing_is_sent_fails(self):
        stage = self.armed()
        plans.time.monotonic.side_effect = itertools.count(step=0.1)
        stage.clean = self.run_dir / "clean.jpg"
        stage.clean.touch()
        with mock.patch.object(plans, "Image", True), mock.patch.object(plans, "paint", return_value=99):
            stage.in_the_middle()
            stage.opt_out()
        self.assertEqual(self.failed(), ["01 off", "08 opted-out"], self.results)

    def test_two_machines_of_one_player_have_no_enemy_to_check(self):
        host, guest = self.allies()
        self.assertEqual(plans.run_coop(host, guest, {"Guest1": 40, "Host": 41}, (0, 0), self.run_dir, self.check), 7)
        self.assertEqual(self.outcome(), [True] * 6, self.results)
        self.assertEqual([path.stem for path in sorted(self.run_dir.glob("*.jpg"))],
                         ["Guest1-04-clean", "Guest1-05-co-op-pointer", "Guest1-06-co-op-order",
                          "Host-01-clean", "Host-02-co-op-pointer", "Host-03-co-op-order"])


@unittest.skipIf(plans.Image is None, "Pillow is not installed")
class Paint(unittest.TestCase):
    def test_counts_what_is_new_and_has_the_colour(self):
        """An ally's hand on ground that has some of its colour already: the light and the dark of the hand count, but
        neither that ground nor the hand's black edge, another player's colour or anything outside the box."""
        blue, dark, red, crimson, black = (0, 66, 255), (0, 40, 150), (255, 3, 3), (255, 3, 20), (0, 0, 0)
        with tempfile.TemporaryDirectory() as folder:
            clean, picture = Path(folder, "clean.png"), Path(folder, "picture.png")
            with plans.Image.new("RGB", (60, 60), (120, 90, 60)) as ground:
                ground.paste(blue, (0, 0, 10, 10))
                ground.save(clean)
                for n, color in enumerate((blue, dark, black, red, crimson)):
                    ground.paste(color, (n * 8, 20, n * 8 + 5, 25))
                ground.paste(blue, (50, 50, 60, 60))
                ground.save(picture)
            self.assertEqual(plans.paint(picture, clean, (0, 0, 48, 48), plans.HUES[1]), 50)
            self.assertEqual(plans.paint(picture, clean, (0, 0, 48, 48), plans.HUES[0]), 50)
            self.assertEqual(plans.paint(clean, clean, (0, 0, 48, 48), plans.HUES[1]), 0)


class CheckReplay(unittest.TestCase):
    def results(self, *sent: tuple[str, int, int]) -> list[bool]:
        """`sent`: a player, its frames with a section, those without. Each stands twice in a replay, for the player's
        own view and for the one with the whole map, and between other kinds of records."""
        records, results = [], []
        for name, sections, others in sent:
            for flags in [0x1000 | 0x3] * sections + [0x3] * others:
                data = bytes(plans.FRAME_HEAD) + struct.pack("<H", flags) + b"rest"
                records += [(name, 5, 0, data), (name, 5, 1, data), (name, 1, 0, b"\0" * 13 + b"\0\x10")]
        clients = [argparse.Namespace(name=name) for name in ("Host", "Guest1", "Guest2")]
        plans.check_replay(records, *clients, lambda label, ok: results.append(ok))
        return results

    def test_both_allies_watched_and_the_enemy_never_got_a_section(self):
        self.assertEqual(self.results(("Host", 2, 3), ("Guest1", 1, 4), ("Guest2", 0, 5)), [True, True, True])

    def test_one_section_for_the_enemy_fails(self):
        self.assertEqual(self.results(("Host", 2, 3), ("Guest1", 1, 4), ("Guest2", 1, 4)), [True, True, False])

    def test_an_ally_without_one_or_nobody_recorded_fails(self):
        self.assertEqual(self.results(("Host", 0, 5), ("Guest1", 5, 0), ("Guest2", 0, 0)), [False, False, False])


if __name__ == "__main__":
    unittest.main()

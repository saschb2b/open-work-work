#!/usr/bin/env python3
"""tools/oww_input.py: one input script for our engine and retail (docs/running-the-game.md#input-scripts).

No display, no game and no game data: a fake game (a Python script) answers the console commands the run sends it
through +exec and com_cmdfile, a fake Clicker records retail's XTest calls and a fake ffmpeg writes retail's shots.
make test-oww-input runs this."""
import os
from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import threading
import time
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import oww_input  # noqa: E402
from oww_input import OURS, RETAIL, ScriptError  # noqa: E402

FAKE_GAME = r'''
import os, sys, time
args = sys.argv[1:]
fake = os.environ["FAKE"]
cmdfile = args[args.index("com_cmdfile") + 1]
shots = 0
def pop(kind):
    """The next answer of a kind (dump-1, dump-2, ...; the last one stays), from files the test wrote."""
    n = int(open(f"{fake}/{kind}.n").read()) + 1 if os.path.exists(f"{fake}/{kind}.n") else 1
    path = f"{fake}/{kind}-{n}"
    if os.path.exists(path):
        open(f"{fake}/{kind}.n", "w").write(str(n))
        return open(path).read()
    return open(f"{fake}/{kind}-{n - 1}").read() if n > 1 else ""
def run(text):
    global shots
    for line in text.splitlines():
        verb, _, rest = line.partition(" ")
        with open(f"{fake}/commands", "a") as log:
            log.write(line + "\n")
        if verb == "echo":
            print(rest, flush=True)
        elif verb == "screenshot":
            os.makedirs("screenshots", exist_ok=True)
            open(f"screenshots/shot{shots:04d}.jpg", "w").write("JPG")
            shots += 1
        elif verb == "quit" and os.path.exists(f"{fake}/noquit"):
            print('Unknown command "quit"', flush=True)
        elif verb == "quit" and not os.path.exists(f"{fake}/deaf"):
            sys.exit(0)
        elif verb in ("uidump", "click"):
            print(pop(verb), flush=True)
open(f"{fake}/pid", "w").write(str(os.getpid()))
run(open(args[args.index("+exec") + 1]).read())
end = time.time() + 60
while time.time() < end:
    if os.path.exists(cmdfile):
        text = open(cmdfile).read()
        os.remove(cmdfile)
        run(text)
    time.sleep(0.01)
'''
FRAME = ('UIFRAME id=3 name={} type=GLUETEXTBUTTON fdf=- parent=- visible={} enabled={} interactive={} hit={} text="{}" '
         'tex=-')


def frame(name, visible=1, enabled=1, interactive=1, hit=1, text=""):
    return FRAME.format(name, visible, enabled, interactive, hit, text)


def alive(pid: int) -> bool:
    try:
        return Path(f"/proc/{pid}/stat").read_text().rsplit(")", 1)[1].split()[0] != "Z"
    except OSError:
        return False


class ParseTest(unittest.TestCase):
    def test_statements_lines_and_comments(self):
        steps = oww_input.parse("wait 2; click 10 20\n# all of this; key Escape\nshot a; # the rest; wait 1", OURS)
        self.assertEqual([(s.line, s.verb, s.args) for s in steps],
                         [(1, "wait", (120,)), (1, "click", (10, 20)), (3, "shot", ("a",))])

    def test_times_are_seconds_or_frames(self):
        self.assertEqual([s.args[0] for s in oww_input.parse("wait 1.5; wait 90f; wait 1f", OURS)], [90, 90, 1])
        for bad in ("wait soon", "wait", "wait 1 2", "wait 0", "wait 0f", "wait -1"):
            with self.assertRaises(ScriptError, msg=bad) as caught:
                oww_input.parse(f"click 1 1\n{bad}", OURS)
            self.assertIn(f"line 2: {bad}", str(caught.exception))

    def test_bad_statements_name_their_line(self):
        cases = {"jump 1 2": "no verb jump", "click 1": "wrong arguments", "click a b": "wrong arguments",
                 "key Hyper": "unknown", "key ctrl+": "no key", "shot a/b": "no name", "console": "no text",
                 'type say "hi"': 'holds a "', "waitlog 5": "no regex", "waitlog 5 ([": "line 1"}
        for text, why in cases.items():
            with self.assertRaises(ScriptError, msg=text) as caught:
                oww_input.parse(text, OURS)
            self.assertIn(why, str(caught.exception), text)
        with self.assertRaises(ScriptError) as caught:
            oww_input.parse("shot a\nshot a", OURS)
        self.assertIn("line 2: shot a: a second shot named a", str(caught.exception))

    def test_our_engines_verbs_are_refused_for_retail(self):
        for text in ("cmd uidump", "uiclick OkButton", "uiwait OkButton", "mark", "waitlog 1 x"):
            with self.assertRaises(ScriptError, msg=text) as caught:
                oww_input.parse(text, RETAIL)
            self.assertIn("runs on our engine only", str(caught.exception))
        self.assertEqual(len(oww_input.parse("wait 1; drag 1 2 3 4; key shift+F9; console greedisgood 500", RETAIL)),
                         4)

    def test_do_and_do_file_join(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "scene.txt"
            path.write_text("shot a\n", encoding="utf-8")
            self.assertEqual(oww_input.read_script("wait 25", str(path)), "wait 25\nshot a\n")
            self.assertEqual(oww_input.read_script("wait 1"), "wait 1")


class OurMappingTest(unittest.TestCase):
    def lines(self, text):
        return [line for s in oww_input.parse(text, OURS) for line in oww_input.console_lines(s)]

    def test_verbs_become_the_scripted_input_commands(self):
        self.assertEqual(self.lines("wait 0.5; click 10 20; rclick 30 40; dclick 5 6; move 7 8"),
                         ["wait 30", "ed_click 10 20 left", "ed_click 30 40 right", "ed_dblclick 5 6 left",
                          "ed_move 7 8"])
        self.assertEqual(self.lines("key Escape; key ctrl+shift+a; key pageup; key F9"),
                         ["ed_key Escape", "ed_key ctrl+shift+a", "ed_key PageUp", "ed_key F9"])
        self.assertEqual(self.lines("type my name; console greedisgood 500; cmd uidump Ok; shot a"),
                         ['ed_type "my name"', "say greedisgood 500", "uidump Ok", "screenshot", "wait 1"])

    def test_a_drag_holds_the_button_through_moves(self):
        self.assertEqual(self.lines("drag 0 0 40 80"), ["ed_move 0 0", "ed_press left", "ed_move 10 20",
                                                        "ed_move 20 40", "ed_move 30 60", "ed_move 40 80",
                                                        "ed_release left"])

    def test_steps_that_need_an_answer_cut_the_batches(self):
        plan = oww_input.plan(oww_input.parse("wait 1f; uiwait Ok; uiclick Ok; shot a", OURS))
        self.assertEqual(plan[0], ["wait 1"])
        self.assertEqual([p.verb for p in plan[1::2]], ["uiwait", "uiclick"])
        self.assertEqual(plan[-1], ["screenshot", "wait 1"])

    def test_every_run_is_bounded(self):
        limit, timeout = oww_input.bounds(oww_input.parse("wait 10; uiwait Ok 5; shot a", OURS))
        self.assertGreater(limit, 600 + 5 * oww_input.FPS)
        self.assertLess(timeout, 1000)


class ReadyTest(unittest.TestCase):
    """uiwait's checks are the ones `click` makes; a label cannot fake them and the name is exact."""

    def test_only_a_frame_click_can_reach_is_ready(self):
        cases = {"hidden": [frame("Ok", visible=0)], "disabled": [frame("Ok", enabled=0)],
                 "static frame": [frame("Ok", interactive=0, hit=0)], "obscured": [frame("Ok", hit=0)],
                 "label fakes the fields": [frame("Ok", hit=0, text=" visible=1 enabled=1 interactive=1 hit=1")],
                 "other frame is ready": [frame("Okay"), frame("Ok", hit=0)]}
        for case, frames in cases.items():
            self.assertFalse(oww_input.ready(frames, "Ok"), case)
        self.assertFalse(oww_input.ready([frame("Ok")], "O."))
        self.assertTrue(oww_input.ready([frame("Ok", hit=0), frame("Ok")], "Ok"))
        self.assertTrue(oww_input.ready(["UIDUMP screen=-", frame("Ok"), "UIDUMP end n=1"], "Ok"))


class OurRunTest(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.fake = Path(self.dir.name)
        (self.fake / "game.py").write_text(FAKE_GAME, encoding="utf-8")
        self.out = self.fake / "run"
        self.out.mkdir()
        self.env = dict(os.environ, FAKE=str(self.fake))

    def tearDown(self):
        pid = self.fake / "pid"
        if pid.exists():
            self.assertFalse(alive(int(pid.read_text())), "the run left its game running")
        self.dir.cleanup()

    def answers(self, kind, *texts):
        for n, text in enumerate(texts, 1):
            (self.fake / f"{kind}-{n}").write_text(text, encoding="utf-8")

    def run_script(self, text):
        steps = oww_input.parse(text, OURS)
        return oww_input.run_ours(steps, [sys.executable, str(self.fake / "game.py")], self.out, self.env,
                                  self.out / "log.txt")

    def commands(self):
        return (self.fake / "commands").read_text().splitlines()

    def test_shots_are_named_in_their_order(self):
        shots, error, code = self.run_script("wait 1f; shot first; click 1 2; shot second")
        self.assertEqual(error, "")
        self.assertEqual(code, 0)
        self.assertEqual([p.name for p in shots], ["first.jpg", "second.jpg"])
        self.assertEqual(self.commands()[:2], ["wait 1", "screenshot"])
        self.assertEqual(self.commands()[-2:], ["wait 2", "quit"])

    def test_uiwait_polls_until_ready_then_uiclick_checks_the_answer(self):
        hidden = "\n".join(["UIDUMP screen=-", frame("Ok", visible=0, hit=0), "UIDUMP end n=1"])
        self.answers("uidump", hidden, hidden, "\n".join(["UIDUMP screen=-", frame("Ok"), "UIDUMP end n=1"]))
        self.answers("click", "UICLICK fail name=Ok reason=input-refused", "UICLICK ok name=Ok id=3 px=1,2 button=1")
        shots, error, _ = self.run_script("uiwait Ok 20\nuiclick Ok\nshot done")
        self.assertEqual(error, "")
        self.assertEqual(self.commands().count("uidump Ok"), 3)
        self.assertEqual(self.commands().count("click Ok"), 2, "a screen sliding in refuses input: click again")
        self.assertEqual([p.name for p in shots], ["done.jpg"])

    def test_the_first_failure_stops_the_run_and_names_its_line(self):
        self.answers("click", "UICLICK fail name=Bad reason=not-found")
        shots, error, _ = self.run_script("# comment\n\nkey Escape\nuiclick Bad\nkey Return\nshot never")
        self.assertIn("line 4: uiclick Bad: UICLICK fail name=Bad reason=not-found", error)
        self.assertNotIn("ed_key Return", self.commands(), "nothing after the failing line runs")
        self.assertEqual(shots, [])

    def test_uiwait_gives_up_at_its_deadline(self):
        self.answers("uidump", frame("Ok", hit=0))
        began = time.monotonic()
        _, error, _ = self.run_script("uiwait Ok 1")
        self.assertIn("line 1: uiwait Ok 1: Ok not visible, enabled, interactive and hit after 1s", error)
        self.assertLess(time.monotonic() - began, 10)

    def test_waitlog_looks_after_the_last_mark(self):
        self.answers("click", "UICLICK ok name=Ok\n  client lobby slot 1: occupied=1 type=human", "UICLICK ok name=Ok")
        _, error, _ = self.run_script("uiclick Ok\nmark\nwaitlog 1 slot 1: occupied=1 .*type=human")
        self.assertIn("line 3: waitlog", error, "the slot line came before the mark")

    def test_waitlog_finds_a_line_after_the_mark(self):
        self.answers("click", "UICLICK ok name=Ok\n  client lobby slot 1: occupied=1 type=human")
        _, error, _ = self.run_script("mark\nuiclick Ok\nwaitlog 1 slot 1: occupied=1 .*type=human")
        self.assertEqual(error, "")

    def test_a_game_that_does_not_quit_is_stopped(self):
        (self.fake / "deaf").touch()
        _, error, _ = self.run_script("shot a")
        self.assertIn("did not quit", error)

    def test_a_program_without_quit_is_named(self):
        """The map editor before #1781 answered quit with Unknown command; a --base build of it still does."""
        (self.fake / "noquit").touch()
        shots, error, _ = self.run_script("shot a")
        self.assertIn("no quit command", error)
        self.assertEqual([p.name for p in shots], ["a.jpg"])

    def test_signals_stop_the_game(self):
        (self.fake / "deaf").touch()
        driver = (f"import sys; sys.path.insert(0, {str(Path(oww_input.__file__).parent)!r}); import oww, oww_input\n"
                  f"from pathlib import Path\noww.stop_on_signals()\n"
                  f"oww_input.run_ours(oww_input.parse('uiwait Never 60', 'ours'), [sys.executable, "
                  f"{str(self.fake / 'game.py')!r}], Path({str(self.out)!r}), None, Path({str(self.out)!r}) / 'log')")
        run = subprocess.Popen([sys.executable, "-c", driver], env=self.env, stderr=subprocess.DEVNULL)
        deadline = time.monotonic() + 20
        while not (self.fake / "pid").exists():
            self.assertLess(time.monotonic(), deadline, "the game never started")
            time.sleep(0.05)
        time.sleep(0.5)
        run.send_signal(signal.SIGTERM)
        run.wait(15)
        time.sleep(0.2)


class FakeClicker:
    def __init__(self):
        self.calls = []

    def __getattr__(self, name):
        return lambda *args: self.calls.append((name, *args))


class RetailRunTest(unittest.TestCase):
    def test_verbs_become_xtest_input_and_shots(self):
        with tempfile.TemporaryDirectory() as tmp:
            ffmpeg = Path(tmp) / "ffmpeg"
            ffmpeg.write_text('#!/bin/sh\nfor last; do :; done\nprintf PNG > "$last"\necho "$@" > "$FAKE_ARGS"\n')
            ffmpeg.chmod(0o755)
            old = dict(os.environ)
            os.environ.update(OWW_FFMPEG=str(ffmpeg), FAKE_ARGS=str(Path(tmp) / "args"))
            try:
                x, shots = FakeClicker(), []
                steps = oww_input.parse("wait 1f; click 1 2; rclick 3 4; key ctrl+a; console hi; shot s", RETAIL)
                oww_input.run_retail(steps, x, ":42", "1024x768", Path(tmp) / "out", threading.Event(), shots)
            finally:
                os.environ.clear()
                os.environ.update(old)
            self.assertEqual(x.calls, [("click", 1, 1, 2), ("click", 3, 3, 4), ("key", "Control_L", True),
                                       ("key", "a", True), ("key", "a", False), ("key", "Control_L", False),
                                       ("key", "Return", True), ("key", "Return", False), ("type", "hi"),
                                       ("key", "Return", True), ("key", "Return", False)])
            self.assertEqual([p.name for p in shots], ["s.png"])
            self.assertIn("-i :42", (Path(tmp) / "args").read_text())

    @unittest.skipUnless(sys.platform.startswith("linux"), "retail runs are Linux only")
    def test_retail_refuses_a_bad_script_or_two_drivers_before_it_starts_anything(self):
        import oww_retail
        ok, text = oww_retail.run("probe.w3x", script="uiwait Ok")
        self.assertFalse(ok)
        self.assertIn("retail --do: line 1: uiwait Ok: uiwait runs on our engine only", text)
        ok, text = oww_retail.run("probe.w3x", driver="true", script="wait 1")
        self.assertFalse(ok)
        self.assertIn("--do and --driver", text)

    def test_a_drag_and_a_stop(self):
        x, stop = FakeClicker(), threading.Event()
        oww_input.run_retail(oww_input.parse("drag 0 0 40 80", RETAIL), x, ":1", "800x600", Path("."), stop, [])
        self.assertEqual(x.calls[:2], [("move", 0, 0), ("button", 1, True)])
        self.assertEqual(x.calls[-2:], [("move", 40, 80), ("button", 1, False)])
        stop.set()
        with self.assertRaises(ScriptError):
            oww_input.run_retail(oww_input.parse("wait 60", RETAIL), x, ":1", "800x600", Path("."), stop, [])


if __name__ == "__main__":
    unittest.main()

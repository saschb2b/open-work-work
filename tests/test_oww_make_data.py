#!/usr/bin/env python3
"""tools/oww.py hands make the data folder named in $WC3DATA or .wc3data, so the targets that read retail data
(test-render-golden, run, the audits) find it instead of game.mk's default data/Warcraft III (#2320).
make test-oww-test runs this."""
from pathlib import Path
import shlex
import subprocess
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import oww  # noqa: E402

FOLDER = "/games/Program Files (x86)/Warcraft III (Legacy)"  # made up, shaped like a Wine install's


def named(value):
    return lambda: (value, ".wc3data")


class MakeDataArgs(unittest.TestCase):
    def test_the_named_folder_goes_to_make_escaped(self):
        args = oww.make_data_args(["test-render-golden"], named(FOLDER))
        self.assertEqual(len(args), 1)
        self.assertTrue(args[0].startswith("WC3DATA="))
        # game.mk's recipes use it unquoted (-data $(WC3DATA)) and quoted with the backslashes removed.
        value = args[0].removeprefix("WC3DATA=")
        self.assertEqual(shlex.split(f"-data {value}"), ["-data", FOLDER])
        self.assertEqual(value.replace("\\", ""), FOLDER)

    def test_a_windows_folder_keeps_its_separators(self):
        value = oww.make_data_args([], named("C:\\Games\\Warcraft III"))[0].removeprefix("WC3DATA=")
        self.assertEqual(value.replace("\\", ""), "C:/Games/Warcraft III")

    def test_nothing_named_or_named_on_the_command_line_adds_nothing(self):
        self.assertEqual(oww.make_data_args(["run"], named("")), [])
        self.assertEqual(oww.make_data_args(["run", "WC3DATA=elsewhere"], named(FOLDER)), [])

    def test_render_golden_reads_the_named_folder(self):
        args = oww.make_data_args([], named(FOLDER))
        cmd, env = oww.make_command(["-n", "-o", "mdxtool", "-o", "imgdiff", *args, "test-render-golden"])
        proc = subprocess.run(cmd, cwd=oww.ROOT, env=env, capture_output=True, text=True, encoding="utf-8")
        self.assertEqual(proc.returncode, 0, proc.stderr)
        self.assertIn(f'--data "{FOLDER}"', proc.stdout)


if __name__ == "__main__":
    unittest.main()

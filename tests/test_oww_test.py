#!/usr/bin/env python3
"""tools/oww.py test SUITE PATTERN builds what make test-<suite> builds before it runs one program's matching tests:
the prerequisites come from make's own database, read here from a fake make. make test-oww-test runs this."""
import subprocess
import sys
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import oww  # noqa: E402

# What `make -pq` prints, cut down: the variables section holds unexpanded rule text, the files section the rules.
DATABASE = """\
# Variables
define test_schema
$(1): $(4) $(8) | $$(TEST_JUNIT_DIR)
endef
BIN_DIR := build/bin
# Files
test-menu: build/bin/test_openwarcraft3_ui test-assets build/bin/mdxtool | build/tests/junit
#  Phony target (prerequisite of .PHONY).
test-core: build/bin/test_openwarcraft3 | build/tests/junit
test-wc3-engine: test-wc3-engine-classic-0 test-wc3-engine-tft-0
test-wc3-engine-classic-0: build/bin/openwarcraft3-tests test-assets | build/tests/junit
test-wc3-engine-tft-0: build/bin/openwarcraft3-tests test-assets | build/tests/junit
"""


def fake_make(args: list[str]) -> tuple[list[str], dict[str, str]]:
    """A make that prints DATABASE for -pq, as GNU make does whether or not the target is up to date."""
    return [sys.executable, "-c", "import sys; sys.stdout.write(sys.argv[1]); sys.exit(1)", DATABASE], {}


class MakePrerequisites(unittest.TestCase):
    def setUp(self):
        patcher = mock.patch.object(oww, "make_command", fake_make)
        patcher.start()
        self.addCleanup(patcher.stop)

    def test_a_suite_target_brings_its_tools(self):
        self.assertEqual(oww.make_prerequisites("test-menu"),
                         ["build/bin/test_openwarcraft3_ui", "test-assets", "build/bin/mdxtool"])

    def test_order_only_prerequisites_are_left_out(self):
        self.assertEqual(oww.make_prerequisites("test-core"), ["build/bin/test_openwarcraft3"])

    def test_shards_are_replaced_by_what_they_need(self):
        self.assertEqual(oww.make_prerequisites("test-wc3-engine"), ["build/bin/openwarcraft3-tests", "test-assets"])

    def test_a_target_make_does_not_know_stops_the_run(self):
        with self.assertRaises(SystemExit):
            oww.make_prerequisites("test-nothing")


class RunTestPattern(unittest.TestCase):
    def test_the_pattern_path_builds_what_make_test_suite_needs(self):
        """test_menu_oracle.c starts build/bin/mdxtool: a pattern run of menu must build it, as make test-menu does."""
        built = []
        ran = subprocess.CompletedProcess([], 0, "=== 2/2 assertions passed in 2 test(s) ===\n", "")
        with mock.patch.object(oww, "make_command", fake_make), \
                mock.patch.object(oww, "run_make", lambda *args: built.extend(args) or (True, "")), \
                mock.patch.object(oww, "run_owned", lambda *a, **k: ran), \
                mock.patch.object(oww, "keep_log", lambda *a: "log"):
            ok, _ = oww.run_test("menu", "menu_oracle*")
        self.assertTrue(ok)
        self.assertIn("build/bin/mdxtool", built)
        self.assertIn("test-assets", built)


if __name__ == "__main__":
    unittest.main()

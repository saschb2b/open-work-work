#!/usr/bin/env python3
"""tools/game_abi_audit.py: one flat, typed callback per slot, with or without a trailing attribute."""
import importlib.util
from pathlib import Path
import unittest

SPEC = importlib.util.spec_from_file_location(
    "game_abi_audit", Path(__file__).resolve().parents[1] / "tools/game_abi_audit.py")
AUDIT = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(AUDIT)


def table(*fields):
    return "struct game_import {\n" + "".join(f"    {field};\n" for field in fields) + "};\n"


class GameAbiAuditTest(unittest.TestCase):
    def test_counts_flat_callbacks(self):
        self.assertEqual(AUDIT.audit(table("void (*a)(int x)", "bool (*b)(void)"), "game_import", 2), 2)

    def test_accepts_a_trailing_attribute(self):
        source = table("void (*error)(cstring_t fmt, ...) __attribute__((noreturn, format(printf, 1, 2)))")
        self.assertEqual(AUDIT.audit(source, "game_import", 1), 1)

    def test_rejects_two_callbacks_in_one_slot(self):
        with self.assertRaises(ValueError):
            AUDIT.audit(table("void (*a)(void), (*b)(void)"), "game_import", 2)

    def test_rejects_a_callback_returning_a_callback(self):
        with self.assertRaises(ValueError):
            AUDIT.audit(table("void (*(*a)(void))(int)"), "game_import", 1)

    def test_holds_the_budget(self):
        with self.assertRaises(ValueError):
            AUDIT.audit(table("void (*a)(void)", "void (*b)(void)"), "game_import", 1)


if __name__ == "__main__":
    unittest.main()

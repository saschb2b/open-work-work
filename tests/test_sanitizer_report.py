"""tools/sanitizer_report.py: findings parsed from sanitizer output, and the baseline ratchet."""

import io
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import sanitizer_report  # noqa: E402

ASAN = """\
=================================================================
==12==ERROR: AddressSanitizer: heap-buffer-overflow on address 0x502 at pc 0x7f bp 0x7f sp 0x7f
READ of size 1 at 0x502 thread T0
    #0 0x7f12 in __interceptor_strlen ../../../../src/libsanitizer/sanitizer_common/sanitizer_common_interceptors.inc:391
    #1 0x7f13 in SCR_GetDrawText client/cl_layout.c:450
    #2 0x7f14 in SCR_LayoutRect client/cl_layout.c:590

0x502 is located 0 bytes after 2-byte region
"""
UBSAN = """\
client/cl_scrn.c:1659:20: runtime error: member access within misaligned address 0x7c3d for type 'const struct \
uiLabel_t', which requires 2 byte alignment
    #0 0x55 in layout_text ./client/cl_scrn.c:1659
    #1 0x56 in main tests/test_runner.c:10
games/warcraft-3/game/g_save.c:88:9: runtime error: left shift of 1 by 31 places cannot be represented in type 'int'
"""
ODR = """\
==9==ERROR: AddressSanitizer: odr-violation (0x7f):
  [1] size=24 'hotkeys_layout_names' ./games/warcraft-3/common/hotkeys.c:85:17 in /x/libgame.so
  [2] size=24 'hotkeys_layout_names' ./games/warcraft-3/common/hotkeys.c:85:17 in /x/libmenu.so
"""
TESTS = "  wc3_save.round_trip FAIL\n  wc3_save.other ok\n"


class FindingsTest(unittest.TestCase):
    def test_asan_names_the_first_frame_of_the_repository(self):
        self.assertEqual(sanitizer_report.findings(ASAN),
                         {"heap-buffer-overflow SCR_GetDrawText client/cl_layout.c"})

    def test_ubsan_drops_values_and_names_the_file_it_fired_in(self):
        self.assertEqual(sanitizer_report.findings(UBSAN), {
            "ubsan member access within misaligned address for type 'const struct uiLabel_t' in client/cl_scrn.c",
            "ubsan left shift of N by N places cannot be represented in type 'int' in games/warcraft-3/game/g_save.c",
        })

    def test_ubsan_path_starts_at_the_repository_when_lines_interleave(self):
        # Parallel test programs write one log: another program's dots stick to the path ("...common/mpq.c"), which
        # made a baselined finding read as new on #2046's run and as fixed under its own name.
        log = ("...common/mpq.c:1351:30: runtime error: shift exponent 40 is too large for 32-bit type 'int'\n"
               ".common/mpq.c:12:5: runtime error: load of misaligned address 0x1 for type 'uint32_t'\n"
               "editor: its script is not in World Editor'sgames/warcraft-3/game/m_unit.c:2774:10: runtime error: "
               "load of misaligned address 0x5 for type 'const uint32_t', which requires 4 byte alignment\n"
               "editor: Diese Karte wird ngames/warcraft-3/tests/test_editor_symcentre.c:53:24: runtime error: "
               "load of misaligned address 0x5 for type 'uint16_t', which requires 2 byte alignment\n")
        self.assertEqual(sanitizer_report.findings(log), {
            "ubsan shift exponent N is too large for N-bit type 'int' in common/mpq.c",
            "ubsan load of misaligned address for type 'uint32_t' in common/mpq.c",
            "ubsan load of misaligned address for type 'const uint32_t' in games/warcraft-3/game/m_unit.c",
            "ubsan load of misaligned address for type 'uint16_t' in games/warcraft-3/tests/test_editor_symcentre.c",
        })

    def test_ubsan_path_forms_of_issue_2065_are_the_baselined_files(self):
        # Every garbled spelling #2065 and its comments quote, as CI's shared logs held them (runs 49298752380,
        # 49301846037, 49302141561): GCC's UBSan prints to stderr whatever log_path says (docs/sanitizers.md).
        log = (".common/mpq.c:282:73: runtime error: shift exponent 69 is too large for 32-bit type 'int'\n"
               "..common/mpq.c:282:73: runtime error: shift exponent 69 is too large for 32-bit type 'int'\n"
               "....common/mpq.c:749:20: runtime error: load of misaligned address 0x5 for type 'uint32_t', "
               "which requires 4 byte alignment\n"
               "ngames/warcraft-3/tests/test_editor_symcentre.c:53:24: runtime error: load of misaligned address "
               "0x5 for type 'uint16_t', which requires 2 byte alignment\n"
               "objects: Units\\CommonAbilityStrings.txgames/warcraft-3/tests/test_editor_symcentre.c:44:64: "
               "runtime error: store to misaligned address 0x5 for type 'uint16_t', which requires 2 byte alignment\n")
        self.assertEqual(sanitizer_report.findings(log), {
            "ubsan shift exponent N is too large for N-bit type 'int' in common/mpq.c",
            "ubsan load of misaligned address for type 'uint32_t' in common/mpq.c",
            "ubsan load of misaligned address for type 'uint16_t' in games/warcraft-3/tests/test_editor_symcentre.c",
            "ubsan store to misaligned address for type 'uint16_t' in games/warcraft-3/tests/test_editor_symcentre.c",
        })

    def test_odr_violation_names_the_symbol(self):
        self.assertEqual(sanitizer_report.findings(ODR),
                         {"odr-violation hotkeys_layout_names games/warcraft-3/common/hotkeys.c"})

    def test_failed_test_is_a_finding(self):
        self.assertEqual(sanitizer_report.findings(TESTS), {"test-failure wc3_save.round_trip"})


class BaselineTest(unittest.TestCase):
    def run_report(self, log_text, baseline_text, *extra):
        with tempfile.TemporaryDirectory() as tmp:
            log, baseline = Path(tmp) / "run.log", Path(tmp) / "sanitizers.txt"
            log.write_text(log_text, encoding="utf-8")
            baseline.write_text(baseline_text, encoding="utf-8")
            out = io.StringIO()
            with redirect_stdout(out):
                code = sanitizer_report.main([str(log), "--baseline", str(baseline), *extra])
            return code, out.getvalue(), baseline.read_text(encoding="utf-8")

    def test_a_folder_of_per_process_reports_is_read_with_the_log(self):
        with tempfile.TemporaryDirectory() as tmp:
            reports, log, baseline = Path(tmp) / "reports", Path(tmp) / "run.log", Path(tmp) / "sanitizers.txt"
            reports.mkdir()
            (reports / "report.101").write_text(ASAN, encoding="utf-8")
            (reports / "report.102").write_text(ODR, encoding="utf-8")
            log.write_text(TESTS, encoding="utf-8")
            with redirect_stdout(io.StringIO()):
                sanitizer_report.main([str(log), str(reports), "--baseline", str(baseline), "--update"])
            self.assertEqual(baseline.read_text(encoding="utf-8").splitlines()[1:], [
                "heap-buffer-overflow SCR_GetDrawText client/cl_layout.c",
                "odr-violation hotkeys_layout_names games/warcraft-3/common/hotkeys.c",
                "test-failure wc3_save.round_trip"])

    def test_new_finding_fails(self):
        code, out, _ = self.run_report(ASAN + TESTS, "test-failure wc3_save.round_trip\n")
        self.assertEqual(code, 1)
        self.assertIn("new: heap-buffer-overflow SCR_GetDrawText client/cl_layout.c", out)

    def test_baselined_findings_pass_and_fixed_ones_are_listed(self):
        code, out, _ = self.run_report(TESTS, "# header\ntest-failure wc3_save.round_trip\nubsan gone in x.c\n")
        self.assertEqual(code, 0)
        self.assertIn("ubsan gone in x.c", out)

    def test_too_few_tests_fails_even_without_findings(self):
        summary = "=== 3/3 assertions passed in 2 test(s) ===\n"
        self.assertEqual(self.run_report(summary, "", "--min-tests", "2")[0], 0)
        code, out, _ = self.run_report(summary, "", "--min-tests", "3")
        self.assertEqual(code, 1)
        self.assertIn("2 tests run, fewer than 3", out)

    def test_update_rewrites_the_baseline(self):
        code, _, baseline = self.run_report(TESTS, "ubsan gone in x.c\n", "--update")
        self.assertEqual(code, 0)
        self.assertEqual(baseline.splitlines()[1:], ["test-failure wc3_save.round_trip"])


if __name__ == "__main__":
    unittest.main()

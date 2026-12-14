"""shared/sanitizer_logs.c: with GCC's ASan and UBSan in one process, each report lands in a file of its process.

GCC links two runtimes (libasan.so, libubsan.so); UBSan's call that sets the report path binds to ASan's copy, so
without the fix every UBSan `runtime error` goes to stderr and interleaves with other test programs' output in CI's
shared log (#2116, docs/sanitizers.md). The test builds a library with the fix and a program that trips ASan, then
UBSan in that library, then ASan again, and runs it with CI's log_path options.
"""

import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FLAGS = ["-g", "-fsanitize=address,undefined", "-fsanitize-recover=address,undefined"]

LIB = """
#include <stdint.h>
int lib_shift(int c) { return c << (31 + c); }
uint32_t lib_load(char *b, int c) { return *(uint32_t *)(b + c); }
"""
# argc is 1: the shift overflows, the load is misaligned, and each heap read is out of bounds.
MAIN = """
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
int lib_shift(int); uint32_t lib_load(char *, int);
int main(int argc, char **argv) {
    char *b = malloc(16);
    int before = b[15 + argc];
    printf("%d %u\\n", lib_shift(argc), lib_load(b, argc));
    int after = b[16 + argc];
    free(b);
    return before + after > 1000;
}
"""


def gcc_with_both_runtimes() -> str | None:
    """GCC that links libasan and libubsan as two libraries, the case the fix is for; else None."""
    cc = shutil.which("gcc")
    if not sys.platform.startswith("linux") or not cc:
        return None
    with tempfile.TemporaryDirectory() as tmp:
        src, exe = Path(tmp) / "t.c", Path(tmp) / "t"
        src.write_text("int main(void) { return 0; }\n", encoding="utf-8")
        if subprocess.run([cc, *FLAGS, str(src), "-o", str(exe)], capture_output=True).returncode:
            return None
        ldd = subprocess.run(["ldd", str(exe)], capture_output=True, text=True).stdout
    return cc if "libubsan.so" in ldd and "libasan.so" in ldd else None


CC = gcc_with_both_runtimes()


@unittest.skipUnless(CC, "needs GCC on Linux linking libasan and libubsan")
class ReportFilesTest(unittest.TestCase):
    def test_each_report_is_in_a_file_of_its_process_and_none_on_stderr(self):
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            (tmp / "lib.c").write_text(LIB, encoding="utf-8")
            (tmp / "main.c").write_text(MAIN, encoding="utf-8")
            logs = tmp / "logs"
            logs.mkdir()
            lib = tmp / "liblogs.so"
            subprocess.run([CC, *FLAGS, "-fPIC", "-shared", str(tmp / "lib.c"), str(ROOT / "shared" / "sanitizer_logs.c"),
                            "-o", str(lib)], check=True)
            exe = tmp / "prog"
            subprocess.run([CC, *FLAGS, str(tmp / "main.c"), str(lib), f"-Wl,-rpath,{tmp}", "-o", str(exe)], check=True)
            env = dict(os.environ,
                       ASAN_OPTIONS=f"halt_on_error=0:detect_leaks=0:log_path={logs}/asan",
                       UBSAN_OPTIONS=f"print_stacktrace=1:halt_on_error=0:log_path={logs}/ubsan")
            run = subprocess.run([str(exe)], env=env, capture_output=True, text=True, timeout=60)
            reports = {p.name.rsplit(".", 1)[0]: p.read_text(encoding="utf-8", errors="replace")
                       for p in logs.iterdir()}
            self.assertNotIn("runtime error", run.stderr, "UBSan wrote to stderr, not to its log_path")
            ubsan = reports.get("ubsan.runtime-error", "")
            self.assertEqual(ubsan.count("runtime error"), 2, f"UBSan's own file: {sorted(reports)}")
            self.assertEqual(sum(t.count("ERROR: AddressSanitizer") for t in reports.values()), 2,
                             f"an ASan report was lost or overwritten: {sorted(reports)}")


if __name__ == "__main__":
    unittest.main()

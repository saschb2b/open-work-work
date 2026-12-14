#!/usr/bin/env python3
"""tools/oww.py's ccache decision and tools/ccache_cc.py's plan, on fakes: no compiler and no ccache run.
make test-oww-ccache runs this."""
import os
from pathlib import Path
import shlex
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import ccache_cc  # noqa: E402
import oww  # noqa: E402


def which_ccache(name):
    return "/usr/bin/ccache" if name == "ccache" else None


class CcacheSetup(unittest.TestCase):
    def test_present_puts_the_wrapper_in_cc(self):
        args, env = oww.ccache_setup(which_ccache, "posix", "linux", {})
        self.assertEqual(args[1], "CCACHE=")  # commands.mk must not put ccache in front of the wrapper
        cc = shlex.split(args[0].removeprefix("CC="))
        self.assertEqual(cc[0], sys.executable)
        self.assertEqual(cc[-3:], [str(oww.CCACHE_WRAPPER), "/usr/bin/ccache", "gcc"])
        self.assertEqual(env, {"CCACHE_BASEDIR": str(oww.ROOT)})

    def test_another_checkout_is_its_own_base(self):
        _, env = oww.ccache_setup(which_ccache, "posix", "linux", {}, root=Path("/elsewhere/src"))
        self.assertEqual(env, {"CCACHE_BASEDIR": str(Path("/elsewhere/src"))})

    def test_openbsd_keeps_the_makefiles_clang(self):
        args, _ = oww.ccache_setup(which_ccache, "posix", "openbsd7", {})
        self.assertTrue(args[0].endswith(" clang"))

    def test_absent_off_and_windows_change_nothing(self):
        self.assertEqual(oww.ccache_setup(lambda name: None, "posix", "linux", {}), ([], {}))
        self.assertEqual(oww.ccache_setup(which_ccache, "posix", "linux", {"OWW_CCACHE": "0"}), ([], {}))
        self.assertEqual(oww.ccache_setup(which_ccache, "nt", "win32", {}), ([], {}))

    def test_doctor_line_says_why(self):
        self.assertIn("not installed", oww.ccache_line(lambda name: None, "posix", {}))
        self.assertIn("Windows", oww.ccache_line(which_ccache, "nt", {}))
        self.assertIn("OWW_CCACHE=0", oww.ccache_line(which_ccache, "posix", {"OWW_CCACHE": "0"}))

    def test_summary_counts_hits_and_misses_and_deletes_the_log(self):
        with tempfile.TemporaryDirectory() as tmp:
            stats = Path(tmp) / "stats.log"
            stats.write_text("# a.c\ndirect_cache_hit\nlocal_storage_hit\n# b.c\ncache_miss\ndirect_cache_miss\n"
                             "# c.c\npreprocessed_cache_hit\n# \nno_input_file\n", encoding="utf-8")
            self.assertEqual(oww.ccache_summary(stats), "; ccache 2 hits, 1 misses")
            self.assertFalse(stats.exists())
            self.assertEqual(oww.ccache_summary(stats), "")


class WrapperPlan(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.cwd = os.getcwd()
        os.chdir(self.tmp.name)
        self.prefix = f"-fdebug-prefix-map={os.getcwd()}=."

    def tearDown(self):
        os.chdir(self.cwd)
        self.tmp.cleanup()

    def plan(self, args, stdin=b""):
        return ccache_cc.plan("ccache", "gcc", args.split(), read_stdin=lambda: stdin, objects_dir="obj")

    def test_unity_link_compiles_stdin_from_a_file_then_links(self):
        src = b'#include "game/a.c"\n'
        cmds = self.plan("-g -I. -fPIC -shared -Wl,-rpath,x -x c -o build/lib/libgame.so - common/mpq.c -Lbuild/lib "
                         "-lshared -lm", src)
        unity = "build/ccache/stdin-" + __import__("hashlib").sha1(src).hexdigest()[:16] + ".c"
        self.assertEqual(Path(unity).read_bytes(), src)
        self.assertEqual(cmds, [
            ["ccache", "gcc", "-g", "-I.", "-fPIC", self.prefix, "-iquote", ".", "-c", "-x", "c", unity, "-o",
             os.path.join("obj", "0.o")],
            ["ccache", "gcc", "-g", "-I.", "-fPIC", self.prefix, "-iquote", ".", "-c", "-x", "c", "common/mpq.c",
             "-o", os.path.join("obj", "1.o")],
            ["gcc", "-g", "-I.", "-fPIC", "-shared", "-Wl,-rpath,x", "-o", "build/lib/libgame.so",
             os.path.join("obj", "0.o"), os.path.join("obj", "1.o"), "-Lbuild/lib", "-lshared", "-lm"]])

    def test_test_program_keeps_its_link_order(self):
        cmds = self.plan("-O0 -DBZ_TESTS -o build/bin/t tests/a.c tests/b.c -Wl,--gc-sections -lshared")
        self.assertEqual([c[0] for c in cmds], ["ccache", "ccache", "gcc"])
        self.assertNotIn("-iquote", cmds[0])  # no standard input, nothing to resolve differently
        self.assertEqual(cmds[-1], ["gcc", "-O0", "-DBZ_TESTS", "-o", "build/bin/t", os.path.join("obj", "0.o"),
                                    os.path.join("obj", "1.o"), "-Wl,--gc-sections", "-lshared"])

    def test_syntax_check_of_stdin_goes_through_ccache(self):
        cmds = self.plan("-Wall -fsyntax-only -x c -", b"int x;\n")
        self.assertEqual(len(cmds), 1)
        self.assertEqual(cmds[0][:4], ["ccache", "gcc", self.prefix, "-iquote"])
        self.assertTrue(cmds[0][-1].startswith("build/ccache/stdin-"))

    def test_syntax_check_of_several_sources_checks_each(self):
        cmds = self.plan("-Wall -fsyntax-only -x c - common/mpq.c", b"int x;\n")
        self.assertEqual(len(cmds), 2)
        self.assertEqual(cmds[1], ["ccache", "gcc", "-Wall", "-fsyntax-only", self.prefix, "-iquote", ".", "-x", "c",
                                   "common/mpq.c"])
        self.assertTrue(cmds[0][-1].startswith("build/ccache/stdin-"))

    def test_object_compile_keeps_its_own_arguments(self):
        cmds = self.plan("-MMD -MP -MF o.d -c a.c -o o.o")
        self.assertEqual(cmds, [["ccache", "gcc", self.prefix, "-MMD", "-MP", "-MF", "o.d", "-c", "a.c", "-o",
                                 "o.o"]])

    def test_what_ccache_would_not_cache_goes_to_the_compiler_unchanged(self):
        for args in ("-MM -MP -MT t a.c b.c", "-E a.c", "-o t a.o b.o -lm", "-c a.c b.c"):
            self.assertEqual(self.plan(args), [["gcc", *args.split()]], args)
        self.assertFalse(Path("build/ccache").exists())  # standard input is left for the compiler to read

    def test_res_after_x_none_is_a_link_input(self):
        cmds = self.plan("-x c -o app.exe - -x none app.res -lSDL2", b"int main(void){return 0;}\n")
        self.assertEqual(len(cmds), 2)
        self.assertEqual(cmds[-1], ["gcc", "-o", "app.exe", os.path.join("obj", "0.o"), "app.res", "-lSDL2"])


if __name__ == "__main__":
    unittest.main()

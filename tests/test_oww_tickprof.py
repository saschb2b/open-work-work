#!/usr/bin/env python3
"""tools/oww_tickprof.py (tools/oww.py tick --profile): tickprof.c's samples become self and inclusive shares
(docs/diagnostic-tools.md#function-level-profile-of-the-server-tick). Made-up samples and mappings; on Linux one
real run of the sampler on a small program built here. make test-oww-tick runs this."""
from pathlib import Path
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import oww_tickprof  # noqa: E402

MAPS = """\
55d000000000-55d000001000 r--p 00000000 08:01 1 /bin/game
55d000001000-55d000005000 r-xp 00001000 08:01 1 /bin/game
7f0000000000-7f0000010000 r--p 00000000 08:01 2 /lib/libshared.so
7f0000010000-7f0000020000 r-xp 00010000 08:01 2 /lib/libshared.so
7f0000030000-7f0000031000 rw-p 00000000 00:00 0
7ffd00000000-7ffd00001000 r-xp 00000000 00:00 0 [vdso]
"""

# a C program whose hot loop runs only under prof_root, with a cooler function beside it
PROGRAM = r"""
#include <stdio.h>
#include <time.h>
volatile double sink;
__attribute__((noinline)) void prof_hot(void) { for (int i = 0; i < 4000000; i++) sink += i * 0.5; }
__attribute__((noinline)) void prof_cool(void) { for (int i = 0; i < 400000; i++) sink += i * 0.5; }
__attribute__((noinline)) void prof_root(void) { prof_hot(); prof_cool(); }
int main(void) {
    clock_t end = clock() + CLOCKS_PER_SEC / 2;
    while (clock() < end) prof_root();
    printf("%f\n", sink);
    return 0;
}
"""


def sample_file(samples, interval=2000, lost=0) -> bytes:
    out = oww_tickprof.MAGIC + struct.pack("<3I", interval, len(samples), lost)
    for tid, pcs in samples:
        out += struct.pack(f"<2I{len(pcs)}Q", tid, len(pcs), *pcs)
    return out


class Files(unittest.TestCase):
    def test_reads_the_samples_leaf_first(self):
        data = sample_file([(7, (0x10, 0x20, 0x30)), (8, ())], interval=1000, lost=3)
        self.assertEqual(oww_tickprof.read_samples(data), (1000, 3, [(7, (0x10, 0x20, 0x30)), (8, ())]))

    def test_refuses_another_file(self):
        with self.assertRaises(ValueError):
            oww_tickprof.read_samples(b"ELF....." + bytes(12))

    def test_keeps_executable_mappings_of_files_with_their_load_base(self):
        """The base is the file's mapping at offset 0, not its executable one: a shared object's file addresses
        count from where its first segment was put."""
        self.assertEqual(oww_tickprof.read_maps(MAPS), [
            (0x55d000001000, 0x55d000005000, "/bin/game", 0x55d000000000),
            (0x7f0000010000, 0x7f0000020000, "/lib/libshared.so", 0x7f0000000000)])


class Resolve(unittest.TestCase):
    def setUp(self):
        self.asked = {}

    def names(self, path, addrs):
        self.asked[path] = addrs
        return [{0x1234: "G_RunEntities", 0x10010: "Vector3_add"}.get(a, "??") for a in addrs]

    def test_one_lookup_per_module_at_addresses_less_the_load_base(self):
        maps = oww_tickprof.read_maps(MAPS)
        named = oww_tickprof.resolve({0x55d000001234, 0x7f0000010010, 0x7f0000010500, 0x1}, maps, self.names)
        self.assertEqual(named, {0x55d000001234: "G_RunEntities", 0x7f0000010010: "Vector3_add",
                                 0x7f0000010500: "?? (libshared.so)", 0x1: "[unmapped]"})
        self.assertEqual(sorted(self.asked["/lib/libshared.so"]), [0x10010, 0x10500])

    def test_a_callers_return_address_is_looked_up_one_byte_back(self):
        """A call as a function's last instruction returns past its end, into the next function."""
        maps = oww_tickprof.read_maps(MAPS)
        funcs = oww_tickprof.stacks([(1, (0x55d000001234, 0x7f0000010011))], maps, self.names)
        self.assertEqual(funcs, [["G_RunEntities", "Vector3_add"]])


class Report(unittest.TestCase):
    FUNCS = [["path", "G_RunEntities", "G_RunFrame", "SV_FrameWorker"]] * 6 + \
            [["jass", "G_RunFrame", "SV_FrameWorker"]] * 2 + \
            [["snap", "SV_FrameWorker"]] * 2 + \
            [["R_Draw", "main"]] * 10

    def rows(self, lines, title):
        at = next(i for i, line in enumerate(lines) if line.startswith(title))
        out = []
        for line in lines[at + 1:]:
            if not line.startswith(" "):
                break
            self_pct, incl_pct, name = line.split()
            out.append((name, float(self_pct), float(incl_pct)))
        return out

    def test_shares_are_of_the_samples_under_the_root(self):
        found, lines = oww_tickprof.report(self.FUNCS, 2000, 0, "SV_FrameWorker,SV_Frame", 3)
        self.assertTrue(found)
        self.assertIn("20 samples of 2 ms CPU (0.0 s), 10 (50.0%) under SV_Frame|SV_FrameWorker", lines[0])
        self.assertEqual(self.rows(lines, "by self"), [("path", 60.0, 60.0), ("jass", 20.0, 20.0), ("snap", 20.0, 20.0)])
        self.assertEqual(self.rows(lines, "by inclusive"),
                         [("SV_FrameWorker", 0.0, 100.0), ("G_RunFrame", 0.0, 80.0), ("path", 60.0, 60.0)])

    def test_callers_above_the_root_are_left_out(self):
        funcs = [["path", "SV_FrameInternal", "Main_Frame", "main"], ["fow", "SV_FrameInternal", "main"]]
        found, lines = oww_tickprof.report(funcs, 2000, 0, "SV_FrameInternal", 5)
        self.assertEqual([name for name, _, _ in self.rows(lines, "by inclusive")], ["SV_FrameInternal", "path", "fow"])

    def test_under_nothing_is_every_thread(self):
        found, lines = oww_tickprof.report(self.FUNCS, 2000, 4, "", 1)
        self.assertTrue(found)
        self.assertIn("20 (100.0%) in all threads; 4 past the buffer were dropped", lines[0])
        self.assertEqual(self.rows(lines, "by self"), [("R_Draw", 50.0, 50.0)])

    def test_a_root_no_sample_passes_names_the_most_sampled(self):
        found, lines = oww_tickprof.report(self.FUNCS, 2000, 0, "G_Missing", 3)
        self.assertFalse(found)
        self.assertIn("no sample under G_Missing", lines[1])
        self.assertIn("R_Draw, path", lines[1])

    def test_no_samples_file_says_the_game_did_not_exit(self):
        with tempfile.TemporaryDirectory() as tmp:
            lines = oww_tickprof.summarize(Path(tmp) / "x.prof")
        self.assertIn("did not reach its normal exit", lines[0])


class Platform(unittest.TestCase):
    def test_says_why_outside_linux(self):
        with mock.patch.object(oww_tickprof.sys, "platform", "darwin"):
            self.assertIn("Linux only", oww_tickprof.unsupported())
        with mock.patch.object(oww_tickprof.sys, "platform", "win32"):
            self.assertIn("Linux only", oww_tickprof.unsupported())

    def test_says_why_without_addr2line(self):
        with mock.patch.object(oww_tickprof.sys, "platform", "linux"), \
                mock.patch.object(oww_tickprof.shutil, "which", lambda name: None if name == "addr2line" else name):
            self.assertIn("binutils", oww_tickprof.unsupported())


@unittest.skipIf(oww_tickprof.unsupported(), "the sampler runs on Linux with cc and addr2line")
class Sampler(unittest.TestCase):
    def test_the_hot_function_under_the_root_leads(self):
        """tickprof.c preloaded into a program that spins half a CPU second: the samples resolve to its functions,
        prof_hot about ten times prof_cool, both under prof_root."""
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            library, why = oww_tickprof.build(tmp / "libtickprof.so")
            self.assertIsNotNone(library, why)
            (tmp / "p.c").write_text(PROGRAM, encoding="utf-8")
            cc = shutil.which("cc") or shutil.which("gcc")
            subprocess.run([cc, "-O1", "-o", str(tmp / "p"), str(tmp / "p.c")], check=True)
            env = {**os.environ, "LD_PRELOAD": str(library), "OWW_PROF_OUT": str(tmp / "p.prof"), "OWW_PROF_US": "1000"}
            subprocess.run([str(tmp / "p")], check=True, env=env, capture_output=True, timeout=60)
            interval, lost, samples = oww_tickprof.read_samples((tmp / "p.prof").read_bytes())
            self.assertEqual((interval, lost), (1000, 0))
            self.assertGreater(len(samples), 100)
            lines = oww_tickprof.summarize(tmp / "p.prof", "prof_root", 2)
            self.assertIn("by self time", lines[1])
            self.assertTrue(lines[2].split()[-1] == "prof_hot", lines)
            self.assertGreater(float(lines[2].split()[0]), 70.0, lines)
            self.assertTrue((tmp / "p.profile.txt").exists())


if __name__ == "__main__":
    unittest.main()

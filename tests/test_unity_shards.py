#!/usr/bin/env python3
"""tools/unity_shards.awk: a module's sources split into stable shards, rewritten only when their text changes."""

from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SCRIPT = ROOT / "tools/unity_shards.awk"
AWK = shutil.which("awk")


def run(out, sources, n=4, **opts):
    """Runs the script as the Makefile does and answers the objects it printed."""
    args = [AWK, "-v", f"dir={out}", "-v", f"n={n}"]
    for name, value in opts.items():
        args += ["-v", f"{name}={value}"]
    text = "".join(f"{s}\n" for s in sorted(sources))
    done = subprocess.run(args + ["-f", str(SCRIPT)], input=text, capture_output=True, text=True, check=True)
    return done.stdout.split()


def includes(path):
    return [line.split('"')[1] for line in path.read_text(encoding="utf-8").splitlines() if line.startswith("#include")]


@unittest.skipUnless(AWK, "awk is not installed")
class UnityShardsTest(unittest.TestCase):
    def setUp(self):
        self.dir = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.dir)
        self.sources = [f"mod/f{i:02d}.c" for i in range(40)]

    def shards(self):
        return {p.name: includes(p) for p in sorted(self.dir.glob("[0-9][0-9].c"))}

    def test_every_source_lands_in_exactly_one_shard(self):
        objects = run(self.dir, self.sources)
        listed = [s for files in self.shards().values() for s in files]
        self.assertEqual(sorted(listed), sorted(self.sources))
        self.assertEqual(objects, [str(self.dir / n.replace(".c", ".o")) for n in self.shards()])
        for files in self.shards().values():
            self.assertEqual(files, sorted(files), "a shard keeps the sorted order of its sources")

    def test_adding_a_source_rewrites_only_its_own_shard(self):
        run(self.dir, self.sources)
        old = self.shards()
        stamps = {p.name: p.stat().st_mtime_ns for p in self.dir.glob("*.c")}
        run(self.dir, self.sources + ["mod/new.c"])
        changed = [n for n, files in self.shards().items() if files != old.get(n)]
        self.assertEqual(len(changed), 1)
        self.assertIn("mod/new.c", self.shards()[changed[0]])
        for p in self.dir.glob("*.c"):
            if p.name not in changed:
                self.assertEqual(p.stat().st_mtime_ns, stamps[p.name], f"{p.name} was rewritten unchanged")

    def test_group_shares_one_unit_in_the_order_given(self):
        objects = run(self.dir, self.sources + ["mod/world.c"], group="mod/world.c mod/f03.c")
        self.assertEqual(includes(self.dir / "group.c"), ["mod/world.c", "mod/f03.c"])
        self.assertIn(str(self.dir / "group.o"), objects)
        self.assertNotIn("mod/f03.c", [s for files in self.shards().values() for s in files])

    def test_once_and_flags(self):
        objects = run(self.dir, self.sources, once="lib/impl.h", flags="-O0 -DX")
        self.assertEqual(includes(self.dir / "once.c"), ["lib/impl.h"])
        self.assertEqual(objects[-1], str(self.dir / "once.o"))
        self.assertEqual((self.dir / "flags").read_text(encoding="utf-8"), "-O0 -DX\n")
        run(self.dir, self.sources, once="lib/impl.h", flags="-O2 -DX")
        self.assertEqual((self.dir / "flags").read_text(encoding="utf-8"), "-O2 -DX\n")

    def test_one_shard_is_the_whole_module(self):
        objects = run(self.dir, self.sources, n=1)
        self.assertEqual(objects, [str(self.dir / "00.o")])
        self.assertEqual(includes(self.dir / "00.c"), sorted(self.sources))


if __name__ == "__main__":
    unittest.main()

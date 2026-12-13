"""Check runner selection and the production commands target without a hosted runner."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
CI = (ROOT / ".github/workflows/ci.yml").read_text(encoding="utf-8")


class Throughput(unittest.TestCase):
    def test_drafts_defer_builds_and_ready_rechecks_the_head(self):
        self.assertIn("ready_for_review", CI)
        self.assertIn("converted_to_draft", CI)
        self.assertIn("github.event.pull_request.draft", CI)

    def test_compiler_and_dependency_caches(self):
        self.assertIn("CCACHE_DIR", CI)
        for job in ("windows", "macos"):
            section = CI.split(f"\n  {job}:\n")[1].split("      - name: Build (BUILD")[0]
            self.assertIn("uses: ./.github/actions/ffmpeg", section)
        cache = (ROOT / ".github/actions/ffmpeg/action.yml").read_text(encoding="utf-8")
        for field in ("runner.os", "runner.arch", "steps.compiler.outputs.id", "dist-scripts/ffmpeg/build.sh"):
            self.assertIn(field, cache.split("key: ")[1].splitlines()[0])
        self.assertIn("if: steps.cache.outputs.cache-hit != 'true'", cache)
        self.assertIn("run: bash dist-scripts/ffmpeg/build.sh", cache)

    def test_commands_compile_individual_objects_and_run_distinct_shards(self):
        unset = ("MAKEFLAGS", "MFLAGS", "MAKELEVEL", "TEST_SHARD", "TEST_ORDER")
        env = {k: v for k, v in os.environ.items() if k not in unset}
        result = subprocess.run(["make", "-n", "test-commands", "BIN_DIR=build/plan/bin",
                                 "TEST_JUNIT_DIR=build/plan/reports"], cwd=ROOT, env=env, check=True,
                                text=True, capture_output=True)
        plan = result.stdout.splitlines()
        compiles = [line for line in plan if " -c " in line and "client/cl_editor.c" in line]
        self.assertTrue(any(" -MMD " in line and "client/cl_launcher.c" not in line for line in compiles))
        runs = [line for line in plan if "TEST_SHARD=" in line]
        self.assertEqual(len(runs), 4)
        for i in range(4):
            self.assertTrue(any(f"{i}/4" in line and f"test-commands-{i}.xml" in line for line in runs))

    def test_header_rebuild_missing_dependencies_and_source_removal(self):
        # Exercise the production rules in a private tree. A dry run cannot catch an unnecessary warm rebuild.
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            shutil.copyfile(ROOT / "games/warcraft-3/commands.mk", root / "commands.mk")
            (root / "Makefile").write_text("BIN_DIR := out/bin\nWC3_DIR := .\ninclude commands.mk\n", encoding="utf-8")
            (root / "game.mk").touch()
            (root / "one.c").write_text('#include "one.h"\nint one;\n', encoding="utf-8")
            (root / "one.h").touch()
            (root / "two.c").write_text("int two;\n", encoding="utf-8")
            obj = root / "out/obj/commands"
            first, second = obj / "one.o", obj / "two.o"
            link = obj / "link.rsp"

            def build(sources):
                targets = [f"out/obj/commands/{name}.o" for name in sources]
                args = ["make", "-j2", "CCACHE=", "COMMAND_SRCS=" + " ".join(name + ".c" for name in sources)]
                env = {k: v for k, v in os.environ.items() if k not in ("MAKEFLAGS", "MFLAGS", "MAKELEVEL")}
                subprocess.run([*args, *targets, "out/obj/commands/link.rsp"], cwd=root, env=env, check=True)

            build(["one", "two"])
            for path in root.iterdir():
                if path.is_file():
                    os.utime(path, (1000, 1000))
            for path in (first, second, link):
                os.utime(path, (2000, 2000))
            build(["one", "two"])
            self.assertEqual([p.stat().st_mtime for p in (first, second, link)], [2000] * 3)
            (root / "one.h").touch()
            build(["one", "two"])
            self.assertGreater(first.stat().st_mtime, 2000)
            self.assertEqual(second.stat().st_mtime, 2000)
            second.with_suffix(".d").unlink()
            build(["two"])
            self.assertGreater(second.stat().st_mtime, 2000)
            self.assertEqual(link.read_text(encoding="utf-8").splitlines(), ["out/obj/commands/two.o"])


if __name__ == "__main__":
    unittest.main()

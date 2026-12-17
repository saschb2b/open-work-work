"""Exercise CI selection, production build dependencies and port source lists on the host."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
CI = (ROOT / ".github/workflows/ci.yml").read_text(encoding="utf-8")


class Throughput(unittest.TestCase):
    def test_module_rebuilds_only_header_consumers_and_recovers_lost_depfiles(self):
        # Exercise the actual editor schema with two tiny objects in a private output tree.
        (ROOT / "build").mkdir(exist_ok=True)
        with tempfile.TemporaryDirectory(dir=ROOT / "build") as folder:
            base = Path(folder).relative_to(ROOT)
            for name, body in {"one.c": '#include "private.h"\nint one;\n', "two.c": "int two;\n",
                               "private.h": '#include "nested.h"\n', "nested.h": ""}.items():
                (ROOT / base / name).write_text(body, encoding="utf-8")
            recipe = """sources := $(addprefix $(fixture)/,$(files))
$(eval $(call src_lib_schema,$(LIB_DIR)/sample.so,,sample,-fPIC,$(sources),))
"""
            env = {k: v for k, v in os.environ.items() if k not in ("MAKEFLAGS", "MFLAGS", "MAKELEVEL")}

            def build(*args, files="one.c two.c"):
                return subprocess.run(
                    ["make", "--no-print-directory", "-f", "Makefile", "-f", "-", f"fixture={base}",
                     f"LIB_DIR={base}/lib", f"BIN_DIR={base}/bin", f"SERVER_HEADERS={base}/private.h",
                     f"files={files}", *args, f"{base}/lib/sample.so"],
                    input=recipe, cwd=ROOT, env=env, text=True, capture_output=True, check=True).stdout

            build()
            objects = ROOT / base / "obj/sample/x" / base
            first, second = objects / "one.o", objects / "two.o"
            for path in (first, second):
                self.assertTrue(path.is_file())
            self.assertNotIn("[sample]", build())
            for header in ("private.h", "nested.h"):
                with self.subTest(header=header):
                    plan = build("-n", "-W", str(base / header))
                    self.assertIn("one.c", plan)
                    self.assertNotIn("two.c", plan)
            second.with_suffix(".d").unlink()
            with self.subTest(missing_depfile=True):
                self.assertIn("[sample]", build())
                self.assertTrue(second.with_suffix(".d").is_file())
            with self.subTest(source_removed=True):
                self.assertIn("[sample]", build(files="one.c"))
                self.assertNotIn("[sample]", build(files="one.c"))

    def test_ports_ship_only_runtime_game_sources(self):
        game = ROOT / "games/warcraft-3/game"
        expected = {p.resolve() for p in game.rglob("*.c") if "tests" not in p.relative_to(game).parts}

        def verify(paths):
            actual = {p.resolve() for p in paths if game in p.resolve().parents}
            self.assertEqual(sorted(expected - actual)[:3], [])
            self.assertEqual(sorted(actual - expected)[:3], [])

        def includes(unit):
            return (unit.parent / line.split('"')[1] for line in unit.read_text(encoding="utf-8").splitlines()
                    if line.startswith('#include "'))

        with tempfile.TemporaryDirectory() as folder:
            out = Path(folder)
            with self.subTest(port="web"):
                subprocess.run([sys.executable, "port/web/build-engine.py", "--check", "--out", folder],
                               cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
                verify(includes(out / "game_unity.c"))
            with self.subTest(port="ipad"):
                env = {k: v for k, v in os.environ.items() if k not in ("MAKEFLAGS", "MFLAGS", "MAKELEVEL")}
                result = subprocess.run(["make", "-sf", "packaging/ipad/build.mk", "-f", "-", "sources",
                                         "SDK_PATH=", "SDK_VERSION="], cwd=ROOT, env=env, text=True, check=True,
                                        input="sources:\n\t@echo $(GAME_SRCS)\n", capture_output=True)
                verify(ROOT / name for name in result.stdout.split())
            if shutil.which("cmake"):
                with self.subTest(port="android"):
                    # Run the source generator on the host. No Android libraries are linked.
                    (out / "include").mkdir()
                    (out / "CMakeLists.txt").write_text("add_library(SDL2::SDL2 INTERFACE IMPORTED GLOBAL)\n")
                    subprocess.run(["cmake", "-S", "packaging/android", "-B", str(out / "android"),
                                    "-DANDROID=ON", "-DBZ_ANDROID_GAME=ON", f"-DSDL_SOURCE_DIR={out}"],
                                   cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
                    verify(includes(out / "android/realm_game_unity.c"))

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

    def test_tool_compiles_record_actual_includes_outside_bin(self):
        env = {k: v for k, v in os.environ.items() if k not in ("MAKEFLAGS", "MFLAGS", "MAKELEVEL")}
        (ROOT / "build").mkdir(exist_ok=True)
        with tempfile.TemporaryDirectory(dir=ROOT / "build") as folder:
            base = Path(folder).relative_to(ROOT)
            result = subprocess.run(["make", "-n", "ability_map", "jass-tool", f"BIN_DIR={base}/bin",
                                     f"LIB_DIR={base}/lib"], cwd=ROOT, env=env, text=True, capture_output=True, check=True)
            for name in ("ability_map", "jass"):
                with self.subTest(tool=name):
                    line = next(s for s in result.stdout.splitlines() if f"tools/{name}.c" in s and " -o " in s)
                    self.assertIn(" -MMD ", line)
                    self.assertIn(f" -MF {base}/obj/tools/{name}.d ", line)
                    self.assertIn(f" -MT {base}/bin/{name} ", line)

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

#!/usr/bin/env python3
"""PortMaster aarch64 packaging, verifier, launcher, metadata, and CI/Release workflow tests."""

import importlib.util
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest
from unittest.mock import patch
from xml.etree import ElementTree as ET
import zipfile

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("portmaster_verify", ROOT / "dist-scripts/portmaster/verify.py")
verify = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(verify)

PM_DIR = ROOT / "dist-scripts/portmaster"


def png_size(path: Path) -> tuple[int, int]:
    data = path.read_bytes()
    assert data[:8] == b"\x89PNG\r\n\x1a\n", f"{path} is not a PNG"
    assert data[12:16] == b"IHDR", f"{path} missing IHDR"
    return struct.unpack(">II", data[16:24])


def write_synthetic_zip(dest: Path, *, omit=(), extra=(), mode_overrides=None, symlink=None) -> Path:
    """Create a valid synthetic PortMaster zip (no binaries executed) for verifier testing."""
    mode_overrides = mode_overrides or {}
    entries = {
        "open-work-work.sh": (b"#!/bin/bash\n", 0o100755),
        "open-work-work/openwarcraft3.aarch64": (b"\x7fELF", 0o100755),
        "open-work-work/isoextract.aarch64": (b"\x7fELF", 0o100755),
        "open-work-work/wc3setup.aarch64": (b"\x7fELF", 0o100755),
        "open-work-work/port.json": ((PM_DIR / "port.json").read_bytes(), 0o100644),
        "open-work-work/gameinfo.xml": ((PM_DIR / "gameinfo.xml").read_bytes(), 0o100644),
        "open-work-work/cover.png": ((PM_DIR / "cover.png").read_bytes(), 0o100644),
        "open-work-work/README.md": ((PM_DIR / "README.md").read_bytes(), 0o100644),
        "open-work-work/WC3-ISO-IMPORT.md": ((PM_DIR / "WC3-ISO-IMPORT.md").read_bytes(), 0o100644),
        "open-work-work/share/warcraft-3/config.cfg": (b'seta cl_gamepad "1"\n', 0o100644),
        "open-work-work/licenses/EULA.txt": ((ROOT / "EULA.txt").read_bytes(), 0o100644),
        "open-work-work/licenses/open-work-work-LICENSE.txt": ((ROOT / "LICENSE").read_bytes(), 0o100644),
        "open-work-work/licenses/ffmpeg/COPYING.LGPLv2.1": (b"LGPL 2.1\n", 0o100644),
        "open-work-work/licenses/ffmpeg/SOURCE.txt": (b"FFmpeg 8.1.4\n", 0o100644),
        "open-work-work/gamefiles/warcraft-3/.gitkeep": (b"", 0o100644),
    }
    for lib in verify.REQUIRED_ENGINE_LIBS:
        entries[f"open-work-work/libs.aarch64/{lib}"] = (b"\x7fELF", 0o100755)
    for stem, major in (
        ("libavcodec", 62),
        ("libavformat", 62),
        ("libavutil", 60),
        ("libswscale", 9),
        ("libswresample", 6),
    ):
        entries[f"open-work-work/ffmpeg.aarch64/{stem}.so.{major}"] = (b"\x7fELF", 0o100755)
    for name in omit:
        entries.pop(name, None)
    for name, payload, mode in extra:
        entries[name] = (payload, mode)

    with zipfile.ZipFile(dest, "w", compression=zipfile.ZIP_DEFLATED) as zf:
        for name, (payload, mode) in sorted(entries.items()):
            info = zipfile.ZipInfo(name)
            info.external_attr = (mode_overrides.get(name, mode)) << 16
            zf.writestr(info, payload)
        if symlink:
            name, target = symlink
            info = zipfile.ZipInfo(name)
            info.external_attr = 0o120777 << 16
            zf.writestr(info, target.encode("utf-8"))
    return dest


class PortMasterBuildTests(unittest.TestCase):
    def test_portmaster_metadata_artwork_and_docs_exist(self):
        manifest = json.loads((PM_DIR / "port.json").read_text(encoding="utf-8"))
        self.assertEqual(manifest["items"], ["open-work-work.sh", "open-work-work"])
        self.assertEqual(manifest["attr"]["title"], "Open Work Work")
        self.assertIn("aarch64", manifest["attr"]["arch"])
        self.assertIs(manifest["attr"]["rtr"], False)
        self.assertTrue(manifest["attr"]["inst"])

        root = ET.fromstring((PM_DIR / "gameinfo.xml").read_text(encoding="utf-8"))
        self.assertEqual(root.findtext("game/path"), "./open-work-work.sh")
        self.assertEqual(root.findtext("game/image"), "./open-work-work/cover.png")

        self.assertEqual(png_size(PM_DIR / "cover.png"), (512, 512))
        readme = (PM_DIR / "README.md").read_text(encoding="utf-8")
        self.assertIn("War3.mpq", readme)
        self.assertIn("gamefiles/warcraft-3/", readme)

    def test_launcher_uses_native_sdl2_gamepad_and_kill_only_gptokeyb(self):
        launcher = (PM_DIR / "open-work-work.sh").read_text(encoding="utf-8")
        self.assertIn('export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"', launcher)
        self.assertIn('export LD_LIBRARY_PATH="$GAMEDIR/libs.${DEVICE_ARCH}:$LD_LIBRARY_PATH"', launcher)
        self.assertIn('export LD_LIBRARY_PATH="$GAMEDIR/ffmpeg.${DEVICE_ARCH}:$LD_LIBRARY_PATH"', launcher)
        self.assertIn('$GPTOKEYB "openwarcraft3.${DEVICE_ARCH}" &', launcher)
        # Never attach a gptk2 mouse/key remapping file that fights native SDL2 controller input.
        for line in launcher.splitlines():
            stripped = line.strip()
            if stripped.startswith("#"):
                continue
            self.assertNotIn("gptk", stripped, f"active launcher line must not bind gptk: {stripped}")
        self.assertIn("+set cl_gamepad 1", launcher)
        self.assertIn("pm_finish", launcher)

    def test_dockerfile_and_scripts_use_bullseye_cross_and_unified_lgpl_ffmpeg(self):
        dockerfile = (PM_DIR / "Dockerfile").read_text(encoding="utf-8")
        self.assertIn("FROM debian/eol:bullseye", dockerfile)
        self.assertIn("crossbuild-essential-arm64", dockerfile)
        self.assertIn("libsdl2-dev:arm64", dockerfile)
        self.assertIn("libgles2-mesa-dev:arm64", dockerfile)
        self.assertNotIn("ubuntu:22.04", dockerfile)
        self.assertNotIn("apt-get source ffmpeg", dockerfile)
        self.assertNotIn("libavformat-dev", dockerfile)

        ffmpeg_build = (ROOT / "dist-scripts/ffmpeg/build.sh").read_text(encoding="utf-8")
        self.assertIn("--enable-cross-compile", ffmpeg_build)
        self.assertIn("--cross-prefix=", ffmpeg_build)

        build_sh = (PM_DIR / "build.sh").read_text(encoding="utf-8")
        for token in (
            "CROSS_PREFIX=aarch64-linux-gnu-",
            "FFMPEG_ARCH=aarch64",
            "dist-scripts/ffmpeg/build.sh",
            "CC=aarch64-linux-gnu-gcc",
            "GL_BACKEND=gles3",
            "WERROR=1",
            'OWW_VERSION="$OWW_VERSION"',
            "dist-scripts/portmaster/package.sh",
        ):
            self.assertIn(token, build_sh)

        package_sh = (PM_DIR / "package.sh").read_text(encoding="utf-8")
        for token in (
            "Open-Work-Work-${version}-portmaster-aarch64.zip",
            "EULA.txt",
            "COPYING.LGPLv2.1",
            "SOURCE.txt",
            "verify.py",
            "--check-runtime",
            "cp -L",
        ):
            self.assertIn(token, package_sh)

    def test_verify_zip_entries_accepts_valid_archive_and_rejects_defects(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            good = write_synthetic_zip(root / "good.zip")
            self.assertEqual(verify.verify_zip_entries(good), [])

            missing_eula = write_synthetic_zip(root / "no-eula.zip", omit=("open-work-work/licenses/EULA.txt",))
            self.assertTrue(any("EULA.txt" in e for e in verify.verify_zip_entries(missing_eula)))

            non_exec = write_synthetic_zip(
                root / "no-exec.zip", mode_overrides={"open-work-work.sh": 0o100644}
            )
            self.assertTrue(any("executable bit missing" in e for e in verify.verify_zip_entries(non_exec)))

            with_retail = write_synthetic_zip(
                root / "retail.zip",
                extra=[("open-work-work/gamefiles/warcraft-3/War3.mpq", b"MPQ", 0o100644)],
            )
            self.assertTrue(any("forbidden retail" in e for e in verify.verify_zip_entries(with_retail)))

            with_test_lib = write_synthetic_zip(
                root / "testlib.zip",
                extra=[("open-work-work/libs.aarch64/libgame-wc3-test.so", b"ELF", 0o100755)],
            )
            self.assertTrue(any("forbidden library" in e for e in verify.verify_zip_entries(with_test_lib)))

            with_symlink = write_synthetic_zip(
                root / "symlink.zip",
                symlink=("open-work-work/ffmpeg.aarch64/libavcodec.so.62.28.104", "libavcodec.so.62"),
            )
            self.assertTrue(any("symlink bundled" in e for e in verify.verify_zip_entries(with_symlink)))

    def test_verify_elf_binaries_enforces_arch_glibc_floor_and_needed_allowlist(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            good = write_synthetic_zip(root / "good.zip")
            extracted = root / "out"
            verify._extract_preserving_symlinks(good, extracted)

            def fake_run_ok(cmd, **_kwargs):
                if "-h" in cmd:
                    return subprocess.CompletedProcess(cmd, 0, "Class: ELF64\nMachine: AArch64\n", "")
                if "-d" in cmd:
                    out = (
                        " 0x0000000000000001 (NEEDED) Shared library: [libshared.so]\n"
                        " 0x0000000000000001 (NEEDED) Shared library: [libSDL2-2.0.so.0]\n"
                        " 0x0000000000000001 (NEEDED) Shared library: [libc.so.6]\n"
                    )
                    return subprocess.CompletedProcess(cmd, 0, out, "")
                return subprocess.CompletedProcess(cmd, 0, "00000000 GLIBC_2.29 pow\n", "")

            with patch.object(verify.subprocess, "run", side_effect=fake_run_ok):
                self.assertEqual(verify.verify_elf_binaries(extracted), [])

            def fake_run_bad(cmd, **_kwargs):
                if "-h" in cmd:
                    return subprocess.CompletedProcess(cmd, 0, "Class: ELF64\nMachine: Advanced Micro Devices X86-64\n", "")
                if "-d" in cmd:
                    return subprocess.CompletedProcess(
                        cmd, 0, " 0x0000000000000001 (NEEDED) Shared library: [libhostonly.so.1]\n", ""
                    )
                return subprocess.CompletedProcess(cmd, 0, "00000000 GLIBC_2.34 pthread_create\n", "")

            with patch.object(verify.subprocess, "run", side_effect=fake_run_bad):
                errors = verify.verify_elf_binaries(extracted)
            self.assertTrue(any("ELF64 AArch64" in e for e in errors))
            self.assertTrue(any("libhostonly.so.1" in e for e in errors))
            self.assertTrue(any("GLIBC_2.34" in e for e in errors))

    def test_workflows_wire_portmaster_ci_release_and_checksums(self):
        ci = (ROOT / ".github/workflows/ci.yml").read_text(encoding="utf-8")
        ci_pm = ci.split("\n  portmaster:\n")[1].split("\n  release-ready:\n")[0]
        self.assertIn("name: release build (PortMaster)", ci_pm)
        self.assertIn("bash dist-scripts/portmaster/build.sh dev dist", ci_pm)
        self.assertIn("Open-Work-Work-dev-portmaster-aarch64.zip", ci_pm)

        release = (ROOT / ".github/workflows/release.yml").read_text(encoding="utf-8")
        rel_pm = release.split("\n  portmaster:\n")[1].split("\n  publish:\n")[0]
        self.assertIn("needs: candidate", rel_pm)
        self.assertIn('bash dist-scripts/portmaster/build.sh "$VERSION" dist', rel_pm)
        self.assertIn("Open-Work-Work-${{ env.VERSION }}-portmaster-aarch64.zip", rel_pm)

        publish = release.split("\n  publish:\n")[1]
        self.assertIn('pattern: "@(linux|windows|macos|android|portmaster)"', publish)
        self.assertIn('"Open-Work-Work-$v-portmaster-aarch64.zip"', publish)


if __name__ == "__main__":
    unittest.main()

#!/usr/bin/env python3
"""macOS packaging and RecompLauncher manifest regressions; no macOS host required."""

import importlib.util
import json
from pathlib import Path
import plistlib
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("ffmpeg_check_license", ROOT / "dist-scripts/ffmpeg/check_license.py")
ffmpeg_check = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(ffmpeg_check)


class MacOSPackagingTests(unittest.TestCase):
    def test_ffmpeg_check_license_matches_macos_dylib_names(self):
        with tempfile.TemporaryDirectory() as directory:
            folder = Path(directory)
            for name in ffmpeg_check.LIBRARIES:
                (folder / f"lib{name}.60.dylib").write_bytes(b"")
            for name in ffmpeg_check.LIBRARIES:
                self.assertEqual(ffmpeg_check.library_file(folder, name).name, f"lib{name}.60.dylib")
            (folder / "libavcodec.61.dylib").write_bytes(b"")
            with self.assertRaisesRegex(RuntimeError, "2 avcodec libraries"):
                ffmpeg_check.library_file(folder, "avcodec")

    def test_info_plist_template_produces_valid_bundle_metadata(self):
        template = (ROOT / "dist-scripts/macos/Info.plist").read_text(encoding="utf-8")
        rendered = (template
                    .replace("@VERSION@", "0.7.0")
                    .replace("@SHORT_VERSION@", "0.7.0")
                    .replace("@MACOS_MIN@", "13.0"))
        data = plistlib.loads(rendered.encode("utf-8"))
        self.assertEqual(data["CFBundleExecutable"], "openwarcraft3")
        self.assertEqual(data["CFBundleIconFile"], "icon")
        self.assertEqual(data["CFBundleShortVersionString"], "0.7.0")
        self.assertEqual(data["LSMinimumSystemVersion"], "13.0")
        self.assertTrue(data["NSHighResolutionCapable"])
        self.assertTrue(data["GCSupportsControllerUserInteraction"])
        self.assertTrue(data["NSLocalNetworkUsageDescription"])

    def test_recomplauncher_manifest_supports_macos_app_bundle(self):
        manifest = json.loads((ROOT / "recomplauncher.json").read_text(encoding="utf-8"))
        self.assertIn("Open Work Work.app", manifest["start"]["program"])
        self.assertIn("Open Work Work.app", manifest["prepare"]["program"])
        self.assertEqual(manifest["system"]["macos"], {"version": "13.0", "graphics": {"opengl": "3.2"}})

    def test_release_workflow_and_package_script_agree_on_macos_artifacts(self):
        package = (ROOT / "dist-scripts/macos/package.sh").read_text(encoding="utf-8")
        release = (ROOT / ".github/workflows/release.yml").read_text(encoding="utf-8")
        ci = (ROOT / ".github/workflows/ci.yml").read_text(encoding="utf-8")
        self.assertIn("Open-Work-Work-$version-macos-$arch.dmg", package)
        self.assertIn("open-work-work-$version-macos-$arch.zip", package)
        self.assertIn("Open-Work-Work-${{ env.VERSION }}-macos-arm64.dmg", release)
        self.assertIn("open-work-work-${{ env.VERSION }}-macos-arm64.zip", release)
        self.assertIn("Open-Work-Work-dev-macos-arm64.dmg", ci)
        self.assertIn("open-work-work-dev-macos-arm64.zip", ci)

    def test_otool_parser_skips_universal_binary_headers(self):
        package = (ROOT / "dist-scripts/macos/package.sh").read_text(encoding="utf-8")
        self.assertIn("awk '/^[[:space:]]+/ {print $1}'", package)
        self.assertNotIn("otool -L \"$bin\" | tail -n +2", package)
        sample = (
            "build/package/macos/app/Open Work Work.app/Contents/lib/libEOSSDK-Mac-Shipping.dylib (architecture x86_64):\n"
            "\t@rpath/libEOSSDK-Mac-Shipping.dylib (compatibility version 1.0.0, current version 1.19.2)\n"
            "\t/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation (compatibility version 150.0.0)\n"
            "build/package/macos/app/Open Work Work.app/Contents/lib/libEOSSDK-Mac-Shipping.dylib (architecture arm64):\n"
            "\t@rpath/libEOSSDK-Mac-Shipping.dylib (compatibility version 1.0.0, current version 1.19.2)\n"
            "\t/usr/lib/libSystem.B.dylib (compatibility version 1.0.0, current version 1311.0.0)\n"
        )
        out = subprocess.run(
            ["awk", "/^[[:space:]]+/ {print $1}"],
            input=sample, text=True, capture_output=True, check=True,
        ).stdout.splitlines()
        self.assertEqual(out, [
            "@rpath/libEOSSDK-Mac-Shipping.dylib",
            "/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation",
            "@rpath/libEOSSDK-Mac-Shipping.dylib",
            "/usr/lib/libSystem.B.dylib",
        ])


if __name__ == "__main__":
    unittest.main()

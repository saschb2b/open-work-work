#!/usr/bin/env python3
"""Android release APK builder, manifest patching, icon asset, and workflow signing guard tests."""

import importlib.util
from pathlib import Path
import struct
import tempfile
import unittest
from xml.etree import ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("build_probe", ROOT / "tools/android/build_probe.py")
builder = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(builder)

ANDROID_NS = builder.ANDROID_NS
ATTR = lambda name: f"{{{ANDROID_NS}}}{name}"


def png_size(path: Path) -> tuple[int, int]:
    data = path.read_bytes()
    assert data[:8] == b"\x89PNG\r\n\x1a\n", f"{path} is not a PNG"
    assert data[12:16] == b"IHDR", f"{path} missing IHDR"
    return struct.unpack(">II", data[16:24])


class AndroidBuildTests(unittest.TestCase):
    def test_version_code_from_semver_is_monotonic_and_validated(self):
        self.assertEqual(builder.version_code_from_semver("0.0.1"), 1)
        self.assertEqual(builder.version_code_from_semver("0.1.0"), 100)
        self.assertEqual(builder.version_code_from_semver("0.18.0"), 1800)
        self.assertEqual(builder.version_code_from_semver("1.2.3"), 10203)
        self.assertLess(
            builder.version_code_from_semver("0.18.0"),
            builder.version_code_from_semver("0.18.1"),
        )
        self.assertLess(
            builder.version_code_from_semver("0.99.99"),
            builder.version_code_from_semver("1.0.0"),
        )
        for bad in ("0.0.0", "dev", "v0.18.0", "0.18", "0.100.0", "0.1.100", "0.1.0-rc1"):
            with self.subTest(version=bad), self.assertRaises(ValueError):
                builder.version_code_from_semver(bad)

    def test_prepare_manifest_release_strips_debug_and_instrumentation(self):
        source = (ROOT / "packaging/android/GameManifest.xml").read_text(encoding="utf-8")
        patched = builder.prepare_manifest(source, release=True, version="0.18.0")
        root = ET.fromstring(patched)
        self.assertEqual(root.attrib["package"], "io.github.saschb2b.openworkwork")
        self.assertEqual(root.attrib[ATTR("versionName")], "0.18.0")
        self.assertEqual(root.attrib[ATTR("versionCode")], "1800")
        app = root.find("application")
        self.assertIsNotNone(app)
        self.assertEqual(app.attrib[ATTR("debuggable")], "false")
        self.assertEqual(app.attrib[ATTR("icon")], "@mipmap/ic_launcher")
        self.assertEqual(app.attrib[ATTR("banner")], "@drawable/tv_banner")
        self.assertEqual(app.attrib[ATTR("isGame")], "true")
        self.assertEqual(app.attrib[ATTR("appCategory")], "game")
        self.assertIsNone(root.find("instrumentation"))

        features = {el.attrib.get(ATTR("name")): el.attrib.get(ATTR("required")) for el in root.findall("uses-feature")}
        self.assertEqual(features.get("android.hardware.gamepad"), "false")
        self.assertEqual(features.get("android.hardware.touchscreen"), "false")
        self.assertEqual(features.get("android.software.leanback"), "false")

        activities = {el.attrib[ATTR("name")]: el for el in app.findall("activity")}
        self.assertEqual(activities[".LauncherActivity"].attrib[ATTR("screenOrientation")], "sensorLandscape")
        self.assertEqual(activities[".GameActivity"].attrib[ATTR("screenOrientation")], "sensorLandscape")
        categories = {
            cat.attrib[ATTR("name")]
            for cat in activities[".LauncherActivity"].findall("intent-filter/category")
        }
        self.assertIn("android.intent.category.LAUNCHER", categories)
        self.assertIn("android.intent.category.LEANBACK_LAUNCHER", categories)

    def test_prepare_manifest_debug_preserves_debuggable_and_instrumentation(self):
        source = (ROOT / "packaging/android/GameManifest.xml").read_text(encoding="utf-8")
        patched = builder.prepare_manifest(source, release=False, version=None)
        root = ET.fromstring(patched)
        self.assertEqual(root.find("application").attrib[ATTR("debuggable")], "true")
        inst = root.find("instrumentation")
        self.assertIsNotNone(inst)
        self.assertEqual(inst.attrib[ATTR("name")], ".ImportTests")

        dev_release = builder.prepare_manifest(source, release=True, version="dev")
        dev_root = ET.fromstring(dev_release)
        self.assertEqual(dev_root.attrib[ATTR("versionName")], "dev")
        self.assertEqual(dev_root.attrib[ATTR("versionCode")], "1")
        self.assertEqual(dev_root.find("application").attrib[ATTR("debuggable")], "false")
        self.assertIsNone(dev_root.find("instrumentation"))

    def test_release_vs_debug_packaging_lists_and_filenames(self):
        self.assertIn("ImportTests.java", builder.java_sources(game=True, release=False))
        self.assertNotIn("ImportTests.java", builder.java_sources(game=True, release=True))
        self.assertEqual(builder.java_sources(game=False, release=False), ("ProbeActivity.java",))

        self.assertIn("realm_smoke", builder.native_libraries(game=True, release=False))
        self.assertNotIn("realm_smoke", builder.native_libraries(game=True, release=True))
        self.assertIn("warcraft3", builder.native_libraries(game=True, release=True))
        self.assertIn("mpqcheck", builder.native_libraries(game=True, release=True))
        self.assertEqual(builder.native_libraries(game=False, release=False), ("main",))

        self.assertEqual(builder.output_apk_name(game=False, release=False, version=None), "open-work-work-probe.apk")
        self.assertEqual(builder.output_apk_name(game=True, release=False, version=None), "open-work-work.apk")
        self.assertEqual(
            builder.output_apk_name(game=True, release=True, version="0.18.0"),
            "Open-Work-Work-0.18.0-android-arm64.apk",
        )
        self.assertEqual(
            builder.output_apk_name(game=True, release=True, version="dev"),
            "Open-Work-Work-dev-android-arm64.apk",
        )

    def test_keystore_password_resolution(self):
        env = {"MY_KS_PASS": "s3cr3t"}
        self.assertEqual(builder.resolve_keystore_password("env:MY_KS_PASS", env), "s3cr3t")
        self.assertEqual(builder.resolve_keystore_password("MY_KS_PASS", env), "s3cr3t")
        self.assertEqual(builder.resolve_keystore_password("pass:literal-pass", env), "literal-pass")
        self.assertEqual(builder.resolve_keystore_password("raw-value", env), "raw-value")
        with self.assertRaises(ValueError):
            builder.resolve_keystore_password("env:MISSING_PASS", env)
        with tempfile.TemporaryDirectory() as tmp:
            pw_file = Path(tmp) / "pw.txt"
            pw_file.write_text("from-file\nsecond-line\n", encoding="utf-8")
            self.assertEqual(builder.resolve_keystore_password(f"file:{pw_file}", env), "from-file")

    def test_cli_validation_guards_release_signing(self):
        parser = builder.build_parser()
        # Debug probe and game builds remain valid with no extra flags.
        builder.validate_build_args(parser.parse_args([]))
        builder.validate_build_args(parser.parse_args(["--game"]))
        # Signed release build.
        builder.validate_build_args(parser.parse_args([
            "--game", "--release", "--version", "0.18.0",
            "--keystore", "release.jks", "--keystore-pass", "env:ANDROID_KEYSTORE_PASSWORD",
            "--key-alias", "openworkwork",
        ]))
        # CI verification release build with explicit debug-sign escape hatch.
        builder.validate_build_args(parser.parse_args([
            "--game", "--release", "--allow-debug-sign", "--version", "dev",
        ]))
        # Invalid combinations must fail fast.
        invalid = [
            ["--release", "--version", "0.18.0", "--keystore", "k.jks", "--keystore-pass", "p"],
            ["--game", "--release", "--keystore", "k.jks", "--keystore-pass", "p"],
            ["--game", "--release", "--version", "0.18.0"],
            ["--game", "--release", "--version", "dev", "--keystore", "k.jks", "--keystore-pass", "p"],
            ["--game", "--keystore", "k.jks"],
            ["--game", "--keystore-pass", "p"],
        ]
        for argv in invalid:
            with self.subTest(argv=argv), self.assertRaises(ValueError):
                builder.validate_build_args(parser.parse_args(argv))

    def test_android_icon_and_banner_resources_exist_with_expected_dimensions(self):
        res = ROOT / "packaging/android/res"
        expected = {
            "mipmap-mdpi": (48, 108),
            "mipmap-hdpi": (72, 162),
            "mipmap-xhdpi": (96, 216),
            "mipmap-xxhdpi": (144, 324),
            "mipmap-xxxhdpi": (192, 432),
        }
        for folder, (legacy, fg) in expected.items():
            self.assertEqual(png_size(res / folder / "ic_launcher.png"), (legacy, legacy))
            self.assertEqual(png_size(res / folder / "ic_launcher_foreground.png"), (fg, fg))
        self.assertEqual(png_size(res / "drawable-xhdpi/tv_banner.png"), (320, 180))
        ET.fromstring((res / "mipmap-anydpi-v26/ic_launcher.xml").read_text(encoding="utf-8"))
        ET.fromstring((res / "values/ic_launcher.xml").read_text(encoding="utf-8"))

    def test_workflows_and_sdk_script_pin_toolchain_and_guard_release_signing(self):
        sdk_script = (ROOT / "tools/android/setup_sdk.sh").read_text(encoding="utf-8")
        for token in (
            "platforms;android-35",
            "build-tools;35.0.1",
            "ndk;28.2.13676358",
            "SDL2-2.32.10",
            builder.SDL_SHA256,
        ):
            self.assertIn(token, sdk_script)

        release = (ROOT / ".github/workflows/release.yml").read_text(encoding="utf-8")
        android_job = release.split("\n  android:\n")[1].split("\n  portmaster:\n")[0]
        for token in (
            "ANDROID_KEYSTORE_BASE64",
            "ANDROID_KEYSTORE_PASSWORD",
            "ANDROID_KEY_ALIAS",
            "if: steps.apk.outputs.signed == 'true'",
            "::warning title=No Android release key::",
            "Open-Work-Work-${{ env.VERSION }}-android-arm64.apk",
            "application-debuggable",
            "librealm_smoke",
        ):
            self.assertIn(token, android_job)

        publish = release.split("\n  publish:\n")[1]
        self.assertIn("pattern: \"@(linux|windows|macos|android|portmaster)\"", publish)
        self.assertIn('if [ -f "Open-Work-Work-$v-android-arm64.apk" ]; then', publish)

        ci = (ROOT / ".github/workflows/ci.yml").read_text(encoding="utf-8")
        ci_android = ci.split("\n  android:\n")[1].split("\n  portmaster:\n")[0]
        self.assertIn("Open-Work-Work-dev-android-arm64.apk", ci_android)
        self.assertIn("--allow-debug-sign", ci_android)
        self.assertIn("application-debuggable", ci_android)


if __name__ == "__main__":
    unittest.main()

#!/usr/bin/env python3
"""Build the SDL2/GLES3 probe or full WC3 Android APK (debug or signed release) using CMake and Android SDK tools."""
import argparse
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import sys
import time
from xml.etree import ElementTree as ET
import zipfile

ROOT = Path(__file__).resolve().parents[2]
PACKAGE = "io.github.saschb2b.openworkwork.probe"
ANDROID_NS = "http://schemas.android.com/apk/res/android"
SEMVER_RE = re.compile(r"^(\d+)\.(\d+)\.(\d+)$")
DEFAULT_BUILD_TOOLS = "35.0.1"
DEFAULT_NDK_VERSION = "28.2.13676358"
DEFAULT_SDL_VERSION = "2.32.10"
SDL_SHA256 = "5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165"
KEYSTORE_PASS_ENV = "OWW_ANDROID_KEYSTORE_PASS"
KEY_PASS_ENV = "OWW_ANDROID_KEY_PASS"

GAME_JAVA_SOURCES = ("ArchiveStore.java", "LauncherActivity.java", "GameActivity.java")
GAME_DEBUG_JAVA_SOURCES = ("ImportTests.java",)
GAME_NATIVE_LIBS = (
    "warcraft3",
    "realm_shared",
    "realm_sheet",
    "realm_jass",
    "realm_renderer",
    "realm_game",
    "realm_menu",
    "mpqcheck",
)
GAME_DEBUG_NATIVE_LIBS = ("realm_smoke",)


def version_code_from_semver(version: str) -> int:
    """Derive a strictly monotonic Android versionCode from X.Y.Z (major*10000 + minor*100 + patch)."""
    match = SEMVER_RE.fullmatch(version)
    if not match:
        raise ValueError(f"Version must be X.Y.Z, got {version!r}")
    major, minor, patch = (int(part) for part in match.groups())
    if minor >= 100 or patch >= 100:
        raise ValueError(f"Minor and patch version components must be < 100, got {version!r}")
    code = major * 10000 + minor * 100 + patch
    if code < 1:
        raise ValueError(f"Derived Android versionCode must be >= 1, got {code} for {version!r}")
    return code


def prepare_manifest(source_xml: str, *, release: bool, version: str | None) -> str:
    """Patch Android manifest attributes for release/debug builds and return UTF-8 XML text."""
    ET.register_namespace("android", ANDROID_NS)
    root = ET.fromstring(source_xml)
    attr = lambda name: f"{{{ANDROID_NS}}}{name}"

    if version is not None:
        if version == "dev":
            root.set(attr("versionName"), "dev")
            root.set(attr("versionCode"), "1")
        else:
            code = version_code_from_semver(version)
            root.set(attr("versionName"), version)
            root.set(attr("versionCode"), str(code))
    elif release:
        raise ValueError("--version X.Y.Z is required for --release builds")

    app = root.find("application")
    if app is None:
        raise ValueError("Manifest is missing an <application> element")
    app.set(attr("debuggable"), "false" if release else "true")

    if release:
        for child in list(root):
            if child.tag == "instrumentation":
                root.remove(child)

    return '<?xml version="1.0" encoding="utf-8"?>\n' + ET.tostring(root, encoding="unicode") + "\n"


def java_sources(game: bool, release: bool) -> tuple[str, ...]:
    if not game:
        return ("ProbeActivity.java",)
    return GAME_JAVA_SOURCES if release else GAME_JAVA_SOURCES + GAME_DEBUG_JAVA_SOURCES


def native_libraries(game: bool, release: bool) -> tuple[str, ...]:
    if not game:
        return ("main",)
    return GAME_NATIVE_LIBS if release else GAME_NATIVE_LIBS + GAME_DEBUG_NATIVE_LIBS


def output_apk_name(game: bool, release: bool, version: str | None) -> str:
    if not game:
        return "open-work-work-probe.apk"
    if release or version:
        label = version or "dev"
        return f"Open-Work-Work-{label}-android-arm64.apk"
    return "open-work-work.apk"


def resolve_keystore_password(spec: str, environ: dict[str, str] | None = None) -> str:
    """Resolve --keystore-pass from env:VAR, pass:VAL, file:PATH, a named env var, or a literal value."""
    env = os.environ if environ is None else environ
    if not spec:
        raise ValueError("Keystore password must not be empty")
    if spec.startswith("env:"):
        var = spec[4:]
        val = env.get(var, "")
        if not val:
            raise ValueError(f"Environment variable {var!r} is unset or empty")
        return val
    if spec.startswith("pass:"):
        val = spec[5:]
        if not val:
            raise ValueError("Keystore password after pass: must not be empty")
        return val
    if spec.startswith("file:"):
        path = Path(spec[5:])
        val = path.read_text(encoding="utf-8").splitlines()[0] if path.is_file() else ""
        if not val:
            raise ValueError(f"Keystore password file {path} is missing or empty")
        return val
    if spec in env and env[spec]:
        return env[spec]
    return spec


def validate_build_args(args: argparse.Namespace) -> None:
    """Validate release/debug/signing flag combinations before invoking any build tool."""
    if args.release and not args.game:
        raise ValueError("--release is only supported with --game")
    if args.release:
        if not args.version:
            raise ValueError("--release requires --version X.Y.Z")
        if args.version == "dev":
            if not args.allow_debug_sign:
                raise ValueError("--release requires a semantic --version X.Y.Z (pass --allow-debug-sign only for CI dev builds)")
        else:
            version_code_from_semver(args.version)
        if not args.keystore and not args.allow_debug_sign:
            raise ValueError("--release requires --keystore PATH and --keystore-pass (pass --allow-debug-sign only for non-release CI builds)")
    elif args.version and args.version != "dev":
        version_code_from_semver(args.version)
    if args.keystore and not args.keystore_pass:
        raise ValueError("--keystore requires --keystore-pass")
    if args.keystore_pass and not args.keystore:
        raise ValueError("--keystore-pass requires --keystore")


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", default=os.environ.get("ANDROID_HOME", ROOT / "build/android/sdk"))
    parser.add_argument("--sdl", default=ROOT / f"build/android/SDL2-{DEFAULT_SDL_VERSION}")
    parser.add_argument("--ndk-version", default=DEFAULT_NDK_VERSION)
    parser.add_argument("--build-tools-version", default=DEFAULT_BUILD_TOOLS)
    parser.add_argument("--build-dir", help="CMake native build tree (default: build/android/probe/native)")
    parser.add_argument("--out", help="Output directory (default: build/android/game or build/android/probe)")
    parser.add_argument("--jobs", type=int, default=max(1, os.cpu_count() or 3), help="Parallel native build jobs")
    parser.add_argument("--game", action="store_true", help="build the full WC3 runtime and MPQ importer")
    parser.add_argument("--release", action="store_true",
                        help="build a release APK (debuggable=false, omit smoke/test code, versioned filename)")
    parser.add_argument("--version", help="APK versionName X.Y.Z (or 'dev' for non-release CI builds)")
    parser.add_argument("--keystore", help="Path to a release signing keystore (.jks / .p12)")
    parser.add_argument("--keystore-pass",
                        help="Keystore password: env:VAR, file:PATH, pass:VALUE, an env var name, or literal value")
    parser.add_argument("--key-alias", help="Key alias inside --keystore (optional when keystore has one key)")
    parser.add_argument("--key-pass", help="Optional key password if different from --keystore-pass")
    parser.add_argument("--allow-debug-sign", action="store_true",
                        help="Allow ephemeral debug signing with --release for CI verification only (never publish)")
    parser.add_argument("--serial", help="install/launch on this adb device; the probe also requires RESULT PASS")
    return parser


def run(args, **kwargs):
    args = list(map(str, args))
    print("+", shlex.join(args), flush=True)
    return subprocess.run(args, cwd=ROOT, check=True, **kwargs)


def main(argv=None):
    parser = build_parser()
    args = parser.parse_args(argv)
    try:
        validate_build_args(args)
    except ValueError as error:
        parser.error(str(error))

    sdk, sdl, out = (
        Path(value).resolve()
        for value in (args.sdk, args.sdl, args.out or ROOT / ("build/android/game" if args.game else "build/android/probe"))
    )
    native = Path(args.build_dir).resolve() if args.build_dir else (ROOT / "build/android/probe/native").resolve()
    ndk = sdk / "ndk" / args.ndk_version
    tools = sdk / "build-tools" / args.build_tools_version
    android_jar = sdk / "platforms/android-35/android.jar"
    java_home = os.environ.get("JAVA_HOME")
    if not java_home:
        parser.error("Set JAVA_HOME to a JDK (javac and keytool are required)")
    java = Path(java_home) / "bin"
    for path in (
        ndk / "build/cmake/android.toolchain.cmake",
        sdl / "CMakeLists.txt",
        android_jar,
        tools / "aapt2",
        tools / "d8",
        tools / "apksigner",
        tools / "zipalign",
        java / "javac",
    ):
        if not path.is_file():
            parser.error(f"Missing build input: {path}; see docs/android.md")

    keystore_path = None
    keystore_pass = None
    key_pass = None
    if args.keystore:
        keystore_path = Path(args.keystore).resolve()
        if not keystore_path.is_file():
            parser.error(f"Keystore not found: {keystore_path}")
        try:
            keystore_pass = resolve_keystore_password(args.keystore_pass)
            key_pass = resolve_keystore_password(args.key_pass) if args.key_pass else None
        except ValueError as error:
            parser.error(str(error))

    out.mkdir(parents=True, exist_ok=True)
    cmake_version = args.version or "dev"
    run([
        "cmake", "-S", ROOT / "packaging/android", "-B", native, "-G", "Unix Makefiles",
        f"-DCMAKE_TOOLCHAIN_FILE={ndk}/build/cmake/android.toolchain.cmake",
        "-DANDROID_ABI=arm64-v8a",
        "-DANDROID_PLATFORM=android-26",
        "-DCMAKE_BUILD_TYPE=RelWithDebInfo",
        f"-DSDL_SOURCE_DIR={sdl}",
        f"-DBZ_ANDROID_GAME={'ON' if args.game else 'OFF'}",
        f"-DBZ_ANDROID_SMOKE={'OFF' if args.release else 'ON'}",
        f"-DOWW_VERSION={cmake_version}",
    ])
    run([
        "cmake", "--build", native,
        "--target", *(["warcraft3", "mpqcheck"] if args.game else ["main"]),
        "--parallel", str(max(1, args.jobs)),
    ])

    classes, dex = out / "classes", out / "dex"
    shutil.rmtree(classes, ignore_errors=True)
    shutil.rmtree(dex, ignore_errors=True)
    classes.mkdir(parents=True)
    dex.mkdir(parents=True)
    sources = sorted((sdl / "android-project/app/src/main/java").rglob("*.java"))
    sources.extend((ROOT / "packaging/android" / name) for name in java_sources(args.game, args.release))
    # Android's stub LambdaMetafactory lacks the compiler methods; SDK build tools supplies them.
    boot = os.pathsep.join(map(str, (tools / "core-lambda-stubs.jar", android_jar)))
    run([
        java / "javac", "-encoding", "UTF-8", "-source", "8", "-target", "8", "-Xlint:-options",
        "-bootclasspath", boot, "-d", classes, *sources,
    ])
    jar = out / "classes.jar"
    with zipfile.ZipFile(jar, "w") as archive:
        for path in sorted(classes.rglob("*.class")):
            archive.write(path, path.relative_to(classes))
    run([tools / "d8", "--lib", android_jar, "--min-api", "26", "--output", dex, jar])

    manifest_src = ROOT / "packaging/android" / ("GameManifest.xml" if args.game else "AndroidManifest.xml")
    staged_manifest = out / "AndroidManifest.xml"
    staged_manifest.write_text(
        prepare_manifest(manifest_src.read_text(encoding="utf-8"), release=args.release, version=args.version),
        encoding="utf-8",
        newline="\n",
    )

    unsigned = out / "unsigned.apk"
    aligned = out / "aligned.apk"
    unsigned.unlink(missing_ok=True)
    aligned.unlink(missing_ok=True)

    link_cmd = [tools / "aapt2", "link", "-I", android_jar, "--manifest", staged_manifest, "-o", unsigned]
    res_dir = ROOT / "packaging/android/res"
    if args.game and res_dir.is_dir():
        compiled_res = out / "res.zip"
        compiled_res.unlink(missing_ok=True)
        run([tools / "aapt2", "compile", "--dir", res_dir, "-o", compiled_res])
        link_cmd.append(compiled_res)
    run(link_cmd)

    with zipfile.ZipFile(unsigned, "a", compression=zipfile.ZIP_DEFLATED) as apk_zip:
        apk_zip.write(dex / "classes.dex", "classes.dex")
        libraries = [("libSDL2.so", native / "sdl/libSDL2.so")]
        for name in native_libraries(args.game, args.release):
            libraries.append((f"lib{name}.so", native / f"lib{name}.so"))
        for name, source in libraries:
            apk_zip.write(source, f"lib/arm64-v8a/{name}")
        if args.game:
            for source_dir, target in ((ROOT / "share", "share"), (ROOT / "games/warcraft-3/share", "share/warcraft-3")):
                for path in sorted(source_dir.rglob("*")):
                    if path.is_file():
                        apk_zip.write(path, f"assets/{target}/{path.relative_to(source_dir).as_posix()}")

    run([tools / "zipalign", "-f", "-P", "16", "4", unsigned, aligned])

    apk = out / output_apk_name(args.game, args.release, args.version)
    apk.unlink(missing_ok=True)
    sign_env = dict(os.environ)
    if keystore_path is not None:
        sign_env[KEYSTORE_PASS_ENV] = keystore_pass
        sign_cmd = [
            tools / "apksigner", "sign",
            "--ks", keystore_path,
            "--ks-pass", f"env:{KEYSTORE_PASS_ENV}",
        ]
        if args.key_alias:
            sign_cmd.extend(["--ks-key-alias", args.key_alias])
        if key_pass is not None:
            sign_env[KEY_PASS_ENV] = key_pass
            sign_cmd.extend(["--key-pass", f"env:{KEY_PASS_ENV}"])
        sign_cmd.extend(["--out", apk, aligned])
        run(sign_cmd, env=sign_env)
    else:
        if args.release:
            print("WARNING: signing release-mode APK with an ephemeral debug keystore; do not publish!",
                  file=sys.stderr, flush=True)
        key = out / "debug.keystore"
        if not key.exists():
            run([
                java / "keytool", "-genkeypair", "-keystore", key, "-storepass", "android", "-keypass", "android",
                "-alias", "androiddebugkey", "-dname", "CN=Open Work Work Android Debug", "-keyalg", "RSA",
                "-validity", "10000",
            ])
        run([tools / "apksigner", "sign", "--ks", key, "--ks-pass", "pass:android", "--out", apk, aligned])

    run([tools / "apksigner", "verify", "--verbose", apk])
    run([tools / "zipalign", "-c", "-P", "16", "4", apk])
    print(f"APK ready: {apk}", flush=True)
    if not args.serial:
        return
    adb = [sdk / "platform-tools/adb", "-s", args.serial]
    run([*adb, "install", "--no-incremental", "-r", apk])
    if args.game:
        run([*adb, "shell", "am", "start", "-W", "-n", "io.github.saschb2b.openworkwork/.LauncherActivity"])
        return
    run([*adb, "shell", "am", "force-stop", PACKAGE])
    run([*adb, "shell", "am", "start", "-W", "-n", PACKAGE + "/.ProbeActivity"])
    deadline = time.monotonic() + 45
    while time.monotonic() < deadline:
        pid = run([*adb, "shell", "pidof", PACKAGE], capture_output=True, text=True).stdout.strip()
        logs = run([*adb, "logcat", "-d", f"--pid={pid}", "-s", "OWWProbe:I", "*:S"],
                   capture_output=True, text=True).stdout
        if "RESULT " in logs:
            (out / "probe-logcat.txt").write_text(logs, encoding="utf-8", newline="\n")
            print(logs, flush=True)
            with (out / "probe.png").open("wb") as screenshot:
                run([*adb, "exec-out", "screencap", "-p"], stdout=screenshot)
            if "RESULT PASS" not in logs:
                raise SystemExit("Production shader probe failed; see probe-logcat.txt and logcat")
            return
        time.sleep(1)
    raise SystemExit("Timed out waiting for shader results; inspect adb logcat")


if __name__ == "__main__":
    main()

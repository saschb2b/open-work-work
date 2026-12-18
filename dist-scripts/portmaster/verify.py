#!/usr/bin/env python3
"""Verify a packaged PortMaster aarch64 archive before CI upload or GitHub Release.

    python3 dist-scripts/portmaster/verify.py <zip> <expected-version> [--check-runtime]

Checks:
  - Zip structure: launcher, executables, engine modules, LGPL FFmpeg libraries,
    share tree, EULA/MIT/LGPL licenses, PortMaster metadata, cover art, and empty
    gamefiles/warcraft-3 placeholder.
  - Forbidden entries: test modules, desktop editor module, retail MPQ/map/ISO files.
  - POSIX executable bits on open-work-work.sh and the aarch64 executables.
  - ELF headers, maximum GLIBC symbol version (<= GLIBC_2.30 for ArkOS and all
    newer PortMaster CFWs), and NEEDED shared-library closure against the
    PortMaster CFW allowlist + bundled libraries (when aarch64-linux-gnu-readelf
    and aarch64-linux-gnu-objdump are available, or --check-runtime is passed).
  - Under --check-runtime (inside the cross-compile container with qemu-aarch64):
    executes openwarcraft3.aarch64 -version and verifies all five FFmpeg libraries
    report an LGPL license via their runtime *_license() entry points.
"""
from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
from xml.etree import ElementTree as ET
import zipfile

MAX_GLIBC = (2, 30)

REQUIRED_FILES = (
    "open-work-work.sh",
    "open-work-work/openwarcraft3.aarch64",
    "open-work-work/isoextract.aarch64",
    "open-work-work/wc3setup.aarch64",
    "open-work-work/port.json",
    "open-work-work/gameinfo.xml",
    "open-work-work/cover.png",
    "open-work-work/README.md",
    "open-work-work/WC3-ISO-IMPORT.md",
    "open-work-work/share/warcraft-3/config.cfg",
    "open-work-work/licenses/EULA.txt",
    "open-work-work/licenses/open-work-work-LICENSE.txt",
    "open-work-work/licenses/ffmpeg/COPYING.LGPLv2.1",
    "open-work-work/licenses/ffmpeg/SOURCE.txt",
    "open-work-work/gamefiles/warcraft-3/.gitkeep",
)

REQUIRED_EXECUTABLES = (
    "open-work-work.sh",
    "open-work-work/openwarcraft3.aarch64",
    "open-work-work/isoextract.aarch64",
    "open-work-work/wc3setup.aarch64",
)

REQUIRED_ENGINE_LIBS = (
    "libshared.so",
    "libsheet.so",
    "libjass.so",
    "librenderer.so",
    "libgame.so",
    "libmenu.so",
)

REQUIRED_FFMPEG_LIBS = (
    "libavcodec",
    "libavformat",
    "libavutil",
    "libswscale",
    "libswresample",
)

ALLOWED_SYSTEM_LIBS = frozenset({
    "libc.so.6",
    "libm.so.6",
    "libdl.so.2",
    "libpthread.so.0",
    "librt.so.1",
    "ld-linux-aarch64.so.1",
    "libgcc_s.so.1",
    "libz.so.1",
    "libSDL2-2.0.so.0",
    "libEGL.so.1",
    "libGLESv2.so.2",
})

BANNED_EXTENSIONS = frozenset({".mpq", ".w3m", ".w3x", ".w3n", ".iso"})

GLIBC_RE = re.compile(r"GLIBC_(\d+)\.(\d+)(?:\.(\d+))?")
NEEDED_RE = re.compile(r"\(NEEDED\)\s+Shared library:\s+\[([^\]]+)\]")


def parse_glibc_version(text: str) -> tuple[int, ...]:
    versions = []
    for match in GLIBC_RE.finditer(text):
        parts = [int(match.group(1)), int(match.group(2))]
        if match.group(3) is not None:
            parts.append(int(match.group(3)))
        versions.append(tuple(parts))
    return max(versions, default=(0, 0))


def parse_needed(text: str) -> list[str]:
    return NEEDED_RE.findall(text)


def verify_zip_entries(archive: Path) -> list[str]:
    errors = []
    with zipfile.ZipFile(archive, "r") as zf:
        bad = zf.testzip()
        if bad is not None:
            errors.append(f"corrupt zip member: {bad}")
            return errors
        infos = {info.filename: info for info in zf.infolist()}
        names = set(infos)

        for req in REQUIRED_FILES:
            if req not in names:
                errors.append(f"missing required entry: {req}")

        for exe in REQUIRED_EXECUTABLES:
            info = infos.get(exe)
            if info is not None:
                mode = (info.external_attr >> 16) & 0o777
                if (mode & 0o111) == 0:
                    errors.append(f"executable bit missing on {exe} (mode {oct(mode)})")

        for lib in REQUIRED_ENGINE_LIBS:
            entry = f"open-work-work/libs.aarch64/{lib}"
            if entry not in names:
                errors.append(f"missing engine library: {entry}")

        ffmpeg_entries = [n for n in names if n.startswith("open-work-work/ffmpeg.aarch64/") and not n.endswith("/")]
        for stem in REQUIRED_FFMPEG_LIBS:
            pattern = re.compile(rf"^open-work-work/ffmpeg\.aarch64/{stem}\.so\.\d+$")
            if not any(pattern.match(n) for n in ffmpeg_entries):
                errors.append(f"missing FFmpeg SONAME entry for {stem} in open-work-work/ffmpeg.aarch64/")

        for name in sorted(names):
            info = infos[name]
            if ((info.external_attr >> 16) & 0o170000) == 0o120000:
                errors.append(f"symlink bundled (incompatible with FAT32/exFAT SD cards): {name}")
            lower = name.lower()
            if name.endswith("-test.so") or "/libeditor.so" in name:
                errors.append(f"forbidden library bundled: {name}")
            if Path(lower).suffix in BANNED_EXTENSIONS:
                errors.append(f"forbidden retail/archive file bundled: {name}")

        if "open-work-work/port.json" in names:
            try:
                manifest = json.loads(zf.read("open-work-work/port.json").decode("utf-8"))
                if manifest.get("items") != ["open-work-work.sh", "open-work-work"]:
                    errors.append(f"unexpected port.json items: {manifest.get('items')!r}")
                attr = manifest.get("attr", {})
                if "aarch64" not in attr.get("arch", []):
                    errors.append("port.json attr.arch must include aarch64")
                if attr.get("rtr") is not False:
                    errors.append("port.json attr.rtr must be false (retail files required)")
            except (ValueError, UnicodeDecodeError) as exc:
                errors.append(f"invalid port.json: {exc}")

        if "open-work-work/gameinfo.xml" in names:
            try:
                root = ET.fromstring(zf.read("open-work-work/gameinfo.xml").decode("utf-8"))
                path_text = root.findtext("game/path")
                img_text = root.findtext("game/image")
                if path_text != "./open-work-work.sh":
                    errors.append(f"unexpected gameinfo.xml path: {path_text!r}")
                if img_text != "./open-work-work/cover.png":
                    errors.append(f"unexpected gameinfo.xml image: {img_text!r}")
            except (ET.ParseError, UnicodeDecodeError) as exc:
                errors.append(f"invalid gameinfo.xml: {exc}")

        if "open-work-work/cover.png" in names:
            if not zf.read("open-work-work/cover.png").startswith(b"\x89PNG\r\n\x1a\n"):
                errors.append("open-work-work/cover.png is not a PNG")

    return errors


def _extract_preserving_symlinks(archive: Path, dest: Path) -> None:
    """Extract a zip archive while preserving POSIX symlinks and executable modes."""
    with zipfile.ZipFile(archive, "r") as zf:
        for info in zf.infolist():
            target = dest / info.filename
            mode = (info.external_attr >> 16) & 0o170000
            if info.is_dir():
                target.mkdir(parents=True, exist_ok=True)
                continue
            target.parent.mkdir(parents=True, exist_ok=True)
            if mode == 0o120000:
                link_target = zf.read(info).decode("utf-8")
                if target.exists() or target.is_symlink():
                    target.unlink()
                target.symlink_to(link_target)
            else:
                target.write_bytes(zf.read(info))
                perm = (info.external_attr >> 16) & 0o777
                if perm:
                    target.chmod(perm)


def verify_elf_binaries(
    root: Path,
    readelf: str = "aarch64-linux-gnu-readelf",
    objdump: str = "aarch64-linux-gnu-objdump",
) -> list[str]:
    errors = []
    port_dir = root / "open-work-work"
    bundled = set()
    for folder in (port_dir / "libs.aarch64", port_dir / "ffmpeg.aarch64"):
        if folder.is_dir():
            for entry in folder.iterdir():
                bundled.add(entry.name)

    targets = [
        port_dir / "openwarcraft3.aarch64",
        port_dir / "isoextract.aarch64",
        port_dir / "wc3setup.aarch64",
    ]
    for folder in (port_dir / "libs.aarch64", port_dir / "ffmpeg.aarch64"):
        if folder.is_dir():
            for entry in sorted(folder.iterdir()):
                if not entry.is_symlink() and entry.is_file():
                    targets.append(entry)

    allowed = ALLOWED_SYSTEM_LIBS | bundled
    for path in targets:
        rel = path.relative_to(root).as_posix()
        hdr = subprocess.run([readelf, "-h", str(path)], capture_output=True, text=True, check=False)
        if hdr.returncode != 0:
            errors.append(f"{rel}: readelf -h failed: {hdr.stderr.strip()}")
            continue
        if "ELF64" not in hdr.stdout or "AArch64" not in hdr.stdout:
            errors.append(f"{rel}: expected ELF64 AArch64 binary")

        dyn = subprocess.run([readelf, "-d", str(path)], capture_output=True, text=True, check=False)
        if dyn.returncode != 0:
            errors.append(f"{rel}: readelf -d failed: {dyn.stderr.strip()}")
        else:
            for lib in parse_needed(dyn.stdout):
                if lib not in allowed:
                    errors.append(f"{rel}: unexpected NEEDED library {lib}")

        syms = subprocess.run([objdump, "-T", str(path)], capture_output=True, text=True, check=False)
        if syms.returncode != 0:
            errors.append(f"{rel}: objdump -T failed: {syms.stderr.strip()}")
        else:
            max_ver = parse_glibc_version(syms.stdout)
            if max_ver > MAX_GLIBC:
                ver_str = ".".join(str(x) for x in max_ver)
                floor_str = ".".join(str(x) for x in MAX_GLIBC)
                errors.append(f"{rel}: requires GLIBC_{ver_str} (exceeds PortMaster floor GLIBC_{floor_str})")

    return errors


def verify_runtime_qemu(root: Path, expected_version: str) -> list[str]:
    errors = []
    port_dir = root / "open-work-work"
    qemu = shutil.which("qemu-aarch64")
    cross_gcc = shutil.which("aarch64-linux-gnu-gcc")
    if not qemu:
        return ["qemu-aarch64 not found for --check-runtime"]

    env = dict(os.environ)
    env["LD_LIBRARY_PATH"] = (
        f"{port_dir / 'libs.aarch64'}:{port_dir / 'ffmpeg.aarch64'}:/usr/lib/aarch64-linux-gnu"
    )
    proc = subprocess.run(
        [qemu, "-L", "/usr/aarch64-linux-gnu", str(port_dir / "openwarcraft3.aarch64"), "-version"],
        env=env,
        capture_output=True,
        text=True,
        check=False,
    )
    if proc.returncode != 0:
        errors.append(f"openwarcraft3.aarch64 -version failed ({proc.returncode}): {proc.stderr.strip()}")
    else:
        lines = [line.strip() for line in proc.stdout.splitlines() if line.strip()]
        if expected_version not in lines:
            errors.append(f"openwarcraft3.aarch64 -version printed {lines!r}, expected {expected_version!r}")

    if not cross_gcc:
        errors.append("aarch64-linux-gnu-gcc not found for FFmpeg runtime license probe")
        return errors

    probe_src = root / "check_ffmpeg_license.c"
    probe_bin = root / "check_ffmpeg_license"
    with probe_src.open("w", encoding="utf-8", newline="\n") as fh:
        fh.write(
            "#include <dlfcn.h>\n"
            "#include <stdio.h>\n"
            "#include <string.h>\n"
            "int main(int argc, char **argv) {\n"
            "    for (int i = 1; i + 1 < argc; i += 2) {\n"
            "        void *h = dlopen(argv[i], RTLD_NOW | RTLD_GLOBAL);\n"
            "        if (!h) { fprintf(stderr, \"dlopen %s: %s\\n\", argv[i], dlerror()); return 1; }\n"
            "        const char *(*fn)(void) = (const char *(*)(void))dlsym(h, argv[i + 1]);\n"
            "        if (!fn) { fprintf(stderr, \"dlsym %s: %s\\n\", argv[i + 1], dlerror()); return 1; }\n"
            "        const char *lic = fn();\n"
            "        printf(\"%s: %s\\n\", argv[i + 1], lic ? lic : \"(null)\");\n"
            "        if (!lic || strncmp(lic, \"LGPL\", 4) != 0) return 2;\n"
            "    }\n"
            "    return 0;\n"
            "}\n"
        )
    cc = subprocess.run([cross_gcc, "-O2", str(probe_src), "-ldl", "-o", str(probe_bin)], capture_output=True, text=True)
    if cc.returncode != 0:
        errors.append(f"failed to compile FFmpeg license probe: {cc.stderr.strip()}")
        return errors

    ffmpeg_dir = port_dir / "ffmpeg.aarch64"
    probe_args = []
    # Load avutil first, then its dependents, matching dynamic dependency order.
    for name in ("avutil", "swresample", "swscale", "avcodec", "avformat"):
        matches = sorted(p for p in ffmpeg_dir.iterdir() if re.fullmatch(rf"lib{name}\.so\.\d+", p.name))
        if len(matches) != 1:
            errors.append(f"expected one lib{name}.so.N in ffmpeg.aarch64/, found {[p.name for p in matches]}")
            return errors
        probe_args.extend([str(matches[0]), f"{name}_license"])

    run = subprocess.run(
        [qemu, "-L", "/usr/aarch64-linux-gnu", str(probe_bin), *probe_args],
        env=env,
        capture_output=True,
        text=True,
        check=False,
    )
    if run.returncode != 0:
        errors.append(f"FFmpeg LGPL license check failed ({run.returncode}): {run.stdout}{run.stderr}")
    else:
        for line in run.stdout.splitlines():
            print(f"verify.py: {line}")

    return errors


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("archive", type=Path, help="Path to Open-Work-Work-<version>-portmaster-aarch64.zip")
    parser.add_argument("version", help="Expected OWW_VERSION reported by openwarcraft3.aarch64 -version")
    parser.add_argument("--check-runtime", action="store_true", help="Run ELF, GLIBC, qemu -version and LGPL checks")
    args = parser.parse_args(argv)

    if not args.archive.is_file():
        print(f"verify.py: archive not found: {args.archive}", file=sys.stderr)
        return 1

    errors = verify_zip_entries(args.archive)
    readelf = shutil.which("aarch64-linux-gnu-readelf")
    objdump = shutil.which("aarch64-linux-gnu-objdump")

    if not errors and (args.check_runtime or (readelf and objdump)):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            _extract_preserving_symlinks(args.archive, root)
            if not readelf or not objdump:
                errors.append("aarch64-linux-gnu-readelf/objdump required for ELF verification")
            else:
                errors.extend(verify_elf_binaries(root, readelf, objdump))
            if args.check_runtime and not errors:
                errors.extend(verify_runtime_qemu(root, args.version))

    if errors:
        for err in errors:
            print(f"verify.py: FAIL: {err}", file=sys.stderr)
        return 1

    print(f"verify.py: OK ({args.archive.name}, version {args.version})")
    return 0


if __name__ == "__main__":
    sys.exit(main())

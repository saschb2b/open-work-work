#!/usr/bin/env python3
"""A release's update.json: what the game reads at its start to learn that a newer version is out
(client/cl_update.c, docs/updates.md). The release workflow attaches it to every release, so

    https://github.com/saschb2b/open-work-work/releases/latest/download/update.json

always serves the newest one. It names the release's version, tag and network protocol, and for each platform's
file its name, size and SHA-256, which the game checks before it unpacks the file. It holds no address: the game
builds it from the tag, so update.json cannot send a download anywhere else.

    python3 tools/update_manifest.py vX.Y.Z dist > dist/update.json
"""
import hashlib
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REPO = "saschb2b/open-work-work"
# The game's key for each platform (common/update.h, UPD_PLATFORM and UPD_PLATFORM_APPIMAGE) and the release file it
# downloads (.github/workflows/release.yml names them the same). A copy installed by Open-Work-Work-Setup.exe updates
# from the zip like an unzipped one; the installer itself is no update.
FILES = {
    "linux-x86_64": "open-work-work-linux-x86_64.tar.gz",
    "linux-x86_64-appimage": "Open-Work-Work-x86_64.AppImage",
    "windows-x64": "open-work-work-windows-x64.zip",
}


def digest(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def protocol(root=ROOT):
    """BZ_PROTOCOL_VERSION from common/net.h: players see whether the release's LAN games mix with theirs."""
    found = re.search(r"^#define\s+BZ_PROTOCOL_VERSION\s+(\d+)", (root / "common/net.h").read_text(), re.M)
    if not found:
        raise SystemExit("common/net.h has no BZ_PROTOCOL_VERSION")
    return int(found.group(1))


def manifest(tag, folder, root=ROOT):
    if not re.fullmatch(r"v\d+\.\d+\.\d+", tag):
        raise SystemExit(f"{tag} is not a release tag vX.Y.Z")
    files = {}
    for key, name in FILES.items():
        path = Path(folder) / name
        if not path.is_file():
            raise SystemExit(f"{path} is missing: every platform's file is part of a release")
        files[key] = {"name": name, "size": path.stat().st_size, "sha256": digest(path)}
    return {
        "version": tag[1:],
        "tag": tag,
        "protocol": protocol(root),
        "notes": f"https://github.com/{REPO}/releases/tag/{tag}",
        "files": files,
    }


def main(argv):
    if len(argv) != 3:
        raise SystemExit(__doc__)
    print(json.dumps(manifest(argv[1], argv[2]), indent=2))


if __name__ == "__main__":
    main(sys.argv)

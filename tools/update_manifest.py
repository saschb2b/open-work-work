#!/usr/bin/env python3
"""A release's update.json: what the game reads at its start to learn that a newer version is out
(client/cl_update.c, docs/updates.md). The release workflow attaches it to every release, so

    https://github.com/saschb2b/open-work-work/releases/latest/download/update.json

always serves the newest one. It names the release's version, tag and network protocol, and for each platform's
file its name, size and SHA-256, which the game checks before it unpacks the file. It holds no address: the game
builds it from the tag, so update.json cannot send a download anywhere else.

The launcher's What's New (client/cl_launcher.c) shows its title and entries: the centred <h2> and the "### "
headings of docs/releases/TAG.md, else the CHANGELOG section's bold lead sentences, as plain text.

    python3 tools/update_manifest.py vX.Y.Z dist > dist/update.json
"""
import hashlib
import html
import json
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import release_notes  # noqa: E402  (beside this file; finds the tag's notes page or CHANGELOG section)

ROOT = Path(__file__).resolve().parents[1]
REPO = "saschb2b/open-work-work"
# The game's key for each platform (common/update.h, UPD_PLATFORM and UPD_PLATFORM_APPIMAGE) and the release file it
# downloads, {version} being the release's X.Y.Z (dist-scripts/*/package.sh and .github/workflows/release.yml name
# them the same). Since 0.4.2 every file names its version, as launchers such as RecompLauncher expect; older copies
# read the name from update.json, so they find the new names. A copy installed by Open-Work-Work-X.Y.Z-Setup.exe
# updates from the zip like an unzipped one; the installer itself is no update.
FILES = {
    "linux-x86_64": "open-work-work-{version}-linux-x86_64.tar.gz",
    "linux-x86_64-appimage": "Open-Work-Work-{version}-x86_64.AppImage",
    "windows-x64": "open-work-work-{version}-windows-x64.zip",
}


def file_names(version):
    """Each platform's release file for version X.Y.Z."""
    return {key: name.format(version=version) for key, name in FILES.items()}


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


def plain(text):
    """One line the launcher draws as it is: no HTML, links as their words, no Markdown marks, no < or > (the
    game's fonts read those as markup) and no closing full stop on a heading."""
    text = re.sub(r"<[^>]*>", "", text)
    text = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", text)
    text = html.unescape(re.sub(r"[`*]", "", text)).replace("<", "").replace(">", "")
    return re.sub(r"\s+", " ", text).strip().rstrip(".")


def news(tag, root=ROOT):
    """The release's title and entries for the launcher, or {} with a warning when it has no notes yet."""
    found = release_notes.source(tag, str(root))
    if not found:
        print(f"update_manifest: {tag} has no docs/releases/{tag}.md or CHANGELOG section: no What's New",
              file=sys.stderr)
        return {}
    kind, text = found
    if kind == "page":
        title = re.search(r"<h2[^>]*>(.*?)</h2>", text, re.S)
        entries = re.findall(r"^### (.+)$", text, re.M)
    else:  # the CHANGELOG's section: its first sentence, then each entry's bold lead sentence
        title = re.match(r"([^\n-][^.]*\.)", text)
        entries = re.findall(r"^- \*\*(.+?)\*\*", text, re.M)
    out = {"title": plain(title.group(1))} if title else {}
    return {**out, "entries": [plain(e) for e in entries if plain(e)]}


def manifest(tag, folder, root=ROOT):
    if not re.fullmatch(r"v\d+\.\d+\.\d+", tag):
        raise SystemExit(f"{tag} is not a release tag vX.Y.Z")
    files = {}
    for key, name in file_names(tag[1:]).items():
        path = Path(folder) / name
        if not path.is_file():
            raise SystemExit(f"{path} is missing: every platform's file is part of a release")
        files[key] = {"name": name, "size": path.stat().st_size, "sha256": digest(path)}
    return {
        "version": tag[1:],
        "tag": tag,
        "protocol": protocol(root),
        "notes": f"https://github.com/{REPO}/releases/tag/{tag}",
        **news(tag, root),
        "files": files,
    }


def latest_tag(root=ROOT):
    """Newest release tag vX.Y.Z from docs/releases/v*.md, else CHANGELOG.md, or None."""
    tags = []
    releases = root / "docs/releases"
    if releases.is_dir():
        for p in releases.glob("v*.md"):
            m = re.fullmatch(r"v(\d+)\.(\d+)\.(\d+)", p.stem)
            if m:
                tags.append((tuple(int(x) for x in m.groups()), p.stem))
    if not tags and (root / "CHANGELOG.md").is_file():
        for m in re.finditer(r"^## (\d+)\.(\d+)\.(\d+)(?![\w.-])", (root / "CHANGELOG.md").read_text(encoding="utf-8"), re.M):
            tags.append((tuple(int(x) for x in m.groups()), f"v{m.group(1)}.{m.group(2)}.{m.group(3)}"))
    return max(tags)[1] if tags else None


def bundled_notes(version, root=ROOT):
    """Bundled release-notes.json payload for the build: this release's notes, or the newest release for dev builds."""
    tag = None
    if re.fullmatch(r"v?\d+\.\d+\.\d+", version):
        tag = version if version.startswith("v") else f"v{version}"
    if not tag or not release_notes.source(tag, str(root)):
        tag = latest_tag(root)
    if not tag:
        return None
    data = news(tag, root)
    return {"tag": tag, **data} if data else None


def main(argv):
    if len(argv) in (3, 4) and argv[1] == "--notes":
        data = bundled_notes(argv[2])
        if not data:
            return
        text = json.dumps(data, indent=2) + "\n"
        if len(argv) == 4:
            out = Path(argv[3])
            if out.is_file() and out.read_text(encoding="utf-8") == text:
                return
            out.parent.mkdir(parents=True, exist_ok=True)
            out.write_text(text, encoding="utf-8")
        else:
            print(text, end="")
        return
    if len(argv) != 3:
        raise SystemExit(__doc__)
    print(json.dumps(manifest(argv[1], argv[2]), indent=2))


if __name__ == "__main__":
    main(sys.argv)

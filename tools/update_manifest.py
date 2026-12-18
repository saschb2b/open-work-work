#!/usr/bin/env python3
"""A release's update.json: what the game reads at its start to learn that a newer version is out
(client/cl_update.c, docs/updates.md). The release workflow attaches it to every release, so

    https://github.com/saschb2b/open-work-work/releases/latest/download/update.json

always serves the newest one. It names the release's version, tag and network protocol, and for each platform's
file its name, size and SHA-256, which the game checks before it unpacks the file. It holds no address: the game
builds it from the tag, so update.json cannot send a download anywhere else.

The launcher reads plain text from the same page. Only the installed copy carries screenshots.

    python3 tools/update_manifest.py vX.Y.Z dist > dist/update.json
    python3 tools/update_manifest.py --notes X.Y.Z [notes.json]
    python3 tools/update_manifest.py --bundle X.Y.Z build/share/warcraft-3/release-notes.json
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


def paragraph(text):
    """Keep punctuation in descriptions. Images, link targets and font markup never reach the text renderer."""
    text = re.sub(r"!\[[^\]]*\]\([^)]+\)", "", text)
    text = re.sub(r"<[^>]*>", "", text)
    text = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", text)
    text = html.unescape(re.sub(r"[`*]", "", text)).replace("<", "").replace(">", "")
    return re.sub(r"\s+", " ", text).strip()


def plain(text):
    return paragraph(text).rstrip(".")


def section(title, text):
    """Count actual rows, including wrapped Markdown bullets, independently of the summary's printed count."""
    rows = re.findall(r"^- (.+(?:\n[ \t]+.+)*)", text, re.M)
    return {"title": plain(title), "entries": list(filter(None, map(paragraph, rows)))}


def feature_page(text, pictures):
    """Since 0.11 only highlights have ### headings. Preserve their bodies and the two other sections too."""
    parts = re.split(r"^## [^\w\n]*(Highlights|Everything else|Fixes)\s*$", text, flags=re.M)
    blocks = dict(zip(parts[1::2], parts[2::2]))
    if "Highlights" not in blocks:
        return {}
    paragraphs = re.findall(r"<p\b[^>]*>(.*?)</p>", parts[0], re.S)
    intro = list(filter(None, map(paragraph, paragraphs)))
    notice = " ".join(s for s in re.split(r"(?<=\.)\s+", " ".join(intro[1:])) if "GitHub" not in s)
    entries, details = [], []
    for heading, body in re.findall(r"^### ([^\n]+)\n(.*?)(?=^### |\Z)", blocks["Highlights"] + "\n", re.M | re.S):
        title = plain(heading)
        if not title:
            continue
        image = re.search(r'<img\b[^>]*\bsrc="([^"]+)"', body)
        if not details and not image:  # the opening picture can double as the first highlight's
            image = re.search(r'<img\b[^>]*\bsrc="([^"]+)"', parts[0])
        if image and pictures is not None:
            pictures[len(details)] = image.group(1)
        entries.append(title)
        details.append(paragraph(body))
    groups = []
    for summary, body in re.findall(r"<summary>(.*?)</summary>(.*?)</details>", blocks.get("Everything else", ""), re.S):
        groups.append(section(re.sub(r"\s*\(\d+\)$", "", paragraph(summary)), body))
    if "Fixes" in blocks:
        groups.append(section("Fixes", blocks["Fixes"]))
    return {"intro": intro[0] if intro else "", "notice": notice, "entries": entries, "details": details,
            "sections": [group for group in groups if group["title"] and group["entries"]]}


def news(tag, root=ROOT, pictures=None):
    """The release's title and entries for the launcher, or {} with a warning when it has no notes yet."""
    found = release_notes.source(tag, str(root))
    if not found:
        print(f"update_manifest: {tag} has no docs/releases/{tag}.md or CHANGELOG section: no What's New",
              file=sys.stderr)
        return {}
    kind, text = found
    if kind == "page":
        title = re.search(r"<h2[^>]*>(.*?)</h2>", text, re.S)
    else:  # the CHANGELOG's section: its first sentence, then each entry's bold lead sentence
        title = re.match(r"([^\n-][^.]*\.)", text)
    out = {"title": plain(title.group(1))} if title else {}
    if kind == "page" and (page := feature_page(text, pictures)):
        return {**out, **page}
    entries = re.findall(r"^### (.+)$" if kind == "page" else r"^- \*\*(.+?)\*\*", text, re.M)
    return {**out, "entries": list(filter(None, map(plain, entries)))}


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


def install_pictures(tag, pictures, folder, root):
    """Only copy this tag's checked-in screenshots. Slots keep both the output names and the install size bounded."""
    mask = 0
    for index in range(16):  # UPD_NEWS_ENTRIES
        dest = folder / "release" / f"{index}.jpg"
        src = pictures.get(index, "")
        if src and re.fullmatch(rf"\.\./images/{re.escape(tag)}/[\w.-]+\.jpg", src):
            path = root / "docs/images" / tag / Path(src).name
            if path.is_file():
                dest.parent.mkdir(parents=True, exist_ok=True)
                data = path.read_bytes()
                if not dest.is_file() or dest.read_bytes() != data:
                    dest.write_bytes(data)
                mask |= 1 << index
                continue
        if src:
            print(f"update_manifest: no bundled picture for {tag} highlight {index + 1}: {src}", file=sys.stderr)
        dest.unlink(missing_ok=True)
    return mask


def bundled_notes(version, root=ROOT, folder=None):
    """Bundled release-notes.json payload for the build: this release's notes, or the newest release for dev builds."""
    tag = None
    if re.fullmatch(r"v?\d+\.\d+\.\d+", version):
        tag = version if version.startswith("v") else f"v{version}"
    if not tag or not release_notes.source(tag, str(root)):
        tag = latest_tag(root)
    if not tag:
        return None
    pictures = {}
    data = news(tag, root, pictures)
    if folder is not None:
        data["pictures"] = install_pictures(tag, pictures, folder, root)
    return {"tag": tag, **data} if data else None


def encode(data):
    """Keep update.json within the read buffer of already installed versions (UPD_MANIFEST_MAX)."""
    text = json.dumps(data, indent=2) + "\n"
    if len(text) >= 65536 - 1:  # ASCII JSON, leave room for the reader to see EOF and append a terminator
        raise SystemExit("update_manifest: release notes too large for the 64 KiB launcher buffer")
    return text


def main(argv):
    bundle = len(argv) == 4 and argv[1] == "--bundle"
    if bundle or (len(argv) in (3, 4) and argv[1] == "--notes"):
        data = bundled_notes(argv[2], folder=Path(argv[3]).parent if bundle else None)
        if not data:
            return
        text = encode(data)
        if len(argv) == 4:
            out = Path(argv[3])
            if out.is_file() and out.read_text(encoding="utf-8") == text:
                return
            out.parent.mkdir(parents=True, exist_ok=True)
            with out.open("w", encoding="utf-8", newline="\n") as fh:
                fh.write(text)
        else:
            print(text, end="")
        return
    if len(argv) != 3:
        raise SystemExit(__doc__)
    print(encode(manifest(argv[1], argv[2])), end="")


if __name__ == "__main__":
    main(sys.argv)

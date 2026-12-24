#!/usr/bin/env python3
"""Assemble the product pages beside MkDocs and the browser build."""
import argparse
import re
import shutil
from pathlib import Path

import site_design
from update_manifest import ROOT, latest_tag
from site_parity import fragments

BASE = "https://saschb2b.github.io/open-work-work/"
IMAGES = {
    "open-work-work-icon.png": "open-work-work-icon.png",
    "launcher-tft.jpg": "v0.5.0/pr-343-tft-after.jpg",
    "launcher-roc.jpg": "v0.5.0/pr-343-roc-after.jpg",
    "computers-lobby.jpg": "computers/lobby.jpg",
    "computers-attack.jpg": "computers/attack.jpg",
    "computers-creeps.jpg": "computers/creeps.jpg",
    "computers-march.jpg": "computers/march.jpg",
    "computers-retreat.jpg": "computers/retreat.jpg",
    "computers-end.jpg": "computers/end.jpg",
    "bench-2000-units.jpg": "bench-2000-units.jpg",
    "editor-agent.jpg": "editor/agent.jpg",
    "editor-workspace.jpg": "editor/workspace.jpg",
    "editor-brush.jpg": "editor/brush.jpg",
    "editor-inspector.jpg": "editor/inspector.jpg",
    "editor-test-map.jpg": "editor/test-map.jpg",
    "modern-hud.jpg": "v0.6.0/pr-373-modern-hud.jpg",
    "lan-lobby.jpg": "v0.9.0/lobby-chat.jpg",
    "coop-campaign.jpg": "v0.11.0/coop-campaign.jpg",
    "observer-board.jpg": "v0.12.0/observer-board.jpg",
    "map-search.jpg": "v0.12.0/map-search.jpg",
    "custom-campaign.jpg": "v0.10.0/custom-campaign-scene.jpg",
    "replay-viewer.jpg": "v0.11.0/replay-players.jpg",
    "quick-cast.jpg": "v0.11.0/quick-cast.jpg",
    "hotkeys.jpg": "v0.11.0/hotkeys.jpg",
    "mine-workers.jpg": "v0.11.0/lead-mine-workers.jpg",
}


def redirect_bookmarks(site):
    """Keep links from before the wiki moved, including their heading fragments."""
    for page in (site / "docs").rglob("index.html"):
        path = page.relative_to(site / "docs")
        # Only the editor landing page is a product page. Its children are still wiki bookmarks.
        if path.as_posix() == "editor/index.html":
            continue
        if path.parts[0] in ("index.html", "docs", "design", "download", "parity", "play", "assets", "images"):
            continue
        target = "../" * (len(path.parts) - 1) + "docs/" + path.parent.as_posix() + "/"
        old = site / path
        old.parent.mkdir(parents=True, exist_ok=True)
        old.write_text(f'<!doctype html><meta charset="utf-8"><title>Documentation moved</title>\n'
                       f'<script>location.replace("{target}" + location.search + location.hash)</script>\n'
                       f'<a href="{target}">Continue to the documentation</a>\n', encoding="utf-8", newline="\n")


def build(site, issues=None):
    tag = latest_tag()
    if not tag:
        raise SystemExit("No release tag for the download page")
    web = ROOT / "web"
    parity = fragments(ROOT, issues)
    shutil.copytree(web / "assets", site / "assets", dirs_exist_ok=True)
    shutil.copyfile(ROOT / "LICENSE", site / "LICENSE.txt")
    (site / "images").mkdir(exist_ok=True)
    for name, source in IMAGES.items():
        shutil.copyfile(ROOT / "docs/images" / source, site / "images" / name)
    for source in web.rglob("*.html"):
        html = source.read_text(encoding="utf-8").replace("__LATEST_TAG__", tag).replace("__VERSION__", tag[1:])
        for image in re.findall(r'images/([\w.-]+)', html):
            if image not in IMAGES:
                raise SystemExit(f"{source}: unknown image {image}")
        for token, value in parity.items():
            html = html.replace(token, value)
        target = site / source.relative_to(web)
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(html, encoding="utf-8", newline="\n")
    site_design.build(site, BASE, IMAGES)
    redirect_bookmarks(site)
    paths = ["", "download/", "editor/", "parity/", "design/", "docs/"]
    if (site / "play/index.wasm").is_file():
        paths.append("play/")
    elif not (site / "play/index.html").exists():
        # Pages still deploys the wiki and downloads if the optional engine build fails.
        (site / "play").mkdir(exist_ok=True)
        (site / "play/index.html").write_text(
            '<!doctype html><meta charset="utf-8"><title>Browser build unavailable</title>\n'
            '<p>The experimental browser build is unavailable. '
            '<a href="../download/">Download the desktop engine</a> or '
            '<a href="../docs/platform/browser-run/">build it locally</a>.</p>\n',
            encoding="utf-8", newline="\n")
    urls = "".join(f"  <url><loc>{BASE}{path}</loc></url>\n" for path in paths)
    (site / "sitemap.xml").write_text(
        f'<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">\n{urls}</urlset>\n',
        encoding="utf-8", newline="\n")
    print(f"Built Open Work Work {tag} in {site}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("site", type=Path)
    parser.add_argument("--issues", type=Path, help="Paginated parity issues from gh api --paginate --slurp")
    args = parser.parse_args()
    build(args.site, args.issues)

"""Check the published Pages layout and versioned downloads without a network."""
import os
import re
import subprocess
import sys
import tempfile
import unittest
from html.parser import HTMLParser
from pathlib import Path
from urllib.parse import unquote, urljoin, urlsplit
from xml.etree import ElementTree

ROOT = Path(__file__).resolve().parents[1]
BASE = "https://saschb2b.github.io/open-work-work/"
FILES = {
    "Open-Work-Work-0.9.0-Setup.exe", "open-work-work-0.9.0-windows-x64.zip",
    "Open-Work-Work-0.9.0-x86_64.AppImage", "open-work-work-0.9.0-linux-x86_64.tar.gz",
    "Open-Work-Work-0.9.0-macos-arm64.dmg", "open-work-work-0.9.0-macos-arm64.zip",
    "Open-Work-Work-0.9.0-android-arm64.apk",
    "Open-Work-Work-0.9.0-portmaster-aarch64.zip",
}


class Page(HTMLParser):
    def __init__(self, path):
        super().__init__()
        self.tags = []
        self.html = path.read_text(encoding="utf-8")
        self.feed(self.html)

    def handle_starttag(self, tag, attrs):
        self.tags.append((tag, dict(attrs)))


class SiteTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.site = Path(tmp.name)
        for directory in ("docs", "play", "docs/editor/ai-bridge"):
            folder = cls.site / directory
            folder.mkdir(parents=True)
            (folder / "index.html").write_text("existing", encoding="utf-8", newline="\n")
        (cls.site / "play/index.wasm").write_bytes(b"fixture")
        subprocess.run([sys.executable, ROOT / "tools/build_site.py", cls.site], check=True)
        cls.pages = {name: Page(cls.site / name) for name in
                     ("index.html", "download/index.html", "editor/index.html", "parity/index.html", "design/index.html",
                      "404.html")}

    def test_analytics(self):
        for page in self.pages.values():
            scripts = [attrs for tag, attrs in page.tags if tag == "script"]
            trackers = [s for s in scripts if s.get("src") == "https://umami.saschb2b.com/script.js"]
            self.assertEqual(len(trackers), 1)
            tracker = trackers[0]
            self.assertEqual(tracker["data-website-id"], "36f41165-fdc5-492d-8d50-a4403efc5134")
            self.assertEqual(tracker["data-domains"], "saschb2b.github.io")
            self.assertEqual(tracker["data-exclude-hash"], "true")
            self.assertEqual(tracker["data-exclude-search"], "true")
            self.assertIn("defer", tracker)
            self.assertEqual(sum(s.get("src", "").endswith("/analytics.js") for s in scripts), 1)
            self.assertNotIn("data-umami-event", page.html)

    def test_layout(self):
        for folder in ("docs", "play"):
            self.assertEqual((self.site / folder / "index.html").read_text(encoding="utf-8"), "existing")
        self.assertIn("docs/editor/ai-bridge/", (self.site / "editor/ai-bridge/index.html").read_text(encoding="utf-8"))
        self.assertEqual((self.site / "LICENSE.txt").read_bytes(), (ROOT / "LICENSE").read_bytes())
        locations = ElementTree.parse(self.site / "sitemap.xml").findall(".//{*}loc")
        self.assertTrue({BASE, BASE + "download/", BASE + "play/"} <= {loc.text for loc in locations})

    def test_without_browser_build(self):
        with tempfile.TemporaryDirectory() as tmp:
            subprocess.run([sys.executable, ROOT / "tools/build_site.py", tmp], check=True)
            page = Page(Path(tmp) / "play/index.html")
            self.assertIn("browser build is unavailable", page.html)
            self.assertIn('href="../download/"', page.html)

    def test_showcase(self):
        tags = self.pages["index.html"].tags
        self.assertIn('href="play/"', self.pages["index.html"].html)
        self.assertIn('href="../play/"', self.pages["download/index.html"].html)
        tabs = [attrs for _, attrs in tags if attrs.get("role") == "tab"]
        panels = {attrs["id"]: attrs for _, attrs in tags if attrs.get("role") == "tabpanel"}
        self.assertEqual(len(tabs), 5)
        self.assertEqual(sum(tab["aria-selected"] == "true" for tab in tabs), 1)
        for tab in tabs:
            panel = panels[tab["aria-controls"]]
            self.assertEqual(panel["aria-labelledby"], tab["id"])
            self.assertEqual(tab["aria-selected"] == "true", "hidden" not in panel)

    def test_squares_match_their_numbers(self):
        html = self.pages["index.html"].html
        results = [part for part in re.findall(r"<(?:p|td)\b.*?</(?:p|td)>", html, re.S) if 'class="games"' in part]
        self.assertGreater(len(results), 0)
        self.assertEqual(len(results), html.count('class="games"'))
        for result in results:
            won, of = re.search(r'style="--won: (\d+); --of: (\d+)"', result).groups()
            self.assertIn(f"{won} of {of}", re.sub(r"<[^>]*>", "", result))
            self.assertLessEqual(int(won), int(of))

    def test_links(self):
        for name, page in self.pages.items():
            self.assertNotRegex(page.html, r"__[A-Z_]+__")
            for tag, attrs in page.tags:
                for key in ("src", "href", "data-tft-src", "data-roc-src"):
                    if key not in attrs:
                        continue
                    url = urlsplit(urljoin(BASE + name, attrs[key]))
                    if url.hostname != urlsplit(BASE).hostname:
                        continue
                    self.assertTrue(url.path.startswith(urlsplit(BASE).path), url)
                    path = url.path[len(urlsplit(BASE).path):]
                    if path.startswith("docs/"):
                        doc = path[5:].rstrip("/") or "index"
                        if "SITE_DOCS" in os.environ:
                            target = Path(os.environ["SITE_DOCS"]) / path[5:] / "index.html"
                        else:
                            target = ROOT / "docs" / (doc + ".md")
                    else:
                        target = self.site / path
                        if target.is_dir():
                            target /= "index.html"
                    self.assertTrue(target.is_file(), (name, attrs[key], target))
                    if url.fragment and target.suffix == ".html":
                        html = target.read_text(encoding="utf-8")
                        self.assertTrue(re.search(f'(?:id|data-os)="{re.escape(url.fragment)}"', html), url)

    def test_every_css_variable_is_set(self):
        """An SVG shape whose fill names no value is black: --accent-wash went and left the parity chart's early days so."""
        files = [path for path in self.site.rglob("*") if path.suffix in (".html", ".css", ".js")]
        files += (ROOT / "tools").glob("site_*.py")  # what this build without the issues leaves out
        sources = [path.read_text(encoding="utf-8") for path in files]
        used = {name for text in sources for name in re.findall(r"var\(\s*(--[\w-]+)\s*\)", text)}
        given = {name for text in sources for name in re.findall(r"(?<!\()(--[\w-]+)['\"]?\s*[:,]", text)}
        self.assertIn("--border-subtle", used)
        self.assertEqual(used - given, set())

    @unittest.skipUnless("SITE_DOCS" in os.environ, "needs the built wiki")
    def test_wiki_pictures(self):
        """Each picture of a wiki page is on the site: those in raw HTML were not (tools/mkdocs_raw_paths.py)."""
        docs, missing, seen = Path(os.environ["SITE_DOCS"]), [], 0
        for path in docs.rglob("*.html"):
            name = "docs/" + path.relative_to(docs).as_posix()
            for tag, attrs in Page(path).tags:
                url = urlsplit(urljoin(BASE + name, attrs.get("src") or ""))
                if tag not in ("img", "source", "video") or not attrs.get("src") or url.scheme != "https" \
                        or url.hostname != urlsplit(BASE).hostname:
                    continue
                seen += 1
                if not (docs / unquote(url.path).removeprefix(urlsplit(BASE).path + "docs/")).is_file():
                    missing.append((name, attrs["src"]))
        self.assertGreater(seen, 0)
        self.assertEqual(missing, [], f"{len(missing)} of {seen} pictures are missing")

    def test_downloads(self):
        page = self.pages["download/index.html"]
        matches = set()
        primary = {}
        for tag, attrs in page.tags:
            if "data-os" in attrs:
                platform = attrs["data-os"]
            if "data-asset-pattern" not in attrs:
                continue
            self.assertIn("data-download-trigger", attrs)
            names = [f for f in FILES if re.fullmatch(attrs["data-asset-pattern"], f, re.I)]
            self.assertEqual(len(names), 1)
            matches.update(names)
            if "primary-dl" in attrs.get("class", "").split():
                primary[platform] = Path(names[0]).suffix
            url = attrs["href"]
            self.assertIn("/releases/download/v", url)
            version = url.split("/")[-2][1:]
            self.assertEqual(url.split("/")[-1], names[0].replace("0.9.0", version))
        self.assertEqual(matches, FILES)
        self.assertEqual(primary, {
            "windows": ".exe", "linux": ".AppImage", "deck": ".AppImage", "macos": ".dmg",
            "android": ".apk", "portmaster": ".zip",
        })
        self.assertTrue(any(tag == "dialog" and attrs.get("id") == "thanks" for tag, attrs in page.tags))
        self.assertIn('href="https://buymeacoffee.com/saschb2b"', page.html.split('<dialog')[1])


if __name__ == "__main__":
    # Pages and the docs CI job both invoke this file directly.
    from test_site_design import DesignPageTest
    from test_site_editor import EditorPageTest
    from test_site_release import ReleaseParityTest

    unittest.main()

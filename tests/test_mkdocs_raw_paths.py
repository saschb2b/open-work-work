#!/usr/bin/env python3
"""tools/mkdocs_raw_paths.py: a picture in a page's raw HTML is found from the page's source, as GitHub finds it."""

import importlib.util
from pathlib import Path
from types import SimpleNamespace
import unittest

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("mkdocs_raw_paths", ROOT / "tools/mkdocs_raw_paths.py")
hook = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(hook)

# mkdocs' files by their paths in docs/, with their addresses on the site.
FILES = SimpleNamespace(src_uris={path: SimpleNamespace(src_uri=path, url=url) for path, url in {
    "index.md": "./",
    "trailer.md": "trailer/",
    "releases/v1.md": "releases/v1/",
    "images/v1/army.jpg": "images/v1/army.jpg",
    "images/v1/two words.jpg": "images/v1/two%20words.jpg",
    "images/lead.webm": "images/lead.webm",
    "releases/own.jpg": "releases/own.jpg",
    "own.jpg": "own.jpg",
}.items()})


def shown(source, html):
    file = FILES.src_uris[source]
    return hook.on_page_content(html, page=SimpleNamespace(file=file, url=file.url.removeprefix("./")), files=FILES,
                                config=None)


class RawPathTests(unittest.TestCase):
    def test_a_picture_of_a_release_page_leads_out_of_its_folder(self):
        self.assertEqual(shown("releases/v1.md", '<p align="center"><img src="../images/v1/army.jpg" width="640" alt="An army"></p>'),
                         '<p align="center"><img src="../../images/v1/army.jpg" width="640" alt="An army"></p>')

    def test_every_tag_and_attribute_that_shows_a_file(self):
        self.assertEqual(shown("releases/v1.md", '<video controls poster="../images/v1/army.jpg"><source src="../images/lead.webm#t=2"></video>'),
                         '<video controls poster="../../images/v1/army.jpg"><source src="../../images/lead.webm#t=2"></video>')
        self.assertEqual(shown("releases/v1.md", '<img alt="x" src="../images/v1/two%20words.jpg">'),
                         '<img alt="x" src="../../images/v1/two%20words.jpg">')

    def test_a_page_at_the_root(self):
        self.assertEqual(shown("index.md", '<img src="images/v1/army.jpg">'), '<img src="images/v1/army.jpg">')
        self.assertEqual(shown("trailer.md", '<img src="images/v1/army.jpg">'), '<img src="../images/v1/army.jpg">')

    def test_markdowns_own_pictures_and_other_addresses_stay(self):
        for html in ('<img alt="x" src="../../images/v1/army.jpg" />',  # Markdown's own, from releases/v1/
                     '<img src="https://example.org/images/v1/army.jpg">', '<img src="data:image/png;base64,AAAA">',
                     '<img src="/open-work-work/docs/own.jpg">', '<a href="../trailer/">Trailer</a>',
                     '<code>&lt;img src="../images/v1/army.jpg"&gt;</code>'):
            with self.assertNoLogs("mkdocs"):
                self.assertEqual(shown("releases/v1.md", html), html)
        # Two files of one name: Markdown's "own.jpg" is "../own.jpg" from releases/v1/ and means the page's own folder.
        self.assertEqual(shown("releases/v1.md", '<img alt="x" src="../own.jpg" />'), '<img alt="x" src="../own.jpg" />')

    def test_a_picture_that_is_nowhere_fails_the_strict_build(self):
        with self.assertLogs("mkdocs", "WARNING") as log:
            self.assertEqual(shown("releases/v1.md", '<img src="../images/v1/navy.jpg">'), '<img src="../images/v1/navy.jpg">')
        self.assertIn("releases/v1.md shows ../images/v1/navy.jpg", log.output[0])


if __name__ == "__main__":
    unittest.main()

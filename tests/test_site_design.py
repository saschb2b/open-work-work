#!/usr/bin/env python3
"""tools/site_design.py: every page of the design system is on the site with its rules and examples, or the build stops."""
import re
import subprocess
import sys
import tempfile
import unittest
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import design_system  # noqa: E402
import site_design  # noqa: E402

SITE = "https://example.org/game/"
FRAME = "<nav><!-- design:topics --></nav><main><!-- design:articles --></main>"
INDEX = """---
okf_version: "0.2"
odsf_version: "0.2"
---

# Design

One place for it.

The [site](https://example.org/game/design/) shows it.

## Start

| To | Read |
|---|---|
| draw | [Box](components/box.md#states), [this](#start) |

## Foundations

- [Color](foundations/color.md): colors by
  what they mean

## Components

- [Box](components/box.md): a `box` & its lid
"""
COLOR = """---
type: Color
title: Color
description: Colors by what they mean.
applies_to: [game, website]
tokens:
  colors:
    gold: "#fcd312"
  type:
    body: "13px"
sources:
  - resource: UI/Some.fdf
    title: The game's file
  - resource: https://example.org/contrast
    title: Contrast
generated: { by: test, at: "2026-12-22" }
---

# Color

| Token | Means |
|---|---|
| `{colors.gold}` | `a \\| b`, a name |
| `{type.body}` | text |

![A box in **a game**](../../images/v1/box.jpg)
![Another](../../images/v1/lid.jpg)

## Related

- [Box](../components/box.md)
"""
BOX = """---
type: Component
title: Box
description: A box with a [lid](#lid).
tags: [crate, "case"]
applies_to: [game]
symbols:
  src/box.c: [draw_box, BOX_WIDTH]
examples: [box.example.html, box.do.html, box.dont.html]
generated: { by: test, at: "2026-12-22" }
---

# Box

First **words, with `code`**, a < b & a_b_c.
The same paragraph, see [the wiki](../../kinds/box.md#its-lid) and [the index](../../kinds/index.md).

<!-- a remark
## No heading
-->

## States

1. one
2. two, with
   more words

```c
## no heading in code
if (a < b && *p) { box(`x`); }
```

## Lid

An [example](box.example.html) and a [site](https://example.org/).

## Say

- a word

## Don't say

- another word
- a third
"""
EXAMPLE = """<!doctype html>
<html lang="en">
<head><title>Box: {0}</title></head>
<body class="specimen">
<p class="box">{0}</p>
</body>
</html>
"""
FILES = {
    "index.md": INDEX,
    "foundations/color.md": COLOR,
    "components/box.md": BOX,
    "components/box.example.html": EXAMPLE.format("its states"),
    "components/box.do.html": EXAMPLE.format("right"),
    "components/box.dont.html": EXAMPLE.format("wrong"),
    "styles/tokens.css": ":root { --colors-gold: #fcd312; }\n",
}


class WriterTest(unittest.TestCase):
    """What the writer makes of the Markdown the pages use, on a small bundle."""

    def bundle(self, *changes):
        """The small bundle with `(name, old, new)` changed."""
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        files = dict(FILES)
        for name, old, new in changes:
            self.assertIn(old, files.get(name, ""), f"{name} has no {old!r} to change")
            files[name] = files.get(name, "").replace(old, new, 1) if old else new
        for name, text in files.items():
            file = Path(folder.name) / design_system.DIR / name
            file.parent.mkdir(parents=True, exist_ok=True)
            file.write_text(text, encoding="utf-8", newline="\n")
        return design_system.Bundle(folder.name)

    def guide(self, *changes):
        return site_design.Guide(self.bundle(*changes), {"box.jpg": "v1/box.jpg", "lid.jpg": "v1/lid.jpg"}, SITE)

    def article(self, name, *changes):
        guide = self.guide(*changes)
        group = next(group for group, pages in guide.groups for page, _ in pages if page.name == name)
        return guide.article(group, guide.bundle.pages[name])

    def refuses(self, what, *changes):
        """The build stops, and its message starts with the file and the line."""
        with self.assertRaises(SystemExit) as caught:
            self.guide(*changes).articles()
        self.assertEqual(str(caught.exception), "docs/design/" + what)

    def test_words_links_and_code(self):
        html = self.article("components/box.md")
        self.assertIn("<p>First <strong>words, with <code>code</code></strong>, a &lt; b &amp; a_b_c. The same paragraph, see "
                      '<a href="../docs/kinds/box/#its-lid">the wiki</a> and <a href="../docs/kinds/">the index</a>.</p>', html)
        self.assertIn('<p class="lead">A box with a <a href="#components/box/lid">lid</a>.</p>', html)
        self.assertIn('An <a href="components/box.example.html">example</a> and a <a href="https://example.org/">site</a>.', html)
        self.assertIn("<ol><li>one</li><li>two, with more words</li></ol>", html)
        self.assertIn("<pre><code>## no heading in code\nif (a &lt; b &amp;&amp; *p) { box(`x`); }</code></pre>", html)
        self.assertNotIn("remark", html)
        self.assertNotIn("No heading", html)

    def test_a_page_says_where_it_is_used_and_where_it_comes_from(self):
        html = self.article("components/box.md")
        self.assertTrue(html.startswith('<article id="components/box" data-tags="crate case"><p class="group">Components</p>'
                                        '<h2 tabindex="-1">Box</h2>'), html[:200])
        self.assertIn('<ul class="surfaces"><li>Game</li></ul>', html)
        self.assertIn('<h3 id="components/box/dont-say">Don\'t say</h3>', html)
        self.assertIn('<a href="https://github.com/saschb2b/open-work-work/blob/dev/src/box.c">box.c</a> <code>draw_box</code> '
                      "<code>BOX_WIDTH</code>", html)
        self.assertIn('<a href="components/box.md">Markdown</a>', html)
        self.assertIn("/edit/dev/docs/design/components/box.md", html)
        color = self.article("foundations/color.md")
        self.assertIn('The game\'s file <code>UI/Some.fdf</code><br><a href="https://example.org/contrast">Contrast</a>',
                      color.replace("&#x27;", "'"))
        self.assertIn("<dd>Game, Website</dd>", color)

    def test_a_token_stands_there_with_its_value(self):
        html = self.article("foundations/color.md")
        swatch = '<i style="background:#fcd312"></i>'
        self.assertIn(f'<tr><td><span class="token">{swatch}<code>colors.gold</code> #fcd312</span></td>'
                      "<td><code>a | b</code>, a name</td></tr>", html)
        self.assertIn('<td><span class="token"><code>type.body</code> 13px</span></td>', html)
        values = html.index('<h3 id="foundations/color/every-value">')
        self.assertLess(values, html.index('<h3 id="foundations/color/related">'))
        self.assertIn(f'<ul class="values"><li>{swatch}<code>colors.gold</code> <b>#fcd312</b></li></ul>\n'
                      '<ul class="values"><li><code>type.body</code> <b>13px</b></li></ul>', html[values:])

    def test_pictures_below_each_other_stand_beside_each_other(self):
        html = self.article("foundations/color.md")
        self.assertEqual(html.count('<div class="shots">'), 1)
        self.assertIn('<a href="../images/box.jpg" aria-label="Open the picture"><img src="../images/box.jpg" alt="" loading="lazy"></a>'
                      "<figcaption>A box in <strong>a game</strong></figcaption>", html)
        self.assertIn("<figcaption>Another</figcaption>", html)

    def test_an_example_stands_first_and_the_right_and_wrong_ones_beside_each_other(self):
        html = self.article("components/box.md")
        example = ('<figure class="example"><div class="specimen">\n<p class="box">{0}</p>\n</div><figcaption>Box: {0} '
                   '<a href="components/box.{1}.html">Open it alone</a></figcaption></figure>')
        self.assertLess(html.index(example.format("its states", "example")), html.index("<p>First"))
        say, no = (f'<div class="{kind}"><h3 id="components/box/{slug}">{title}</h3>{example.format(words, kind)}<ul>'
                   for kind, slug, title, words in (("do", "say", "Say", "right"), ("dont", "dont-say", "Don't say", "wrong")))
        self.assertIn(f'<div class="rules">{say}<li>a word</li></ul></div>{no}<li>another word</li><li>a third</li></ul></div></div>', html)

    def test_the_overview_shows_the_groups_and_leaves_out_the_link_to_itself(self):
        html = self.guide().overview()
        self.assertIn("<p>One place for it.</p>", html)
        self.assertNotIn("shows it", html)
        self.assertIn('<a href="#components/box/states">Box</a>, <a href="#overview/start">this</a>', html)
        self.assertIn('<h3 id="overview/foundations">Foundations</h3>\n<ul class="tiles"><li><a href="#foundations/color">Color</a>'
                      "<span>Colors by what they mean</span></li></ul>", html)
        self.assertIn('<ul class="tiles tiles--shown"><li><div class="small" aria-hidden="true" inert><div class="specimen">\n'
                      '<p class="box">its states</p>\n</div></div><a href="#components/box">Box</a>'
                      "<span>A <code>box</code> &amp; its lid</span></li></ul>", html)

    def test_the_list_at_the_side_has_the_groups_of_the_index(self):
        self.assertEqual(self.guide().topics(), '<a href="#overview">Overview</a>\n'
                         '<div><h2>Foundations</h2><a href="#foundations/color">Color</a></div>\n'
                         '<div><h2>Components</h2><a href="#components/box">Box</a></div>')

    def test_markdown_the_site_does_not_know_stops_the_build(self):
        box, color = "components/box.md", "foundations/color.md"
        lid = "An [example](box.example.html) and a [site](https://example.org/).\n"
        for text, what in (("> quoted\n", "the site does not know: > quoted"), ("### Deeper\n", "the site does not know: ### Deeper"),
                           ("a *thin* word\n", "the site does not know the `*` in: a *thin* word"),
                           ("a _thin_ word\n", "the site does not know the `_t` in: a _thin_ word"),
                           ("a <br> b\n", "the site does not know the `<b` in: a <br> b"),
                           ("<br>\n", "the site does not know: <br>"), ("***\n", "the site does not know: ***"),
                           ("an `open one\n", "the site does not know the ``` in: an `open one"),
                           ("words ![x](y.jpg)\n", "the site does not know the `![` in: words ![x](y.jpg)"),
                           ("![x](../../images/v1/box.jpg) words\n", "a picture stands on a line of its own"),
                           ("| a |\n|---|\n", "a table is a head, a line of dashes and rows")):
            with self.subTest(text):
                self.refuses(f"{box}:35: {what}", (box, lid, text))
        self.refuses(f"{box}:26: the site does not know a list in a list", (box, "   more words", "   - more words"))
        self.refuses(f"{color}:24: this row has 3 cells and the head 2", (color, "| text |", "| text | more |"))

    def test_a_picture_has_to_be_published(self):
        self.refuses("foundations/color.md:26: ../../images/v1/new.jpg is not published; a picture needs its line in "
                     "tools/build_site.py's IMAGES", ("foundations/color.md", "v1/box.jpg", "v1/new.jpg"))

    def test_what_belongs_together_has_to_be_there(self):
        box = "components/box.md"
        self.refuses(f"{box}:41: `## Don't say` has to follow the section before this one", (box, "## Don't say", "## More"))
        self.refuses(f"{box}:1: no section for components/box.do.html", (box, "## Say", "## More"), (box, "## Don't say", "## Less"))
        self.refuses("index.md:1: no group has components/box.md", ("index.md", "- [Box](components/box.md): a `box` & its lid\n", "Later.\n"))

    def test_the_page_is_filled_and_the_bundle_stands_beside_it(self):
        with tempfile.TemporaryDirectory() as tmp:
            page = Path(tmp) / "design/index.html"
            page.parent.mkdir()
            page.write_text(FRAME, encoding="utf-8", newline="\n")
            images = {"box.jpg": "v1/box.jpg", "lid.jpg": "v1/lid.jpg"}
            site_design.build(Path(tmp), SITE, images, self.bundle())
            html = page.read_text(encoding="utf-8")
            self.assertTrue(html.startswith('<nav><a href="#overview">'), html[:80])
            self.assertEqual(re.findall(r'<article id="([^"]+)"', html), ["overview", "foundations/color", "components/box"])
            box = (page.parent / "components/box.md").read_text(encoding="utf-8")
            self.assertIn(f"[the wiki]({SITE}docs/kinds/box/#its-lid) and [the index]({SITE}docs/kinds/)", box)
            self.assertIn("An [example](box.example.html) and a [site](https://example.org/).", box)
            color = (page.parent / "foundations/color.md").read_text(encoding="utf-8")
            self.assertIn(f"![Another]({SITE}images/lid.jpg)", color)
            self.assertIn("- [Box](../components/box.md)", color)
            for name in ("components/box.do.html", "styles/tokens.css"):
                self.assertEqual((page.parent / name).read_text(encoding="utf-8"), FILES[name])
            # The marks are gone now, so a second build into the same page has nowhere to write.
            with self.assertRaisesRegex(SystemExit, "web/design/index.html: needs <!-- design:topics --> once"):
                site_design.build(Path(tmp), SITE, images, self.bundle())


class DesignPageTest(unittest.TestCase):
    """The design system itself, as build_site.py publishes it."""

    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.site = Path(tmp.name)
        wiki = cls.site / "docs/design/components/checkbox/index.html"
        wiki.parent.mkdir(parents=True)
        wiki.write_text("the wiki's page", encoding="utf-8", newline="\n")
        subprocess.run([sys.executable, ROOT / "tools/build_site.py", cls.site], check=True)
        cls.bundle = design_system.Bundle(ROOT)
        cls.html = (cls.site / "design/index.html").read_text(encoding="utf-8")

    def test_every_page_and_example_is_there(self):
        ids = Counter(re.findall(r'\bid="([^"]*)"', self.html))
        self.assertEqual([name for name, times in ids.items() if times > 1], [])
        for page in self.bundle.pages.values():
            self.assertIn(site_design.Guide.key(page.name), ids)
            self.assertTrue((self.site / "design" / page.name).is_file(), page.name)
            for name in page.examples():
                self.assertIn(f'<a href="{name}">Open it alone</a>', self.html)
                self.assertTrue((self.site / "design" / name).is_file(), name)
        for token, value in self.bundle.tokens().items():
            self.assertRegex(self.html, f"<code>{re.escape(token)}</code> <b>{re.escape(value)}</b>")
        self.assertNotRegex(self.html, r"\{(?:colors|type|layout|launcher|website)\.")

    def test_the_page_loads_the_design_systems_own_styles(self):
        for name in ("styles/tokens.css", "styles/components.css"):
            self.assertIn(f'<link rel="stylesheet" href="{name}">', self.html)
            self.assertTrue((self.site / "design" / name).is_file(), name)
        self.assertIn('<link rel="alternate" type="text/markdown" href="index.md"', self.html)

    def test_the_markdown_reads_without_the_repository(self):
        for page in self.bundle.pages:
            text = (self.site / "design" / page).read_text(encoding="utf-8")
            for link in design_system.LINK.findall(design_system.prose(text)):
                path = link.partition("#")[0]
                if path and not re.match("[a-z]+:", path):
                    target = (self.site / "design" / page).parent / path
                    self.assertTrue(target.is_file() and (self.site / "design").resolve() in target.resolve().parents, (page, link))

    def test_the_wikis_design_pages_get_no_redirect_over_it(self):
        self.assertIn("<h1", self.html)
        self.assertFalse((self.site / "design/components/checkbox").exists())
        self.assertIn("open-work-work/design/</loc>", (self.site / "sitemap.xml").read_text(encoding="utf-8"))


if __name__ == "__main__":
    unittest.main()

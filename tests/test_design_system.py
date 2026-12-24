#!/usr/bin/env python3
"""tools/design_system.py and design_settings.py: the design pages say what the code does, or `oww design` says where not."""
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(REPO / "tools"))
import design_settings  # noqa: E402
import design_system  # noqa: E402

INDEX = """---
okf_version: "0.2"
odsf_version: "0.2"
---

# Design

- [Color](foundations/color.md)
- [Box](components/box.md#states)
- [Options pages](patterns/options-pages.md)
"""
COLOR = """---
type: Color
title: Color
description: Colors by what they mean, the game's first.
tags: [color, tokens]
applies_to: [game, website]
tokens:
  colors:
    label: "#fcd312"
    soft: "rgb(0 0 0 / 50%)"
  type:
    body: "13px"
code:
  src/theme.c:
    colors.label: GOLD
    colors.soft: DARK.shade
  src/site.css:
    colors.label: --gold
  src/theme.h:
    type.body: FONT_BODY
sources:
  - resource: UI/FrameDef/UI/Some.fdf
    title: The game's own file
generated: { by: claude-code/test, at: "2026-12-22" }
---

# Color

`{colors.label}` is a label. `{ not.a token }` is C.
"""
BOX = """---
type: Component
title: Box
description: A box.
applies_to: [game]
symbols:
  src/theme.c: [GOLD, draw_box]
examples: [box.example.html]
generated: { by: claude-code/test, at: "2026-12-22" }
---

# Box

See [color](../foundations/color.md) and [here](#states).

## States

```c
/* [no link](nowhere.md) in code */
```
"""
PAGES = """---
type: Pattern
title: Options pages
description: Every setting.
applies_to: [game, menu]
generated: { by: claude-code/test, at: "2026-12-22" }
---

# Options pages

<!-- settings:begin -->
| Page | Setting | Control | From the start | Cvar |
|---|---|---|---|---|
| Play | Scroll | slider | 50% | `cl_scroll` |
| Play | Edge Scroll | checkbox | off | `cl_edge` |
| Looks | Show during a game: "Denied" over units | checkbox | on | `cl_denied` |
| Looks | Shadows | pop-up: Off, Real-time, 2x | Real-time | `r_shadows` |
| Looks | Device | pop-up: the computer's devices | the system's | `s_device` |
| Looks | Volume | slider | 18% | `s_volume` |
<!-- settings:end -->
"""
EXAMPLE = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>Box</title>
<link rel="stylesheet" href="../styles/tokens.css">
<link rel="stylesheet" href="../styles/components.css">
</head>
<body class="specimen">
<p class="box">A box<br>of two lines</p>
</body>
</html>
"""
TOKENS = """/* The `tokens` of the pages in docs/design/, written by `python3 tools/oww.py design --write`. */
:root {
  --colors-label: #fcd312;
  --colors-soft: rgb(0 0 0 / 50%);
  --type-body: 13px;
}
"""
CONTROLS = r"""#define OPTIONS_SCROLL_SLOW 200.0f // a comment
#define OPTIONS_SCROLL_FAST 2600.0f // another
static optionsMenuItem_t const opt_shadows[] = { /* r_shadows */
    { "OFF", 0 },
    { "Real-time", 1 },
    { "2x", 2 },
};
typedef enum { OPT_CHECK } optionsControlKind_t;
typedef enum {
    /* Play: retail's own page */
    OPTC_SCROLL,
    OPTC_EDGE,
    /* Looks (docs/x.md) */
    OPTC_DENIED,
    OPTC_SHADOWS, /* a remark: not a page */
    OPTC_DEVICE,
    OPTC_VOLUME,
    OPTC_COUNT
} optionsControlId_t;
static optionsControl_t const options_controls[OPTC_COUNT] = {
    [OPTC_SCROLL] = { "cl_scroll", OPT_SPEED, 1400, NULL },
    [OPTC_EDGE] = { "cl_edge", OPT_UNCHECK, 1, NULL },

    [OPTC_DENIED] = { "cl_denied", OPT_CHECK, 1, "\"Denied\" over units" }, /* issue */
    [OPTC_SHADOWS] = OPT_POPUP("r_shadows", 1, "COLON_SHADOWS", opt_shadows),
    [OPTC_DEVICE] = { "s_device", OPT_CHOICE, 0, "Device:" },
    [OPTC_VOLUME] = { "s_volume", OPT_VOLUME, 0.18f, "Volume:" },
};
"""
LISTS = """static optionsLine_t const looks_lines[] = {
    { OPTL_NOTE, "A note." },
    OPT_LINE(OPTC_SHADOWS, 0),
    OPT_LINE(OPTC_DEVICE, OPTF_MENU),
    OPT_LINE(OPTC_VOLUME, 0),
    { OPTL_HEADING, "Show during a game:" },
    OPT_LINE(OPTC_DENIED, 0),
};
static optionsPage_t const options_pages[OPTP_COUNT] = {
    [OPTP_PLAY] = { "Play", "play" }, /* retail's own page */
    [OPTP_LOOKS] = OPT_PAGE("Image", "image", "Looks Options", "|CffffffffL|Rooks", looks_lines),
};
"""
MANUAL = """# Settings

| Page | Row | Cvar | Values |
|---|---|---|---|
| Play | Scroll | `cl_scroll` | slider |
| Play | Edge Scroll | `cl_edge` | checked is 0 |
| Looks | "Denied" over units | `cl_denied` | checkbox |
| Looks | Shadows | `r_shadows` | Off, Real-time |
| Looks | Device | `s_device` | by name |
| Looks | Volume | `s_volume` | slider |
"""
FILES = {
    "docs/design/index.md": INDEX,
    "docs/design/foundations/color.md": COLOR,
    "docs/design/components/box.md": BOX,
    "docs/design/components/box.example.html": EXAMPLE,
    "docs/design/patterns/options-pages.md": PAGES,
    "docs/design/styles/tokens.css": TOKENS,
    "docs/design/styles/components.css": ".specimen { --edge: 1px; }\n.box { color: var(--colors-label); margin: var(--edge); }\n",
    "docs/gameplay-and-sound-options.md": MANUAL,
    "docs/video-and-graphics-options.md": "# None\n",
    "games/warcraft-3/common/options_controls.h": CONTROLS,
    "games/warcraft-3/common/options_pages.h": LISTS,
    "src/theme.c": "/* GOLD is gold. */\nstatic color32_t const GOLD = { 252, 211, 18, 255 }, GREY = { 1, 1, 1, 255 };\n"
                   "theme_t const themes[] = {\n    [LIGHT] = { .shade = { 9, 9, 9, 255 } },\n"
                   "    [DARK] = {\n        .shade = { 0, 0, 0, 128 },\n    },\n};\nvoid draw_box(void) { }\n",
    "src/theme.h": "#define FONT_BODY 13.0f // pixels\n",
    "src/site.css": ":root { --gold-soft: #111111; --gold: #FCD312; }\n",
}


class DesignSystemTest(unittest.TestCase):
    def repo(self, *changes):
        """A small repository whose design pages are right, with `(path, old, new)` changed; new None deletes the file."""
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        files = dict(FILES)
        for path, old, new in changes:
            if new is None:
                del files[path]
                continue
            self.assertIn(old, files.get(path, ""), f"{path} has no {old!r} to change")
            files[path] = files.get(path, "").replace(old, new) if old else new
        for path, text in files.items():
            file = Path(folder.name) / path
            file.parent.mkdir(parents=True, exist_ok=True)
            file.write_text(text, encoding="utf-8", newline="\n")
        return folder.name

    def found(self, *changes):
        return design_system.problems(self.repo(*changes))

    def test_pages_that_agree_with_the_code_pass(self):
        self.assertEqual(self.found(), [])

    def test_a_header_is_read_as_yaml_reads_it(self):
        head = design_system.parse_header(
            "---\na: [b, 'c, d', retail's]\ne: { f: g, h: \"i: j\" }\n# a comment\nk:\n  - l: m\n    n: o\n  - p\n"
            "q/r.c:\n  s.t: --u\n---\nbody\n")
        self.assertEqual(head, {"a": ["b", "c, d", "retail's"], "e": {"f": "g", "h": "i: j"},
                                "k": [{"l": "m", "n": "o"}, "p"], "q/r.c": {"s.t": "--u"}})

    def test_a_header_it_cannot_read_is_named_with_its_line(self):
        for text, line, what in (("a: [b, c", 2, "does not end"), ("a: 'b", 2, "closing quote"), ("a:\nb: c", 2, "no value"),
                                 ("a: b\na: c", 3, "twice"), ("a: b\n    c: d", 3, "further right"), ("a: b: c", 2, "quotes"),
                                 ("- a\nb: c", 3, "one depth"), ("a b", 2, "neither")):
            with self.assertRaisesRegex(design_system.HeaderError, what) as caught:
                design_system.parse_header(f"---\n{text}\n---\n")
            self.assertEqual(caught.exception.line, line, text)

    def test_a_header_it_cannot_read_is_the_only_finding_and_nothing_is_written(self):
        change = ("docs/design/foundations/color.md", "title: Color", "title: Color: a color")
        wrong = ["docs/design/foundations/color.md:3: a value with `: ` or ` #` in it needs quotes"]
        self.assertEqual(self.found(change), wrong)
        root = self.repo(change)
        self.assertEqual(design_system.run(write=True, root=root), (False, "\n".join(
            ["docs/design: 4 pages, 0 tokens, 1 examples: 1 finding(s)", *wrong])))
        self.assertEqual((Path(root) / "docs/design/styles/tokens.css").read_text(encoding="utf-8"), TOKENS)

    def test_a_page_says_what_it_is(self):
        box = "docs/design/components/box.md"
        self.assertEqual(self.found((box, "description: A box.\n", "")), [f"{box}:1: the header has no `description`"])
        self.assertEqual(self.found((box, "# Box\n", "# The box\n")), [f"{box}:12: the page's first heading is not its title"])
        self.assertEqual(self.found((box, "applies_to: [game]", "applies_to: [game, phone]")),
                         [f"{box}:5: `phone` is no surface; there are game, menu, launcher, editor, website"])
        self.assertEqual(self.found((box, 'at: "2026-12-22"', "at: today")),
                         [f"{box}:9: `generated` needs `by` and the day in `at`"])
        self.assertEqual(self.found(("docs/design/index.md", 'odsf_version: "0.2"\n', "")),
                         ["docs/design/index.md:1: the header has no `odsf_version`"])

    def test_links_lead_to_a_page_and_a_heading(self):
        box = "docs/design/components/box.md"
        self.assertEqual(self.found((box, "../foundations/color.md", "../foundations/colour.md")),
                         [f"{box}:14: no file at ../foundations/colour.md"])
        self.assertEqual(self.found((box, "../foundations/color.md", "../foundations/color.md#blue")),
                         [f"{box}:14: ../foundations/color.md has no heading #blue"])
        self.assertEqual(self.found((box, "(#states)", "(#state)")), [f"{box}:14: components/box.md has no heading #state"])

    def test_the_index_lists_every_page(self):
        self.assertEqual(self.found(("docs/design/index.md", "- [Color](foundations/color.md)\n", "")),
                         ["docs/design/index.md:1: foundations/color.md is not listed"])

    def test_a_symbol_that_left_the_code_is_found(self):
        box = "docs/design/components/box.md"
        self.assertEqual(self.found(("src/theme.c", "draw_box", "draw_boxes")),
                         [f"{box}:7: `draw_box` is no longer in src/theme.c"])
        self.assertEqual(self.found((box, "src/theme.c: [GOLD, draw_box]", "src/gone.c: [GOLD]")), [f"{box}:7: src/gone.c is gone"])

    def test_a_token_has_the_value_of_its_source(self):
        color = "docs/design/foundations/color.md"
        self.assertEqual(self.found(("src/theme.c", "252, 211, 18, 255", "252, 211, 19, 255")),
                         [f"{color}:15: colors.label is #fcd312 here and #fcd313 in src/theme.c (GOLD)"])
        self.assertEqual(self.found(("src/theme.c", "0, 0, 0, 128", "0, 0, 0, 255")),
                         [f"{color}:16: colors.soft is rgb(0 0 0 / 50%) here and #000000 in src/theme.c (DARK.shade)"])
        self.assertEqual(self.found(("src/theme.h", "13.0f", "12.5f")),
                         [f"{color}:20: type.body is 13px here and 12.5 in src/theme.h (FONT_BODY)"])
        self.assertEqual(self.found(("src/site.css", "--gold:", "--golden:")),
                         [f"{color}:15: colors.label is #fcd312 here and nothing in src/site.css (--gold)"])

    def test_a_token_has_one_name_and_one_value(self):
        color, box = "docs/design/foundations/color.md", "docs/design/components/box.md"
        self.assertEqual(self.found((color, "`{colors.label}` is", "`{colors.lable}` is")), [f"{color}:29: {{colors.lable}} is no token"])
        twice = self.found((box, "examples:", 'tokens:\n  colors:\n    label: "#fcd312"\nexamples:'))
        self.assertEqual(twice, [f"{color}:9: colors.label is defined in components/box.md as well"])

    def test_an_example_is_a_page_of_its_own_with_the_shared_classes(self):
        box, path = "docs/design/components/box.md", "docs/design/components/box.example.html"
        css = "docs/design/styles/components.css"
        self.assertEqual(self.found((path, "", None)), [f"{box}:8: no file at components/box.example.html", f"{css}:1: no example uses .specimen",
                                                        f"{css}:2: no example uses .box"])
        self.assertEqual(self.found((box, "examples: [box.example.html]\n", "")), [f"{path}:1: no page has it in its `examples`"])
        self.assertEqual(self.found((path, "</p>", "")), [f"{path}:10: <p> is not closed"])
        self.assertEqual(self.found((path, "</p>", "</p></div>")), [f"{path}:10: </div> closes nothing that is open"])
        self.assertEqual(self.found((path, "<title>Box</title>", "<title> </title>")),
                         [f"{path}:1: an example is a whole page: a doctype, `lang` and a title"])
        self.assertEqual(self.found((path, "<p class=\"box\">", "<p class=\"box wide\" onclick=\"x()\">")),
                         [f"{path}:10: an example has no script", f"{path}:10: styles/components.css has no class wide"])
        self.assertEqual(self.found((path, "../styles/tokens.css", "https://example.org/tokens.css")),
                         [f"{path}:1: does not load ../styles/tokens.css",
                          f"{path}:6: loads https://example.org/tokens.css; an example has all it needs beside it"])

    def test_the_shared_classes_use_tokens_that_exist(self):
        css = "docs/design/styles/components.css"
        self.assertEqual(self.found((css, "var(--colors-label)", "var(--colors-name)")),
                         [f"{css}:2: --colors-name is no token and has no value here"])

    def test_write_brings_what_is_made_up_to_date(self):
        root = self.repo(("docs/design/foundations/color.md", 'soft: "rgb(0 0 0 / 50%)"', 'soft: "rgb(1 1 1 / 50%)"'),
                         ("src/theme.c", "0, 0, 0, 128", "1, 1, 1, 128"),
                         ("games/warcraft-3/common/options_controls.h", "OPT_UNCHECK, 1", "OPT_UNCHECK, 0"))
        stale = "out of date; run `python3 tools/oww.py design --write`"
        self.assertEqual(design_system.problems(root), [f"docs/design/patterns/options-pages.md:15: {stale}",
                                                        f"docs/design/styles/tokens.css:4: {stale}"])
        ok, text = design_system.run(write=True, root=root)
        self.assertTrue(ok, text)
        self.assertIn("wrote docs/design/styles/tokens.css\n", text)
        self.assertIn("| Play | Edge Scroll | checkbox | on | `cl_edge` |",
                      (Path(root) / "docs/design/patterns/options-pages.md").read_text(encoding="utf-8"))
        self.assertEqual(design_system.update(root), [], "a second run has nothing to write")

    def test_the_games_tables_and_the_manual_agree(self):
        manual, line = design_settings.MANUAL[0], "    OPT_LINE(OPTC_VOLUME, 0),\n"
        controls, pages = design_settings.CONTROLS, design_settings.PAGES
        volume = f"{controls}:17: OPTC_VOLUME"
        self.assertEqual(self.found((manual, "| Looks | Volume |", "| Sound | Volume |")),
                         [f"{manual}:10: `s_volume` is \"Volume\" on Looks in the game"])
        self.assertIn(f"{volume}: neither {manual} nor {design_settings.MANUAL[1]} has a row for `s_volume`",
                      self.found((manual, "| Looks | Volume | `s_volume` | slider |\n", "")))
        self.assertIn(f"{volume} stands on no page of {pages}", self.found((pages, line, "")))
        self.assertIn(f"{volume} is under Looks here and on Looks and Looks in {pages}", self.found((pages, line, line * 2)))
        self.assertIn(f"{volume} has no row in options_controls[]",
                      self.found((controls, "    [OPTC_VOLUME] = { \"s_volume\", OPT_VOLUME, 0.18f, \"Volume:\" },\n", "")))
        self.assertIn(f"{controls}:16: OPTC_DEVICE has no choices; say what it lists in OWN_LISTS of tools/design_settings.py",
                      self.found((controls, "\"s_device\"", "\"s_other\"")))

    def test_a_key_of_retails_strings_reads_as_words(self):
        self.assertEqual([design_settings.words_of(label) for label in ("OFF", "ALLIED_ONLY", "By side", "Chat From:")],
                         ["Off", "Allied Only", "By side", "Chat From"])


class RepositoryTest(unittest.TestCase):
    """This repository's own pages, through the command people and agents run."""

    def test_the_design_system_agrees_with_the_code(self):
        run = subprocess.run([sys.executable, str(REPO / "tools" / "oww.py"), "design"], capture_output=True, text=True,
                             encoding="utf-8", env={**os.environ, "PYTHONIOENCODING": "utf-8"})
        self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
        self.assertRegex(run.stdout, r"(?m)^docs/design: \d+ pages, \d+ tokens, \d+ examples: ok$")

    def test_every_setting_of_the_game_is_in_the_table(self):
        rows, wrong = design_settings.settings(REPO)
        self.assertEqual(wrong, [])
        text = (REPO / design_settings.CONTROLS).read_text(encoding="utf-8")
        self.assertEqual(len(rows), text.count("\n    [OPTC_"))
        self.assertEqual(len({cvar for *_, cvar in rows}), len(rows))


if __name__ == "__main__":
    unittest.main()

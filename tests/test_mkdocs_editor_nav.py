#!/usr/bin/env python3
"""tools/mkdocs_editor_nav.py: the site's editor section is the "Pages" table of docs/editor.md."""

import importlib.util
from pathlib import Path
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("mkdocs_editor_nav", ROOT / "tools/mkdocs_editor_nav.py")
hook = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(hook)

EDITOR = """# World editor

| M0 | [not a page row](editor/codecs.md) |

## Pages

| Page | What it covers |
|---|---|
| [M0: map-file codecs (built)](editor/codecs.md) | Readers |
| [Escape, pop-ups](editor/escape.md#keys) | Escape |
| [Melee maps](editor/melee.md) | The flag |

## Testing

| [Not a page either](editor/shell.md) | x |
"""


class EditorNavTests(unittest.TestCase):
    def test_the_rows_of_the_pages_table_in_order_without_their_state(self):
        self.assertEqual(hook.pages(EDITOR), [{"M0: map-file codecs": "editor/codecs.md"},
                                              {"Escape, pop-ups": "editor/escape.md"},
                                              {"Melee maps": "editor/melee.md"}])

    def test_on_config_fills_the_section_and_leaves_the_rest(self):
        with tempfile.TemporaryDirectory() as docs:
            (Path(docs) / "editor.md").write_text(EDITOR, encoding="utf-8", newline="\n")
            config = {"docs_dir": docs, "nav": [{"Home": "index.md"}, {"The World Editor": ["stale.md"]}]}
            hook.on_config(config)
            self.assertEqual(config["nav"][0], {"Home": "index.md"})
            self.assertEqual(config["nav"][1]["The World Editor"][0], {"Plan and design": "editor.md"})
            self.assertEqual(len(config["nav"][1]["The World Editor"]), 4)
            with self.assertRaises(SystemExit):
                hook.on_config({"docs_dir": docs, "nav": [{"Home": "index.md"}]})

    def test_the_real_table_names_every_editor_page(self):
        listed = {path for entry in hook.pages((ROOT / "docs/editor.md").read_text(encoding="utf-8"))
                  for path in entry.values()}
        on_disk = {f"editor/{p.name}" for p in (ROOT / "docs/editor").glob("*.md")}
        self.assertEqual(on_disk - listed, set(), "a page in docs/editor/ without its row in docs/editor.md's Pages")


if __name__ == "__main__":
    unittest.main()

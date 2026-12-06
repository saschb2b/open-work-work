"""mkdocs hook: the site's "The World Editor" section lists the rows of docs/editor.md's "Pages" table.

A new editor feature adds its page and one row to that table, and nothing to mkdocs.yml. Every editor pull request
used to add a line at the same place in mkdocs.yml's nav as well, and most of them conflicted there with each other.
mkdocs.yml names this file under `hooks:`; mkdocs calls on_config before it builds the nav.
"""

from __future__ import annotations

import re
from pathlib import Path

SECTION = "The World Editor"
INDEX = "editor.md"
ROW = re.compile(r"^\|\s*\[([^\]]+)\]\((editor/[^)#]+\.md)(?:#[^)]*)?\)\s*\|")
STATE = re.compile(r"\s*\((built|begun)\)$")  # the table's milestone state, not part of the page's name


def pages(text: str) -> list[dict[str, str]]:
    """The nav entries of the rows of the "## Pages" table, in its order."""
    found, inside = [], False
    for line in text.splitlines():
        if line.startswith("## "):
            inside = line.strip() == "## Pages"
        elif inside and (m := ROW.match(line)):
            found.append({STATE.sub("", m.group(1)): m.group(2)})
    return found


def on_config(config, **_):
    text = (Path(config["docs_dir"]) / INDEX).read_text(encoding="utf-8")
    for entry in config["nav"]:
        if isinstance(entry, dict) and SECTION in entry:
            entry[SECTION] = [{"Plan and design": INDEX}, *pages(text)]
            return config
    raise SystemExit(f"mkdocs.yml has no nav section {SECTION!r} for tools/mkdocs_editor_nav.py to fill")

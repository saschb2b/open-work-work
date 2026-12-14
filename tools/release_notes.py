#!/usr/bin/env python3
"""release_notes.py TAG: a GitHub release's notes. The players' own page for
the tag, docs/releases/TAG.md, where there is one; else the CHANGELOG's
section for its version (its "## VERSION" heading to the next "## "). Exits
1 when there is neither, so a tag is never released without notes.

The page names its pictures and files by paths relative to itself
("../images/v0.1.0/first-run-setup.jpg", "../../CHANGELOG.md"), which
GitHub's view of the file shows on any branch before the tag exists; the
release's text gets them at the tag (raw files for pictures, the blob view
for links). Adapted from Cyberworld Endless's tools/release_notes.py.

  python3 tools/release_notes.py v0.1.0 > notes.md
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.environ.get("GITHUB_REPOSITORY", "saschb2b/open-work-work")


def at_tag(text, tag):
    """The page's relative paths as the tag's: files beside the repository's
    root linked to its blob view, pictures in docs/ to their raw files, and
    other documentation pages to their blob view."""
    text = re.sub(r'(\]\(|href=")\.\./\.\./', lambda m: f"{m.group(1)}https://github.com/{REPO}/blob/{tag}/", text)
    text = re.sub(r'(\]\(|href=")\.\./([^)"]*\.md)', lambda m: f"{m.group(1)}https://github.com/{REPO}/blob/{tag}/docs/{m.group(2)}", text)
    return re.sub(r'(\]\(|src="|href=")\.\./', lambda m: f"{m.group(1)}https://raw.githubusercontent.com/{REPO}/{tag}/docs/", text)


def source(tag, root=ROOT):
    """The tag's notes as written: ("page", the text of docs/releases/TAG.md without its front matter and "# Title"
    line), else ("changelog", its CHANGELOG.md section), else None. tools/update_manifest.py takes the launcher's
    What's New from it too."""
    page = os.path.join(root, "docs", "releases", tag + ".md")
    if os.path.exists(page):
        with open(page, encoding="utf-8") as f:
            text = re.sub(r"\A---\n.*?\n---\n", "", f.read(), flags=re.S)
        # The page's own "# Title" line is the documentation site's; the release has its own title.
        return "page", re.sub(r"\A\s*# [^\n]*\n", "", text).strip()
    with open(os.path.join(root, "CHANGELOG.md"), encoding="utf-8") as f:
        text = f.read()
    m = re.search(r"^## " + re.escape(tag[1:]) + r"(?![\w.-]).*?\n(.*?)(?=^## |\Z)", text, re.M | re.S)
    return ("changelog", m.group(1).strip()) if m and m.group(1).strip() else None


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    tag = sys.argv[1] if sys.argv[1].startswith("v") else "v" + sys.argv[1]
    found = source(tag)
    if not found:
        sys.exit(f"CHANGELOG.md has no section for {tag[1:]}")
    if found[0] == "page" and "TODO" in found[1]:
        sys.exit(f"docs/releases/{tag}.md still holds a TODO from `tools/changelog.py notes`: fill it in first")
    print(at_tag(found[1], tag) if found[0] == "page" else found[1])


if __name__ == "__main__":
    main()

"""mkdocs hook: a picture in a page's raw HTML is found from the page's source, as GitHub finds it.

mkdocs gives Markdown's own pictures the site's addresses and leaves <img src="../images/v0.22.0/options.jpg"> as it is
written. But releases/v0.22.0.md becomes releases/v0.22.0/index.html, one folder deeper, so the browser looked in
releases/images/ and every picture of every release page was missing. The pages keep the tag: GitHub shows them by it,
and tools/release_notes.py and the launcher's news read it.
mkdocs.yml names this file under `hooks:`; mkdocs calls on_page_content with each page's HTML before the theme's.
"""

from __future__ import annotations

import logging
import posixpath
import re
from urllib.parse import unquote

LOG = logging.getLogger("mkdocs.hooks.raw_paths")  # a warning of "mkdocs" fails `mkdocs build --strict`
# The path of a tag that shows a file. One with a scheme (https:, data:), from the site's root or of a fragment is no path
# from the page.
SHOWN = re.compile(r'(<(?:img|source|video|audio)\b[^>]*?\s(?:src|poster)=")(?![/#])([^":?#]+)(?=["?#])')


def on_page_content(html, page, files, **_):
    known = files.src_uris  # by their paths in docs/; a picture has the same one on the site

    def place(tag):
        path = unquote(tag[2])
        if posixpath.normpath(posixpath.join(page.url, path)) in known:
            return tag[0]  # Markdown's own, already the site's
        source = posixpath.normpath(posixpath.join(posixpath.dirname(page.file.src_uri), path))
        if source not in known:
            LOG.warning("%s shows %s, which is no file in docs/", page.file.src_uri, tag[2])
            return tag[0]
        return tag[1] + posixpath.relpath(known[source].url, page.url or ".")

    return SHOWN.sub(place, html)

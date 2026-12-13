# Website and downloads

The [homepage](https://saschb2b.github.io/open-work-work/) and
[downloads](https://saschb2b.github.io/open-work-work/download/) are static files from `web/`.
The Pages workflow publishes from `main` or a manual run. Merging into `dev` alone does not deploy.

## Build and check

With the dependencies in `requirements-docs.txt` installed, run from the checkout root in a fresh output folder.

```sh
mkdocs build --strict -d site/docs
python3 tools/build_site.py site
SITE_DOCS=site/docs python3 tests/test_site.py
python3 -m http.server 8000 --bind 127.0.0.1 --directory site
```

Open the server root and `/download/`. For the project-prefixed 404 page, serve the parent of an output folder
named `open-work-work`. MkDocs cleans its own destination. Pointing it at the root would erase the other pages.
The assembler copies the screenshots listed in `IMAGES` from the wiki and writes redirects for the old wiki
page paths, preserving query strings and headings. The [browser publisher](platform/browser-github-pages.md)
owns `/play/`. Run it before assembly. If the optional engine build fails, that path offers desktop downloads.

## Release links

`tools/update_manifest.py` supplies the release tag from the release notes or changelog. Each download link
works as static HTML. The browser asks GitHub for the latest stable release and matches its assets by filename
to update links, sizes and checksums. If packaging names change, update both the static links and patterns in
`web/download/index.html`. Keep the actual release filenames in the test as independent examples.

`python3 tools/oww.py build test-site` checks a temporary build against the Markdown sources. CI sets
`SITE_DOCS` to validate the generated wiki URLs and anchors. Test the edition buttons, feature tabs and gallery
at desktop and phone widths. Try the four platform fragments (`#windows`, `#linux`, `#deck`, `#macos`).
Check that the download starts independently of the thank-you dialog, that Escape returns focus to the link
and that going back restores a pending dialog only until dismissal or the ten-minute timeout.

Keep the data requirement aligned with [first-run setup](first-run-setup.md), compatibility claims with
[what plays](games/warcraft-3/progress-report.md) and frame rates with the
[benchmark conditions](games/warcraft-3/performance.md).

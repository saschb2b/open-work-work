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
owns `/play/`. Run it before assembly. For the complete site, run `make font` and
`make web-warcraft3-engine` with the pinned Emscripten SDK, then
`python3 port/web/publish-pages.py build/web/engine site/play`. Serve the result under the
`/open-work-work/` prefix so the game-scoped service worker can enable cross-origin isolation.
If the optional engine build fails, the browser path offers desktop downloads.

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

## Umami events

The homepage, download page and 404 page use the Open Work Work website ID on `umami.saschb2b.com`.
Page views are limited to `saschb2b.github.io` and omit queries and fragments. The wiki and browser engine
are separate builds. The product pages count links to them without adding tracking inside the game.

| Event | How to read it |
| --- | --- |
| `go-download` | Which link led to downloads (`from`) and which platform it suggested |
| `download` | A file click, with `platform`, release `version`, `file` and `slot` (`best` or `list`). The browser cannot confirm installation or completion. |
| `thanks-open` | The dialog appeared after a click or on return. Filter `on=download` to exclude restored dialogs. |
| `outbound` | External destination and placement. Filter `to=coffee` and `from=thanks` for the support prompt. |
| `navigate`, `go-wiki`, `go-play` | Section navigation, documentation visits from product links and browser port clicks |
| `feature`, `edition`, `screenshot` | Feature tab changes, theme choices and screenshot opens |
| `requirements`, `install-guide` | Expanded prerequisites and platform instructions |

Use the direct event API in `web/assets/analytics.js`. Umami's automatic link tracking cancels the original
click and navigates itself, which interferes with the download dialog and lightbox. Keep navigation independent
of analytics. Run `node --test tests/test_site_analytics.cjs` for local checks with a recording stub.
For browser testing, intercept the collector's `/api/send` requests locally to avoid recording test traffic.

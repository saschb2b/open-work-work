# Website and downloads

The [homepage](https://saschb2b.github.io/open-work-work/),
[Map Editor](https://saschb2b.github.io/open-work-work/editor/),
[parity report](https://saschb2b.github.io/open-work-work/parity/),
[design system](https://saschb2b.github.io/open-work-work/design/) and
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

Open the server root, `/editor/`, `/parity/`, `/design/` and `/download/`. For the project-prefixed 404 page, serve the parent of an output folder
named `open-work-work`. MkDocs cleans its own destination. Pointing it at the root would erase the other pages.
The assembler copies the screenshots listed in `IMAGES` from the wiki and writes redirects for the old wiki
page paths, preserving query strings and headings. Reserve only `editor/index.html` for the product tour.
Older links such as `/editor/terrain/` still redirect to `/docs/editor/terrain/`. Keep the homepage's
`#editor` introduction for existing bookmarks. The [browser publisher](platform/browser-github-pages.md)
owns `/play/`. Run it before assembly. For the complete site, run `make font` and
`make web-warcraft3-engine` with the pinned Emscripten SDK, then
`python3 port/web/publish-pages.py build/web/engine site/play`. Serve the result under the
`/open-work-work/` prefix so the game-scoped service worker can enable cross-origin isolation.
If the optional engine build fails, the browser path offers desktop downloads.

## Product page colors

The shared palette in `web/assets/site.css` pairs dark button text (`--accent-ink`) with ice blue or amber
(`--accent-bright`). Reserve the edition color for actions, links and selected controls. Use neutral separators
and spacing instead of colored borders or glows. The parity charts use fixed category colors so switching to
amber leaves the recorded and uncertain counts distinct. The chart's days before issue tracking are shaded with
`--border-subtle`, neutral like the separators. Name only values that a style sheet sets: `test-site` fails on any
other, because an SVG shape whose fill names no value is black.

On the download page, `download.js` copies the selected platform into `#best`. When that panel is visible,
the platform list uses secondary buttons. Check both the recommended and unrecognized platform layouts.
On the homepage, inspect the performance cards at four, two and one column. Keep padding on every side
and room between the number, label and supporting text.

The homepage pairs the direct download with the README's
[dark RecompLauncher badge](https://recomplauncher.com/assets/press/launcher/badge-dark.svg).
Keep the SVG in `web/assets/recomplauncher.svg` so loading a page makes no request to the launcher.
The link counts as an `outbound` event with `from=hero` and `to=recomplauncher`. The top bar on all
five pages links directly to the Map Editor, the design system and browser play and groups homepage sections
under Explore. It turns into a menu at 1140 pixels. One more link needs a wider breakpoint: at 1141 there are
22 pixels left on both sides of the links.

## The design pages

[`/design/`](https://saschb2b.github.io/open-work-work/design/) shows the [design system](design/index.md) with its
examples drawn beside the rules. A page is written once, in `docs/design/`. The site is made from it.

| File | What it does |
| --- | --- |
| `docs/design/` | the pages, their examples and the examples' `styles/` |
| `tools/site_design.py` | writes the list and the pages into the frame and puts the Markdown beside it, for agents: `/design/components/checkbox.md` |
| `web/design/index.html` | the frame, with a mark for the list and one for the pages |
| `web/assets/design.css`, `design.js` | what is around the examples, the choice of a page and the search |

The address picks the page and the heading, as in `/design/#components/checkbox/states`. Below 860 pixels a select takes
the place of the list. Without the script all pages stand below each other.

`site_design.py` knows the Markdown the pages use and stops at anything else with the file and the line, so that no
rule is missing on the site. A picture needs its line in `IMAGES`, like every other.

To look at a change, make the site without the wiki and open `build/site/design/index.html`. Links to the wiki lead
nowhere there.

```sh
python3 tools/build_site.py build/site
```

`tests/test_site_design.py` has a small bundle for the writer and checks that every page, example and value of the real
one is on the site. `tests/test_site_design.cjs` is about the script.

## Product screenshots

The homepage gallery uses full frames from the release notes. The editor tour and homepage share native
1920 × 1080 captures in `docs/images/editor/`. Use a scratch map copy as in
[scripted control](editor/scripted-control.md). With Lost Temple copied to `build/site-home/warcraft-3/Maps/`,
capture the workspace with the following command.

```sh
python3 tools/oww.py shot 'editor:Maps/(4)LostTemple.w3m' --home build/site-home --size 1920x1080 \
  --do 'wait 0.4; cmd ed_camera 2320 -820 2150; wait 0.6; shot fountain' -- +set ed_scale 1.25
```

Set the editor scale explicitly so the capturing desktop's scale doesn't crowd out the map.
Keep the whole JPEG including the status bar. The PR media tool reduces images to 1280 pixels wide,
so copy product images directly from the capture. Both pages use `lightbox.css` and `site.js`.
Check Open original, Escape and focus return on desktop and phone.

## Animated homepage backgrounds

The homepage runs original WebGL 2 scenes without starting the [browser engine](platform/browser-github-pages.md)
or accessing local game files. Under `web/assets/`, `hero.js` owns the camera, shader setup and ice scene.
`storm.js` draws the windblown banner, rain and meteors. The two mesh modules build geometry once per edition.
`hero-motion.mjs` holds each scene for nine seconds and blends between them for four. Its clock also
drives the blue to amber accent. Only during the transition does `hero.js` draw both scenes. It copies
the storm frame to texture unit 2, draws the ice, then blends the storm back through drifting mist.
Noise and water reflections use units 0 and 1. At the midpoint `editionchange` tells `site.js` to
update the poster, launcher screenshot and lightbox link. There is no stored edition preference.

The composition follows the open part of the retail 1.29.2 menus at 1024 × 768. On the frozen
island, three chain runs reach left and two reach right. The heavy loop passes in front of the
spiral. In the storm, the banner hangs to the left of the diagonal track and the shield leans
into the water at lower right. Keep the plank coordinates in `boards` aligned with the two
shield axes in `storm-mesh.js`. To inspect the reference framing with local game data, run
`python3 tools/oww.py shot menu --size 1024x768` with and without `--roc`.

`hero-weather.mjs` uses that same clock for strikes at 14.20 and 20.25 seconds in each 26-second cycle.
The `thunder` uniform carries the camera offset in units of canvas height, the flash intensity and the
signed bolt intensity. The sign selects the side of the sky. Apply the offset to both the sky and the
projected geometry. It starts 220 ms after the light and leaves the page controls stationary.

Check the grass at 14.28 and 20.33 seconds. Each blade is one triangle with two roots and a tip,
in that order. The vertex shader uses the corner index for the wind and the root-to-tip gradient.
Vary the base angle so the blades catch different amounts of light. Keep the soil out of the wet
rock highlight or it shines through the grass. The flag uses the wind-deformed surface normal and
an approximation of light absorption through dyed fabric. The seams and embroidery transmit less.
The shield mesh gives the boards, iron and brass separate faces so only metal reflects the sky sharply.

For the flag, the mesh stores local coordinates and a resting depth just ahead of the widest band.
`clothPoint` keeps the top seam at that depth and smoothly limits backward motion for the rest
of the fabric. The same constraint applies to the samples used to compute the fold normal.
Check the strong gust at 15.03 seconds. Both wind frequencies repeat together after 20π seconds.

At four seconds check the summit glow, chain bevels and moving reflection. The spiral has a snow top,
a clear ice lip with icicles and a rock underside. The ice shader estimates thickness from the material
and cracks. Both scenes use the same orbit for view-dependent highlights. In the water pass, mirror the
camera height too so glints line up with the reflected geometry.

`hero-motion.mjs` waits until the hero is visible and caps rendering at 30 frames per second. It stops while
offscreen or in a hidden tab. Reduced motion skips WebGL setup. Context loss and shader failures reveal
the ice JPEG. Keep `hero-tft.jpg` and `hero-roc.jpg` aligned with the canvas by capturing each scene at
1280 × 720 and time zero (weight 0 or 1) with `canvas.toDataURL('image/jpeg', 0.89)` immediately after drawing, before
the browser clears the buffer. Capture the canvas alone so the page gradients apply only once.

Run `node --test tests/test_site_*.cjs` and check both editions on desktop and phone. Pause midway through
a transition and resume it. With reduced motion or WebGL disabled the still should fill the same space and the
playback control should stay hidden.

## Parity evidence

The Pages job takes a snapshot at publication. For the mandatory [parity release check](releasing.md#parity-release-check),
use these commands in place of the offline assembly step after building the wiki.

```sh
mkdir -p build
gh api graphql --paginate --slurp -F owner='{owner}' -F name='{repo}' \
  -f query="$(cat tools/site_parity.graphql)" > build/parity.json &&
  python3 tools/build_site.py site --issues build/parity.json
```

Keep the API response outside the published directory. Without `--issues`, the offline build links readers
to GitHub and omits the issue chart and matrix. The historical sample still builds. A supplied file must parse
successfully. Older paginated REST snapshots still work without automatic PR links.

`tools/site_parity.py` excludes pull requests and counts the same open issues on both pages. Areas and
priority or measurement labels overlap. The chart reconstructs filing and latest closure times for issues
currently labelled `parity`. Reopened issues lose their previous closure in this view. A closure alone says
nothing about whether a particular test matched Warcraft III.

The [campaign audit](games/warcraft-3/map-audit.md#completion-results) supplies the final mission table.
The assembler stops if it encounters an unfamiliar result so the text can explain it. The game code count
covers `BZ_COMPAT_GUESS:` markers in production C sources under `games/warcraft-3/game/`. A marker identifies
an assumption and cannot estimate the number of undiscovered differences. Keep the example spell results
in `web/parity/index.html` pinned to the commit that records their measurements.

## Parity history

The chart counts distinct cases in a reviewed sample, with the inherited
[OpenRealm baseline](https://github.com/saschb2b/open-work-work/blob/01d7074dcf3ab0a1995ea4a471ee3a5bcead070d/docs/games/warcraft-3/progress-report.md)
outside the totals. The backfill screened 479 merged PRs and 66 issues before the first labelled report.
The [December 2 report](https://github.com/saschb2b/open-work-work/pull/14) and
[December 7 review](https://github.com/saschb2b/open-work-work/pull/285) establish earlier dates for cases
later moved into [GitHub issues](https://github.com/saschb2b/open-work-work/pull/609). A PR can cover several
behaviors. Documentation, tools, editor-only changes and unrelated improvements do not earn credit for matching
the game. The sample is incomplete. Never subtract two curves to estimate the remaining work.

`tools/site_history.py` reads `web/parity/history/*.csv`. Add a file with the same header for new cases.
Update an existing row when evidence changes. Use UTC dates for GitHub events. Release markers use the
published dates in `CHANGELOG.md` and can share a day. Each row represents one observable behavior.

- `documented` is the earliest record cited here. `source` names a PR (`P14`) or issue (`I308`).
  Put the linked issue number alone in `issue`, including for an issue filed during migration.
- `area` and `behavior` identify the scenario. Keep it narrow enough to test. Record a `gap` date for
  an explicit difference in a report or direct comparison. Leave it empty for a question or change alone.
- `merged` is the merge date of the implementation PR in `change`. `matched` is the merge date of the
  comparison PR in `proof`, with a matching retail capture or measured result. A regression test alone cannot
  establish a retail match. Leave `merged` and `change` empty for a match that required no fix. The comparison
  and implementation can also land together in the same PR.

Pages imports new `parity` issues once by number. An issue can supply a missing change date when GitHub
links its latest closure to a merged PR targeting this repository's `dev` and the first 50 changed files
include runtime C or headers outside tests. Other cases need review. The importer never infers a gap or
retail match. Preserve confirmed results in the CSV so removing a label or reopening an issue cannot
erase that history. Keep pending work on GitHub.

## Release links

`tools/update_manifest.py` supplies the release tag from the release notes or changelog. Each download link
works as static HTML. The browser asks GitHub for the latest stable release and matches its assets by filename
to update links, sizes and checksums. If packaging names change, update both the static links and patterns in
`web/download/index.html`. Keep the actual release filenames in the test as independent examples.

`python3 tools/oww.py build test-site` checks a temporary build against the Markdown sources. CI sets
`SITE_DOCS` to validate the generated wiki URLs and anchors and every picture of the wiki. Test Explore,
the pause button, feature tabs and gallery at desktop and phone widths. Try the four platform fragments
(`#windows`, `#linux`, `#deck`, `#macos`).
Check that the download starts independently of the thank-you dialog, that Escape returns focus to the link
and that going back restores a pending dialog only until dismissal or the ten-minute timeout.

Keep the data requirement aligned with [first-run setup](first-run-setup.md), compatibility claims with
[what plays](games/warcraft-3/progress-report.md) and frame rates with the
[benchmark conditions](games/warcraft-3/performance.md).

## Umami events

The homepage, editor tour, parity page, design pages, download page and 404 page use the Open Work Work website ID on `umami.saschb2b.com`.
Page views are limited to `saschb2b.github.io` and omit queries and fragments. The wiki and browser engine
are separate builds. The product pages count links to them without adding tracking inside the game. The launcher and
the game report to a second website ID, only with the player's permission ([usage statistics](usage-statistics.md)).

| Event | How to read it |
| --- | --- |
| `go-download` | Which link led to downloads (`from`) and which platform it suggested |
| `download` | A file click, with `platform`, release `version`, `file` and `slot` (`best` or `list`). The browser cannot confirm installation or completion. |
| `thanks-open` | The dialog appeared after a click or on return. Filter `on=download` to exclude restored dialogs. |
| `outbound` | External destination and placement. Filter `to=coffee` and `from=thanks` for the support prompt. |
| `navigate`, `go-wiki`, `go-play` | Section navigation, documentation visits from product links and browser port clicks. On the design pages `to` is the page a link opened |
| `feature`, `screenshot` | Feature tab changes and screenshot opens |
| `requirements`, `install-guide` | Expanded prerequisites and platform instructions |

Use the direct event API in `web/assets/analytics.js`. Umami's automatic link tracking cancels the original
click and navigates itself, which interferes with the download dialog and lightbox. Keep navigation independent
of analytics. Run `node --test tests/test_site_analytics.cjs` for local checks with a recording stub.
For browser testing, intercept the collector's `/api/send` requests locally to avoid recording test traffic.

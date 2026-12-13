# What to run before a change is done

The narrow check for each kind of change, what `make lint` holds back, and what CI runs. The commands themselves
(`tools/oww.py`, make targets) are in `AGENTS.md`, "Build and verify".

## Checks by change

Run the narrow check for what you touched, and the reproducer test first (the testing rules,
`.claude/rules/testing.md`). CI runs everything on every push.

| Change | Run | Look at |
|---|---|---|
| Game rules, abilities, AI, JASS natives | the new reproducer, `make test-wc3-engine`, `make test-jass-build` | the assertion that failed before the fix passes |
| Network messages, snapshots, lobby | `make test-core test-server-net`; bump `BZ_PROTOCOL_VERSION` if the wire changed | PR states network impact |
| LAN play, map transfer, cross-OS | `make test-server-net test-commands`, then `tools/lan_pair.py --guest native` (add `--guest wine` with a Windows build and `--guest ssh:USER@HOST` for another machine) | every check `ok`; the screenshots in `build/lan/<time>/` show each player's base |
| LAN rejoin, timeouts, held slots | `make test-server-net`, the `client_rejoin.*`/`client_session.*` and `wc3_jass_map.lan*` engine tests, then `tools/lan_pair.py --guest native --rejoin` | every check `ok`; `Host-while-away.jpg` shows the game going on, `*-after-rejoin.jpg` the guest back at its base |
| A guest's CustomKeys.txt | the `wc3_custom_keys*` and `client_user_text.*` engine tests, `server_user_text.*` (server-net), then `tools/lan_pair.py --guest native --keys` | every check `ok`: the host's log reads the guest's keys for its player alone |
| A LAN guest's replay | `wc3_score_replay_guests.*` (engine), `server_save_transfer.*` (server-net), then `tools/lan_pair.py --guest native --replay` | every check `ok`: the guest's `LastReplay.owr` equals the host's |
| Saving a LAN game | the `wc3_mp_save.*` and `server_session.*` engine tests, then `tools/lan_pair.py --guest native --save` | every check `ok`; among `*-saving-*.jpg` a frame with the dimmed world under the Saving Game... box, white on the host's, green on the guest's |
| Loading a LAN save into a lobby | `wc3_mp_load.*`, `server_lobby_load.*`, `menu_lan_load.*`, then `tools/lan_pair.py --guest native --load` | every check `ok` (a melee save's load waits on #816); `Host-load-screen.jpg` lists the save, `Host-load-lobby.jpg` shows the saved rows locked, `*-loaded.jpg` the saved game |
| Saves | the save/load suites in `make test-wc3-engine` | save version bumped if the format changed |
| Client UI, FDF, menus, canvas | `make test-menu test-ui-canvas`, then `tools/oww.py shot menu_<scene>` | the picture against retail |
| Renderer, shaders, models, terrain | `make test-renderer-model test-renderer-frame test-mdx-ui`, then a shot of a map | the picture; FPS line |
| Map loading, campaign flow | `make test-wc3-map-launch`, then `tools/oww.py shot Maps/Campaign/<map>.w3m` | log has no errors; picture in game |
| Archives, MPQ, filesystem | `make test-mpq-compat test-commands` | |
| Main loop, anything the server thread and the client share | `make test-renderer-frame test-commands test-server-net`; ThreadSanitizer run ([threads](architecture/threads.md)) | client paths into `server/` call `Com_ServerWorkerJoin` |
| Process lifetime: `com_exit_with_parent`, how tools start and stop the game | `make test-exit-with-parent test-lan-pair` | no `openwarcraft3` of yours left running ([runtime](architecture/runtime.md#runs-that-end-with-their-parent)) |
| Build flags, Makefile, new files | `tools/oww.py build` (after `make clean` when a flag changed: make does not notice one), then `tools/oww.py build release` (CI's `-O2 -Werror` in `build/release/`; `-O2` adds warnings such as unchecked `fread`), `make lint` | no warnings; new files have doc/layout rows |
| Tools (`tools/*.py`, `*.sh`) | `make lint` (Python compiles), `shellcheck --severity=warning <file>` | |
| Docs only | `make lint` (doc-paths, docs-links), then `tools/oww.py docs` when a page or a heading moved or `mkdocs.yml` changed (CI's `mkdocs build --strict`; it runs in a Python container where mkdocs is not installed) | links and anchors resolve; no build needed |
| CI workflows | push; CI runs actionlint | |
| Map browser, map site parsing, HTTPS client | `make test-mapsite test-update test-menu`; a changed screen or download gets the feed or live run in [docs/map-browser.md](map-browser.md#testing) | the screen's picture; `mapsite:` log lines say where maps went |
| Updater, release packaging | `make test-update test-update-manifest test-changelog test-linux-media-release test-menu`, `dist-scripts/<os>/package.sh` ([what a release holds](releasing.md#what-a-release-holds)); a changed download or install path also gets the local-feed run in [docs/updates.md](updates.md#testing) | the log reaches `is the newest release` on the new version |
| Release | the release skill ([.claude/skills/release/](https://github.com/saschb2b/open-work-work/blob/dev/.claude/skills/release/SKILL.md)) | |

`make test-<suite>` and `tools/oww.py test <suite>` are the same run; `tools/oww.py test <suite> '<pattern>'` runs
only the matching tests of that suite. On Windows the suites that need Linux (`test-menu`, `test-wc3-engine`) run
in the CI image: `tools/oww.py linux test-menu` ([windows-build.md](windows-build.md)).

## Lint

`make lint` runs `tools/lint.py`. Checks without a baseline must report nothing: conflict markers, banned files
(retail data, binaries), foreign games, Python that doesn't compile, malformed `changelog.d/` entries. Checks with a baseline in `tests/lint/` only
ratchet down: a new finding fails, and a fixed one fails until `make lint-update` drops it from the baseline.

| Baseline | Holds back |
|---|---|
| `doc-paths.txt` | Repository paths and relative links in Markdown that point nowhere |
| `file-size.txt` | `.c` files over 1000 lines, `.h` over 400 |
| `function-size.txt` | C functions over 120 lines |
| `headers.txt` | Headers that don't compile on their own |
| `large-files.txt` | Tracked files over 1 MiB |

Don't add to a baseline to get a change through. Split the function, include what the header uses, fix the link.

Checks without a baseline also cover: a relative link in `docs/` that leaves `docs/`; `.claude/rules/` files (their
`paths:`, size budget, link in `AGENTS.md`, and matching `.agents/rules/` glob wrappers for Antigravity); `.claude/skills/`
frontmatter and `.agents/skills.json`; and `AGENTS.md` over its size budget. A finding prints what to do about it. For `file-size` and `function-size` that is never
packing lines: put the new code in a new file, or split the function.

## CI is the gate

[`.github/workflows/ci.yml`](https://github.com/saschb2b/open-work-work/blob/dev/.github/workflows/ci.yml) runs on every push to `main` and `dev` and on every pull
request, as parallel jobs: shellcheck and actionlint, `make lint`, a strict docs build (`mkdocs build --strict`), a
`WERROR=1` Linux debug build with `make test` (and a front-end-only `check-game check-jass` with the AI trace flags,
[Diagnostic Commands](games/warcraft-3/player-ai.md#diagnostic-commands)), a `WERROR=1` Linux release build, and a `WERROR=1` Windows (MSYS2)
release build with its DLLs bundled, then `make test-windows` ([the suites that pass there](windows-build.md#tests-on-windows)). CI's compilers (Ubuntu 24.04's GCC 13, MinGW) warn in places a newer local GCC
doesn't, so a green local build can still fail there: read the job log and fix the warning, never silence it with a
flag. Apt packages come from the Actions cache (`.github/actions/linux-deps`) and MSYS2 packages from setup-msys2's
cache. A pull request that only touches docs (`docs/`, `*.md`, `mkdocs.yml`, issue templates) skips the three
builds; lint and the docs build still run. CI never has game data; shots stay local. Push and let CI run the full
matrix rather than holding a branch back for a local full run; read the failing job's log and fix forward.

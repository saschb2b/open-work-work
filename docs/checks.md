# What to run before a change is done

Find the affected rows below. See [tool commands](https://github.com/saschb2b/open-work-work/blob/dev/tools/README.md#repository-checks-and-agent-tools)
and the [focused test and replay loop](retail-measurement.md#repeatable-comparisons).

## Checks by change

Run the narrow check for what you touched, and the reproducer test first (the testing rules,
`.claude/rules/testing.md`). The [CI schedule](#ci-is-the-gate) depends on the event and files changed.

| Change | Run | Look at |
|---|---|---|
| Game rules, abilities, AI, JASS natives | the new reproducer, `make test-wc3-engine`, `make test-jass-build` | the assertion that failed before the fix passes |
| Network messages, snapshots, lobby | `make test-core test-server-net`; bump `BZ_PROTOCOL_VERSION` if the wire changed | PR states network impact |
| LAN play, map transfer, cross-OS | `make test-server-net test-commands`, then `tools/lan_pair.py --guest native` (add `--guest wine` with a Windows build and `--guest ssh:USER@HOST` for another machine) | every check `ok`; the screenshots in `build/lan/<time>/` show each player's base |
| LAN rejoin, timeouts, held slots | `make test-server-net`, the `client_rejoin.*`/`client_session.*` and `wc3_jass_map.lan*` engine tests, then `tools/lan_pair.py --guest native --rejoin` (a host's slow load: `--slow-host 15`; the disconnect notice's Rejoin: `--rejoin-button`) | every check `ok`; `Host-while-away.jpg` shows the game going on, `*-after-rejoin.jpg` the guest back at its base |
| A LAN game that goes on without its host | `server_handover.*`, `server_takeover.*` (server-net), `client_handover.*` (core), `wc3_host_transfer.*` (engine), `make test-lan-pair`, then `tools/lan_pair.py --host-transfer` (four programs, about 4 minutes) | every check `ok`; `*-goes-on.jpg` and `*-crash.jpg` show each player in the new host's game, `*-leaves.jpg` what they read meanwhile ([host transfer](architecture/host-migration.md)) |
| Observers joining a running LAN game | `server_observer_join.*` (server-net), `wc3_observer_join.*` (engine), `menu_join_in_progress.*` (menu), then `tools/lan_pair.py --guest native --observe-late` | every check `ok`; `Watcher-lan-list.jpg` shows "(in progress - observe)", `Watcher-watching.jpg` the game from the observer |
| Automatic pause for LAN rejoin | `wc3_rejoin_pause.*` and `wc3_lan_pause.*` engine tests, then `tools/lan_pair.py --guest native --rejoin-pause` | the game clock stops until the guest returns, then advances again |
| A guest's CustomKeys.txt | the `wc3_custom_keys*` and `client_user_text.*` engine tests, `server_user_text.*` (server-net), then `tools/lan_pair.py --guest native --keys` | every check `ok`: the host's log reads the guest's keys for its player alone |
| A LAN guest's replay | `wc3_score_replay_guests.*` (engine), `server_save_transfer.*` (server-net), `net.window_guest*` (core), then `tools/lan_pair.py --guest native --replay` | Both machines have identical `LastReplay.owr` files. Only the guest has the confirmed named copy. |
| Saving a LAN game | the `wc3_mp_save.*` and `server_session.*` engine tests, then `tools/lan_pair.py --guest native --save` | every check `ok`; among `*-saving-*.jpg` a frame with the dimmed world under the Saving Game... box, white on the host's, green on the guest's |
| Loading a LAN save into a lobby | `wc3_mp_load.*`, `server_lobby_load.*`, `menu_lan_load.*`, then `tools/lan_pair.py --guest native --load` | every check `ok` (a melee save's load waits on #816); `Host-load-screen.jpg` lists the save, `Host-load-lobby.jpg` shows the saved rows locked, `*-loaded.jpg` the saved game |
| What allies see of each other's plans | `wc3_ally_plans.*` (engine), `net_peers.*` (core), `make test-lan-pair`, then `tools/lan_pair.py --ally-plans`, and with `--coop-campaign` for two machines of one player | every check `ok`; `Host-*.jpg` and from the second half on `Guest1-*.jpg` show each plan as the ally sees it ([Ally Plans](games/warcraft-3/ally-plans.md#tests)) |
| Saves | the save/load suites in `make test-wc3-engine` | save version bumped if the format changed |
| Client UI, FDF, menus, canvas | `make test-menu test-ui-canvas`, then `tools/oww.py shot menu_<scene>` | the picture against retail |
| A setting, a color, a control or a page of the [design system](design/index.md) | `tools/oww.py design`, for a setting also the [Options tests](options-pages.md#verification) | both Options screens at 1280x720; the changed page on the [design site](website.md#the-design-pages) |
| Renderer, shaders, models, terrain | `make test-renderer-model test-renderer-frame test-mdx-ui`, then a shot of a map | the picture; FPS line |
| Map loading, campaign flow | `make test-wc3-map-launch`, then `tools/oww.py shot Maps/Campaign/<map>.w3m` | log has no errors; picture in game |
| Archives, MPQ, filesystem | `make test-mpq-compat test-commands` | |
| Main loop, anything the server thread and the client share | `make test-renderer-frame test-commands test-server-net`; ThreadSanitizer run ([threads](architecture/threads.md)) | client paths into `server/` call `Com_ServerWorkerJoin` |
| Process lifetime: `com_exit_with_parent`, how tools start and stop the game | `make test-exit-with-parent test-lan-pair` | no `openwarcraft3` of yours left running ([runtime](architecture/runtime.md#runs-that-end-with-their-parent)) |
| What sessions leave behind: `tools/oww.py clean`, the test programs' temp folders, the shared pr-media and baseline checkouts | `make test-oww-clean test-oww-media`, `tools/oww.py test core 'test_temp_sweep.*'`, then `tools/oww.py clean` without `--yes` | the report lists only finished worktrees, ended runs' folders and idle scratch ([what sessions leave behind](running-the-game.md#what-sessions-leave-behind)) |
| Build rules, flags, platform code, dependencies, packaging or release changes | `tools/oww.py build` (use a separate tree for different flags), then `tools/oww.py build release` (CI's `-O2 -Werror` in `build/release/`), `make lint`; for a changed make rule also `tools/oww.py build test`, all suites at once as CI runs them | no warnings, including those only emitted with optimization; no suite that fails only beside others ([what one rule did to the rest](test-performance.md#execution-contract)) |
| Buffers, parsers, byte streams, pointer lifetimes; a `sanitizers` CI finding | `tools/oww.py test SUITE PATTERN --asan` ([sanitizers](sanitizers.md)) | no `sanitizer:` line; the fixed finding deleted from `tests/lint/sanitizers.txt` |
| A source moved, renamed or given a new shared helper | `make -j check-standalone` ([parallel unity shards](build-and-renderer-platforms.md#parallel-unity-shards)) | every source compiles on its own |
| A new in-engine test file (`t_*.c`) | `tools/oww.py build check-game-wc3-test` (CI runs it beside `check-standalone`) | no `redefinition` of another test file's static or macro |
| Tools (`tools/*.py`, `*.sh`) | `make lint` (Python compiles), `shellcheck --severity=warning <file>` | |
| The [compiler cache](build-and-renderer-platforms.md#compiler-cache) (`tools/ccache_cc.py`) | `make test-oww-ccache`, then `tools/oww.py build` in a fresh worktree | the summary line's ccache counts: no misses on a warm cache |
| Docs only | `make lint` (doc-paths, docs-links), then `tools/oww.py docs` when a page or a heading moved or `mkdocs.yml` changed (CI's `mkdocs build --strict`; it runs in a Python container where mkdocs is not installed) | links and anchors resolve; no build needed |
| CI workflows | `make test-pr-merge test-test-build`, `actionlint` | PR routing, build and release checks pass |
| Map browser, map site parsing, HTTPS client | `make test-mapsite test-update test-menu`; a changed screen or download gets the feed or live run in [docs/map-browser.md](map-browser.md#testing) | the screen's picture; `mapsite:` log lines say where maps went |
| Launcher, install chooser, copying the game files between launchers | `make test-commands test-lan-share`; a changed page or dialog gets a picture ([the launcher](first-run-setup.md#testing-it), [two launchers on one computer](launcher-lan-share.md#tests)) | the picture; `LAN share:` log lines say what is shared |
| Updater, release packaging | `make test-update test-update-manifest test-changelog test-linux-media-release test-replay-file-type test-menu`, `dist-scripts/<os>/package.sh` ([what a release holds](releasing.md#what-a-release-holds)); a changed download or install path also gets the local-feed run in [docs/updates.md](updates.md#testing) | the log reaches `is the newest release` on the new version |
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
| `sanitizers.txt` | ASan and UBSan findings of `SANITIZE=1 make test`, checked by CI's `sanitizers` job, not `make lint` ([sanitizers](sanitizers.md)) |

Don't add to a baseline to get a change through. Split the function, include what the header uses, fix the link.

Checks without a baseline also cover: a relative link in `docs/` that leaves `docs/`; `.claude/rules/` files (their
`paths:`, 8,192 UTF-8 bytes per guide or rule, link in `AGENTS.md`, and matching `.agents/rules/` glob wrappers for Antigravity); `.claude/skills/`
frontmatter and `.agents/skills.json`; `AGENTS.md` over its size budget; `design-system`, everything `tools/oww.py design`
checks ([how it is kept](design/index.md#how-it-is-kept)); `game-layout`, a new top-level source in
`games/warcraft-3/game/` or one moved into a folder other than its row in the
[layout map](games/warcraft-3/game-module-layout.md); and `client-tables`, a picture, model or font the client looks up
by a number from the server without a check ([what a host sends](architecture/network.md#what-a-host-sends)). A finding
prints what to do about it. For `file-size` and `function-size` that is never packing lines: put the new code in a new
file, or split the function.

## CI is the gate

[`ci.yml`](https://github.com/saschb2b/open-work-work/blob/dev/.github/workflows/ci.yml) selects work as follows.

| Event | Checks |
|---|---|
| Draft PR or documentation or website only PR | File classification, shellcheck, actionlint, lint, strict docs and site tests |
| Ordinary code PR | Same checks plus the Linux debug build and tests, and the [sanitizers](sanitizers.md) run |
| Build, platform or packaging PR | Full matrix |
| Push to `dev` | Linux debug build and tests on the integrated tree |
| Nightly at 02:37 UTC on the default branch (`dev`) or manual CI | Full matrix |

On ordinary PRs the lint job runs the same script and docs actions as full CI on one runner. The classifier
and Linux tests each use one more runner. Drafts defer builds until marked ready. The skipped draft job uses
a different name so it cannot satisfy the ready PR's Linux requirement. GitHub never evaluates a skipped job's
name, so on a ready docs-only PR the Linux job still runs and skips only its steps: skipping the whole job
reported no "build and test (Linux)" and left such PRs blocked.

The full matrix includes all PR checks, WebAssembly linking and packaging, and release builds and packaging
on Ubuntu 22.04, Windows and macOS with `make test-windows` and `make test-macos` on their respective runners.
The Linux debug job uses Ubuntu 24.04, `make test` and the [AI trace checks](games/warcraft-3/player-ai.md#diagnostic-commands).
Native builds use `WERROR=1`. Fix compiler warnings at their source. CI has no game data. Shots stay local.

The Linux job restores a daily `ccache` snapshot for [commands tests](unit-testing-cookbook.md#commands-and-editor-tests).
Only a successful `dev` push saves it. The compiler checks the inputs for each object on every cache lookup.
The macOS and Windows jobs cache the pinned FFmpeg prefix and runtime libraries by runner image, architecture,
compiler, workspace path and build recipe. Tagged releases build FFmpeg from source, including the license checks.
Run the local release build before pushing build-sensitive changes as listed above. Ordinary code edits need
the compiler check, affected suites and lint.

The classifier checks both sides of renames. Makefiles, workflow and action files, CI dependencies, build scripts,
packaging, ports and native platform files trigger the full matrix. At the API limit of 3,000 files it runs
everything. For platform code inside an ordinary shared file, request all jobs with
`gh workflow run ci.yml --ref BRANCH`. A PR push cancels its own superseded run. A burst of `dev` merges leaves
one integration run executing and only the newest push pending. Nightly and manual checks run independently.

Merging an authorized `release/X.Y.Z` PR starts [Release](releasing.md#release-flow) on the merge SHA.
It reuses the quality checks and runs the platform builds and tests with the actual release version.
Nightly and manual CI remain available for independent checks.
Investigate a nightly failure from the last successful full run and fix forward. The merge guard checks only
`dev` push runs so a platform failure does not stop unrelated PRs.

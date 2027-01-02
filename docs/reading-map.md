# Reading map

Search this index by topic. [AGENTS.md](https://github.com/saschb2b/open-work-work/blob/dev/AGENTS.md) lists the rules by path. Add new documents here and in the nearest subsystem index.

| Topic | File |
|-------|------|
| Owner decisions about scope, launcher, editor and legacy JASS | [Project decisions](project-decisions.md) |
| Architecture, engine boundaries, struct/API discipline, network contracts | [ARCHITECTURE.md](https://github.com/saschb2b/open-work-work/blob/dev/ARCHITECTURE.md) |
| Game/client boundary: universal client, where logic goes, parameters vs results, camera-noise worked example | [docs/architecture/game-client-boundary.md](architecture/game-client-boundary.md) |
| Client camera samples, Euler snapshot, quat slerp | [docs/architecture/client.md](architecture/client.md) |
| SDL2 direct touch, mouse and keyboard coexistence, browser canvas gestures | [docs/architecture/touch-input.md](architecture/touch-input.md) |
| Xbox, PlayStation and Steam controller bindings, trackpads, command shortcuts and radial menu | [Gamepad controls](games/warcraft-3/gamepad-controls.md) |
| Cursor confinement: retail 1.29.2's `ClipCursor` rules, `UI_WINDOW_FREE_CURSOR`, `cl_confine_cursor`, two monitors | [docs/architecture/cursor-confinement.md](architecture/cursor-confinement.md) |
| Browser Gamepad API normalization and shared SDL2 controller input bridge | [docs/platform/browser-gamepad.md](platform/browser-gamepad.md) |
| Server-selected presentation effects and generic effect contracts | [docs/architecture/server-selected-effects.md](architecture/server-selected-effects.md) |
| Environment lighting samples, day-phase stat, per-game fill hook | [docs/architecture/environment-lighting.md](architecture/environment-lighting.md) |
| Native game coordinate systems and axis migration | [AXIS.md](https://github.com/saschb2b/open-work-work/blob/dev/AXIS.md) |
| Server-authored UI payload design, limits, diagnostics, scrollbar postmortem | [docs/architecture/ui-payloads.md](architecture/ui-payloads.md) |
| Client-managed gameplay windows, focus, z-order, dragging, modal input, text arenas | [docs/architecture/client-windows.md](architecture/client-windows.md) |
| UI canvas: window geometry, stretch/expand/centered policies, the world beside the 4:3 console, hidden widescreen tiles, resizing | [docs/architecture/ui-canvas.md](architecture/ui-canvas.md) |
| Web browser fullscreen and post-layout canvas resize synchronization | [docs/platform/browser-fullscreen.md](platform/browser-fullscreen.md) |
| Shared GL/ES shader generation, typed submission and lifetime | [docs/architecture/shared-shaders.md](architecture/shared-shaders.md) |
| Test discipline, build & linking rules, MPQ fixture rules | [CONTRIBUTING.md](https://github.com/saschb2b/open-work-work/blob/dev/CONTRIBUTING.md) |
| Browser ISO 9660/Joliet sector reader, limits, test command, integration boundary | [docs/platform/browser-iso9660.md](platform/browser-iso9660.md) |
| Building, serving, importing game data, and running the experimental browser engine | [docs/platform/browser-run.md](platform/browser-run.md) |
| Browser static hosting on GitHub Pages, Service Worker isolation and example | [docs/platform/browser-github-pages.md](platform/browser-github-pages.md) |
| Product pages, downloads and wiki redirects on GitHub Pages | [docs/website.md](website.md) |
| One More Game trailer, captions, chapter markers, edit list and War Drums score | [docs/trailer.md](trailer.md) |
| The Brandon Zwink Release, Night Elf campaign fixes, firelight, HDR and MetalFX in 0.26.0 | [Release notes](releases/v0.26.0.md) |
| PortMaster, custom Heroes and bridge targeting in 0.19.0 | [Release notes](releases/v0.19.0.md) |
| Windows launcher update fix in 0.17.1 | [Release notes](releases/v0.17.1.md) |
| Player highlights and compatibility for 0.17.0 | [Release notes](releases/v0.17.0.md) |
| Player highlights and compatibility for 0.16.0 | [Release notes](releases/v0.16.0.md) |
| Player highlights and compatibility for 0.15.0 | [Release notes](releases/v0.15.0.md) |
| Player highlights and compatibility for 0.14.0 | [Release notes](releases/v0.14.0.md) |
| Player highlights and compatibility for 0.13.0 | [Release notes](releases/v0.13.0.md) |
| GitHub release publication, contributor notes, platform artifacts (archives, `update.json`, `SHA256SUMS.txt`) and verification | [docs/releasing.md](releasing.md) |
| Pull request descriptions: Before/After/Retail pictures on `pr-media`, the Checked list | [docs/pull-requests.md](pull-requests.md) |
| The map editor: goal, World Editor's own data files (`WorldEditLayout.txt`, `WorldEditStrings.txt`, `WorldEditData.txt`, the metadata SLKs, `WorldEditUI` icons), design, the launcher, milestones, testing, decisions, and the table of its pages | [docs/editor.md](editor.md) |
| The map editor, one page per feature (codecs, the shell, terrain, placement, the Object Editor, the script, scripted control and the rest): the Pages table of [docs/editor.md](editor.md#pages) lists them all, so a new editor page adds its row there and none here | [docs/editor/](editor/codecs.md) |
| What to run for each kind of change (Checks by change), what each lint check and baseline holds back, what CI runs | [docs/checks.md](checks.md) |
| AddressSanitizer and UBSan: `SANITIZE=1`, `oww.py test --asan`, reading and fixing a finding, the `sanitizers.txt` baseline | [docs/sanitizers.md](sanitizers.md) |
| Starting the game from a script: `tools/oww.py shot`, input scripts (`--do`: clicks, keys, cheats, named shots on both engines), command-line conventions (`+` commands, `com_frame_limit`, fast-forward, `screenshot N`), the config and user-data layout | [docs/running-the-game.md](running-the-game.md) |
| Coordinating bug and parity work, recording and replaying probes, measuring retail 1.29.2 under Wine, `--do` input scripts and `--driver`, two instances on one LAN (`--lan`) | [docs/retail-measurement.md](retail-measurement.md) |
| The rules by path (C style, engine boundary, game module, UI, tests, editor, tools, docs), loaded by Claude Code (`.claude/rules/`) and Antigravity (`.agents/rules/`, with skills registered in `.agents/skills.json`) when a matching file is opened | [.claude/rules/](https://github.com/saschb2b/open-work-work/blob/dev/.claude/rules) |
| Changelog entries, one file per pull request, and the release's fold into `CHANGELOG.md` | [changelog.d/README.md](https://github.com/saschb2b/open-work-work/blob/dev/changelog.d/README.md) |
| The map browser: epicwar.com search, sort and player filters, previews, downloads into `Maps/epicwar/<map>/`, `index.txt` and duplicate checks, how the site is reached, `OWW_MAPSITE_FEED` | [docs/map-browser.md](map-browser.md) |
| The Internet game list: its search, filters, sortable columns and details, the lobby attributes each game publishes and which are required, the map-state cache, `online_fixture` for pictures | [docs/internet-game-list.md](internet-game-list.md) |
| The replay list (View Replay): the search by map, player, race and day, the sort, reading hundreds of files without a pause, automatically saved replays and their names, both measured in 1.29.2 | [docs/replay-list.md](replay-list.md) |
| The game's own updates: the start's look, the main menu's box, download, SHA-256, staging and the swap at the next start, `cl_update_check`, `OWW_UPDATE_FEED`, `-version` | [docs/updates.md](updates.md) |
| RecompLauncher: `recomplauncher.json`, `RECOMPLAUNCHER_DATA` as the home, the updater off under `RECOMPLAUNCHER=1`, where the file ships | [docs/recomplauncher.md](recomplauncher.md) |
| Agent documentation capture, placement, templates, and indexing | [docs/documentation-guide.md](documentation-guide.md) |
| Diagnostic tools (mpqtool, mdxtool, ability_audit, profiler) | [docs/diagnostic-tools.md](diagnostic-tools.md) |
| Vendored third-party code and its licenses | [docs/vendored-dependencies.md](vendored-dependencies.md) |
| UI screen authoring, FDF conventions, backdrop borders and tiles, ConsoleUI, stb_fdf.h, `uidump`/`click`/`type` console diagnostics | [docs/ui-authoring.md](ui-authoring.md) |
| The design system: colors, type, spacing and words, which control to use (checkbox, pop-up, slider), what a page of Options may hold, menus, marks over the battlefield, the launcher's, editor's and website's own looks. Read it before you add or change a screen, a setting or a color | [docs/design/index.md](design/index.md) |
| How the Options pages are built (main menu and in-game Esc dialog): the two shared tables, the builder, the commands, OK and Cancel, the taller right box, what the wire allows | [docs/options-pages.md](options-pages.md) |
| Options, Video and Image Quality: each setting and its cvar, the retail rows removed, FSR 1/FXAA/gamma post-processing, HDR, enhanced lighting, anisotropic filtering, particle levels | [docs/video-and-graphics-options.md](video-and-graphics-options.md) |
| Options, Gameplay, Interface and Sound: each setting and its cvar (scroll speeds, subtitles, unit responses, Game Speed), the retail rows removed | [docs/gameplay-and-sound-options.md](gameplay-and-sound-options.md) |
| Test-suite performance measurement and parallel execution | [docs/test-performance.md](test-performance.md) |
| WC3 ground shadows: how dark, building shadows and `war3map.shd` in one grid, the red mark of a shadow picture | [docs/games/warcraft-3/ground-shadows.md](games/warcraft-3/ground-shadows.md) |
| WC3 ground-shadow cutoffs, cliff receivers, transparent borders and framebuffer tests | [docs/games/warcraft-3/shadow-borders.md](games/warcraft-3/shadow-borders.md) |
| WC3 building ground textures (`uberSplat`, `UberSplatData.slk`): when they come and go, and what lies over them | [docs/games/warcraft-3/building-ground-textures.md](games/warcraft-3/building-ground-textures.md) |
| Entity sound architecture | [docs/architecture/sound.md](architecture/sound.md) |
| WC3 retail audio admission, Ghidra/r2 setup, recovered structures and parity gaps | [docs/games/warcraft-3/audio-retail-analysis.md](games/warcraft-3/audio-retail-analysis.md) |
| WC3 background music, `Music.slk`/skin lookup, `svc_music`, optional FFmpeg streaming | [docs/games/warcraft-3/music.md](games/warcraft-3/music.md) |
| WC3 Phoenix summon, Phoenix Fire, self-damage, Egg rebirth and verification | [docs/games/warcraft-3/phoenix.md](games/warcraft-3/phoenix.md) |
| WC3 Naga Sea Witch Tornado summon, damage/slow/spin/wander and lifecycle | [docs/games/warcraft-3/tornado.md](games/warcraft-3/tornado.md) |
| WC3 MDX filter modes (alpha cut-offs, blends, layer alpha), material filter ordering, layered composition, draw order of blended layers, particles, ribbons and weather in the world and in portraits, flat (XY quad) particles, line emitters, light on scaled and bent bones, HumanX03Secret portal | [docs/games/warcraft-3/mdx-materials.md](games/warcraft-3/mdx-materials.md) |
| Reforged's models: MDX version 1800, bone weights by vertex, levels of detail, normal, `ORM` and emissive maps | [docs/games/warcraft-3/reforged-models.md](games/warcraft-3/reforged-models.md) |
| WC3 race-specific area targeting decal and transient green object preview | [docs/games/warcraft-3/area-targeting-preview.md](games/warcraft-3/area-targeting-preview.md) |
| WC3 MDX bones that turn to the camera (billboards), wholly or about one axis: rules measured in 1.29.2, the camera's direction | [docs/games/warcraft-3/mdx-billboards.md](games/warcraft-3/mdx-billboards.md) |
| WC3 MDX `EVTS` presentation events, `SND` sounds, `SPN` child models, `SPL`/`FPT` SplatData decals (blood, footprints; blending, direction, water row, height, sound, repeats), `UBR` UberSplats, transient lifetimes | [docs/games/warcraft-3/mdx-event-objects.md](games/warcraft-3/mdx-event-objects.md) |
| WC3 custom doodad `.w3d` models, animation ownership and Rexxar Forcewall presentation | [docs/games/warcraft-3/doodad-animation.md](games/warcraft-3/doodad-animation.md) |
| WC3 data model (SLK, unit stats, combat) | [docs/wc3-data-model.md](wc3-data-model.md) |
| WC3 optional SC2API Raw agent transport, observations, actions and stepping | [docs/games/warcraft-3/sc2api-agent-interface.md](games/warcraft-3/sc2api-agent-interface.md) |
| WC3 Obsidian Statue (`Arpl`/`Arpm`) and Destroyer (`Aave`/`Afak`/`Advm`/`Aabs`): data, effects, morph and remaining parity gaps | [docs/games/warcraft-3/obsidian-statue-destroyer.md](games/warcraft-3/obsidian-statue-destroyer.md) |
| WC3 Devour (`Adev`/`ACdv`): off-world digestion, death ejection, data fields, save lifecycle and tests | [docs/games/warcraft-3/devour.md](games/warcraft-3/devour.md) |
| WC3 Mountain Giant War Club (`Agra`): tree targeting, Attack 2, 15 swings, animation, persistence and remaining retail gaps | [docs/games/warcraft-3/mountain-giant-war-club.md](games/warcraft-3/mountain-giant-war-club.md) |
| WC3 critter wandering (`Awan`): idle scheduling, Move ownership events, flee, building clearance, save fields, scheduler-path tests | [docs/games/warcraft-3/critter-ai.md](games/warcraft-3/critter-ai.md) |
| WC3 Dark Ranger Silence, Charm, Black Arrow and Life Drain: targeting, summon/attack lifecycle, authored effects and beam/audio cleanup | [docs/games/warcraft-3/dark-ranger.md](games/warcraft-3/dark-ranger.md) |
| WC3 Fan of Knives (`AEfk`) target cap, enhanced-physical damage, cast-model FX, and retail parity gaps | [docs/games/warcraft-3/fan-of-knives.md](games/warcraft-3/fan-of-knives.md) |
| WC3 Mass Teleport, Scroll of Town Portal (`AItp`), Staff of Teleportation (`AImt`), Preservation/Sanctuary (`ANpr`/`ANsa`), and Dark Summoning (`AUds`): ground/minimap 1000-unit snap, `UNIT_TYPE_TOWNHALL`, charge timing, measured in 1.29.2 | [docs/games/warcraft-3/mass-teleport-channel-cleanup.md](games/warcraft-3/mass-teleport-channel-cleanup.md) |
| WC3 Shockwave travelling wave measured in 1.29.2: hit timing, reach, lateral width, the cap split per tick | [docs/games/warcraft-3/shockwave.md](games/warcraft-3/shockwave.md) |
| WC3 Raise Dead corpse search radius measured in 1.29.2: edge to edge by the caster type's acquire | [docs/games/warcraft-3/raise-dead.md](games/warcraft-3/raise-dead.md) |
| WC3 corpses a script makes: CreateCorpse, UnitSuspendDecay, CreatePermanentCorpseLocBJ, the decay event, a Hero's corpse, a Graveyard's corpses | [docs/games/warcraft-3/script-corpses.md](games/warcraft-3/script-corpses.md) |
| WC3 Carrion Swarm / Crushing Wave finite sweep, optional missile art, damage-cap order, persistence and tests | [docs/games/warcraft-3/carrion-wave.md](games/warcraft-3/carrion-wave.md) |
| WC3 Pit Lord Howl/Cleave art, Rain of Fire waves/burns and Doom persistent damage/death summon | [docs/games/warcraft-3/pit-lord.md](games/warcraft-3/pit-lord.md) |
| WC3 Wisp Detonate point cast, area dispel/mana/summons, Blight protection and remaining parity gaps | [docs/games/warcraft-3/detonate.md](games/warcraft-3/detonate.md) |
| WC3 attack damage math, runtime modifiers, armor/type multipliers, projectile impact timing | [docs/games/warcraft-3/attack-damage.md](games/warcraft-3/attack-damage.md) |
| WC3 damage bonus of auras, Roar and curses: one whole number from the weapon's average, in every hit and in the info panel | [docs/games/warcraft-3/attack-damage-bonus.md](games/warcraft-3/attack-damage-bonus.md) |
| WC3 attack reach: where a swing or shot starts on a unit and on a building (collision circle, footprint contact), measured in 1.29.2 | [docs/games/warcraft-3/attack-reach.md](games/warcraft-3/attack-reach.md) |
| An Attack order whose target dies or is removed first, or that nobody can walk to: how far the attacker walks, when its order ends, the orders a computer's unit gives itself afterwards | [docs/games/warcraft-3/attack-target-lost.md](games/warcraft-3/attack-target-lost.md) |
| WC3 Spirit Walker forms, Rowt training, revival and remaining parity | [docs/games/warcraft-3/spirit-walker.md](games/warcraft-3/spirit-walker.md) |
| WC3 Beastmaster Stampede (`ANst`/`Arsp`), channelled lizard missiles, delayed blasts, save callbacks | [docs/games/warcraft-3/stampede.md](games/warcraft-3/stampede.md) |
| WC3 Pandaren Brewmaster cone ignition, Haze miss/slow, and Storm/Earth/Fire hero split lifecycle | [docs/games/warcraft-3/pandaren-brewmaster.md](games/warcraft-3/pandaren-brewmaster.md) |
| WC3 Firelord Lava Spawn replication, Incinerate autocast, Volcano rock presentation | [docs/games/warcraft-3/firelord.md](games/warcraft-3/firelord.md) |
| WC3 Goblin Alchemist Healing Spray bottles, Chemical Rage forms, Acid Bomb DOT and Transmute bounty/impact | [docs/games/warcraft-3/goblin-alchemist.md](games/warcraft-3/goblin-alchemist.md) |
| WC3 Goblin Tinker Engineering (`ANeg`), Cluster Rockets (`ANcs`), Robo-Goblin (`ANrg`), Demolish (`ANde`) | [docs/games/warcraft-3/goblin-tinker.md](games/warcraft-3/goblin-tinker.md) |
| WC3 Spell Book (`Aspb`): command-card submenu, shared cooldown (`DataB`), Base Order ID (`DataE`) merging, min/max selection, disabled passive containers, item books | [docs/games/warcraft-3/spell-book.md](games/warcraft-3/spell-book.md) |
| WC3 Pillage research, primary-hit salvage, per-player fractional rewards and persistence | [docs/games/warcraft-3/pillage.md](games/warcraft-3/pillage.md) |
| WC3 Night Elf Moon Glaive (`Remg`), mbounce weapon dispatch, damage-loss chain, research ownership, remaining FX gaps | [docs/games/warcraft-3/moon-glaive.md](games/warcraft-3/moon-glaive.md) |
| WC3 Crypt Fiend Burrow (`Abur`/`Rubu`), `ucry`/`ucrm` transform and verification gaps | [docs/games/warcraft-3/crypt-fiend-burrow.md](games/warcraft-3/crypt-fiend-burrow.md) |
| WC3 group Attack, target chase, collision range, and remaining combat-movement gaps | [docs/games/warcraft-3/group-attack-chase-gaps.md](games/warcraft-3/group-attack-chase-gaps.md) |
| WC3 naval movement, FLOAT/AMPH water pathing, collision domains, bridge semantics | [docs/games/warcraft-3/naval-movement.md](games/warcraft-3/naval-movement.md) |
| WC3 alarm/captain AI natives and full-screen model cinematic compatibility | [docs/games/warcraft-3/campaign-ai-model-cinematic.md](games/warcraft-3/campaign-ai-model-cinematic.md) |
| WC3 JASS native coverage, callback contracts, state ownership | [games/warcraft-3/jass-native-coverage.md](https://github.com/saschb2b/open-work-work/blob/dev/games/warcraft-3/jass-native-coverage.md) |
| WC3 AI next-upgrade cost queries and `ShiftTownSpot` construction placement state | [docs/games/warcraft-3/ai-upgrade-costs-and-town-spot.md](games/warcraft-3/ai-upgrade-costs-and-town-spot.md) |
| WC3 event-trigger queueing, synchronous `TriggerExecute`, coroutine context | [docs/games/warcraft-3/trigger-events.md](games/warcraft-3/trigger-events.md) |
| WC3 event filters (`TriggerRegisterPlayerUnitEvent`, `TriggerRegisterFilterUnitEvent`), `TriggerRegisterUnitInRange` | [docs/games/warcraft-3/event-filters.md](games/warcraft-3/event-filters.md) |
| WC3 rescuable units: `SetUnitRescuable`, `SetUnitRescueRange`, `EVENT_PLAYER_UNIT_RESCUED`, `ALLIANCE_RESCUABLE`, rescuable slots | [docs/games/warcraft-3/rescue.md](games/warcraft-3/rescue.md) |
| WC3 region enter and leave triggers, their order, overlapping regions | [docs/games/warcraft-3/region-event-order.md](games/warcraft-3/region-event-order.md) |
| WC3 JASS `GetLocalPlayer()`, per-player values (lanes), local-player `if` chains, a `return` in one player's branch, their snapshot encoding and limits | [docs/games/warcraft-3/jass-local-player.md](games/warcraft-3/jass-local-player.md) |
| WC3 JASS choice dialogs, modal input, event context, remaining retail gaps | [docs/games/warcraft-3/jass-dialogs.md](games/warcraft-3/jass-dialogs.md) |
| WC3 timer-dialog mission countdowns, stock FDF HUD, local visibility, save/load identity | [docs/games/warcraft-3/timer-dialogs.md](games/warcraft-3/timer-dialogs.md) |
| WC3 JASS timers: countdown, expiry order within a frame, periods shorter than a frame, measured 1.29.2 period floor; script sleeps, their order and a sleep in the middle of an expression | [docs/games/warcraft-3/jass-timers.md](games/warcraft-3/jass-timers.md) |
| 1.29.2's 5 ms game clock: the float steps, where it starts over, whether a training, research, revival or upgrade ends before or after a script's look | [docs/games/warcraft-3/tick-clock.md](games/warcraft-3/tick-clock.md) |
| WC3 leaderboards, counted-objective HUDs, per-player assignment, save/load identity | [docs/games/warcraft-3/leaderboards.md](games/warcraft-3/leaderboards.md) |
| WC3 Team Resources HUD, multiboard sharing and advanced shared-control permission boundary | [docs/games/warcraft-3/team-resources.md](games/warcraft-3/team-resources.md) |
| JASS leak cleanup idioms (DestroyGroup, RemoveLocation, DestroyForce, RemoveRect, run-once triggers, DestroyEffect, dummy casters, fading text tags, leaking maps): retail behaviour, ours, tests, leak cost | [docs/games/warcraft-3/leak-cleanup-idioms.md](games/warcraft-3/leak-cleanup-idioms.md) |
| WC3 multiboard/texttag JASS registries, single visible board, suppression, HUD limitations | [docs/games/warcraft-3/multiboard-and-texttag.md](games/warcraft-3/multiboard-and-texttag.md) |
| WC3 campaign map bulk runtime and static difficulty-source audit, per-map reports, commands | [docs/games/warcraft-3/map-audit.md](games/warcraft-3/map-audit.md) |
| WC3 campaign screen ambient sound: CampaignStrings `AmbientSound`, AmbienceSounds.slk, the menu's loop | [docs/games/warcraft-3/campaign-ambient.md](games/warcraft-3/campaign-ambient.md) |
| WC3 campaign completion check: playing every mission to its end headless, plans, results, the driver's cheats | [docs/games/warcraft-3/campaign-completion.md](games/warcraft-3/campaign-completion.md) |
| WC3 custom-map sweep: running popular maps in bulk, what was fixed, open gaps | [docs/games/warcraft-3/custom-map-compatibility.md](games/warcraft-3/custom-map-compatibility.md) |
| WC3 tower defense, engine damage and effects benchmark, repeated attacks, selling towers and wave orders | [docs/games/warcraft-3/tower-defense.md](games/warcraft-3/tower-defense.md) |
| WC3 hero siege maps (X Hero Siege): steps from hero pick to victory, castle damage, the end-game chain, driving a run | [docs/games/warcraft-3/hero-siege.md](games/warcraft-3/hero-siege.md) |
| WC3 DotA custom-map playability, protected-MPQ load, hashtable demand | [docs/games/warcraft-3/dota-map-playability.md](games/warcraft-3/dota-map-playability.md) |
| WC3 Reforged-era maps on 1.29.2 data: w3i 33, doo skins, object data v3, 24-slot players, Reforged natives | [docs/games/warcraft-3/reforged-maps.md](games/warcraft-3/reforged-maps.md) |
| WC3 Reforged art from the player's own install (`fs_reforged`), its animation times, its own campaign missions | [docs/games/warcraft-3/reforged-art.md](games/warcraft-3/reforged-art.md) |
| WC3 JASS group handle lifecycle, DestroyGroup slot reuse, save/load identity | [docs/games/warcraft-3/jass-groups.md](games/warcraft-3/jass-groups.md) |
| WC3 order of units in a JASS group, `FirstOfGroup`, the order `GroupEnumUnits*` calls its filter in, measured | [docs/games/warcraft-3/group-member-order.md](games/warcraft-3/group-member-order.md) |
| WC3 campaign game cache, persisted Hero progression, `StoreUnit`/`RestoreUnit` | [docs/games/warcraft-3/campaign-game-cache.md](games/warcraft-3/campaign-game-cache.md) |
| WC3 Human09 cinematic lifecycle, selection/region diagnostics, and campaign failure evidence | [docs/games/warcraft-3/human09-cinematic-lifecycle.md](games/warcraft-3/human09-cinematic-lifecycle.md) |
| WC3 campaign unlocks, completed-difficulty tracking, ORCP migration, selector visibility | [docs/games/warcraft-3/campaign-progress.md](games/warcraft-3/campaign-progress.md) |
| WC3 custom campaigns: the `.w3n` file, war3campaign.w3f, its object data, button unlocks | [docs/games/warcraft-3/file-docs/w3n.md](games/warcraft-3/file-docs/w3n.md) |
| WC3 difficulty preference, fresh-map initialization and JASS difficulty state | [docs/games/warcraft-3/game-difficulty.md](games/warcraft-3/game-difficulty.md) |
| WC3 optional travel/waypoints, retained orders, player records, interned animation strings and ability payload | [docs/games/warcraft-3/state-review.md](games/warcraft-3/state-review.md) |
| WC3 game module layout: domain folders, which source goes where, moving a source, hubs that grow no further | [docs/games/warcraft-3/game-module-layout.md](games/warcraft-3/game-module-layout.md) |
| WC3 sparse edict state and components: lookup, allocation, release and persistence | [docs/games/warcraft-3/pooled-entity-state.md](games/warcraft-3/pooled-entity-state.md) |
| WC3 game save/load format, Hero walk diagnostic, `F_CFUNCTION` C callbacks, and `field_t` synchronization | [docs/games/warcraft-3/save-load.md](games/warcraft-3/save-load.md) |
| WC3 automatic saves of a solo game: when, how many, their names, the switch; a save's size and how long the game stops for it | [docs/games/warcraft-3/automatic-saves.md](games/warcraft-3/automatic-saves.md) |
| WC3 handle numbers (`GetHandleId`): the first number, players, placed trees, what each native takes, when a number is used again, measured | [docs/games/warcraft-3/handle-numbers.md](games/warcraft-3/handle-numbers.md) |
| WC3 hashtables (`InitHashtable`): what an entry holds, when it loads as null, per-player values, flush order, limits and saves, measured | [docs/games/warcraft-3/hashtables.md](games/warcraft-3/hashtables.md) |
| WC3 `Preload`/`PreloadGenEnd` files in CustomMapData: the record, retail's text (1.29.2 measured), probe traces | [docs/games/warcraft-3/preload-files.md](games/warcraft-3/preload-files.md) |
| WC3 HUD texture/font indices vs names across `SV_Map` / save-load | [docs/games/warcraft-3/hud-media.md](games/warcraft-3/hud-media.md) |
| WC3 fog states, scripted reveals, fog modifiers, shared vision, cinematic separation | [docs/games/warcraft-3/fog-and-cinematics.md](games/warcraft-3/fog-and-cinematics.md) |
| WC3 ground tile atlas layout, nested `<tileset>.mpq` texture layer, Water.slk water height/tint/animation, shore waves | [docs/games/warcraft-3/terrain-tiles-and-water.md](games/warcraft-3/terrain-tiles-and-water.md) |
| WC3 environmental terrain fog / distance mist, `SetTerrainFogEx`, the `TerrainZFog` a map starts in, which layers, particles, weather and splats fade, renderer handoff | [docs/games/warcraft-3/environmental-fog.md](games/warcraft-3/environmental-fog.md) |
| WC3 runtime water tint, `SetWaterBaseColor`, scene configstring and W3M water-layer shader multiply | [docs/games/warcraft-3/water-base-color.md](games/warcraft-3/water-base-color.md) |
| WC3 simulation time of day, Dawn/Dusk data, JASS game state, sight/regen consumers | [docs/games/warcraft-3/time-of-day.md](games/warcraft-3/time-of-day.md) |
| WC3 Night Elf Hide/Shadow Meld, ambush order, fade/reveal rules, detection integration | [docs/games/warcraft-3/shadowmeld.md](games/warcraft-3/shadowmeld.md) |
| WC3 invisibility causes, detector integration, Wind Walk/Ghost/item invisibility, Wind Walk's fade (1.29.2 measured), missiles at a target that hides, Ghost Visible/Burrow compatibility policy | [docs/games/warcraft-3/invisibility.md](games/warcraft-3/invisibility.md) |
| WC3 natural neutral-creep sleep, `canSleep`, sleep natives, wake rules, and known camp gaps | [docs/games/warcraft-3/creep-sleep.md](games/warcraft-3/creep-sleep.md) |
| Idle units going back to where they stood after a fight of their own (guard position, 48 short, next enemy first), explicit-order priority, the call for help between a player's units (`[Misc] CallForHelp`), and broader creep/JASS guard follow-up | [docs/games/warcraft-3/guard-position.md](games/warcraft-3/guard-position.md) |
| WC3 Neutral Hostile camp assistance, creep guard leash, scripted guard controls and persistence | [docs/games/warcraft-3/neutral-creep-guard.md](games/warcraft-3/neutral-creep-guard.md) |
| Whom a unit attacks by itself and when it turns to another: 1.29.2's 64-bit weight of a target, its shells, what computers and strong creeps ask more, the looks of a unit in a fight, what a hit changes | [docs/games/warcraft-3/target-choice.md](games/warcraft-3/target-choice.md) |
| WC3 regeneration auras and Fountain health/mana alias/data flow | [docs/games/warcraft-3/regeneration-auras.md](games/warcraft-3/regeneration-auras.md) |
| WC3 Disease Cloud carriers, cloud model, Plague Ward, Meat Wagon's Plague Toss | [docs/games/warcraft-3/disease-cloud.md](games/warcraft-3/disease-cloud.md) |
| WC3 aura target masks, when an aura starts and stops to help and who gets it, RoC rank columns, source pattern vs recipient glow | [docs/games/warcraft-3/aura-targets-and-overlays.md](games/warcraft-3/aura-targets-and-overlays.md) |
| RoC aura RTTI registrations and hardcoded `AHad`→`BHad` mapping evidence | [docs/games/warcraft-3/roc-aura-registrations.md](games/warcraft-3/roc-aura-registrations.md) |
| WC3 mutable Blight world state, what one corner covers (SetBlight's circle, the four-tile read), which corners show it (not water, cliffs, rock), the dirt it leaves, Abli growth, placement/regen, JASS natives, save/load | [docs/games/warcraft-3/blight.md](games/warcraft-3/blight.md) |
| WC3 craters, ripples, waves and shaking ground: who sees a deformation in fog, what a script's stop ends, the renderer's registry | [docs/games/warcraft-3/terrain-deformation.md](games/warcraft-3/terrain-deformation.md) |
| WC3 Barkskin modal autocast, authored armor status, expiry/death inverse | [docs/games/warcraft-3/barkskin.md](games/warcraft-3/barkskin.md) |
| WC3 camera viewport/bounds, cinematic camera state, cinematic bars, world-overlay clipping | [docs/games/warcraft-3/cinematics.md](games/warcraft-3/cinematics.md) |
| WC3 cine filter and fades: game, client and renderer roles, the rectangle 1.29.2 fits it in | [docs/games/warcraft-3/cine-filter.md](games/warcraft-3/cine-filter.md) |
| WC3 Reforged player camera zoom, W3I force min/default/max policy, F5/reset controls | [docs/games/warcraft-3/camera-zoom.md](games/warcraft-3/camera-zoom.md) |
| WC3 camera target height: 1.29.2's smoothed ground (block means, nine samples), game and renderer, how it was measured | [docs/games/warcraft-3/camera-height.md](games/warcraft-3/camera-height.md) |
| WC3 triggered dialogue, gameplay/cinematic presentation split, message and transmission lifetimes | [docs/games/warcraft-3/triggered-dialogue.md](games/warcraft-3/triggered-dialogue.md) |
| WC3 pre-rendered movies, optional FFmpeg backend, `PlayCinematic` lifecycle, campaign camera rows | [docs/games/warcraft-3/pre-rendered-movies.md](games/warcraft-3/pre-rendered-movies.md) |
| WC3 W3I/W3R/JASS weather lifecycle, Weather.slk particle rendering, rain tails | [docs/games/warcraft-3/weather.md](games/warcraft-3/weather.md) |
| WC3 lightning bolts: `LightningData.slk`, shape, texture run, ends, life and fade of every spell's bolt, Lightning Attack, `AddLightning` | [docs/games/warcraft-3/lightning.md](games/warcraft-3/lightning.md) |
| WC3 images and ubersplats a script makes: `CreateImage`, `CreateUbersplat`, types and layers, above water, constant height, fog, life | [docs/games/warcraft-3/script-images.md](games/warcraft-3/script-images.md) |
| WC3 weather emitters: retail's 512-unit cells, categories, rate split, the traced addresses | [docs/games/warcraft-3/weather-cells.md](games/warcraft-3/weather-cells.md) |
| WC3 alerts, minimap pings, eight-entry Spacebar recent-alert history, quick-position fallback | [docs/games/warcraft-3/alerts-and-minimap-pings.md](games/warcraft-3/alerts-and-minimap-pings.md) |
| WC3 automatic minimap unit/building/Hero/mine contacts, snapshot metadata, team colors, known marker gaps | [docs/games/warcraft-3/minimap-markers.md](games/warcraft-3/minimap-markers.md) |
| WC3 minimap extent: the playable area (w3i margins) under fog, contacts, camera box and clicks; the retail probe | [docs/games/warcraft-3/minimap-playable-area.md](games/warcraft-3/minimap-playable-area.md) |
| WC3 minimap clicks: left and right button with nothing, an order, a building, an item or the signal waiting, measured | [docs/games/warcraft-3/minimap-clicks.md](games/warcraft-3/minimap-clicks.md) |
| WC3 minimap buttons (Signal, Terrain, Ally Color Mode, Creep Display, Formation): skin art, tooltips, geometry, Alt-A | [docs/games/warcraft-3/minimap-buttons.md](games/warcraft-3/minimap-buttons.md) |
| WC3 Quest journal, single-player Message Log, upper-button wiring, retained message history | [docs/games/warcraft-3/quest-and-message-log-ui.md](games/warcraft-3/quest-and-message-log-ui.md) |
| Developer cheat commands, WC3 quest/trigger/objective/JASS/cinematic debugging and in-game console feedback | [docs/cheat-commands.md](cheat-commands.md) |
| WC3 in-game Menu/F10 overlay, EscMenu panel flow, modal pause/input, leave/exit actions | [docs/games/warcraft-3/in-game-menu.md](games/warcraft-3/in-game-menu.md) |
| WC3 main menu keys: the letter each page's buttons take, Tab from control to control, Enter and Escape, text longer than its edit box, measured 1.29.2 | [docs/games/warcraft-3/menu-keys.md](games/warcraft-3/menu-keys.md) |
| WC3 Allies/F11 dialog, directional alliances, shared vision/control, draft/Accept semantics | [docs/games/warcraft-3/allies-menu.md](games/warcraft-3/allies-menu.md) |
| WC3 Hero skill tree, skill points, rank requirements, learning UI, JASS progression | [docs/games/warcraft-3/hero-abilities.md](games/warcraft-3/hero-abilities.md) |
| WC3 Arthas Paladin/Death Knight abilities, hero aura presentation, corpse revival/sacrifice contracts | [docs/games/warcraft-3/arthas-abilities.md](games/warcraft-3/arthas-abilities.md) |
| WC3 label under the cursor: owner, Hero, level or gold for each viewer, the name pool | [docs/games/warcraft-3/hover-label.md](games/warcraft-3/hover-label.md) |
| WC3 gathering, immobile units, construction HUD, overhead bars | [docs/games/warcraft-3/economy-and-unit-presentation.md](games/warcraft-3/economy-and-unit-presentation.md) |
| How long a chop and a gold or lumber trip take, measured against 1.29.2 | [docs/games/warcraft-3/harvest-timing.md](games/warcraft-3/harvest-timing.md) |
| When a Haunted or Entangled Gold Mine pays an Acolyte's or a Wisp's gold, measured against 1.29.2 | [docs/games/warcraft-3/haunted-and-entangled-mine-income.md](games/warcraft-3/haunted-and-entangled-mine-income.md) |
| WC3 3D unit portraits: `_Portrait.mdx` scope/case resolution, `CAMS` skip, `animProps` & `Stand` fallback, vertex tinting, portrait light and framing (1.29.2 measured) | [docs/games/warcraft-3/unit-portraits.md](games/warcraft-3/unit-portraits.md) |
| WC3 unit model versions: which of `NAME.mdx`, `NAME_V0.mdx` and `NAME_V1.mdx` a type shows, `UnitUI.slk` `fileVerFlags`, object data `uver`, custom types and imports, both editions (1.29.2 measured) | [docs/games/warcraft-3/unit-model-versions.md](games/warcraft-3/unit-model-versions.md) |
| WC3 units, items, destructables and abilities that Reign of Chaos does without: the tables' `version` column, `edition_rows.c` (1.29.2 measured) | [docs/games/warcraft-3/edition-rows.md](games/warcraft-3/edition-rows.md) |
| WC3 hit points and mana under the portrait: invulnerable buildings, text too wide for the portrait | [docs/games/warcraft-3/portrait-hit-points.md](games/warcraft-3/portrait-hit-points.md) |
| WC3 neutral shops, patrons, item/mercenary stock and purchase/pawn flow | [docs/games/warcraft-3/neutral-shops.md](games/warcraft-3/neutral-shops.md) |
| WC3 look of an open shop: sold-out, locked and customerless wares, count box, the Hero's dimmed items (1.29.2 measured) | [docs/games/warcraft-3/shop-looks.md](games/warcraft-3/shop-looks.md) |
| WC3 Orc Burrow cargo, Load/Stand Down, occupant state, Burrow attack gating/scaling | [docs/games/warcraft-3/orc-burrows.md](games/warcraft-3/orc-burrows.md) |
| WC3 info panel's line under a unit's name: a creep's level, the class (Mechanical, Undead, Tauren, Giant), measured 1.29.2 | [docs/games/warcraft-3/unit-class-line.md](games/warcraft-3/unit-class-line.md) |
| WC3 info panel of an ally's building (the ally's gold, lumber and food), of another player's Hero (no experience bar) and what an enemy's unit shows (ranks, buffs, items), measured 1.29.2 | [docs/games/warcraft-3/ally-panel.md](games/warcraft-3/ally-panel.md) |
| WC3 info panel of a holder with units aboard (Burrow, Zeppelin, ship, Meat Wagon, Entangled Gold Mine), seats per unit (`cargoSize`), who sees the passengers, measured 1.29.2 | [docs/games/warcraft-3/hold-panel.md](games/warcraft-3/hold-panel.md) |
| WC3 script `load` and `unload` orders on a transport (Goblin Zeppelin, Transport Ship), a unit's own `smart` or `board` at one that then comes for it, `unload` on an Orc Burrow, mine or Meat Wagon, a click on a passenger's icon, measured 1.29.2 | [docs/games/warcraft-3/transport-script-orders.md](games/warcraft-3/transport-script-orders.md) |
| WC3 load events (`EVENT_UNIT_LOADED`), alliance change event, events 1.29.2 never raises | [docs/games/warcraft-3/load-events.md](games/warcraft-3/load-events.md) |
| WC3 gold/lumber gain transactions and world-space `+N` presentation | [docs/games/warcraft-3/resource-gain-text.md](games/warcraft-3/resource-gain-text.md) |
| WC3 Human Call to Arms, Peasant/Militia pairing, timed in-place transform, Back to Work | [docs/games/warcraft-3/call-to-arms-and-militia.md](games/warcraft-3/call-to-arms-and-militia.md) |
| WC3 Polymorph (`Aply`), Ply1-Ply5 data, reversible morph presentation, dispel/JASS/save behavior | [docs/games/warcraft-3/polymorph.md](games/warcraft-3/polymorph.md) |
| WC3 selected-unit timed-status countdown bar, Bmil/BTLF eligibility, HUD data flow | [docs/games/warcraft-3/timed-status-presentation.md](games/warcraft-3/timed-status-presentation.md) |
| WC3 `SetUnitVertexColor`, per-frame tint transport, explicit alpha-zero semantics, tints and fades of invisible, melded, banished and illusory units and portraits, what states and new forms leave of a script's colour (1.29.2 measured) | [docs/games/warcraft-3/unit-vertex-color.md](games/warcraft-3/unit-vertex-color.md) |
| WC3 dissipating Heroes and ethereal units drawn additive (`EF_ADDITIVE`), what 1.29.2 shows, game/client/renderer roles | [docs/games/warcraft-3/ghost-draw.md](games/warcraft-3/ghost-draw.md) |
| WC3 enemy/neutral selection, relationship colours, command authority, fog/death deselection, which unit of a group is active as it changes | [docs/games/warcraft-3/selection-and-control.md](games/warcraft-3/selection-and-control.md) |
| WC3 click, Shift-click and drag-box selection rules from the 1.29.2 exe, foreign/neutral/shared-control units | [docs/games/warcraft-3/selection-rules.md](games/warcraft-3/selection-rules.md) |
| WC3 selecting an item on the ground or a barrel: panel, portrait, ring, box (1.29.2 measured) | [docs/games/warcraft-3/widget-selection.md](games/warcraft-3/widget-selection.md) |
| WC3 player/team/unit color ownership, MDX TeamColor/TeamGlow precedence, projectile/effect/UI inheritance, lobby and JASS overrides | [docs/games/warcraft-3/team-colors.md](games/warcraft-3/team-colors.md) |
| WC3 colors of the bars over units by life or by side (own, ally, neutral, enemy), the set for red-green color blindness | [docs/games/warcraft-3/health-bar-colors.md](games/warcraft-3/health-bar-colors.md) |
| WC3 SDL2 gamepad input, Xbox/Nintendo face-button styles, 10-sector command radial and control-group bindings | [docs/games/warcraft-3/gamepad-controls.md](games/warcraft-3/gamepad-controls.md) |
| WC3 mouse-edge scroll cursors, eight authored MDX directions, retail keyboard distinction | [docs/games/warcraft-3/scroll-cursors.md](games/warcraft-3/scroll-cursors.md) |
| WC3 retail cursor frame/sprite ownership, animation clocks, virtual xrefs, D3D draw chain, reusable Ghidra/Frida probes | [docs/games/warcraft-3/cursor-rendering.md](games/warcraft-3/cursor-rendering.md) |
| Client numbered control groups (`cl.groups`), WC3 binds, double-tap camera focus | [docs/games/warcraft-3/control-groups.md](games/warcraft-3/control-groups.md) |
| WC3 12/24 selection policy, authoritative trimming, compact HUD and client-side cap | [docs/games/warcraft-3/selection-limit.md](games/warcraft-3/selection-limit.md) |
| WC3 Shift command queuing, per-unit FIFO orders, target revalidation, replacement/Stop semantics | [docs/games/warcraft-3/order-queue.md](games/warcraft-3/order-queue.md) |
| WC3 point-order confirmation markers, transient feedback, support-surface grounding | [docs/games/warcraft-3/command-feedback.md](games/warcraft-3/command-feedback.md) |
| Quick Cast option: a spell's hotkey casts at the cursor, area spells on release; client reports the cursor, game finishes the target mode | [docs/games/warcraft-3/quick-cast.md](games/warcraft-3/quick-cast.md) |
| Ally Plans (Options, Multiplayer page): allies' cursors, next orders, structures to be placed and selections, opting out of being seen; who sees whom, the pointer report, the peers section of the game datagram, coloured cursors, broken rings | [docs/games/warcraft-3/ally-plans.md](games/warcraft-3/ally-plans.md) |
| WC3 issued target/point-order JASS events, order/target/point callback context, campaign tutorial compatibility, the order of a building that trains, researches or upgrades and its payment, `undefend`/`unimmolation` as a unit dies, is removed, paused or given away (unit indexing) | [docs/games/warcraft-3/issued-target-order-events.md](games/warcraft-3/issued-target-order-events.md) |
| WC3 persistent Hero and idle-worker HUD shortcuts, event-driven invalidation, F1-F8 cycling | [docs/games/warcraft-3/unit-shortcuts.md](games/warcraft-3/unit-shortcuts.md) |
| WC3 army key (`cmd selectarmy`, no key from the start): who belongs to the army, an army larger than one selection | [docs/games/warcraft-3/army-key.md](games/warcraft-3/army-key.md) |
| WC3 arrow key player events (`EVENT_PLAYER_ARROW_*`): a press and a release each, no repeats, none from the chat box, measured 1.29.2 | [docs/games/warcraft-3/arrow-key-events.md](games/warcraft-3/arrow-key-events.md) |
| WC3 CustomKeys.txt: the player's own hotkeys, button positions and tips, precedence over map edits, measured 1.29.2 | [docs/games/warcraft-3/custom-keys.md](games/warcraft-3/custom-keys.md) |
| WC3 Deny Indicator: a floating "Denied" over a unit killed by its own side, fog, the per-player option (`UI_TEXT_OPTION`), not measured against Reforged | [docs/games/warcraft-3/deny-indicator.md](games/warcraft-3/deny-indicator.md) |
| WC3 command card: size and place of the buttons and of the inventory's icons, buttons that share a Buttonpos cell, where each goes, the card order, dead Heroes' cells, which is not shown, the lit button of one unit and of a group, the dark button of a spell that is still on, measured 1.29.2 | [docs/games/warcraft-3/command-card-layout.md](games/warcraft-3/command-card-layout.md) |
| WC3 Options Hotkeys page: Classic, Grid and Custom layouts, rebinding a card's buttons, conflicts, the CustomKeys.txt it writes, the keys of the item slots and of the army | [docs/games/warcraft-3/hotkey-editor.md](games/warcraft-3/hotkey-editor.md) |
| WC3 building construction: the index of the construction pages below | [docs/games/warcraft-3/building-construction.md](games/warcraft-3/building-construction.md) |
| WC3 build menu authority, `wc3_build_all`, tech maxima, training queues | [docs/games/warcraft-3/building-construction/build-menu.md](games/warcraft-3/building-construction/build-menu.md) |
| WC3 in-place `uupt` structure upgrades, unit-to-unit upgrades, upgrade cancel and occupant displacement | [docs/games/warcraft-3/building-construction/structure-upgrades.md](games/warcraft-3/building-construction/structure-upgrades.md) |
| WC3 cancel refund rates (construction, train, research, revive, upgrade) and the measured construction damage penalty | [docs/games/warcraft-3/building-construction/cancel-refund-rates.md](games/warcraft-3/building-construction/cancel-refund-rates.md) |
| WC3 status-panel build-timer bar, `FT_BUILDQUEUE` transport, info-panel and command-card invalidation | [docs/games/warcraft-3/building-construction/status-panel-progress.md](games/warcraft-3/building-construction/status-panel-progress.md) |
| WC3 hidden versus disabled build buttons, transitive requirement counting, `DIS` button art | [docs/games/warcraft-3/building-construction/melee-visibility.md](games/warcraft-3/building-construction/melee-visibility.md) |
| WC3 building cost taken at the build order, refunds before the site starts | [docs/games/warcraft-3/building-construction/build-cost-at-order.md](games/warcraft-3/building-construction/build-cost-at-order.md) |
| WC3 building placement: grid snap, placement checks, Construction Site Indicators, arrival-time revalidation | [docs/games/warcraft-3/building-construction/placement.md](games/warcraft-3/building-construction/placement.md) |
| WC3 unbuildable (blue) path-texture texels and the ring around halls, measured 1.29.2 | [docs/games/warcraft-3/building-construction/unbuildable-footprint-texels.md](games/warcraft-3/building-construction/unbuildable-footprint-texels.md) |
| WC3 own units leaving a building site or an Ancient's root place as the order is given, what busy ones do next, measured 1.29.2 | [docs/games/warcraft-3/building-construction/site-clearing.md](games/warcraft-3/building-construction/site-clearing.md) |
| WC3 JASS construction orders: `IssueBuildOrderById`, building rawcodes as point orders | [docs/games/warcraft-3/building-construction/jass-construction-orders.md](games/warcraft-3/building-construction/jass-construction-orders.md) |
| WC3 build placement cancellation and Shift-chained build sites | [docs/games/warcraft-3/building-construction/placement-cancellation.md](games/warcraft-3/building-construction/placement-cancellation.md) |
| WC3 green/red placement grid preview under the build ghost | [docs/games/warcraft-3/building-construction/placement-grid-preview.md](games/warcraft-3/building-construction/placement-grid-preview.md) |
| WC3 cancelling a spawned construction: `CmdCancelBuild`, refund, order 851976, footprint teardown | [docs/games/warcraft-3/building-construction/spawned-construction-cancellation.md](games/warcraft-3/building-construction/spawned-construction-cancellation.md) |
| WC3 race-specific construction strategies (Human, Orc, Undead, Night Elf, Naga) | [docs/games/warcraft-3/building-construction/race-lifecycles.md](games/warcraft-3/building-construction/race-lifecycles.md) |
| WC3 Human construction, the primary builder and `Arep` power building | [docs/games/warcraft-3/building-construction/human-power-building.md](games/warcraft-3/building-construction/human-power-building.md) |
| WC3 Repair orders: time and cost, range, Smart and Auto Repair, target rules | [docs/games/warcraft-3/building-construction/repair-orders.md](games/warcraft-3/building-construction/repair-orders.md) |
| WC3 construction and Repair known gaps | [docs/games/warcraft-3/building-construction/known-gaps.md](games/warcraft-3/building-construction/known-gaps.md) |
| WC3 construction verification: focused tests, runtime checks, `wc3_quest_debug` construction traces | [docs/games/warcraft-3/building-construction/verification.md](games/warcraft-3/building-construction/verification.md) |
| WC3 command-button active highlight and the ability sentinel 255 | [docs/games/warcraft-3/building-construction/command-button-highlight.md](games/warcraft-3/building-construction/command-button-highlight.md) |
| Where CreateUnit puts a structure in 1.29.2: grid snap, placement flags, the ring search off blocked ground | [docs/games/warcraft-3/create-structure-snap.md](games/warcraft-3/create-structure-snap.md) |
| Where CreateUnit puts a unit next to units: squares of pathing cells, collision 0, Ghost and Locust (1.29.2 measured) | [docs/games/warcraft-3/unit-placement-cells.md](games/warcraft-3/unit-placement-cells.md) |
| Where a trained, sold, revived or awakened unit leaves its building: the 32-unit ring walk past each pathing texture (1.29.2 measured) | [docs/games/warcraft-3/unit-exit-spot.md](games/warcraft-3/unit-exit-spot.md) |
| Where a summoned unit, a Wand of Illusion's illusion or a split Brewmaster stands and faces (1.29.2 measured) | [docs/games/warcraft-3/summon-spots.md](games/warcraft-3/summon-spots.md) |
| WC3 race-specific construction strategies and remaining Human/Orc/Undead/Night Elf mechanic gaps | [docs/games/warcraft-3/race-mechanics.md](games/warcraft-3/race-mechanics.md) |
| WC3 research queues, player tech state, attack/armor/movement effects, Night Elf Nature’s Blessing | [docs/games/warcraft-3/research-and-upgrades.md](games/warcraft-3/research-and-upgrades.md) |
| WC3 research effects `rats` (attack speed), `rart` (armor type), `raud` (War Drums), `rauv` (Ultravision), `rlum` (lumber per trip), and which `UpgradeData.slk` effect codes are applied | [docs/games/warcraft-3/research-effect-coverage.md](games/warcraft-3/research-effect-coverage.md) |
| WC3 Siphon Mana overcharge, decay, Life Drain distinction, persistence and HUD saturation | [docs/games/warcraft-3/drain-channel-pulses.md](games/warcraft-3/drain-channel-pulses.md) |
| WC3 wave spell timing: Blizzard and Rain of Fire's `Cast` wave interval and channel length, Death and Decay's one-second pulse and building reduction, Starfall, Tranquility, Earthquake, Monsoon, Volcano intervals | [docs/games/warcraft-3/wave-spell-timing.md](games/warcraft-3/wave-spell-timing.md) |
| WC3 area spell reach: a unit's collision circle reaching into Thunder Clap, Blizzard, Flame Strike and the rest (Fan of Knives measures to the centre; 1.29.2 measured) | [docs/games/warcraft-3/area-spell-reach.md](games/warcraft-3/area-spell-reach.md) |
| WC3 Human Barracks unit abilities: Defend toggle/animation, Long Rifles range, Animal War Training max life, remaining fidelity gaps | [docs/games/warcraft-3/human-barracks-unit-abilities.md](games/warcraft-3/human-barracks-unit-abilities.md) |
| WC3 building damage fire thresholds, MDX Sprite attachments, race-specific effect families | [docs/games/warcraft-3/building-damage-rendering.md](games/warcraft-3/building-damage-rendering.md) |
| WC3 area-based JASS doodad animation, show/hide, looping and non-looping sequence lifecycle | [docs/games/warcraft-3/doodad-animation.md](games/warcraft-3/doodad-animation.md) |
| WC3 Build/Repair blocked-footprint approach routing | [docs/games/warcraft-3/build-repair-routing.md](games/warcraft-3/build-repair-routing.md) |
| WC3 generic autocast hooks, command-button right click, Auto Repair nearest-valid acquisition | [docs/games/warcraft-3/autocast.md](games/warcraft-3/autocast.md) |
| WC3 autocast of a unit with two forms (Druid of the Talon and Storm Crow, Crypt Fiend and burrow), a default autocast whose research comes late, their on orders (`s_form_autocast.c`) | [docs/games/warcraft-3/form-autocast.md](games/warcraft-3/form-autocast.md) |
| WC3 what a unit keeps of the abilities a script gave or took as its type changes (morphs, Hero forms, building upgrades), `UnitMakeAbilityPermanent`, `SetUnitInvulnerable`'s `Avul`, measured 1.29.2 (`units/unit_form.c`) | [docs/games/warcraft-3/form-abilities.md](games/warcraft-3/form-abilities.md) |
| WC3 spell events (CHANNEL, CAST, EFFECT, FINISH, ENDCAST) of a worker's repair, a transport's load and unload and a Burrow's Battle Stations and Stand Down, `workCast_t`, an Acolyte's `restoration` and a Wisp's `renew` order | [docs/games/warcraft-3/work-spell-events.md](games/warcraft-3/work-spell-events.md) |
| WC3 spell cast phases measured in 1.29.2: turn and its 11.7 degree tolerance, cast point, backswing, instant spells; the cast thinker's `castPhase_t` | [docs/games/warcraft-3/spell-cast-phases.md](games/warcraft-3/spell-cast-phases.md) |
| WC3 hold after an instant cast or toggle: no acquisition until the next ordinary order, a hit issues `attack` (`unitOrders_t.acquire_held`) | [docs/games/warcraft-3/instant-cast-acquire-hold.md](games/warcraft-3/instant-cast-acquire-hold.md) |
| WC3 what a computer's units and creeps cast in a fight, when and at whom: 1.29.2's rule for each spell at an enemy, at a crowd and for the caster itself (`S_AITold`, `S_AIHit`, `ai_spells`) | [docs/games/warcraft-3/ai-spell-rules.md](games/warcraft-3/ai-spell-rules.md) |
| WC3 what computer players' units and creeps cast in turns, without autocast: heals, friends' buffs, wards, dispels, corpses, forms (`S_TryUnitAICast`), Defend, channels, what is left out | [docs/games/warcraft-3/ai-spell-casting.md](games/warcraft-3/ai-spell-casting.md) |
| WC3 spells creeps throw as a fight begins and at hits (Sleep, Cyclone, Purge, bolts, Charm, Drain Life): moments, enemies, the shared second, measured | [docs/games/warcraft-3/creep-opening-spells.md](games/warcraft-3/creep-opening-spells.md) |
| WC3 player-wide ability availability, stock training gates, disable lifecycle, and persistence | [docs/games/warcraft-3/research-and-upgrades.md](games/warcraft-3/research-and-upgrades.md) |
| WC3 food/supply ownership, training reservations, provider lifecycle, upkeep income | [docs/games/warcraft-3/food-and-upkeep.md](games/warcraft-3/food-and-upkeep.md) |
| WC3 Hero death line ("... has fallen."): who reads it, when, its race variants (measured in 1.29.2) | [docs/games/warcraft-3/hero-death-message.md](games/warcraft-3/hero-death-message.md) |
| WC3 "Select Target" line while a command waits for its target, and how errors replace it (measured in 1.29.2) | [docs/games/warcraft-3/select-target-hint.md](games/warcraft-3/select-target-hint.md) |
| WC3 Hero death persistence, Altar revival lifecycle and the Tavern's instant revival (Awaken) | [docs/games/warcraft-3/hero-revival.md](games/warcraft-3/hero-revival.md) |
| WC3 hero tokens: the free first hero of a melee game at an altar or Tavern, its cancel and tooltip | [docs/games/warcraft-3/hero-tokens.md](games/warcraft-3/hero-tokens.md) |
| WC3 Rally producer state, Smart handoff, target lifetime, JASS getters | [docs/games/warcraft-3/rally-points.md](games/warcraft-3/rally-points.md) |
| WC3 pathfinding, flow fields, collision-sized routing, unreachable lumber targets | [docs/games/warcraft-3/pathfinding.md](games/warcraft-3/pathfinding.md) |
| What leads a unit until its route field is built, whose is built next, what a fallen tree or new building changes (1.29.2 measured) | [docs/games/warcraft-3/route-fields.md](games/warcraft-3/route-fields.md) |
| A unit `SetUnitX/Y` put on closed ground, or whose ground a script closed: when and where it leaves (1.29.2 measured) | [docs/games/warcraft-3/blocked-ground.md](games/warcraft-3/blocked-ground.md) |
| How many free pathing cells a mover of a given collision needs, where a blocked point order stops (1.29.2 measured) | [docs/games/warcraft-3/pathing-footprint.md](games/warcraft-3/pathing-footprint.md) |
| Routes, arrival, group spread, gaps and structure snapping traced against 1.29.2 with `route_probe.py`, and what differs | [docs/games/warcraft-3/route-traces.md](games/warcraft-3/route-traces.md) |
| How a point Move ends at the crowd already standing on its point (1.29.2 measured) | [docs/games/warcraft-3/move-crowd-arrival.md](games/warcraft-3/move-crowd-arrival.md) |
| Reinforcements sent one after another to one point: packing round it instead of a single file beside the fight (1.29.2 measured) | [docs/games/warcraft-3/crowd-stream.md](games/warcraft-3/crowd-stream.md) |
| Where a Move or an Attack order to a point ends in open ground: the arrival snap, 1.29.2 measured | [docs/games/warcraft-3/move-end-point.md](games/warcraft-3/move-end-point.md) |
| Which of two walkers of one player stands aside while the other steps round it, and for how long (1.29.2 measured) | [docs/games/warcraft-3/move-yield.md](games/warcraft-3/move-yield.md) |
| Melee blobs: how a chaser behind its own fighting front stops pacing, goes round, or turns to an enemy it can reach (1.29.2 measured) | [docs/games/warcraft-3/crowd-melee.md](games/warcraft-3/crowd-melee.md) |
| Where a unit ordered to an unreachable point stops, measured in 1.29.2 on a flat map, and what is open | [docs/games/warcraft-3/move-unreachable-goal.md](games/warcraft-3/move-unreachable-goal.md) |
| How 1.29.2 spreads a group given one GroupPointOrder or a player's right-click (grid, spacing per collision, speed) and how it is matched | [docs/games/warcraft-3/group-order-spread.md](games/warcraft-3/group-order-spread.md) |
| Where a unit ordered to an unreachable point stops, measured in 1.29.2 on a flat map, the rule Open Work Work follows, and what is open | [docs/games/warcraft-3/move-unreachable-goal.md](games/warcraft-3/move-unreachable-goal.md) |
| Why a chase onto a gate that closes a room, or onto a building beside a closed pocket, stood still (field rooted inside the room), and how both are reached now | [docs/games/warcraft-3/attack-enclosed-gate.md](games/warcraft-3/attack-enclosed-gate.md) |
| When a unit's next swing starts: weapon cooldown and backswing, not the attack animation's end; damage points and recovery in whole ticks; an attack speed that changes during a swing; measured in 1.29.2 | [docs/games/warcraft-3/attack-swing-rate.md](games/warcraft-3/attack-swing-rate.md) |
| How long a ranged attack's missile flies: the launch point (launchY ahead), Missilespeed, the near hit at the damage point, the launch frame's step; measured in 1.29.2 | [docs/games/warcraft-3/missile-flight.md](games/warcraft-3/missile-flight.md) |
| How 1.29.2 spreads a group given one GroupPointOrder (grid, spacing per collision, speed) and how it is matched | [docs/games/warcraft-3/group-order-spread.md](games/warcraft-3/group-order-spread.md) |
| How idle flyers push each other apart (UnitBalance repulse, 150 or 205 by repulseParam), measured in 1.29.2 | [docs/games/warcraft-3/flyer-repulse.md](games/warcraft-3/flyer-repulse.md) |
| Attack reaction delay: the random `ReactionDelay` wait before an Attack order acts, which orders wait, the probes | [docs/games/warcraft-3/attack-reaction-delay.md](games/warcraft-3/attack-reaction-delay.md) |
| Fleeing a hit: a unit that cannot answer a hit takes an Attack order 300 straight away from the hitter; an invulnerable hitter; the step of a creep and a computer's guard; who runs, the probes | [docs/games/warcraft-3/flee-when-hit.md](games/warcraft-3/flee-when-hit.md) |
| Unit facing: the gameplay facing (`edict_t.facing`) and the drawn one (`s.angle`, `GetUnitFacing`), the `orientInterp` curve and its exe addresses | [docs/games/warcraft-3/unit-facing.md](games/warcraft-3/unit-facing.md) |
| Turret heads: which units turn the model bone `bone_turret` to their target, how fast, what a script's `SetUnitLookAt` turns, `entityState_t.look_at` and its exe addresses | [docs/games/warcraft-3/turret-heads.md](games/warcraft-3/turret-heads.md) |
| Custom unit types with an emptied or zero field (turn rate, movement type, weapon, armor, range, missile speed, name), and `Amov` added, removed and given back | [docs/games/warcraft-3/empty-unit-fields.md](games/warcraft-3/empty-unit-fields.md) |
| Moving buildings: unit types marked as a building (`ubdg`) that have a speed, what keeps one in place, and the footprint, ground texture and shadow one leaves behind | [docs/games/warcraft-3/moving-buildings.md](games/warcraft-3/moving-buildings.md) |
| Buildings in the fog as the player last saw them: what 1.29.2 goes on showing of one that is upgraded, given away, killed or walks off, the looks a building keeps, `RecallEntity` | [docs/games/warcraft-3/last-seen-buildings.md](games/warcraft-3/last-seen-buildings.md) |
| Formation movement: the player's on/off preference (minimap button, Alt-F), Alt flipping one order, the Options toggle row | [docs/games/warcraft-3/formation-movement.md](games/warcraft-3/formation-movement.md) |
| Formation ranks: where each UnitData formation rank of a mixed group stands (melee in front), columns, rank gap, centre, measured in 1.29.2 | [docs/games/warcraft-3/formation-ranks.md](games/warcraft-3/formation-ranks.md) |
| How two groups crossing head-on pass each other: the side a blocked walker takes, measured against 1.29.2 | [docs/games/warcraft-3/group-crossing.md](games/warcraft-3/group-crossing.md) |
| WC3 Way Gates, JASS destination/activation state, explicit Smart traversal, portal-routing gap | [docs/games/warcraft-3/way-gates.md](games/warcraft-3/way-gates.md) |
| WC3 unit altitude, `moveHeight`, the ground of flyers over hills, rings of flyers (`selZ`), water/bridge support surfaces, fly-height natives, projectile impact Z | [docs/games/warcraft-3/unit-altitude.md](games/warcraft-3/unit-altitude.md) |
| WC3 runtime unit spawn, `CreateUnit` birth ownership, immediate stand state, and stale birth waits | [docs/games/warcraft-3/unit-spawn-lifecycle.md](games/warcraft-3/unit-spawn-lifecycle.md) |
| WC3 Human07 mission-end investigation, confirmed fixes, and regression evidence | [docs/games/warcraft-3/human07-troubleshooting.md](games/warcraft-3/human07-troubleshooting.md) |
| WC3 Required Animation Names (`animProps`/`uani`), clips from a script (`SetUnitAnimation`, `QueueUnitAnimation`), paused and stunned units' clips, alternate forms, `AddUnitAnimationProperties`, tagged MDX sequence selection | [docs/games/warcraft-3/unit-animation-properties.md](games/warcraft-3/unit-animation-properties.md) |
| WC3 resource-worker crowd routing and Human02 30-Peasant simulation | [docs/games/warcraft-3/worker-crowd-routing.md](games/warcraft-3/worker-crowd-routing.md) |
| WC3 inventory, world-item lifecycle, item UI presentation | [docs/games/warcraft-3/inventory-and-items.md](games/warcraft-3/inventory-and-items.md) |
| WC3 item hit points, death events, what a used-up or removed item reports, attack orders on items (1.29.2 measured) | [docs/games/warcraft-3/item-life.md](games/warcraft-3/item-life.md) |
| WC3 where an item lies that is put on a building or tree: `CreateItem`, `SetItemPosition`, drops (1.29.2 measured) | [docs/games/warcraft-3/item-ground.md](games/warcraft-3/item-ground.md) |
| WC3 `TriggerRegisterDeathEvent` (id 89) for units, trees and items, the order of a unit's death events, what `RemoveUnit` and `RemoveDestructable` report, a tree's life, new maximum and restoring from a script (1.29.2 measured) | [docs/games/warcraft-3/widget-death-events.md](games/warcraft-3/widget-death-events.md) |
| WC3 item keys: which number pad key uses which slot, NumLock and Shift, an item used while a spell waits for its target, no keys while the script holds control, measured 1.29.2 | [docs/games/warcraft-3/item-keys.md](games/warcraft-3/item-keys.md) |
| WC3 custom maps' inventories past six slots: `OwwSetUnitInventorySize`, melee refusal, the 3-column HUD grid, saves | [docs/games/warcraft-3/inventory-size.md](games/warcraft-3/inventory-size.md) |
| WC3 JASS `UnitUseItem*` natives, scripted and computer-player item use | [docs/games/warcraft-3/script-item-use.md](games/warcraft-3/script-item-use.md) |
| WC3 carried items: which ask for a point or a unit and which go off at the click | [docs/games/warcraft-3/item-aims.md](games/warcraft-3/item-aims.md) |
| WC3 Wand of Mana Stealing, Amulet of Recall, Ancestral Staff, Wand of Neutralization, Stuffed Penguin; item uses 1.29.2 refuses on the user or without mana | [docs/games/warcraft-3/stock-item-spells.md](games/warcraft-3/stock-item-spells.md) |
| WC3 script orders at a target: what `smart`, `move`, `attack`, `patrol`, `attackonce`, `attackground` take from a unit and from a group, slots nobody plays | [docs/games/warcraft-3/script-orders-at-targets.md](games/warcraft-3/script-orders-at-targets.md) |
| WC3 script orders without a target (`IssueImmediateOrder(u, "move")` stops the unit), order ids without a name (851970, 851988, 852460), how far `autoharvestgold` looks | [docs/games/warcraft-3/bare-orders.md](games/warcraft-3/bare-orders.md) |
| WC3 script orders to a stunned or paused unit: held until the stun ends, refused but `stop` under `PauseUnit`, `GetUnitCurrentOrder` 851973, `heldOrder_t`; what Cyclone, Sleep and Storm Bolt leave of an order | [docs/games/warcraft-3/held-orders.md](games/warcraft-3/held-orders.md) |
| WC3 units under Ensnare, Web, Entangling Roots or in Purge's pause: the order they keep, new orders by script and click, dark buttons, whom they fight, reach, measured 1.29.2 | [docs/games/warcraft-3/bound-units.md](games/warcraft-3/bound-units.md) |
| WC3 `IssueNeutralImmediateOrder`, `IssueNeutralPointOrder`, `IssueNeutralTargetOrder` on any unit, what a stranger's unit refuses; `IssuePointOrderById` with a building | [docs/games/warcraft-3/neutral-orders.md](games/warcraft-3/neutral-orders.md) |
| WC3 script orders of a spell: `IssueTargetOrder` on a point spell, which form each spell takes, event order | [docs/games/warcraft-3/script-spell-aims.md](games/warcraft-3/script-spell-aims.md) |
| WC3 two abilities on one order: which one is cast, two War Stomps at once, each ability's own cooldown | [docs/games/warcraft-3/shared-orders.md](games/warcraft-3/shared-orders.md) |
| WC3 JASS `ChooseRandomItem`/`ChooseRandomItemEx`, ItemData `Level` versus `oldLevel` | [docs/games/warcraft-3/random-item-natives.md](games/warcraft-3/random-item-natives.md) |
| WC3 Rexxar stash `h003`, Orc Backpack inventory activation, six-slot evidence and campaign handoff | [docs/games/warcraft-3/rexxar-stash.md](games/warcraft-3/rexxar-stash.md) |
| WC3 HumanX06 elevators: authored height state, wall blockers, and transition sequences | [docs/games/warcraft-3/elevators.md](games/warcraft-3/elevators.md) |
| WC3 Goblin Land Mines `AIpm`/`Amin`/`Amnx`, delayed death AOE, targeted-item charge completion | [docs/games/warcraft-3/land-mines.md](games/warcraft-3/land-mines.md) |
| WC3 ability/item presentation art, the fires of Immolation, effect edict lifetimes, JASS effect handles, consumable charge semantics | [docs/games/warcraft-3/ability-and-item-effects.md](games/warcraft-3/ability-and-item-effects.md) |
| WC3 effects on units: attachment point names of the data and of scripts, `Origin Ref`, a model without the point, an effect's Death on its unit | [docs/games/warcraft-3/effect-attachment-points.md](games/warcraft-3/effect-attachment-points.md) |
| WC3 ability and buff `Effectsound`/`Effectsoundlooped`: lookup, where the cast path and buff art play them, what is still silent | [docs/games/warcraft-3/ability-effect-sounds.md](games/warcraft-3/ability-effect-sounds.md) |
| WC3 ability implementation from data, behavior, and focused evidence | [docs/games/warcraft-3/ability-implementation.md](games/warcraft-3/ability-implementation.md) |
| WC3 Blood Mage Flame Strike authored warning, landing, fire-field and damage art | [docs/games/warcraft-3/flame-strike.md](games/warcraft-3/flame-strike.md) |
| WC3 Tiny Structures, item-owned construction, shared placement cursor, racial Tiny Great Hall | [docs/games/warcraft-3/tiny-structures.md](games/warcraft-3/tiny-structures.md) |
| WC3 creep ability aliases, `code=` mapping, parent-owned registry rows | [docs/games/warcraft-3/creep-ability-aliases.md](games/warcraft-3/creep-ability-aliases.md) |
| WC3 neutral-creep ability source matrix and synthetic headless contract coverage | [docs/games/warcraft-3/neutral-creep-ability-tests.md](games/warcraft-3/neutral-creep-ability-tests.md) |
| WC3 retail shop item listing/rawcode/stock fixture and behavior regressions | [docs/games/warcraft-3/retail-shop-item-tests.md](games/warcraft-3/retail-shop-item-tests.md) |
| WC3 charged/power-up/consumed/permanent/artifact item references and retail-first regression matrix | [docs/games/warcraft-3/hero-item-reference-tests.md](games/warcraft-3/hero-item-reference-tests.md) |
| WC3 poison on-hit buff state (`Aven`/`Apoi`/`Apo2`), data-driven periodic DPS | [docs/games/warcraft-3/poison-attacks.md](games/warcraft-3/poison-attacks.md) |
| WC3 Anti-Magic Shell Bams immunity vs Bam2 DataC absorption, Aam2/ACam aliases | [docs/games/warcraft-3/anti-magic-shell.md](games/warcraft-3/anti-magic-shell.md) |
| WC3 Dispel Magic / Disenchant / Devour Magic DataB vs DataE and per-buff heals | [docs/games/warcraft-3/dispel-magic.md](games/warcraft-3/dispel-magic.md) |
| WC3 spell immunity and Divine Shield in spell targeting: what pierces, measured 1.29.2 table | [docs/games/warcraft-3/spell-immunity.md](games/warcraft-3/spell-immunity.md) |
| WC3 refused spell target clicks: the CommandStrings error line and sound per reason, measured 1.29.2 table | [docs/games/warcraft-3/spell-target-refusals.md](games/warcraft-3/spell-target-refusals.md) |
| WC3 illusions: Mirror Image and Wand of Illusion damage factors, timed life, dispel death | [docs/games/warcraft-3/illusions.md](games/warcraft-3/illusions.md) |
| WC3 Cyclone organic-enemy lock, BuffID fallback, and attack/move/spell gates | [docs/games/warcraft-3/cyclone.md](games/warcraft-3/cyclone.md) |
| WC3 Soul Burn BNso drain/reduction and cast silence shared with BNsi | [docs/games/warcraft-3/soul-burn.md](games/warcraft-3/soul-burn.md) |
| WC3 Ensnare Bena/Beng/Bens lock, flyer land-and-restore, ANen alias | [docs/games/warcraft-3/ensnare.md](games/warcraft-3/ensnare.md) |
| WC3 Volcano channeled waves, DataB/C/D/E mapping, stun vs channel duration | [docs/games/warcraft-3/volcano.md](games/warcraft-3/volcano.md) |
| WC3 Taunt (Atau/ANta) picks, the Attack order and its event, retail reach gap | [docs/games/warcraft-3/taunt.md](games/warcraft-3/taunt.md) |
| WC3 Pocket Factory timed producer, DataB Clockwerk unitCode, ANs1–ANs3 aliases | [docs/games/warcraft-3/pocket-factory.md](games/warcraft-3/pocket-factory.md) |
| WC3 Self Destruct Asdg/Asd2/Asd3 death blast, DataF Explodes on Death, Asds code= | [docs/games/warcraft-3/self-destruct.md](games/warcraft-3/self-destruct.md) |
| WC3 Rain of Chaos Inferno landings, DataA abilCode, not a Rain of Fire alias | [docs/games/warcraft-3/rain-of-chaos.md](games/warcraft-3/rain-of-chaos.md) |
| WC3 Inferno ANin landing damage/stun/DataC delay, DataB summon life, not Thunder Bolt | [docs/games/warcraft-3/inferno.md](games/warcraft-3/inferno.md) |
| WC3 Dark Portal ANdp DataA/B/C min-max exits, Dur interval, not Mass Teleport | [docs/games/warcraft-3/dark-portal.md](games/warcraft-3/dark-portal.md) |
| WC3 Purge Apg2 DataD/DataE immobilize, Aprg/AIlp aliases, Bprg slow | [docs/games/warcraft-3/purge.md](games/warcraft-3/purge.md) |
| WC3 Possession Apos/ACps instant and Aps2 channel, caster consume, DataB amp | [docs/games/warcraft-3/possession.md](games/warcraft-3/possession.md) |
| WC3 Unstable Concoction Auco air suicide blast, DataB/C/D splash, caster dies | [docs/games/warcraft-3/unstable-concoction.md](games/warcraft-3/unstable-concoction.md) |
| WC3 Meat Wagon corpse cargo Amel/Amed/Amtc, its orders (`loadcorpse`, `loadcorpseinstant`, `unloadallcorpses`), buttons, autocast and spell events, Exhume Corpses Aexh, stored-corpse consumers | [docs/games/warcraft-3/exhume-corpses.md](games/warcraft-3/exhume-corpses.md) |
| WC3 corpse decay/raisability/reservation, artillery and SetUnitExploded explosions, shadows of the dead, Graveyard Agyd, Cannibalize Acan, Raise Dead Arai/ACrd/AIrd | [docs/games/warcraft-3/corpse-mechanics.md](games/warcraft-3/corpse-mechanics.md) |
| WC3 Unsummon Building Auns timed DataB demolition, progressive DataA refund, Buns immunity | [docs/games/warcraft-3/unsummon.md](games/warcraft-3/unsummon.md) |
| WC3 Undead Sacrifice Asac/Alam Acolyte-to-Shade production lifecycle | [docs/games/warcraft-3/sacrifice.md](games/warcraft-3/sacrifice.md) |
| WC3 Crypt Lord Carrion Beetles AUcb corpse consumption, permanent DataC summons, DataE cap, and autocast | [docs/games/warcraft-3/carrion-beetles.md](games/warcraft-3/carrion-beetles.md) |
| WC3 Hippogryph couple Acoa/Acoh mount and Adec dismount, UnitID ehpr | [docs/games/warcraft-3/hippogryph-couple.md](games/warcraft-3/hippogryph-couple.md) |
| WC3 Spirit Link Aspl DataA share / DataB cap, Bspl redirect via T_Damage | [docs/games/warcraft-3/spirit-link.md](games/warcraft-3/spirit-link.md) |
| WC3 Crypt Lord Impale `AUim`/`ACmp` travelling wave, stun, lift, target filters and hit identity | [docs/games/warcraft-3/impale.md](games/warcraft-3/impale.md) |
| WC3 Crypt Lord Locust Swarm `AUls`/`AOls` roaming flight, attack/return healing and expiry cleanup | [docs/games/warcraft-3/locust-swarm.md](games/warcraft-3/locust-swarm.md) |
| WC3 Mana Flare Amfl channel, Bmfl armor/DataE, enemy-cast flare hook | [docs/games/warcraft-3/mana-flare.md](games/warcraft-3/mana-flare.md) |
| WC3 Stasis Trap Asta arm/detect/detonate, DataA–D and Bsta stun | [docs/games/warcraft-3/stasis-trap.md](games/warcraft-3/stasis-trap.md) |
| WC3 Sentry Ward Aeye/AIsw, Adt1 Rng detect via S_UnitIsDetected | [docs/games/warcraft-3/sentry-ward.md](games/warcraft-3/sentry-ward.md) |
| WC3 Night Elf Sentinel (`Resc`/`Aesn`) one-use tree-target owl, independent fog/detection and dispel | [docs/games/warcraft-3/sentinel.md](games/warcraft-3/sentinel.md) |
| WC3 Ancestral Spirit target rules, authored data, and same-edict corpse revival | [docs/games/warcraft-3/ancestral-spirit.md](games/warcraft-3/ancestral-spirit.md) |
| WC3 Mana Shield toggle, authored damage/mana ratio, buff and order lifecycle | [docs/games/warcraft-3/mana-shield.md](games/warcraft-3/mana-shield.md) |
| WC3 Gargoyle Stone Form AbilityData endpoints and reversible unit rebind | [docs/games/warcraft-3/stone-form.md](games/warcraft-3/stone-form.md) |
| WC3 demo/TFT FOURCC-to-class extraction, registration offsets, generated references | [docs/games/warcraft-3/demo-ability-classes.md](games/warcraft-3/demo-ability-classes.md) |
| WC3 player AI, Blizzard AI script contract, Human02 implementation plan | [docs/games/warcraft-3/player-ai.md](games/warcraft-3/player-ai.md) |
| WC3 player AI architecture and implementation postmortem | [docs/games/warcraft-3/player-ai-postmortem.md](games/warcraft-3/player-ai-postmortem.md) |
| WC3 computer player gathering: `HarvestGold`/`HarvestWood` and town mines for Acolytes, Ghouls, Wisps, Haunted and Entangled mines | [docs/games/warcraft-3/player-ai-gathering.md](games/warcraft-3/player-ai-gathering.md) |
| WC3 computer player expansion for all four races: `GetNextExpansion`, `GetExpansionPeon`, `SetExpansion`, towns founded by a Haunted Mine, the Night Elf entangle | [docs/games/warcraft-3/player-ai-expansion.md](games/warcraft-3/player-ai-expansion.md) |
| What `SetProduce` answers and why Blizzard's build loop needs true for a request that only waits | [docs/games/warcraft-3/player-ai-setproduce.md](games/warcraft-3/player-ai-setproduce.md) |
| When `TownThreatened` is true: which hits count, how near a building and for how long | [docs/games/warcraft-3/ai-town-threatened.md](games/warcraft-3/ai-town-threatened.md) |
| Footman Frenzy's clan AI scripts: what each waits for before attack and armor research, measured in both engines | [docs/games/warcraft-3/footman-frenzy-ai-research.md](games/warcraft-3/footman-frenzy-ai-research.md) |
| What `GetUnitGoldCost`/`GetUnitWoodCost` answer for a computer's free first Hero and its revivals, the evidence and a measured game | [docs/games/warcraft-3/player-ai-hero-cost.md](games/warcraft-3/player-ai-hero-cost.md) |
| The `common.ai` natives campaign scripts reach beyond the melee set, how to list unregistered ones | [docs/games/warcraft-3/player-ai-campaign-natives.md](games/warcraft-3/player-ai-campaign-natives.md) |
| Where 1.29.2 sends a computer's unit a script made: the walk to its town, the gathering there with `AImove`, order 851974 | [docs/games/warcraft-3/player-ai-unit-homing.md](games/warcraft-3/player-ai-unit-homing.md) |
| Which computer units harvest passes, build orders and captains leave to a script: released with `RemoveGuardPosition`, hidden or on its order; what AMAI needs of them | [docs/games/warcraft-3/player-ai-released-units.md](games/warcraft-3/player-ai-released-units.md) |
| AMAI, the community's stronger computer: how to play it here, what it needs of the natives, whether its Heroes learn skills (`SetHeroLevels`), what its log lines mean, games against itself and against Insane | [docs/games/warcraft-3/player-ai-amai.md](games/warcraft-3/player-ai-amai.md) |
| Where a computer's attack captain is: its own walk, `CaptainIsHome`, `CaptainAtGoal`, `CaptainIsFull`, what `InitAssault`, `AddAssault`, `AttackMoveKill` and `SuicidePlayer` change, its home | [docs/games/warcraft-3/player-ai-captain-walk.md](games/warcraft-3/player-ai-captain-walk.md) |
| How a computer's attack captain keeps its group together: who is near it or lost, the call to the captain, its pace while it waits, the run home | [docs/games/warcraft-3/player-ai-captain-group.md](games/warcraft-3/player-ai-captain-group.md) |
| Whom a computer's attack captain fights, what its group is told, what ends the fight, `CaptainInCombat` | [docs/games/warcraft-3/player-ai-captain-fight.md](games/warcraft-3/player-ai-captain-fight.md) |
| The units a computer keeps at home: whom its defence captain leads, how it gathers them, goes for the town's attacker and lets go of him, `AddDefenders`, `RemoveInjuries`, `RemoveSiege` | [docs/games/warcraft-3/player-ai-home-army.md](games/warcraft-3/player-ai-home-army.md) |
| What 1.29.2's engine does with a computer's attack captain (when it breaks off a fight, home after the goal, order events) and with `SetDefendPlayer`, measured | [docs/games/warcraft-3/player-ai-captain-measured.md](games/warcraft-3/player-ai-captain-measured.md) |
| Whom a computer's script is told to attack: `GetEnemyBase`, `GetEnemyExpansion`, `GetMegaTarget`, `IsTowered`, `GetExpansionFoe`, and where 1.29.2's go wrong | [docs/games/warcraft-3/player-ai-enemy-targets.md](games/warcraft-3/player-ai-enemy-targets.md) |
| Which creep camp a computer's script is sent at by `GetCreepCamp`: how a camp's strength and its way are counted, who leads it, measured | [docs/games/warcraft-3/player-ai-creep-camps.md](games/warcraft-3/player-ai-creep-camps.md) |
| Where a computer builds: rings round the point between hall and mine, the clearances, the measured runs | [docs/games/warcraft-3/ai-build-site.md](games/warcraft-3/ai-build-site.md) |
| Where a computer's expansion hall goes, and how close to a Gold Mine a Town Hall may stand (768), measured | [docs/games/warcraft-3/ai-expansion-site.md](games/warcraft-3/ai-expansion-site.md) |
| When a computer's unit or Hero steps back from a hit and how far: its life, its range and its attacker's, what its captain has it do next, measured | [docs/games/warcraft-3/ai-unit-flee.md](games/warcraft-3/ai-unit-flee.md) |
| When a computer's units use each item they carry, and what its Heroes buy: the rules of 1.29.2 by class of item | [docs/games/warcraft-3/ai-item-rules.md](games/warcraft-3/ai-item-rules.md) |
| Measured item uses of a computer: restore items, escape potions, Town Portal and Staff, wards, figurines | [docs/games/warcraft-3/ai-item-measurements.md](games/warcraft-3/ai-item-measurements.md) |
| When a computer Hero drinks its healing potion: as an enemy's weapon hit lands, before its damage, measured | [docs/games/warcraft-3/ai-hero-potion-hit.md](games/warcraft-3/ai-hero-potion-hit.md) |
| WC3 client UI lifecycle, glue Birth/Stand/Death transitions, single-player campaign/mission/custom-game flow | [docs/games/warcraft-3/architecture/ui-flow.md](games/warcraft-3/architecture/ui-flow.md) |
| WC3 main-menu transparent layers, MenuZFog, #620/#621 regression history and visual checks | [docs/games/warcraft-3/main-menu-rendering.md](games/warcraft-3/main-menu-rendering.md) |
| WC3 campaign loading lifecycle, texture references, unused FDF art, cliff transitions | [docs/games/warcraft-3/loading-and-assets.md](games/warcraft-3/loading-and-assets.md) |
| WC3 loading-screen title, subtitle and text: `Loading.fdf` layout, 1.29.2 measurements, wrapping, capturing the loading screen | [docs/games/warcraft-3/loading-screen.md](games/warcraft-3/loading-screen.md) |
| WC3 perf hot spots: MDX bone/geoset setup, shadow batching, client/server entity scans | [docs/games/warcraft-3/performance.md](games/warcraft-3/performance.md) |
| Long spawn games (Footmen Frenzy, Line Tower Wars): limits, area grid, `wc3_frame_profile`, stress map | [docs/games/warcraft-3/long-spawn-games.md](games/warcraft-3/long-spawn-games.md) |
| Server tick budget: `tools/oww.py tick`, per-tick p95/p99 by part (JASS, AI, entities, fog, snapshots), heavy custom map measurements | [docs/games/warcraft-3/server-tick.md](games/warcraft-3/server-tick.md) |
| Computer against computer without a window: `tools/oww.py match`, how often each side wins, playing one game again by its seed (`wc3_seed`) | [docs/games/warcraft-3/match-runner.md](games/warcraft-3/match-runner.md) |
| Our own computers, "Computer (Hard)" and "Computer (Master)" (`OpenWorkWork.ai`): how they play, their income, maps with a computer of their own, measured games against Normal and Insane | [docs/games/warcraft-3/master-computer.md](games/warcraft-3/master-computer.md) |
| Snapshot cost per player: per-edict cache misses, what scenery skips, measuring with a SIGPROF sampler and byte-identical seeded replays | [docs/games/warcraft-3/snapshot-cost.md](games/warcraft-3/snapshot-cost.md) |
| ARM render-culling worker experiment and threading boundaries | [docs/games/warcraft-3/parallel-work-investigation.md](games/warcraft-3/parallel-work-investigation.md) |
| WC3 RAM profiling: MDX buffer overhead, FDF pools, texture residency, loopback budgets | [docs/games/warcraft-3/memory.md](games/warcraft-3/memory.md) |
| FS / VFS / MPQ loading stack, config/share dir resolution | [docs/fs-loading-architecture.md](fs-loading-architecture.md) |
| Config load order, cvar registry, `bind SHIFT+N` modifiers, `fs_basepath`/`fs_homepath`, `share/<game>/` + `~/.<game>/` layout | [docs/architecture/runtime.md](architecture/runtime.md) |
| LAN games with lost packets, from the lobby to the score screen: what is resent (`Netchan_MessageToReliable`, `CL_SendCmd`, `SV_Lasting`) and what goes out once, one reliable message in flight, the repeated map-change notice, `new <position>`, the loss tests | [docs/architecture/lossy-start.md](architecture/lossy-start.md) |
| A LAN game of another version of the program: the marked row, what Join and the host's lobby say, the refusal old releases read (`SV_LanRefuseVersion`, `lan_version.c`), which releases play together | [docs/architecture/lan-versions.md](architecture/lan-versions.md) |
| Start data: the configstrings and baselines a guest fetches as one packed block (`svc_start_data`, `getstart`, `gamedata`), how long a LAN start and a rejoin take, `SV_XferPack` | [docs/architecture/start-data.md](architecture/start-data.md) |
| Named media: all models, pictures, sounds, fonts and unit names a map can bring are configstrings from its start (`G_NameMapMedia`), so a first use tells no client anything; files loaded when first shown (`CS_LATER`, `CL_Shown`), the pools' sizes and how full maps make them | [docs/architecture/named-media.md](architecture/named-media.md) |
| The end of a LAN game: who leaves on whose OK, black screens after the game (held exit, hidden dialog, missing next level, lost packets) | [docs/games/warcraft-3/lan-game-end.md](games/warcraft-3/lan-game-end.md) |
| LAN lobby start countdown: retail 1.29.2's 5..1 lines, locks and timing, `svc_lobby_setup`'s countdown bytes, `sv_lobby_countdown.c`, driving retail under Wine | [docs/architecture/lobby-start-countdown.md](architecture/lobby-start-countdown.md) |
| WC3 multiplayer save and load in 1.29.2 (measured): who may save, where the file lands, the Saving box, the LAN screen's Load Game and the lobby a save makes; not implemented yet | [docs/games/warcraft-3/multiplayer-save-load.md](games/warcraft-3/multiplayer-save-load.md) |
| Internet (EOS) rejoin: held peers outside the private room, `Online_Rejoin` by Product User ID, the Internet list's rejoin row, refusals with attempt 0, what is not covered | [docs/architecture/internet-rejoin.md](architecture/internet-rejoin.md) |
| Host transfer (`sv_host_transfer`): a LAN game goes on at a guest's machine when its host leaves or crashes, the copies two guests hold, who goes on, how the others follow, what does not come along, measured save size, hitch and load time | [docs/architecture/host-migration.md](architecture/host-migration.md) |
| Internet (EOS) observers: a started room listed again while it takes a late observer (`Online_Watch`, `Online_Admission`), the observe row, the watcher's connect through its room, what is not verified live | [docs/architecture/internet-observers.md](architecture/internet-observers.md) |
| The disconnect notice's Rejoin button: when a lost game is offered (`cl_rejoin_game`), the `rejoin` command, the relabelled dialog, the design decision | [docs/architecture/rejoin-button.md](architecture/rejoin-button.md) |
| LAN lobby picks: which slot popups each player gets in retail 1.29.2, `lobby_picks` and `lobby_pick`, what `sv_lobby_picks.c` refuses, two retail instances in network namespaces | [docs/architecture/lobby-picks.md](architecture/lobby-picks.md) |
| WC3 observers and referees: the lobby's observer rows and team 255, an observer's vision, orders, "Game over." and score screen in 1.29.2 (measured), what is not done | [docs/games/warcraft-3/observers.md](games/warcraft-3/observers.md) |
| WC3 co-op campaign: a second LAN machine shares the one campaign player (owner decision 2026-12-14), the lobby's Share Units row and team 254, one game client played from several connections, saves, what is left | [docs/games/warcraft-3/coop-campaign.md](games/warcraft-3/coop-campaign.md) |
| WC3 chat targets: Enter, Shift+Enter and the Messaging dialog in 1.29.2 (measured), `say`, `say_all` and `chatto`, who receives each line, the two prompt frames, `/squelch` and hidden minimap signals, whose chat is shown (`cl_chat_from`), `/mute` for good and its list (`cl_muted_players`) | [docs/games/warcraft-3/chat.md](games/warcraft-3/chat.md) |
| WC3 chat cheat codes in a single-player game (`greedisgood`, `daylightsavings`, ...) as 1.29.2 measured them, their message, the codes still to come | [docs/games/warcraft-3/chat-cheats.md](games/warcraft-3/chat-cheats.md) |
| WC3 lobby Advanced Options: the map flags each control sets in 1.29.2 (measured), `lobby_options`, lobby teams, drawn and Teams Together start locations, visibility, Lock Teams in the Allies dialog | [docs/games/warcraft-3/lobby-options.md](games/warcraft-3/lobby-options.md) |
| Server thread: what runs where, joins, locks on archives/cvars/SLK pools, game RNG, `com_server_worker`, ThreadSanitizer recipe | [docs/architecture/threads.md](architecture/threads.md) |
| Reading files out of a Warcraft III: Reforged install: CASC storage, path tables, indices, BLTE | [docs/architecture/casc-reader.md](architecture/casc-reader.md) |
| Asynchronous model and texture loading: `asset-decode` workers, budgeted main-thread GL upload, `r_async_load`, 1.29.2 `Preload`/first-sight measurements | [docs/architecture/async-asset-loading.md](architecture/async-asset-loading.md) |
| Replays: the server-side recorder, a LAN guest's own recording, fog and full-vision views, keyframes, the `.owr` format and seeking | [docs/architecture/replays.md](architecture/replays.md) |
| Tampered hosts and broken replay files: which numbers, sizes and circles the client checks, where, and what it does past a limit | [What a host sends](architecture/network.md#what-a-host-sends) |
| Fog leaks (maphack hardening): every server-to-client channel checked for what a player's fog hides, each leak's issue or decision, how to check a new channel | [docs/architecture/fog-leaks.md](architecture/fog-leaks.md) |
| Code patterns that work well (file-shaped structs, table-driven parsing, pointer-walk parsers) | [docs/code-patterns-that-work.md](code-patterns-that-work.md) |
| Launching UI/model scenes and maps from the command line; `make run` and `make run-map` shortcuts | [docs/rendering-scene-workflow.md](rendering-scene-workflow.md) |
| Release/debug builds, MSAA, GL/GLES backends, GLSL version (`GLSL=120/140/150`), shader dialect tokens, bone palette, video modes | [docs/build-and-renderer-platforms.md](build-and-renderer-platforms.md) |
| Flatpak/Steam Deck packaging, portal-selected Warcraft data, XDG writable state, Steam shortcut integration | [docs/flatpak-steam-deck.md](flatpak-steam-deck.md) |
| macOS (Apple Silicon) build, pinned shared SDL2, LGPL FFmpeg, `.app`/`.dmg`/RecompLauncher `.zip` packaging | [docs/macos-build.md](macos-build.md) |
| Metal on Apple silicon: the GL layer, shader translation, `GL_BACKEND=metal`, `OWW_METAL_DUMP` | [docs/renderer-metal.md](renderer-metal.md) |
| iPad packaging without Xcode project, Makefile-driven SDL2/GLES3 build, bundle/sign/deploy, Documents data import | [packaging/ipad/README.md](https://github.com/saschb2b/open-work-work/blob/dev/packaging/ipad/README.md) |
| Android SDK/emulator, GLES3 shader probe, full WC3 APK, MPQ importer and on-device startup tests | [docs/android.md](android.md) |
| PortMaster (aarch64 Linux handhelds): Debian bullseye cross-compile image, LGPL FFmpeg, `GLIBC_2.30` floor, native gamepad launcher, and release verification | [docs/portmaster.md](portmaster.md) |
| Shared model shader lighting and packed grass uniform contracts | [docs/architecture/model-shader.md](architecture/model-shader.md) |
| Renderer backend: thin pipelines, root struct, GL state cache, MSAA/alpha-key, `r_stats` | [docs/renderer-backend.md](renderer-backend.md) |
| Font fallback: Hangul and Han from MiscUI.txt `[ChatFonts]`, the per-run pick, shared font data | [docs/font-fallback.md](font-fallback.md) |
| Text line breaks: `\n`, `\r`, `\r\n` and `\|n` as retail 1.29.2's text tokenizer reads them, CRLF in map strings | [docs/text-line-breaks.md](text-line-breaks.md) |
| Word wrap: 1.29.2 breaks only at spaces and breaks an over-long word at its overflowing character, which wraps Chinese and Japanese; the retail probe; how a line is cut, and where one in the middle of its box stands | [docs/text-line-breaking.md](text-line-breaking.md) |
| Glyph spacing: 1.29.2 steps a glyph by its ink box, a space by its advance, and kerns pairs; the launcher's own spacing; the retail probe | [docs/text-glyph-spacing.md](text-glyph-spacing.md) |
| `<` and `>` in text: 1.29.2 draws them all, the renderer's one `<Icon,N>` tag, where tooltips' `<ABCD,Field>` references are resolved | [docs/text-angle-brackets.md](text-angle-brackets.md) |
| `\|c` and `\|r` colour codes in text: what counts as a code, a short `\|c` drawn as text | [docs/text-colour-codes.md](text-colour-codes.md) |
| `CS_SKY`, WC3 `SetSkyModel`, camera-relative sky models, sequence-0 animation, cross-game producer gaps | [docs/architecture/skybox-and-cs-sky.md](architecture/skybox-and-cs-sky.md) |
| The launcher every start shows (install, edition, Play, Update, What's New, Settings, Editor) and its install chooser: finding the player's Warcraft III files, folder picker, test hooks | [first-run-setup.md](first-run-setup.md) |
| Copying the game files from another launcher on the local network: `cl_share*`, port 27912, search, consent prompt, transfer, what is copied and checked | [launcher-lan-share.md](launcher-lan-share.md) |
| Usage statistics to Umami (`client/cl_statistics.c`): consent file, page views and events, why the Overview read 0 visitors, the User-Agent and Umami's bot filter, testing without live traffic | [usage-statistics.md](usage-statistics.md) |

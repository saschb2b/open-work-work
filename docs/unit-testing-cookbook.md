# Unit testing cookbook

How to keep in-engine tests independent of their order, then practical command-line recipes for spawning and
inspecting units; the in-game commands require `sv_cheats 1`.
For full command reference see [cheat-commands.md](cheat-commands.md). For scene launch commands
see [rendering-scene-workflow.md](rendering-scene-workflow.md).

## Order-independent tests

The in-engine tests of `build/bin/openwarcraft3-tests` share one game module: `g_edicts`, `level`, `game.constants`,
the record pools, the registries and every `static` cache outlive a test. `reset_test_state` in
`games/warcraft-3/game/tests/t_utils.c` runs before each test and returns that state to the fixture's starting point.
`reset_entities` and `setup_test_world` rebuild the world inside a test but leave trigger registrations in `level`.
When each case registers callbacks with its own `run_test_jass`, give each case a separate `TEST` so the harness
clears the registrations between cases. A second `run_test_jass` closes the first VM, leaving any surviving
registrations pointing at freed script functions. See `t_training_point_order.c` for cases sharing a setup helper.

The build compiles the files in `games/warcraft-3/game/tests/` together as one translation unit. Give even
`static` helpers names specific to their test, such as `CaptureDialogChoices`. Two files that both define
`capture` will fail to compile when their branches meet on `dev`.

test-core (`build/bin/test_openwarcraft3`) links the client files against `test_client_stubs.c`. Its before-each hook,
`test_client_reset` in `games/warcraft-3/tests/test_client_reset.c`, clears what `CL_ClearState` clears in the game
(windows, minimap pings, layout layers and resources, frame history, the map transfer, control groups) and then calls
`test_client_stubs_init()`, which zeroes `cl`, `cls`, `re` and `menu` and installs the stub renderer. A client file
that gains `static` state of its own adds its clear there. A test that draws or hit-tests sets the renderer imports
it reaches itself; the client never checks an `re.*` entry for NULL (`.claude/rules/c-style.md`).

test-menu (`build/bin/test_openwarcraft3_ui`) links the menu library itself. Its before-each hook,
`test_menu_before_each` in `games/warcraft-3/tests/test_menu_fdf.c`, starts every test as a fresh process would:
`reset_ui_state`'s imports, then `M_Shutdown` (no screen, no glue transition, no frames, not initialized), an active
menu, the LAN screen in browser mode, the 1000x750 stretched window and the Reign of Chaos edition. The `menu_*`
console commands outlive `M_Shutdown`, as in the game, where they are registered once per process;
`test_command_imports` registers them (`UI_RegisterMenuCommands`), so a test that runs one does not need an earlier
test's `M_Init` (issue #497). What a screen keeps across visits on purpose, such as the Internet list's sort and
filters, is restored by the test that changes it.

**A test sets every piece of state its assertions depend on**: the weapon, attack and armor type, the constants, the
SLK rows and the upgrade or ability levels it reads. The fixture archive has no `UnitWeapons.slk`, so a unit from
`alloc_test_unit` has no authored attack type; a test that goes through a melee or ranged gate sets
`unit_state->attack1` itself. A test that passes only because an earlier one left a value behind fails as soon as it
runs alone, in another shard (`TEST_SHARD`) or after a new test is added before it. When the leak is global state that
a reset should clear, fix the reset rather than the one test, so every test starts clean.

Run one test alone, then the whole suite reversed and shuffled:

```bash
build/bin/openwarcraft3-tests -data build/tests +dedicated 1 +test 'wc3_spell.thorns_aura_returns_authored_fraction_for_melee_hits'
TEST_ORDER=reverse build/bin/openwarcraft3-tests -data build/tests +dedicated 1 +test '*'
TEST_ORDER=shuffle build/bin/openwarcraft3-tests -data build/tests +dedicated 1 +test '*'
```

`TEST_ORDER` works for every test program and `+test` pattern; a whole reordered run takes as long as a source-order
one (about 45 s single-threaded). A shuffle prints its seed (`=== test order: TEST_ORDER=shuffle:1765112345 ===`); set
`TEST_ORDER=shuffle:<seed>` to repeat that order. With `TEST_SHARD`, each shard takes its tests in source order first
and then reorders them.

When a test fails only in some order, find the test that breaks it with `TEST_ORDER=list:FILE`, which runs only the
tests FILE names, one per line, in that order: put the failing test last and halve the tests that ran before it until
one is left. Two of them suffice to confirm the pair:

```bash
printf '%s\n' wc3_pathfinding.heatmap_cache_miss_different_goal \
  wc3_ai_natives.unsummon_all_loop_unsummons_every_building_and_ends > build/pair.txt
TEST_ORDER=list:build/pair.txt build/bin/openwarcraft3-tests -data build/tests +dedicated 1 +test '*'
```

When no single earlier test is enough, the leak builds up across tests (a cache filled at indices several tests
handed out); find what the failing test reads under `gdb` instead. Every test alone takes about three minutes on 16
cores, at about 0.1 s per process:

```bash
TEST_JUNIT=build/names.xml build/bin/openwarcraft3-tests -data build/tests +dedicated 1 +test '*'
grep -o 'testcase name="[^"]*"' build/names.xml | cut -d'"' -f2 | xargs -P "$(nproc)" -I{} sh -c \
  'build/bin/openwarcraft3-tests -data build/tests +dedicated 1 +test "{}" 2>&1 | grep -q "in 1 test(s) ===$" || echo "FAIL {}"'
```

State that outlived a test and broke another, and where it is reset now:

| State | Broke | Reset |
|---|---|---|
| The HUD frame write list (`hud.c`), NULL until a layout was written | `wc3_game.hud_disabled_button_*` crashed alone | `reset_test_state` |
| The cached Messaging bindings after a dialog test cleared the templates | Run `wc3_chat_dialog.no_other_human_greys_send_to_player`, `wc3_dialog.displaying_choice_suppresses_pending_result_fallback`, then `wc3_chat_dialog.a_pick_sets_enter_target_and_refreshes_the_dialog`. The last test dereferenced a missing popup menu. | Clear `hud.chat` in `reset_test_state` so the first request binds it again. |
| `currentplayer`, GetLocalPlayer's player | `GetLocalPlayer()` blocks ran for the wrong player | `reset_test_state` |
| The pathing map, a 10x10 one from `wc3_pathfinding` | units outside it could not move | `reset_test_state` (no map, as at start) |
| `g_models[]`, filenames cached at indices a `game_test_media.ModelIndex` stub handed out | a later model got another model's sequences | `reset_test_state` (`G_FreeModels`) |
| Which units have regenerated in this frame (`s_regen_clock.c`), by entity number, serial and time | after `wc3_tranquility.timers_read_the_life_as_it_comes`, the Hero of `wc3_paused_hero_regeneration.*` missed 0.1 s | `reset_test_state` (`S_BeginFrameRegen`) |
| `world.info`'s default zoom override | the next camera reset used 1800 instead of 1650 | the test that sets it restores it |
| A staged difficulty transition (`ChangeLevel`) | a later `gameresult_reduce_difficulty` did nothing | `reset_test_state` (`G_TestResetScoreTransition`) |
| The `menu_*` console commands, registered by the first test that called `M_Init` | 53 of test-menu's 191 tests failed alone, `menu_fdf.options_video_mode_*` among them (issue #497) | `test_command_imports` (`UI_RegisterMenuCommands`) |
| The menu's own state: `M_SetActive`, a glue transition left running, `M_Init` with no screen | `M_MouseEvent` and `M_Refresh` ignored a later test's clicks and ticks | test-menu's `test_menu_before_each` (`M_Shutdown`) |
| The fixture's edition (`test_fs_expansion`), the window, `lan.mode` after a skirmish | campaign titles of The Frozen Throne; a refused skirmish entry looked accepted | `test_menu_before_each` |
| The Internet list's sort and filters, kept across visits as in the game | the room it expected first came later | the test that changes them restores them |
| A queued `menu_main` or `menu_disconnected` command | ran inside a later client test's key event | the client test that sends keys drops what is queued |
| The client canvas (window size and policy) | pixel hit tests missed the HUD | the client tests that click resolve their own |
| `gamepad_unready_reset`, spent by an earlier frame that was not ready | the release frame was skipped | the test that needs it sets it |
| The selected rejoin (`cl_rejoin` in `cl_rejoin.c`), set by `CL_ParseRejoin` in `client_rejoin.svc_rejoin_is_kept_with_host_and_map` | in every reverse run, `client_session.connection_reply_restarts_sequenced_netchan`'s `client_connect` downloaded `FF.w3x` instead of sending `new` (issue #1797) | the test that parses it ends with `CL_RejoinSelect(NULL)` |
| A 2.5 s minimap ping from `net.minimap_ping_packet_reaches_generic_client_state` | the loading-minimap test drew it through a NULL `re.WorldToMinimap` and crashed | test-core's `test_client_reset` (`CL_ClearMinimap`) |
| Layout layers and open client windows | layout draws called renderer imports the next test never set; console hit tests and `net.screen_layout_draws_client_windows` miscounted | test-core's `test_client_reset` |
| Decoded frames in `cl_layout.c` | In reverse order, `edit_art_ignores_selection_colour` found a text child from the wrapped text test after its layer was freed | `SCR_Clear(NULL)` in `test_client_reset` after the stub canvas is ready |
| `cl.selection`, read as the "unchanged" value before `test_client_stubs_init()` zeroed it | `net.set_selection_rejects_*` compared against a stale count | the tests set a selection after the reset and assert what the message leaves |
| Maps saved into the editor's home folder (test-play's `Maps\Test\TFT.w3x`), listed once a test mounted that folder with `FS_AddUserMapsDirectory` | File > Open listed two maps for `tft.w3x` in `editor.saves_an_unchanged_map_byte_for_byte` (issue #454) | `TE_Fresh` in `test_editor.c`, before each test of `test_commands`: an empty `editor-home` |
| `ed_recent.c`'s `seta ed_recent_N` lines, queued by a test that calls `ex.Init` and `Ed_SaveAs` without the host's loop | they ran in the next test's first frame, over the recent maps `editor.recent_maps_*` had cleared | `TE_Fresh`: `Cbuf_Clear` |

**JASS fixture declarations.** `run_test_jass`, `run_test_jass_error` and `run_test_jass_reforged` check map names
before evaluating global initializers or calling `main`. A message such as
`war3map.j:2 UNDECLARED_IDENTIFIER EVENT_NOT_DECLARED_ANYWHERE` points into the test's script, including code
that never runs. Check spelling and declaration order first. Add missing Warcraft declarations to
`games/warcraft-3/tests/resources-src/Scripts/common.j` using the matching values from `common.j`. A missing
event constant used to pass null to the registration and make a negative assertion pass for the wrong reason.

`JASS_MODE_CHECK_NAMES` reuses the editor's identifier checks with the globals and functions in the fixture VM,
including the optional Reforged additions. Direct calls can also name a native registered by the host, as in
`VM_EvalCall`. A `function Name` reference needs a script declaration. Runtime argument checks still run in the VM.
Ordinary map loading keeps its existing mode. Run `python3 tools/oww.py test wc3-engine 'wc3_jass_identifiers.*'`
to check the harness.

## Commands and editor tests

`python3 tools/oww.py test commands` runs four processes inside one runner. Each writes a separate
`test-commands-N.xml`. Pass a pattern for a single focused run. Setting `TEST_ORDER` or `TEST_SHARD` explicitly
keeps the single-process diagnostic path. Use `TEST_ORDER=source` to run the entire suite sequentially.
`TEST_SLOW_MS=100` reports individual cases taking at least 100 ms in the full log.

`games/warcraft-3/commands.mk` compiles the suite into separate objects with header dependencies. The linker
reads the ordered object list from `link.rsp` so removing a wildcard source also relinks. A missing dependency
file rebuilds its object. The recipe uses `ccache` when installed. Set `CCACHE=` to measure without it.

Only test copies of the editor and launcher frame loops and their input and skin code use
`tests/test_ui_clock.h`. A frame delay advances the clock by the requested milliseconds. The renderer,
events, frame limits and elapsed-time logic still run. Worker threads use real timers, so a frame budget is
microseconds of real time: a step that waits for a worker (the update check reading `update.json`) must wait for
the thread, not count frames. `LT_EndFrame` sleeps 1 ms of real time on each frame while the update check runs and
leaves those frames out of `LT_MAX_FRAMES`; counting them made Windows CI time out while a slow thread was still
reading (issue #1271; a 100 ms delay in the thread reproduces it). Keep scratch paths
process-local and restore mounted archives and settings that affect later tests. Running the suite in reverse
exposed a mounted installer archive, a cursor override and a theme change that leaked into later cases.

## Tests on real UDP sockets

Several copies of one test program run at once: worktrees, CI shards, `make -j`, agents. A test that binds a fixed
port shares it with every other copy; one copy's bind fails, or its datagrams reach another copy's server, and tests
fail at random (issue #503). `test_server_net.c` therefore never binds a fixed port: `bind_server_socket()` opens the
server on a port the kernel hands out and returns it, and `use_free_game_port()` only sets `game_port` to one for a
test whose server opens its socket itself (`SV_StartLobby`). Send to the port they return. A fixed port in a
`netadr_t` that nothing binds (a client the test makes up) is fine.

Check such a test with many copies at once, in one network namespace so they compete for ports, then each in a
namespace of its own (`unshare -rn sh -c 'ip link set lo up; exec build/bin/test_server_net'`) so only timing differs:

```bash
for i in $(seq 16); do TEST_ORDER=shuffle:$i build/bin/test_server_net > build/udp-$i.log 2>&1 & done; wait
grep -l 'test(s) ===$' build/udp-*.log | wc -l   # 16 when every copy passed
```

## Warcraft III

WC3 units use FOURCC rawcodes (four ASCII characters). The `give unit` command uses the full
CreateUnit lifecycle; `debugspawn` uses the simpler `SP_SpawnAtLocation`.

### Human

```bash
# Basic human army
openwarcraft3 -data 'data/Warcraft III' +set sv_cheats 1 \
  +map 'Maps/(2)Rivercross.w3m' \
  +give unit hfoo +give unit hfoo +give unit hkni +give unit hrif

# Paladin hero with Holy Light and Divine Shield
openwarcraft3 -data 'data/Warcraft III' +set sv_cheats 1 \
  +map 'Maps/(2)Rivercross.w3m' \
  +give unit Hpal AHhb AHds

# Archmage with Blizzard and Water Elemental
openwarcraft3 -data 'data/Warcraft III' +set sv_cheats 1 \
  +map 'Maps/(2)Rivercross.w3m' \
  +give unit Hamg AHbz AHwe

# Mountain King with Thunder Clap and Storm Bolt
openwarcraft3 -data 'data/Warcraft III' +set sv_cheats 1 \
  +map 'Maps/(2)Rivercross.w3m' \
  +give unit Hmkg AHtb AHtc
```

Human units:

| Unit              | Rawcode | Notes             |
|-------------------|---------|-------------------|
| Peasant           | `hpea`  |                   |
| Footman           | `hfoo`  |                   |
| Rifleman          | `hrif`  |                   |
| Knight            | `hkni`  |                   |
| Priest            | `hmpr`  |                   |
| Sorceress         | `hsor`  |                   |
| Mortar Team       | `hmtm`  |                   |
| Siege Engine      | `hmtt`  |                   |
| Gryphon Rider     | `hgry`  |                   |
| Dragonhawk Rider  | `hdhw`  | TFT               |
| Spell Breaker     | `hspt`  | TFT               |
| Paladin           | `Hpal`  | Hero              |
| Archmage          | `Hamg`  | Hero              |
| Mountain King     | `Hmkg`  | Hero              |
| Blood Mage        | `Hblm`  | Hero, TFT         |

Human hero abilities:

| Ability           | Rawcode | Hero        |
|-------------------|---------|-------------|
| Holy Light        | `AHhb`  | Paladin     |
| Divine Shield     | `AHds`  | Paladin     |
| Devotion Aura     | `AHad`  | Paladin     |
| Resurrection      | `AHre`  | Paladin     |
| Blizzard          | `AHbz`  | Archmage    |
| Summon Water Elem.| `AHwe`  | Archmage    |
| Brilliance Aura   | `AHab`  | Archmage    |
| Mass Teleport     | `AHmt`  | Archmage    |
| Storm Bolt        | `AHtb`  | Mountain King |
| Thunder Clap      | `AHtc`  | Mountain King |
| Bash              | `AHbh`  | Mountain King |
| Avatar            | `AHav`  | Mountain King |
| Flame Strike      | `AHfs`  | Blood Mage  |
| Banish            | `AHbn`  | Blood Mage  |
| Siphon Mana       | `AHdr`  | Blood Mage  |
| Phoenix           | `AHpx`  | Blood Mage  |

### Orc

```bash
# Orc ground army
openwarcraft3 -data 'data/Warcraft III' +set sv_cheats 1 \
  +map 'Maps/(2)Rivercross.w3m' \
  +give unit ogru +give unit ogru +give unit orai +give unit otau

# Blademaster with Wind Walk and Critical Strike
openwarcraft3 -data 'data/Warcraft III' +set sv_cheats 1 \
  +map 'Maps/(2)Rivercross.w3m' \
  +give unit Obla AOwk AOcr

# Far Seer with Chain Lightning
openwarcraft3 -data 'data/Warcraft III' +set sv_cheats 1 \
  +map 'Maps/(2)Rivercross.w3m' \
  +give unit Ofar AOcl
```

Orc units:

| Unit              | Rawcode | Notes             |
|-------------------|---------|-------------------|
| Peon              | `opeo`  |                   |
| Grunt             | `ogru`  |                   |
| Raider            | `orai`  |                   |
| Tauren            | `otau`  |                   |
| Headhunter        | `ohun`  |                   |
| Shaman            | `oshm`  |                   |
| Witch Doctor      | `odoc`  |                   |
| Kodo Beast        | `okod`  |                   |
| Wind Rider        | `owyv`  |                   |
| Batrider          | `otbr`  | TFT               |
| Spirit Walker     | `ospw`  | TFT               |
| Blademaster       | `Obla`  | Hero              |
| Far Seer          | `Ofar`  | Hero              |
| Tauren Chieftain  | `Otch`  | Hero              |
| Shadow Hunter     | `Oshd`  | Hero, TFT         |

Orc hero abilities:

| Ability           | Rawcode | Hero             |
|-------------------|---------|------------------|
| Wind Walk         | `AOwk`  | Blademaster      |
| Mirror Image      | `AOmi`  | Blademaster      |
| Critical Strike   | `AOcr`  | Blademaster      |
| Bladestorm        | `AObd`  | Blademaster      |
| Chain Lightning   | `AOcl`  | Far Seer         |
| Far Sight         | `AOfs`  | Far Seer         |
| Feral Spirit      | `AOsf`  | Far Seer         |
| Earthquake        | `AOeq`  | Far Seer         |
| Shockwave         | `AOsh`  | Tauren Chieftain |
| War Stomp         | `AOws`  | Tauren Chieftain |
| Endurance Aura    | `AOae`  | Tauren Chieftain |
| Reincarnation     | `AOre`  | Tauren Chieftain |

### Undead

```bash
# Undead army
openwarcraft3 -data 'data/Warcraft III' +set sv_cheats 1 \
  +map 'Maps/(2)Rivercross.w3m' \
  +give unit ugho +give unit ugho +give unit uabo +give unit uban

# Death Knight with Death Coil and Unholy Aura
openwarcraft3 -data 'data/Warcraft III' +set sv_cheats 1 \
  +map 'Maps/(2)Rivercross.w3m' \
  +give unit Udea AUdc AUau

# Lich with Frost Nova and Dark Ritual
openwarcraft3 -data 'data/Warcraft III' +set sv_cheats 1 \
  +map 'Maps/(2)Rivercross.w3m' \
  +give unit Ulic AUfn AUdr
```

Undead units:

| Unit              | Rawcode | Notes             |
|-------------------|---------|-------------------|
| Acolyte           | `uaco`  |                   |
| Ghoul             | `ugho`  |                   |
| Crypt Fiend       | `ucry`  |                   |
| Gargoyle          | `ugar`  |                   |
| Abomination       | `uabo`  |                   |
| Banshee           | `uban`  |                   |
| Necromancer       | `unec`  |                   |
| Meat Wagon        | `umtw`  |                   |
| Frost Wyrm        | `ufro`  |                   |
| Obsidian Statue   | `uobs`  | TFT               |
| Destroyer         | `ubsp`  | TFT               |
| Death Knight      | `Udea`  | Hero              |
| Lich              | `Ulic`  | Hero              |
| Dreadlord         | `Udre`  | Hero              |
| Crypt Lord        | `Ucry`  | Hero, TFT         |

Undead hero abilities:

| Ability           | Rawcode | Hero         |
|-------------------|---------|--------------|
| Death Coil        | `AUdc`  | Death Knight |
| Death Pact        | `AUdp`  | Death Knight |
| Unholy Aura       | `AUau`  | Death Knight |
| Animate Dead      | `AUan`  | Death Knight |
| Frost Nova        | `AUfn`  | Lich         |
| Frost Armor       | `AUfa`  | Lich         |
| Dark Ritual       | `AUdr`  | Lich         |
| Death and Decay   | `AUdd`  | Lich         |
| Carrion Swarm     | `AUcs`  | Dreadlord    |
| Sleep             | `AUsl`  | Dreadlord    |
| Vampiric Aura     | `AUav`  | Dreadlord    |
| Inferno           | `AUin`  | Dreadlord    |

### Night Elf

```bash
# Night Elf army
openwarcraft3 -data 'data/Warcraft III' +set sv_cheats 1 \
  +map 'Maps/(2)Rivercross.w3m' \
  +give unit earc +give unit earc +give unit edot +give unit edob

# Keeper of the Grove with Entangling Roots and Force of Nature
openwarcraft3 -data 'data/Warcraft III' +set sv_cheats 1 \
  +map 'Maps/(2)Rivercross.w3m' \
  +give unit Ekee AEer AEfn

# Demon Hunter with Mana Burn and Evasion
openwarcraft3 -data 'data/Warcraft III' +set sv_cheats 1 \
  +map 'Maps/(2)Rivercross.w3m' \
  +give unit Edem AEmb AEev
```

Night Elf units:

| Unit              | Rawcode | Notes             |
|-------------------|---------|-------------------|
| Wisp              | `ewsp`  |                   |
| Archer            | `earc`  |                   |
| Huntress          | `esen`  |                   |
| Dryad             | `edry`  |                   |
| Druid of the Claw | `edoc`  |                   |
| Druid of the Talon| `edot`  |                   |
| Mountain Giant    | `emtg`  |                   |
| Hippogryph        | `ehip`  |                   |
| Chimera           | `echm`  |                   |
| Faerie Dragon     | `efdr`  | TFT               |
| Demon Hunter      | `Edem`  | Hero              |
| Keeper of Grove   | `Ekee`  | Hero              |
| Priestess of Moon | `Emoo`  | Hero              |
| Warden            | `Ewar`  | Hero, TFT         |

Night Elf hero abilities:

| Ability             | Rawcode | Hero              |
|---------------------|---------|-------------------|
| Mana Burn           | `AEmb`  | Demon Hunter      |
| Immolation          | `AEim`  | Demon Hunter      |
| Evasion             | `AEev`  | Demon Hunter      |
| Metamorphosis       | `AEme`  | Demon Hunter      |
| Entangling Roots    | `AEer`  | Keeper of Grove   |
| Force of Nature     | `AEfn`  | Keeper of Grove   |
| Thorns Aura         | `AEah`  | Keeper of Grove   |
| Tranquility         | `AEtq`  | Keeper of Grove   |
| Scout               | `AEst`  | Priestess of Moon |
| Searing Arrows      | `AHfa`  | Priestess of Moon |
| Trueshot Aura       | `AEar`  | Priestess of Moon |
| Starfall            | `AEsf`  | Priestess of Moon |
| Fan of Knives       | `AEfk`  | Warden            |
| Blink               | `AEbl`  | Warden            |
| Shadow Strike       | `AEsh`  | Warden            |
| Vengeance           | `AEsv`  | Warden            |

### Giving abilities to existing units

Select a unit first (click it in-game or use `hero select`), then:

```
give ability AHhb          # learn Holy Light on the selected unit
give ability AOwk          # learn Wind Walk on the selected unit
give ability AInv          # grant an inventory to a non-hero unit
```

### Spawning with abilities in one command

Trailing four-character arguments after the rawcode (and optional coordinates) are learned as abilities:

```
give unit Hpal AHhb AHds AHad           # Paladin with 3 abilities
give unit Hpal 128 128 AHhb AHds        # at position (128, 128) with 2 abilities
give unit Obla AOwk AOcr AOmi AObd      # Blademaster with full skill set
```

### WC3 headless screenshots

```bash
# Spawn human army and screenshot
openwarcraft3 -data 'data/Warcraft III' +set sv_cheats 1 \
  +map 'Maps/(2)Rivercross.w3m' \
  +give unit hfoo +give unit hkni +give unit Hpal AHhb \
  +vid_hidden 1 +screenshot 10 +com_frame_limit 20

# Use debugspawn for lower-level entity testing
openwarcraft3 -data 'data/Warcraft III' +set sv_cheats 1 \
  +map 'Maps/(2)Rivercross.w3m' \
  +debugspawn hfoo +vid_hidden 1 +screenshot 10 +com_frame_limit 20
```

## Combined workflows

### Verify a unit renders correctly

```bash
# 1. Spawn unit headless and capture
openwarcraft3 -data 'data/Warcraft III' +set sv_cheats 1 \
  +map 'Maps/(2)Rivercross.w3m' \
  +give unit hkni +vid_hidden 1 +screenshot 10 +com_frame_limit 20

# 2. Check the output
ls screenshots/
open screenshots/shot0000.png
```

### Test god mode and kill

```bash
# WC3: spawn hero, grant abilities, toggle god, test kill
openwarcraft3 -data 'data/Warcraft III' +set sv_cheats 1 \
  +map 'Maps/(2)Rivercross.w3m' \
  +give unit Hpal AHhb +god
```

### Multi-race battle scene

```bash
# WC3: spawn human vs orc on a melee map
openwarcraft3 -data 'data/Warcraft III' +set sv_cheats 1 \
  +map 'Maps/(2)Rivercross.w3m' \
  +give unit hfoo +give unit hkni +give unit Hpal AHhb \
  +give unit ogru 200 200 +give unit orai 210 200
```

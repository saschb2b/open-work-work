# Diagnostic Tools

## EOS Internet acceptance

`make EOS=1 test-eos-service` runs offline SDK session regressions. The
EOS-enabled test executable also provides the explicit `+online_acceptance`
command for bounded live publication, paired packet transport, forced-relay
and host-crash cleanup checks. It is never invoked by ordinary test runs.
See [EOS acceptance and gameplay release gate](architecture/epic-online-services.md#bounded-live-adapter-checks)
for commands, required separate guest identities and remaining gameplay checks.

## Warcraft III Campaign Map Audit

Use `make audit-wc3-maps` to run every shipped RoC/TFT campaign map for a
bounded headless frame budget and produce per-map JSON, Markdown, and raw logs.
Use `make test-wc3-map-audit` for the retail-data-independent tool tests. See
[Warcraft III Campaign Map Audit](games/warcraft-3/map-audit.md) for focused
runs, longer frame budgets, report semantics, and the GitHub issue command.
Loose custom maps are not in that enumerator; see
[DotA Custom-Map Playability](games/warcraft-3/dota-map-playability.md).

Use `make audit-wc3-hero-saveload` to walk the player Hero on every campaign
map, save, load, and compare origin/abilities/inventory. Parser tests are
`make test-wc3-hero-saveload-audit`. See
[Hero walk / save / load](games/warcraft-3/save-load.md#hero-walk-save-load).

## Ability brief (ability_audit)

Poll one Warcraft III ability from the installed MPQs without parsing SLK by
hand. This is the first command when implementing or finishing an ability.
See [Mechanical Workflow](games/warcraft-3/ability-implementation.md#mechanical-workflow).

```sh
make build/bin/ability_audit
build/bin/ability_audit -data 'data/Warcraft III' -raw Aams
```

`-raw ID` prints a ROC section then a TFT section: `id`/`code`, TFT class and
parent, per-level targs/cost/range/duration/DataA–I/BuffID, Name/Ubertip,
each BuffID token's Buffubertip, and other rows that share `code=`. Data cells
that store a unit or ability fourcc (`ncgb`, `ANin`) print as fourcc, not `0`.

- `-roc` / `-tft` restrict to one overlay. `-roc` must be used to see ROC
  AbilityData; a plain `-data` walk would otherwise let War3x.mpq win.
- `-all` still lists abilities. `-raw` is the implementation brief.

Do not write a new SLK walker for this. `ability_audit` uses the same DDX
schema as `g_metadata.c`.

## Retail data

`tools/oww.py data` reads any retail file the way the engine loads it, from the data folder `oww.py doctor` names
(`$WC3DATA` or `.wc3data`; never written). It walks the archives in `common/common.c`'s order: every `.mpq` below the
data folder, sorted by file name and searched last-mounted first (War3xLocal, War3x, War3Patch, War3Local, War3,
then the movie and other archives), each filtered as `FS_ArchiveFileVisible` filters it. `--roc` hides the `War3x`
archives (all but War3xLocal's fonts) and War3Local's `Scripts\*.ai`, as `fs_expansion 0` does; a `.blp` the edition
hides still loads; loose files of `games/warcraft-3/share` and the data folder come last. `--map MAP` searches a map
first, as the game mounts it over the archives (a path on disk, below the data folder, or inside an archive such as
`Maps\Campaign\Human01.w3m`).

```bash
tools/oww.py data cat 'Units\UnitData.slk'            # the file; "Units\UnitData.slk: War3x.mpq, 309954 bytes" on stderr
tools/oww.py data cat 'Units\UnitData.slk' --all --roc  # every archive holding it: which is read, which hidden
tools/oww.py data cat war3map.j --map 'Maps/(4)LostTemple.w3m' -o build/lt.j
tools/oww.py data ls Units                            # subfolders, then files with the archive that wins
tools/oww.py data find 'BTNFootman*'                  # a glob without a slash matches file names
tools/oww.py data grep Color 'UI\MiscData.txt'        # one line per hit in the copy the engine reads
tools/oww.py data slk UnitBalance hfoo HP goldcost Name  # an SLK row and its section of the profile .txt files
tools/oww.py data str GAMEOVER_VICTORY_MSG             # FDF StringLists and KEY= tables below UI\
tools/oww.py data str TRIGSTR_009 --map 'Maps\Campaign\Human01.w3m'
tools/oww.py data img 'Environment\Sky\DalaranSky\DalaranSky.blp'  # PNG in build/shots/data/, path printed
```

- `slk TABLE` takes a table name (`UnitData`: the listed `UnitData.slk` nearest the root, so `Units\UnitBalance.slk`
  wins over `Custom_V1\Units\UnitBalance.slk`) or a path. It reads the row as `games/warcraft-3/sheet/sheet.c` does
  (row 1 names the columns, column 1 the row; a repeated row only fills the columns the first lacks), then the row
  id's section in the profile files in `FindConfigValue`'s order, read from `config_files[]` and `profile_files[]` of
  `games/warcraft-3/game/core/g_metadata.c`. The first file whose section has a key wins, and in a section the last
  assignment wins. A map's object data (`war3map.w3u` and kin), which the game reads before both, is not applied.
- `str KEY` shows every definition below `UI\` (each FDF `StringList` and `KEY=value` tables such as
  `WorldEditStrings.txt`), since the screen asking decides which file it loaded; `TRIGSTR_n` or `n` reads the map's
  `war3map.wts`.
- `img` decodes through `build/bin/blp2jpg -o out.png`, which reads BLP1 JPEG with the engine's band order
  (`STBI_WARCRAFT3_BLP_JPEG_RGBA_BANDS`, as `renderer/r_blp1.c`), BLP1 paletted, BLP2 and TGA. It used to refuse BLP1
  JPEG and wrote JPEG on macOS only.
- Output past 200 lines goes whole to `build/logs/data-<command>.log`; a file or row not found exits 1 with the
  archives searched.

## MPQ Inspection (mpqtool)

- To read retail data as the game does, use [`tools/oww.py data`](#retail-data); `mpqtool` works on one archive.
- When investigating Warcraft III assets, prefer using the local CLI utility `build/bin/mpqtool` instead of guessing file paths.
- Use `ls` mode to browse archive structure incrementally:
	- `build/bin/mpqtool -mpq <path-to-mpq> ls`
	- `build/bin/mpqtool -mpq <path-to-mpq> ls <subdir>`
- Use `cat` mode to dump file contents to stdout:
	- `build/bin/mpqtool -mpq <path-to-mpq> cat <archive-file>`
	- Example with redirect: `build/bin/mpqtool -mpq <path-to-mpq> cat Scripts/war3map.j > /tmp/war3map.j`
- Normalize slashes as needed; both `\` and `/` are accepted.
- Default to this tool whenever you need to discover MPQ contents, inspect text assets, or extract raw file bytes for analysis.

## MDX Inspection (mdxtool)

- Use `build/bin/mdxtool` to validate MDX assets and detect data problems before debugging render code.
- CLI synopsis:
	- `build/bin/mdxtool -mpq <path-to-mpq> -model <archive-model-path> [--anim <sequence>] [--use-model-camera] [--front-ortho] [--info] [--dump-all] [--once]`
- Viewer mode (opens window):
	- `build/bin/mdxtool -mpq <path-to-mpq> -model <archive-model-path>`
- Front-ortho viewer (flat UI layers):
	- `build/bin/mdxtool -mpq <path-to-mpq> -model <archive-model-path> --front-ortho`
- Info mode (no window, stdout only):
	- `build/bin/mdxtool -mpq <path-to-mpq> -model <archive-model-path> --info`

Common flags:
- `--anim <sequence>`: render or inspect a specific sequence by name.
- `--use-model-camera`: prefer the first embedded MDX camera when present.
- `--front-ortho`: use a front-facing orthographic preview camera for flat UI models.
- `--info`: print model metadata and chunk counts without opening a window.
- `--dump-all`: print loaded model details including nodes, bones, geosets, materials, and cameras.
- `--once`: render one frame and exit; useful for scripted diagnostics.
- `--sprite <x> <y>`: use the production UI sprite path at the specified top-origin UI hotspot.
- `--size <width> <height>`: choose the framebuffer dimensions.
- `--background <archive-image>`: composite a background before the sprite; uncompressed TGA supports captured framebuffers.
- `--frame <ms> -o <output.png>`: sample animation time relative to the selected interval and save a clean frame.

For retail cursor comparisons, `tools/frida/compare_wc3_cursor_capture.py` packs an
extracted MDX and supplied textures with a captured background, invokes the sprite
path, and compares RGB components. See [cursor framebuffer evidence](games/warcraft-3/cursor-rendering.md#engine-clock-and-framebuffer-corrections)
for capture instructions, pixel-center conversion and precision controls.


When to use `--info`:
- Confirm the model exists and loads from MPQ path.
- Check whether a model has cameras (`CAMS`), sequences (`SEQS`), textures (`TEXS`), pivots (`PIVT`).
- Check optional systems that often explain missing visuals: lights (`LITE`), particle emitters (`PRE2`), attachments (`ATCH`), helpers (`HELP`), bones (`BONE`), collision shapes (`CLID`), geosets (`GEOS`), geoset anims (`GEOA`).

Agent guidance:
- Prefer `--info` first for existence, chunk counts, and camera availability.
- Use `--dump-all --once` when chunk summaries are not enough.
- Use `--front-ortho` for glue sprites, panel layers, logos, and other flat UI-facing models.
- Use `--use-model-camera` only when the model actually contains a useful embedded camera.

## MDX Animation Reference (WarsmashModEngine)

The `data/WarsmashModEngine/` directory contains a Java port of the mdx-m3-viewer used as reference for MDX animation behaviour. Key differences from the C implementation:

- **Keyframe wrapping** (`SdSequence.getValue` in `AnimatedObject.java`): when the animation frame exceeds the last keyframe within the sequence interval, the game interpolates from the last keyframe's value back toward the first keyframe's value — it does NOT clamp to the last pose.
- **Per-sequence keyframe filtering**: Warsmash builds a separate filtered keyframe list for each sequence at load time (`SdSequence` constructor), selecting keyframes with `start <= frame <= end` (inclusive). Our code filters at evaluation time with exclusive upper bound.

When investigating animation crop/truncation bugs, the relevant source files are:
- `data/WarsmashModEngine/.../mdx/AnimatedObject.java`
- `data/WarsmashModEngine/.../mdx/SdSequence.java`
- `data/WarsmashModEngine/.../mdx/Sd.java`
- `data/WarsmashModEngine/.../mdx/MdxComplexInstance.java` (updateAnimations method)

## Print values without editing code

`tools/oww.py trace` prints values at source lines of a test or a game run under gdb, against the debug build: no
temporary `fprintf`, no rebuild, nothing to remove afterwards. It runs what `tools/oww.py test SUITE PATTERN` runs
(`game` runs the game hidden and bounded, as `shot` does) and answers with one line per hit, the test summary or the
exit code, and a crash's backtrace; gdb's whole output is in `build/logs/trace-SUITE.log` (`tools/oww_trace.py`).

```sh
# printf-style: a FORMAT (it holds a %) and its expressions; the 10 first hits of each location (--max N)
tools/oww.py trace wc3-engine 'wc3_save.*' --at games/warcraft-3/game/session/g_save.c:1592 'sum=%#x' footer.checksum
# any type, structs too: EXPR=value per expression; `LOC if COND` filters; --bt adds a backtrace per hit
tools/oww.py trace wc3-engine 'wc3_save.*' --at 'g_save.c:1590 if payload < 100000' size payload --bt
# backtrace, arguments and locals at a location's first hit
tools/oww.py trace wc3-engine 'wc3_save.*' --break games/warcraft-3/game/session/g_save.c:1586
# each change of a value and the line that made it; set where --watch-from is first reached (default main)
tools/oww.py trace wc3-engine 'wc3_save.sacrifice*' --watch level.time --max 3
# a hidden game run of N frames
tools/oww.py trace game 'Maps/(4)LostTemple.w3m' --frames 300 --at G_RunFrame level.time --max 3
```

- A location is anything gdb's `break` takes: `path:line` (a path with a folder is checked before the build),
  `file.c:line`, a function name. A line's probe runs **before** that line does.
- A location gdb does not know when the run starts stays pending until its library loads; one that never ran is
  answered `never hit`, with the line's text so a stale line number shows.
- gdb is required: Linux, and MSYS2's `mingw-w64-x86_64-gdb` on Windows. lldb (macOS) is not supported; trace on
  Linux there.
- Attaching to a game that is already running is the [stutter](#stutter-in-a-running-game-windows-gdb) recipe.

## Scripted play

Play a map in a hidden window and steer it from outside: `com_cmdfile` runs the file's lines once and deletes it
([runtime.md](architecture/runtime.md)), so write a line, wait until the file is gone, read the log. For clicks, keys,
cheats and shots in a fixed order, `tools/oww.py shot START --do "..."` does all of it
([input scripts](running-the-game.md#input-scripts)); the commands below are for asking the game questions.

```sh
OWW_UI_TEST=1 build/bin/openwarcraft3 -data "$(cat .wc3data)" -tft +set vid_hidden 1 +set cl_camera_edge_scroll 0 \
  +set sv_cheats 1 +set com_cmdfile "$PWD/build/play/cmd" +map 'Maps/(4)LostTemple.w3m' +com_frame_limit 200000
echo 'units hfoo' > build/play/cmd      # UNIT <entity> <rawcode> player=<n> x= y= hp=<life>/<max>, then UNITS <count>
```

| Command | Does |
|---|---|
| `units [rawcode]` | Lists living units (cheat): the entity numbers the other commands take |
| `players` | Prints every map player's gold, lumber and food as `PLAYER <n> gold= lumber= food=<used>/<cap>` (cheat): bounty, costs and refunds in a scripted run |
| `status` | `STATUS map= t= player= ui=game\|cinematic control= paused= result= score= observer=`, then `DIALOG <dialog> <button> <text>` per button of each script dialog you see (cheat); answers on the score screen too |
| `roster [own\|friend\|neutral\|enemy]`, `roster destructable <rawcode>...` | `ROSTER <entity> <rawcode> player= rel= kind= x= y= hidden= inv= life= [items=]` per living unit or destructable, then `ROSTER_END <count>` (cheat; the lines go to stderr) |
| `fog on\|off`, `god all on\|off` | See the whole map; make every unit you own invulnerable (cheats) |
| `select <entity>` | Selects one of your units |
| `smartpoint <x> <y>`, `smart <entity>` | Right-click on the ground or on a unit |
| `button <rawcode>` | Presses a command button of the selection: train, buy, cast |
| `give gold\|lumber <n>`, `give unit <rawcode> [x y]`, `give item <rawcode>` | Cheats; `give item` goes to the selected unit |
| `jass <function>` | Runs a map's zero-argument JASS function (cheat) |
| `camera selected`, `camera move <x> <y>` | Moves the view before a `screenshot` |
| `click_at <x> <y>` | Clicks window pixels, e.g. a map's dialog buttons (needs `OWW_UI_TEST=1`) |
| `mouse_at <x> <y>` | Moves the pointer to window pixels without a click, e.g. to aim a spell's preview (needs `OWW_UI_TEST=1`) |
| `key_press <key> <1\|0>` | Presses (1) or lets go (0) of a letter or digit key through the real key path: hotkeys, Quick Cast's release (needs `OWW_UI_TEST=1`) |
| `peers` | What the server showed this client of other players' screens ([Ally Plans](games/warcraft-3/ally-plans.md)): `PEERS frames= reports= own=<on>,<x>,<y> pointers= ghosts= marks=` counts the frames that had any and the reports of its own pointer, then a `PEER`, `PEER_GHOST` or `PEER_MARK` line per record of the newest (to stderr; needs `OWW_UI_TEST=1`) |

A plain `+map` keeps every user slot of the map as a human player, so a map that removes the units of empty slots
keeps them all. To start as the single-player Custom Game screen does, run its lobby commands
([network.md](architecture/network.md)) from an `+exec` file: `lobby_start_local "<map>"`, `lobby_config 2 <slots>
"<name>"`, one `lobby_slot` per slot (type 1 for yours, 2 for computers, 0 for open slots, which close), then `map
"<map>"`.

## Map editor scripted control

| Tool | What it answers |
|---|---|
| `-editor <map> +set vid_hidden 1 +set com_cmdfile <file>` with `ed_click`, `ed_key`, `ed_type`, `ed_paste`, `ed_stroke`, `ed_point`, `ed_camera` and `ed_state` | Drives the editor's real GUI headless: clicks, keys, typing, pasting a file, strokes and points in world units; `ed_state` prints the map, its changed flag, the palette and brush, the dialog, the pointer's ground point, the counts and the history on one log line. Commands and an example: [editor](editor/scripted-control.md) |

## UI Diagnostics

- [Retail WC3 button particles](games/warcraft-3/ui-button-particles.md): autocast/quest skin keys, MDX emitter definitions, demo DLL sprite call sites, and PRE2 count limitations.

- Use `mdxtool --info` first when a UI model itself may be missing or malformed.
- For startup-menu diagnostics, invoke a concrete menu command directly with `+`. Do not add router-style paths, a generic `ui` console command, or startup cvars for menu routing. Register concrete commands such as `menu_credits` or `menu_options`. Examples:
	- `build/bin/openwarcraft3 -data data/Warcraft\ III +menu_main +com_frame_limit 1`
	- `build/bin/openwarcraft3 -data data/Warcraft\ III +menu_single_player_campaign +screenshot 5 +com_frame_limit 10``

## Stutter in a running game (Windows, gdb)

Units that hitch every second or so while the FPS line stays high and the music plays on mean long game ticks on the
`server-frame` thread: a tick over 100 ms makes the next snapshot late. Attach MSYS2's gdb to the running game; it
never needs a restart, and `detach` leaves it playing.

- **Tick times:** a non-stopping breakpoint at the end of the server worker's frame in `common/main.c` (after
  `SV_FrameWorker`) whose Python `stop()` reads `server_worker.last_ms`, writes the values over 2 ms and returns
  `False`. Most calls take under 1 ms; the 10 Hz game tick is the spike.
- **Where the time goes:** a Python loop that arms `threading.Timer(0.12, lambda: gdb.post_event(lambda:
  gdb.execute("interrupt")))`, runs `continue`, then switches to the thread named `server-frame` and writes
  `gdb.newest_frame()`'s chain. A few hundred samples are enough; count the deepest game function per sample.
- Run either with `/c/msys64/mingw64/bin/gdb.exe -batch -nx -p <pid> -x script.gdb`, where the script sets
  `pagination off`, `confirm off`, sources the Python, and ends with `detach` and `quit`.

Found this way (2026-12-08, Footmen Frenzy with eight computer players): each line written to stderr cost about
9 ms on Windows, because MinGW's printf (`__USE_MINGW_ANSI_STDIO`, on for C99 and later) hands a stream one
character at a time and the CRT starts stderr unbuffered, so every character was a `WriteFile` of its own. A log
line per tick was itself a stutter. `PF_Unicast: recipient unavailable` in the log now means a message for a player
a connection plays found no spawned client (still signing on, or an identity that did not resolve); a message for a
player no connection plays (a computer, an empty slot) is dropped without a line (#1346). Computer players' spell
cooldowns once printed it on every tick through `G_RefreshInventoryLayer`. The second largest share was `jass_evaluateboolexpr` allocating a whole `jass_t` per unit
a `GroupEnumUnitsInRect` filter tests.

**stderr has a buffer on Windows** (`common/sys_log.c`), so a log line no longer costs the thread that writes it:

| 55-character lines into a file | Unbuffered (before) | 4 KB buffer (now) |
|---|---|---|
| 5000 lines | 550 ms, 0.11 ms a line | 5 ms, 0.001 ms a line |

- **Where it is set:** `Sys_LogBuffer`, the second line of `main` (after `Sys_ParentRemember`), before anything is
  written to stderr: `setvbuf(stderr, NULL, _IOFBF, 4096)`. MSVCRT has no line buffering (`_IOLBF` is full
  buffering), so the flushes below are what keeps the file current.
- **Where it is flushed:** a timer-queue timer every 100 ms (`SYS_LOG_FLUSH_MS`) from a thread of its own, which
  keeps the file at most a tenth of a second behind the game, the launcher, the editor, a loading map and `+test`
  runs alike, none of which share a loop. Every way the process ends by itself (`exit`, `_exit`, `abort`,
  `ExitProcess`) unloads msvcrt.dll, whose detach writes the buffer. A crash ends the process without that, so an
  unhandled-exception filter (`Sys_LogCrash`) flushes first and then hands the fault to MinGW's filter before it. A
  kill from outside (Task Manager, `TerminateProcess`, a harness's timeout) loses at most the last 100 ms.
- **Threads:** stdio locks the stream for each `fprintf` call, so the server thread's and the main thread's lines
  stay whole; two threads writing 20 000 lines each into the buffered stream while a third flushed every
  millisecond gave no broken line.
- **Tests:** `tests/test_sys_log.c` (`tools/oww.py test commands 'sys_log.*'`) starts the test program again as a
  child that buffers stderr into a file, checks its line is still in the buffer, and then crashes, aborts, or waits
  and ends with `_exit` after the timer ran; the parent finds the line in the file each time.
- Linux and macOS keep stderr unbuffered: glibc's and Apple's printf write one call to an unbuffered stream at once.

## Function-level profile of the server tick

`tools/oww.py tick MAP` ([server tick](games/warcraft-3/server-tick.md)) says which part of the tick is slow;
`--profile` says which function. It works where `perf` does not (`kernel.perf_event_paranoid` above 2, no Valgrind):

```sh
tools/oww.py build release
tools/oww.py tick 'Maps/(12)DivideAndConquer.w3m' --ticks 1200 --warmup 300 --profile
tools/oww.py tick 'Maps/(4)LostTemple.w3m' --profile --under G_RunEntities --top 30   # inside one pass
tools/oww.py tick 'Maps/(4)LostTemple.w3m' --profile --under ''                       # every thread, loading too
```

- **How:** `tools/tickprof/tickprof.c` (a folder of its own: make builds every `tools/*.c` as a program), built into `build/tickprof/libtickprof.so` on first use, is preloaded into the release
  game (`LD_PRELOAD`). `setitimer(ITIMER_PROF)` raises `SIGPROF` every `--profile-us` (2,000) microseconds of the
  process's CPU time in the thread that used it; the handler keeps that thread's stack (glibc's `backtrace`, the
  handler's and the signal trampoline's frames dropped) in a buffer mapped at start. At exit it writes the samples
  and `/proc/self/maps`; `tools/oww_tickprof.py` resolves each address with `addr2line -f` against its module's
  symbol table (a shared object's or PIE's address less its load base, a caller's return address one byte back).
- **The answer:** the tick table as before, then the samples under `--under` (default `SV_FrameInternal`,
  `SV_Frame`, `SV_FrameWorker`: the frame and the snapshots after it) ranked by self share (the innermost function)
  and by inclusive share (anywhere in the stack, cut above the root). The full rankings go to
  `build/logs/tick-<map>-<run>.profile.txt`, the samples to `.prof` and `.prof.maps` beside the log.
- **CPU time, not wall time**: a loaded machine slows the run but does not move the shares, so two builds compare on
  a busy machine where their tick times do not. The samples span the whole run, warm-up and the level's start
  included; `--under` keeps them to the tick.
- **What the names mean:** a release build has no debug lines, so a sample is named by the symbol table; a static
  function the compiler inlined counts as its caller (`SV_Frame` disappears into `Com_ServerStep`, which is why
  the root is `SV_FrameInternal`). `?? (libgame.so)` is a PLT stub: the game's calls into `libshared` go through
  one. Use `--debug` for the debug build's unoptimized stacks.
- **Where it cannot run:** Linux with glibc only. Elsewhere, without `addr2line` (binutils) or a C compiler, the
  command says why and runs nothing; on macOS use the Time Profiler below. A run that does not reach its normal
  exit (the wall-clock timeout) writes no samples, and the answer says so.
- Tests: `make test-oww-tick` (`tests/test_oww_tickprof.py`) checks the file, the address arithmetic and the
  rankings on made-up samples, and on Linux preloads the sampler into a small program built in the test and finds
  its hot function.

## Time Profiler (macOS)

For Linux WC3 entity-rendering profiles and CPU-sample interpretation, see
[the August 2026 ARM profile review](#linux-wc3-arm-profile-review-2026-08-26).

- For runtime CPU profiling on macOS, prefer Instruments `xctrace` with the local `xctraceprof` parser.
- Record a run:
	- `/Applications/Xcode.app/Contents/Developer/usr/bin/xctrace record --template "Time Profiler" --time-limit 20s --output /private/tmp/openwarcraft3-orc01.trace --launch -- /Users/igor/Developer/openwarcraft3/build/bin/openwarcraft3 -data "/Users/igor/Developer/openwarcraft3/data/Warcraft III" +map "Maps\\Campaign\\Orc01.w3m"`
- Export to XML:
	- `/Applications/Xcode.app/Contents/Developer/usr/bin/xctrace export --input /private/tmp/openwarcraft3-orc01.trace --xpath '/trace-toc/run[@number="1"]/data/table[@schema="time-profile"]' > /private/tmp/openwarcraft3-orc01-timeprof.xml`
- Summarize:
	- `build/bin/xctraceprof --window 8:18 --top 25 /private/tmp/openwarcraft3-orc01-timeprof.xml`
	- `build/bin/xctraceprof --window 8:18 --focus R_RenderFogOfWar --top 25 /private/tmp/openwarcraft3-orc01-timeprof.xml`
	- `build/bin/xctraceprof --window 8:18 --focus SV_Frame --top 20 /private/tmp/openwarcraft3-orc01-timeprof.xml`
- Use `R_RenderFogOfWar` for renderer-owned fog, `CL_ParseFogOfWar`/`R_SetFogOfWarData` for client texture upload, `SV_Frame`/`G_FowUpdate` for server/game tick work.

## Linux WC3 ARM Profile Review (2026-08-26)

Source: [open-realm perf report, address mappings, and interpretation](https://gist.github.com/sookyboo/632574119cc8e03abb7da133d5c039f0).
Reviewed against local revision `011be57b`. The user reports 21 FPS; the gist does not identify the exact build revision,
map/camera, build flags, GL startup information, or wall-clock/GPU timings. It contains about 7K `cycles:ppp` samples,
zero reported lost samples, and additional audio/driver threads. Percentages below are sampled CPU-cycle shares,
not frame milliseconds or GPU execution time. Inclusive parent and child percentages must not be added.

| Profile path | Sample share | Interpretation |
|---|---:|---|
| Main view `R_DrawEntities` | 46.54% | Includes models and their shadows; all call sites total 47.10% |
| MDX geoset branch | 18.87% | Geometry/material submission, including driver work |
| MDX bone-binding branch | 16.31% | Node evaluation, clearing/scanning, palette construction and GL upload |
| `R_RenderShadow` | 8.33% | Separate from the two MDX branches |
| `CL_AddEntities` | 7.11% self | Address `0x15a14`; full client-slot traversal in current source |
| `CL_ParseFrame` | 4.33% self | Address `0xc7e0`; another full client-slot traversal per snapshot |
| `G_RunEntities` | 10.18% inclusive | Simulation; not the largest aggregate target |

### Source-confirmed work and limits

- `client/cl_view.c:CL_AddEntities` scans all 16,384 client slots each rendered frame, even when few are occupied.
  `client/cl_parse.c:CL_ParseFrame` scans the same capacity and copies active states each snapshot. Together their
  self samples are 11.44%. Occupancy counters and instruction-level attribution are needed before assigning all
  this cost to empty-slot scanning. `git blame` traces the render-side capacity loop to `d68a52eda` (2023).
- `games/warcraft-3/renderer/mdx/r_mdx_anim.c:MDLX_BindBoneMatrices` clears 1,024 matrices (64 KiB), scans
  1,024 node slots twice, constructs 128 palette entries and uploads `tr.bone_count` matrices per rendered model.
  The fixed-capacity work is attributed by blame to `2bfbd4e03`. Only about 5.11% of the report is under the
  `R_CalculateNodeMatrix` call site; do not advertise the entire 16.31% as removable by local-pose caching.
- Local transforms also depend on interpolation fraction and global-sequence time (`tr.viewDef.time`, or
  `SDL_GetTicks()` when zero). `(model, frame, oldframe)` alone is not a sufficient persistent cache key.
  Billboard global transforms depend on the model transform. Measure reuse before introducing a cache.
- `MDLX_BindGeosetMatrixPalette` uploads a geoset-specific palette after model bone binding. Count uploads and
  inspect all consumers before deciding whether the earlier upload can be removed.
- `games/warcraft-3/renderer/w3m/r_war3map_ground.c:R_RenderRectSplat` batches tiles within one splat, then flushes
  at the end of each call. `R_RenderModel` interleaves each entity's splats and model drawing. Existing batching
  is not batching across entities; changing pass order must preserve blending/depth behavior. Blame attributes
  the current tile batch to `4af98697c`.
- `r_mdx_merge_opaque` from the gist interpretation is absent from this checkout and the available history search
  for `games/warcraft-3/renderer`. It may be fork-specific; setting it here does not enable a merging path.
- The raw driver addresses resolve only to `libGL.so.1`, not named GL functions. The interpretation identifies
  gl4es, but the report alone does not prove its version or separate state overhead from submission/stalls.

### Next measurements

1. Obtain the tested revision, release/debug flags, renderer startup log and exact scene. Compare a clean
   `BUILD=release GL_BACKEND=gles3 MSAA=0` Linux build with the existing backend; see
   [build profiles](build-and-renderer-platforms.md#build-profiles). A local Mac run cannot validate ARM/gl4es speed.
2. On the same scene/camera, collect `r_stats 1` with `r_unit_shadows 1` and `0`, restoring `1` afterward.
   Example bounded ROC launch (repeat with `-tft`; substitute the reported map when known):

   ```sh
   build/bin/openwarcraft3 -data 'data/Warcraft III' +map 'Maps\Campaign\Orc01.w3m' +set r_stats 1 +set r_unit_shadows 0 +com_frame_limit 300
   ```

3. Add targeted temporary logs for occupied client slots, submitted/visible models, occupied MDX nodes,
   actual matrix upload counts, and unique poses including time/interpolation. Capture a bounded run before
   changing traversal, caching, or draw submission. Verify ROC and TFT and run `make test` for implementation changes.

21 FPS is 47.62 ms/frame; 30 FPS requires 33.33 ms/frame, a 30% frame-time reduction. The 8.33% shadow sample share
cannot establish the wall-time benefit of disabling shadows. Even under a simplified proportional CPU-only model,
removing that entire share predicts only about 22.9 FPS, not 30. Prioritize MDX submission/bone work and the two
client traversals, then reprofile; the report does not justify a promised FPS improvement.

## Warcraft III Demo Ability Class Extraction

`python3 tools/extract_wc3_ability_classes.py data/warcraft3demo/game.dll -o /tmp/demo-abilities.txt`
extracts 197 FOURCC-to-`CAbility*` mappings from the demo's actual class registration
calls and factory RTTI references. Add `--all-classes` for all 526 static classes.
The same tool accepts `"data/Warcraft III/Warcraft III.exe"` (TFT 1.29.2.9231):
489 ability classes, or 1,076 static classes plus four helper RTTI entries with `--all-classes`. The complete
TFT export is `games/warcraft-3/tft-ability-classes.txt`.
See [binary offsets, validation, and the generated reference](games/warcraft-3/demo-ability-classes.md).
This differs from `ability_map.c`, whose rawcode relationships are manually transcribed.

EOS paired gameplay diagnostics (`game-relay`, `game-crash`, `game-guest-crash`) and the no-login loopback check use the generated Transport map; see [paired gameplay acceptance](architecture/epic-online-services.md#paired-gameplay-acceptance).

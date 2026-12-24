# Measuring retail 1.29.2

Retail Warcraft III 1.29.2 is the spec. When a doc or an issue says `needs-measurement`, run retail on a probe map
and write what it did into the subsystem's doc. Every retail run goes through one command:

```bash
python3 tools/oww.py retail probe.w3x --result probe.txt
```

It runs `Warcraft III.exe -window -graphicsapi OpenGL2 -loadfile probe.w3x` from the data folder (`$WC3DATA` or
`.wc3data`, which must be the full 1.29.2 install, not only its MPQs) under Wine. It waits for the map's
`PreloadGenEnd("probe.txt")` and copies that file to `build/retail/probe.txt`. Then it stops everything it started.
The game log is `build/logs/retail.log`.

## Rules

- **Look in the data before measuring.** A colour, a size or a threshold retail draws is often a key of its text
  files or a value in its models: `tools/oww.py data grep Color "UI\MiscData.txt"` lists the
  game's colours (`[FogOfWar]` holds the minimap's, `[SelectionCircle]` the rings', `[PingColor]` the pings'),
  `UI\war3skins.txt` names the minimap's models, and a UI model's GEOS vertices are its size in UI units
  ([camp discs](games/warcraft-3/minimap-markers.md#camp-discs-take-their-models-size)). Measure a shot only for what
  the engine computes. Three minimap colours were measured pixel by pixel before they were found in `MiscData.txt`.
- **The command plays at High detail** ([#3027](https://github.com/saschb2b/open-work-work/issues/3027)). It gives a
  prefix the registry section of 1.29.2's Video page before the game starts (`tools/oww_retail_video.py`). Without it
  1.29.2 draws [195 stock models at Medium detail](#medium-models-in-runs-before-2026-12-19). A prefix that has the
  section keeps its values, so a run can measure another detail: set `modeldetail` in its `user.reg`. The command says
  so whenever the models are not the High ones.
- **Never start Wine or Xvfb by hand** for a retail run: no `xvfb-run`, no `wine "Warcraft III.exe"` in a script of
  your own. On 2026-12-13 such scripts opened a Wine desktop on the owner's screen (Wine on `DISPLAY=:0`) and left
  thirteen Xvfb servers running for hours after the scripts that started them had gone.
- **Never use the desktop's display** (`DISPLAY=:0`, `WAYLAND_DISPLAY`). The command starts an Xvfb of its own and
  removes `WAYLAND_DISPLAY` from Wine's environment.
- **Never `wineserver -k` a prefix you did not make.** The command's prefix is `build/retail/wine` (`build/` belongs
  to one checkout, so to one session), or `--prefix DIR`. One run at a time uses a prefix; a second is refused.
- **A run that needs the player's input** (clicks, keys, a chat cheat, screenshots) passes an input script, the
  same one our engine takes: `--do "wait 25; console greedisgood 500; click 512 384; shot a"` or `--do-file FILE`
  ([input scripts](running-the-game.md#input-scripts)). It runs as XTest input on the run's own Xvfb, fullscreen
  (in windowed mode 1.29.2 maps the mouse wrongly; fullscreen clicks land 1:1), takes each `shot NAME` as
  `build/retail/shots/<time>/NAME.png`, and the run ends when the script does, or at `--timeout`. Its waits count
  from the game's launch, so the first one covers the map's loading (about 20 s for a melee map). Never write a
  click script or a `shots.sh` of your own; a verb the language lacks becomes a verb of `tools/oww_input.py`.
- **What the verbs cannot say** (wait for a probe's file, shoot every few seconds) goes into `--driver CMD`: a shell
  command run beside the game with `DISPLAY` and `WINEPREFIX` set to the run's; `oww_clicks.Clicker` has the XTest
  calls (`move`, `button`, `click`, `key`, `type`). The run ends when the driver does. Use `--fullscreen`.
  A probe that shows one scene every few seconds gets one frame of each from `tools/parity/probes/step-shots-driver.py`
  ([portrait hit points](games/warcraft-3/portrait-hit-points.md#how-it-was-measured) has the command).
  A Reign of Chaos map waits at "Press any key" after loading; `STEP_CONTINUE=X,Y` has the driver click there every
  2 s until the probe's ready file appears.
- **Clicks the map asks for** need no driver: with `--clicks NAME` the run reads the map's `PreloadGenEnd("NAME")`
  file at every poll and clicks each `CLICK <n> <button> <x> <y>` line numbered above the last one done (button 1
  left, 3 right, screen pixels; `tools/oww_clicks.py`). A probe sets up a scene, asks for the click, and logs what the
  player's order did: [a selection's move](games/warcraft-3/group-order-spread.md) is measured this way.
- **What only a lobby sets** (a computer's level, a slot's race) needs `--menu`: the game starts at the main menu with
  MAP in its `Maps\Download` folder, and the input script opens Custom Game, picks it and sets the slots.
  `tools/parity/probes/insane-income.txt` is one that does. `-loadfile` and `oww parity` give every computer the
  Normal level.
- **Pictures of the main menu** need `--menu` too. A map without `config` drops the player to the menu, but 1.29.2 then
  leaves the snow, the light rays and the star out of the scene. After a normal start it draws them as we do
  (2026-12-24, #3161).
- Arguments after `--` go to the game, for example `-- -nativefullscr`.

## Medium models in runs before 2026-12-19

Until #3027 every new prefix drew these 195 models from `War3_med.mpq` and `War3x_med.mpq`, archives inside `War3.mpq`
and `War3x.mpq`. They have the names of the High ones that we load: the Footman, Archer, Grunt, Peasant, Peon, most
Heroes and many creeps. All other settings were High already. If a value is missing from a section that exists, 1.29.2
takes Medium for it, so the command writes the whole section.

| What was read from a run | Can a Medium model have changed it? |
|---|---|
| Hits, damage, orders, events, positions | No. `combat-attacks.j` logs the same hits at Medium and High for its 21 attacker types. |
| Sequence times | Rifleman Spell 1.433 s, High 1.267. Water Elemental Birth 0.9 s, High 1.067. Grunt Stand Ready 1 s, High 0.966. Flying Machine Attack Two and Death are longer at Medium. All others that both files have are equal. |
| Art on attachment points | On the Headhunter (chest 101 and head 127 units off in the file), Tuskarr Spearman (weapon, 99), Wyvern Rider, Goblin Zeppelin, Flying Machine, Militia, Archmage and Tauren Chieftain (14 to 30). Witch Doctor, War Eagle, Priest and Gryphon Rider name some points otherwise. The rest are within 11 units. |
| Clicks | Little: the mesh is coarser, the Blademaster has a box more and the Murgul Slave no collision shape at Medium. |
| A model's look in a picture | Yes: fewer triangles, other layers and emitters. The Water Elemental's legs are solid at Medium and see-through at High. |

Checked again at High on 2026-12-19:

- The drawing order of see-through models (`world-overlap.j`, #2942) is the same. Its rule was measured on generated
  models (`world-layers.py`).
- The Banshee's glow stays under her robe (#2218). The colours of 1.29.2's Banshee in
  [MDX materials](games/warcraft-3/mdx-materials.md#plane-0-under-the-blended-layers) are the Medium model's.

The rules for opacity, tint, portraits and particles stand on generated models or on the same unit before and after a
change. A retail picture of one of these units in an older pull request can show the Medium model.

## What stops what

| Way out | What ends the run's processes |
|---|---|
| The result came, the time ran out, the game or the driver ended | `wineserver -k` in the run's prefix, then the launcher's and the driver's process groups, then the Xvfb |
| An exception, Ctrl-C, SIGTERM, SIGHUP | The same, from the `finally` (`oww.stop_on_signals()` turns the signals into an exception) |
| SIGKILL of the tool (no `finally` runs) | The kernel kills the Xvfb, the launcher and the driver with it (`PR_SET_PDEATHSIG`); Wine's processes lose their display and end |
| Anything still left | Each run keeps a record in `build/retail/runs/` while it lasts. The next run, `tools/oww.py retail --cleanup` and `tools/oww.py doctor` find the records of runs that are gone and stop that prefix's Wine processes and that Xvfb, matched by pid and start time so a reused pid is never hit |

The recorders of [Recording the screen and the sound](#recording-the-screen-and-the-sound) stop first, so their files
are finished, and their PipeWire sink goes with them; a SIGKILLed run's recorders die with it the same way.

`tests/test_oww_retail.py` (`make test-oww-retail`) checks each row with fake Xvfb, Wine and wineserver. With
GE-Proton 11-17 a SIGKILLed run's Xvfb, game, `explorer.exe` and wineserver were all gone within three seconds; only
its record stayed for `--cleanup`.

## Recording the screen and the sound

Motion (a ping's Birth and Death, an effect's fade) and sound (when a one-shot plays, whether a loop runs) need a
recording instead of a screenshot:

```sh
python3 tools/oww.py retail probe.w3x --fullscreen --size 800x600 --timeout 40 \
    --video build/retail/probe.mkv --video-crop 400x300+400+0 --audio build/retail/probe.wav
```

| Option | What it does |
|---|---|
| `--video FILE` | ffmpeg records the run's Xvfb (`x11grab`, H.264, `-crf 18`) from before the game starts; the container follows the extension, and `.mkv` stays readable after a killed run. Log: `build/logs/retail-video.log` |
| `--video-crop WxH+X+Y` | Only that part of the screen; an odd size is padded to even |
| `--video-fps N` | Frames a second, 30 by default |
| `--audio FILE` | The game's sound as a 48 kHz stereo WAV. An interactive `pw-cli` makes a PipeWire null sink of the run's own (`oww-retail-PID`, without `object.linger`), Wine plays into it through `PULSE_SINK` (winepulse is a libpulse client), and `pw-record` records its monitor. Log: `build/logs/retail-audio.log` |

The run's answer names each file and its size, and says when a recorder ended early. With `--lan` only the host is
recorded. PipeWire removes a sink without `object.linger` when the client that made it goes, so the sink ends with
its `pw-cli`: at the end of the run (end of its input), and when the kernel kills it with a SIGKILLed tool. A run
without `--audio` gets the same sink, unrecorded, so a retail run in the background stays silent on the desktop; only
a machine without `pw-cli` plays it on the default output, and the run says so. Checked 2026-12-13 with GE-Proton 11-17 and
PipeWire 1.6.2: a probe on qm1 recorded its music rising to about -16 dBFS over 15 s, and `pw-cli ls Node` listed no
`oww-retail` sink afterwards. Find an event in the WAV by its level over time (Python's `wave` module), and step the
video with `ffmpeg -i probe.mkv -vf fps=10 frame%03d.png`.

## Two instances on one LAN

A lobby, a guest's rights, chat, pause or a multiplayer save needs a host and a guest. `--lan` runs both:

```sh
python3 tools/oww.py retail --lan --fullscreen --driver "sh drive.sh" --timeout 600 [MAP]
```

| What | Host | Guest |
|---|---|---|
| Wine prefix | `--prefix` (`build/retail/wine`) | `--guest-prefix` (the host's with `-guest`) |
| Screen, in the driver's environment | `DISPLAY` | `OWW_RETAIL_GUEST_DISPLAY` (`OWW_RETAIL_GUEST_PREFIX` names its prefix) |
| Network | `10.66.0.1` in a namespace of its own | `10.66.0.2` in another, joined to the host's by a veth pair |
| Start | The main menu; MAP, if given, in `Documents\Warcraft III\Maps\Download` | The same |
| Game log | `build/logs/retail.log` | `build/logs/retail-guest.log` |

Why namespaces: 1.29.2's LAN list always listens on UDP 6112, so two instances on one network stack cannot both see
games, and `netgameport` does not change that. The tool makes the namespaces itself without root (`unshare --user
--map-current-user`; the uid stays the user's so Wine finds its prefix and wineserver), and both Xvfbs stay outside
them: an Xvfb started inside a new network namespace finds the desktop's abstract `:0` socket free, takes display 0
and replaces the desktop's `/tmp/.X11-unix/X0` (2026-12-13). So **never wrap `tools/oww.py retail` in `unshare`,
`nsenter` or another namespace**; Wine inside reaches its Xvfb through the path socket. Where user namespaces are not
allowed (`kernel.apparmor_restrict_unprivileged_userns` without a profile for `unshare`), `--lan` stops with that
error. `tests/test_oww_retail.py` checks the wiring with fakes and, where namespaces are allowed, that a broadcast on
UDP 6112 crosses from host to guest.

## A probe map

1. Make an empty map: `build/bin/maptool -newmap -data War3.mpq -data War3x.mpq -data War3xLocal.mpq -save new.w3x`
   (the archives from the data folder). `-objects` adds custom units; see [pathing footprint](games/warcraft-3/pathing-footprint.md#measured-in-1292)
   for one with sixteen custom footmen.
2. Write the probe as `war3map.j`: create the units, issue the orders, and log what happens with `Preload(text)` lines
   and the game time. End with `PreloadGenEnd("probe.txt")`, which writes the file the command waits for. The file's
   format is in [Preload files](games/warcraft-3/preload-files.md). The script needs a `config` function too
   (`SetPlayers`, a start location, the player slot; copy the one at the end of `tools/parity/probes/buff-level.j`):
   without it 1.29.2 drops the map at load and sits at the main menu until the run times out.
3. Put the script in: `build/bin/maptool -script new.w3x -data War3.mpq -data War3x.mpq -j war3map.j -save probe.w3x`
   checks the script and packs it.
4. Run it and read the result: `grep -o 'PR [^"]*' build/retail/probe.txt` when each `Preload` line starts with `PR`.

Write the measured values into the subsystem's doc under a "Measured in 1.29.2" heading, with the probe described
well enough to repeat it, and the open questions as `needs-measurement` issues.

## Queue

When choosing backlog work, start in a worktree of your own. The queue reads all open GitHub issues and PRs
through authenticated `gh api` on each list or claim. It never writes to GitHub.

```bash
python3 tools/oww.py queue
python3 tools/oww.py queue --claim auto
python3 tools/oww.py queue --release
```

- Claim the next group with `auto`, or stay on one subsystem with `ui`, `jass`, `ai`, `gameplay`, `network`,
  `tools` or `other`. `measure` takes `needs-measurement` work separately. Each issue appears once. Among
  equally ranked groups, automatic dispatch favours less occupied areas. Initial weights are UI 30, JASS 20,
  gameplay including AI 20, measurement 15, network 10 and tools 5. High priority comes first.
- Read the issues before editing. A shared probe or source filename suggests a common investigation. Combine
  fixes only where they share a cause and can be verified together. A partial fix still needs its issue open.
  Use `Part of #N` or `Fixes #N` for each issue in the PR. The queue skips issues claimed that way by open PRs
  (including drafts) or assigned on GitHub. See `build/logs/parity-queue.log` for the groups and exclusions.
- Claims live in the main checkout's `build/parity-queue.sqlite`. One worktree holds one group. Repeat the claim
  to renew before two hours pass. Release after opening the PR or putting work back. Abandoned claims expire.
  Separate clones do not share leases, so check GitHub before starting and use a draft PR for cross-machine work.
- Measure an unknown before fixing it. Record the evidence in the subsystem doc and update the issue's
  measurement status when settled. Search existing reports before filing a newly observed difference.

## Repeatable comparisons

Check the subsystem doc and `oww.py data` first. Search `tools/parity/probes/` for an existing deterministic
probe. For example, `current-order` checks a Footman's order before, during and after a move on Lost Temple.
Use the full 1.29.2 install on Linux for recording.

```bash
python3 tools/oww.py parity current-order --ensure
python3 tools/oww.py loop 'wc3_current_order_idle.*' current-order
python3 tools/oww.py loop
```

- A name selects `tools/parity/probes/<name>.j`. Explicit file paths still work.
  `--ensure` records twice only on a missing reference. Worktrees share a lock per reference and
  recheck after waiting. An invalid existing reference is an error.
  `--record` forces two fresh measurements. Without either flag `parity` only replays.
- Reproduce first with the focused test. For repeated edits `loop PATTERN [PROBE]` builds the test
  prerequisites alongside `check` in one make invocation. Both must pass before the matching wc3-engine
  tests run. Only passing tests proceed to optional native replay.
  Omit the probe when a test covers the behavior. Use `--suite commands` for another test program
  or `--roc` for ROC tests without a probe. Pass the same `--stock` and `--import` options as for recording.
- Bare `loop` repeats the last selection from this worktree's `build/loop.json` in the same directory.
  It reruns each check, never starts Wine and never reuses a pass. Changing inputs can require another
  `parity NAME --ensure`. Finish with lint and the [affected suites](checks.md#checks-by-change).
- Each replay builds incrementally and clears its old report first. A stale executable once crashed
  against a new game library and left misleading rows. Read the summary first. Positions are one-based
  retail/native row numbers (`-` for missing), then count and retail → native excerpts. Inspect the
  full rows in the report for any omitted differences.

For visual work use the same scripted inputs and `python3 tools/oww.py compare before.jpg after.jpg retail.jpg`.
The last line measures both frames against retail. Use `--crop x,y,w,h` for an affected region and inspect
the [whole frames](pull-requests.md#pictures) for final evidence. A smaller pixel difference alone cannot
prove that behavior matches. A melee picture shows [additions](project-decisions.md#beyond-retail) that 1.29.2 lacks.
Leave them out of a comparison with
`oww shot ... -- +set cl_game_timer 0 +set cl_mine_workers 0 +set cl_deny_indicator 0`.

### Probe format

The command splices `// globals` through `// endglobals` and `Probe_Start()` into a temporary copy of
`Maps/(4)LostTemple.w3m` (override with `--stock` relative to the data folder, or with the full path of
[an empty map](#a-probe-map) made under this checkout's `build/`). The route harness supplies the
splice. It inserts declarations before the first line starting with the keyword `endglobals`, ignoring
indentation and skipping generated library comments such as `//endglobals from Library`. It removes the
calls to `InitCustomTriggers` and `RunInitializationTriggers` in `main`. A probe that needs the map's own
orders must restore those calls in their original order before observing play. Use a stock melee map with
the same script layout. Both engines play the same file with TFT data.
Emit ordered `Preload("PROBE ...")` observations, a final `PROBE done S end` and one literal
`PreloadGenEnd("name.txt")`. The [file format](games/warcraft-3/preload-files.md) includes unrelated engine loads.
Only probe rows count. Leave probes with variable events or intermediate writes to their specialized comparisons.

`--import PATH=FILE` (repeatable) writes a file into that map copy under PATH with `maptool -imports` before
either engine plays it, for what a script cannot set: `--import war3mapMisc.txt=build/misc.txt` with `[Misc]` and
`FollowRange=200` changes that gameplay constant in both engines (1.29.2 and the engine read a map's
`war3mapMisc.txt` over `Units\MiscData.txt`). The imported bytes are part of the map, so each set of imports gets
its own reference.

`--record` uses the managed retail runner twice. Only complete, identical observations become a local regression
fixture under the main checkout's `build/parity/references/`. The key hashes the packed map and file sizes and
modification times for the retail executable and main archives. Record again after changing data, even if a copy
preserved timestamps. Replay makes no Wine calls. The engine uses a scratch home, a hidden window and fast forward.
It receives `quit` once the trace appears, with hard limits of 1,800 frames and 180 seconds.

`build/parity/<probe>/comparison.json` points to the fixture and gives native rows, first positions and counts
of each distinct mismatch. The comparison preserves order and ignores only trailing zeroes in decimal fields
(`R2S` writes three places in retail and six here). Exit 0 means equal, 1 means different, 2 signals a tool or
input error. Investigate variation between runs before attributing a difference to a game rule. Keep maps and
captures out of Git. Turn a confirmed difference into a failing in-engine test with generated data so CI can
guard the fix without retail.

## Wine

The command takes `$OWW_WINE`, else the newest GE-Proton under Steam's `compatibilitytools.d`, else `wine` on `PATH`,
and `$OWW_XVFB` or `Xvfb`. The wineserver that ends a run is the one beside that Wine, else the one on `PATH`, else
the one in `/usr/lib/<machine>-linux-gnu/wine`, where Debian and Ubuntu keep it. Without one no run starts.
A new prefix is made with `wineboot -i` on the first run (a minute or more).
`tools/oww.py doctor` names them and says when ended runs left processes behind. Linux only: on Windows,
`Warcraft III.exe` runs as it is, and macOS has neither Xvfb nor `PR_SET_PDEATHSIG`.

Everything 1.29.2 writes stays in the prefix. Plain Wine links a prefix's `Documents`, `Desktop` and the like to the
user's own folders, so a run first puts folders of the prefix in their place. Results, logs and crash reports of older
runs may still lie in `~/Documents/Warcraft III`.

A new prefix is told that the intro was seen (`seenintromovie` in the `Misc` registry section,
`tools/oww_retail_video.py`). 1.29.2 plays it before the first map otherwise. The film (`Movies/IntroX.mpq`) runs 189
seconds where Wine can decode it, so the run reached its time limit with a black picture and no result.

# Warcraft III Campaign Map Audit

`tools/wc3_map_audit.py` runs every retail RoC and TFT campaign map for a
bounded number of headless server frames, and can smoke-run a loose custom map
under the data tree with `--loose-map`. It retains raw logs and produces a
JSON report plus a GitHub-ready Markdown matrix containing the human-readable
map name, filename, result, and errors observed for every map.

This is a smoke audit, not a completion test. Reaching the frame limit does not
show that objectives progress, the player can survive, cinematics render, or a
mission can be won.

## Prerequisites

Build the engine and MPQ diagnostic tool, and ensure the retail installation is
available at `data/Warcraft III`:

```sh
make build/bin/openwarcraft3 build/bin/mpqtool
```

The Make target builds these dependencies automatically.

## Run All Campaign Maps

The canonical audit uses 600 frames (60 simulated seconds at the fixed 10 Hz
server loop), four isolated workers, a 120-second per-map wall timeout, and a
serial confirmation run for every first-pass crash:

```sh
make audit-wc3-maps
```

Outputs are written to:

- `build/wc3-map-audit/report.json`: complete machine-readable results;
- `build/wc3-map-audit/report.md`: issue-ready summary and per-map tables; and
- `build/wc3-map-audit/logs/`: complete first-pass and serial-rerun logs.

To replace the body of the tracking issue with a fresh report:

```sh
gh issue edit 418 --body-file build/wc3-map-audit/report.md
```

Hero walk / save / load on the same campaign enumerator is a separate local
diagnostic: `make audit-wc3-hero-saveload`. See
[Save/Load](save-load.md#hero-walk-save-load).

Custom-map playability for DotA is tracked separately in upstream OpenRealm
[#431](https://github.com/corepunch/open-realm/issues/431).

## Focused and Longer Runs

Pass runner arguments through `WC3_AUDIT_ARGS`:

```sh
make audit-wc3-maps WC3_AUDIT_ARGS='--map Human05.w3m --frames 18000 --jobs 1'
make audit-wc3-maps WC3_AUDIT_ARGS='--map "Human*.w3m" --frames 1200 --jobs 2'
```

At 10 Hz, `18000` frames requests 30 simulated minutes. For Human05 that can
exercise timer expiry only if gameplay is able to advance without player
actions. It still cannot prove that the defense is winnable. A deterministic
scenario must separately establish a valid player state and assert timer,
attack-wave, objective, survival, and victory milestones.

Useful direct options include:

```text
--frames N          server-frame budget per map
--timeout N         wall-clock seconds per map
--jobs N            concurrent isolated map processes
--map GLOB          filename or archive-path filter
--loose-map PATH    audit a disk-resident .w3m/.w3x under --data (repeatable)
--limit N           audit only the first N filtered maps
--rerun-crashes     rerun first-pass crashes serially
--fail-on-crash     return nonzero after reports have been written
--output-dir PATH   report/log destination
```

Each worker receives a temporary `XDG_DATA_HOME` and a unique `game_port`.
This prevents persistent campaign state and socket collisions from leaking
between maps. Four workers is intentionally conservative because large maps can
consume significant memory.

## Run the Tool Tests

Parser, diagnostic-compaction, and report tests require no retail data:

```sh
make test-wc3-map-audit
# equivalent:
python3 tests/test_wc3_map_audit.py
```

For an integration check against retail data without sweeping all maps:

```sh
make audit-wc3-maps WC3_AUDIT_ARGS='--map Human05.w3m --frames 10 --jobs 1'
```

## Interpretation

The report preserves exact native names, AI script paths, unit rawcodes, event
counts, and full raw logs. High-volume unit/resource messages are compacted
into counted families so one map remains one readable table row.

`completed` means only that the process reached `com_frame_limit` with exit
code zero. `SIGSEGV`, `timeout`, and `auditor-error` are process-level failures.
Warnings and runtime errors remain listed even when the process reaches its
frame limit. Visual correctness requires a rendered pass or human inspection;
mission completion requires scripted milestones or human play.

## Completion results

The [campaign completion check](campaign-completion.md) plays each mission to its end; what each result means is in
[What the results mean](campaign-completion.md#what-the-results-mean). Results with retail 1.29.2 data, Normal
difficulty, `make audit-wc3-campaign-complete`, December 2026.

The issue's three questions (#576):

| Mission | Result | Notes |
|---|---|---|
| Human07 (The Culling) | finished | Own victory; Human08 loads. |
| NightElfX01 (Rise of the Naga) | finished | Own victory. The start is closed by an Elven Gate (`LTe1`) the script creates at 20% life; the plan breaks it, reaches both villages, the waterfall, both Watcher prisons (`DTg1`, `DTg3`) and the Naga town. The harbour lies across water. Units never damage the north prison gate `DTg1`, so the optional "Search and Rescue" quest stays open ([#629](https://github.com/saschb2b/open-work-work/issues/629)); since [#849](https://github.com/saschb2b/open-work-work/pull/849) units walk up and break it, which this run predates. |
| OrcX01 to OrcX02 (Rexxar's stash) | finished | OrcX01 stores the three items the plan puts into the stash (`h003`); OrcX02, started from the menu, gives them back. This was a blocker until the game cache of a campaign map moved to the user folder ([#625](https://github.com/saschb2b/open-work-work/issues/625)). |

Every mission: 84 finished, 51 by their own victory and 33 by a scripted win. No mission is
blocked by the game. Zone maps such as `OrcX01_02` are played inside their mission's run, so they have no row. Rows
marked "rerun" come from a second run after a fix to the check or the game; the sweep's own result is in the note.

| Mission | Result | Notes |
|---|---|---|
| BonusCredits | finished | back to the menu; 0.5 simulated min |
| Human01 | finished, scripted win | Human02.w3m loads; 6.1 simulated min |
| Human02 | finished, scripted win | Human02Interlude.w3m loads; 6.8 simulated min |
| Human02Interlude | finished | Human03.w3m loads; 0.4 simulated min |
| Human03 | finished, scripted win | Human04.w3m loads; 8.5 simulated min |
| Human04 | finished | Human05.w3m loads; 1.8 simulated min |
| Human05 | finished | Human05Interlude.w3m loads; 3.4 simulated min |
| Human05Interlude | finished | Human06.w3m loads; 0.3 simulated min |
| Human06 | finished, scripted win | Human06Interlude.w3m loads; 10.3 simulated min |
| Human06Interlude | finished | Human07.w3m loads; 0.5 simulated min |
| Human07 | finished | Human08.w3m loads; 2.3 simulated min |
| Human08 | finished | Human09.w3m loads; 5.9 simulated min |
| Human09 | finished, scripted win | back to the menu; 8.5 simulated min |
| NightElf01 | finished | NightElf02.w3m loads; 1.3 simulated min |
| NightElf02 | finished, scripted win | NightElf03.w3m loads; 25.0 simulated min; rerun: the sweep's run lost Tyrande to the old select-then-kill |
| NightElf03 | finished, scripted win | NightElf04.w3m loads; 11.8 simulated min |
| NightElf04 | finished, scripted win | NightElf05.w3m loads; 13.2 simulated min |
| NightElf05 | finished | NightElf06.w3m loads; 1.6 simulated min |
| NightElf06 | finished | NightElf06Interlude.w3m loads; 3.8 simulated min |
| NightElf06Interlude | finished | NightElf07.w3m loads; 0.1 simulated min |
| NightElf07 | finished, scripted win | BonusCredits.w3m loads; 7.2 simulated min |
| Orc01 | finished, scripted win | Orc02.w3m loads; 7.1 simulated min |
| Orc02 | finished, scripted win | Orc02Interlude.w3m loads; 8.5 simulated min |
| Orc02Interlude | finished | Orc03.w3m loads; 0.2 simulated min |
| Orc03 | finished, scripted win | Orc04.w3m loads; 11.6 simulated min |
| Orc04 | finished | Orc04Interlude.w3m loads; 3.5 simulated min |
| Orc04Interlude | finished | Orc05.w3m loads; 0.2 simulated min |
| Orc05 | finished | Orc06.w3m loads; 0.8 simulated min |
| Orc06 | finished | Orc07.w3m loads; 2.4 simulated min |
| Orc07 | finished, scripted win | Orc08.w3m loads; 16.2 simulated min |
| Orc08 | finished, scripted win | back to the menu; 9.2 simulated min |
| Prologue01 | finished, scripted win | Prologue02.w3m loads; 5.5 simulated min |
| Prologue02 | finished | back to the menu; 1.9 simulated min |
| Undead01 | finished, scripted win | Undead02.w3m loads; 9.2 simulated min |
| Undead02 | finished, scripted win | Undead02Interlude.w3m loads; 8.7 simulated min |
| Undead02Interlude | finished | Undead03.w3m loads; 0.2 simulated min |
| Undead03 | finished | Undead04.w3m loads; 2.7 simulated min |
| Undead04 | finished, scripted win | Undead05.w3m loads; 15.3 simulated min |
| Undead05 | finished, scripted win | Undead05Interlude.w3m loads; 9.3 simulated min |
| Undead05interlude | finished | Undead06.w3m loads; 0.3 simulated min |
| Undead06 | finished | Undead07.w3m loads; 2.5 simulated min |
| Undead07 | finished | Undead08.w3m loads; 3.4 simulated min |
| Undead08 | finished, scripted win | back to the menu; 9.6 simulated min |
| WarCraftIIICredits | finished | back to the menu; 0.3 simulated min |
| HumanX01 | finished, scripted win | HumanX02.w3x loads; 8.6 simulated min |
| HumanX02 | finished | HumanX03.w3x loads; 1.1 simulated min |
| HumanX03 | finished, scripted win | HumanX03Interlude.w3x loads (the script also names HumanX03Secret.w3x, the secret level, played in its own row); 25.0 simulated min |
| HumanX03Interlude | finished | HumanX04.w3x loads; 0.3 simulated min |
| HumanX03Secret | finished | HumanX03Interlude.w3x loads; 15.3 simulated min |
| HumanX04 | finished | HumanX04Interlude.w3x loads; 3.1 simulated min |
| HumanX04Interlude | finished | HumanX05.w3x loads; 0.3 simulated min |
| HumanX05 | finished, scripted win | HumanX06.w3x loads; 9.0 simulated min |
| HumanX06 | finished | HumanX06Finale.w3x loads; 4.2 simulated min |
| HumanX06Finale | finished | back to the menu; 0.3 simulated min |
| NightElfX01 | finished | NightElfX02.w3x loads; 7.6 simulated min; the sweep's run; own victory in a run of its own too (the question above) |
| NightElfX02 | finished | NightElfX03.w3x loads; 4.7 simulated min |
| NightElfX03 | finished, scripted win | NightElfX04.w3x loads; 11.8 simulated min |
| NightElfX04 | finished, scripted win | NightElfX04Interlude.w3x loads; 10.3 simulated min |
| NightElfX04Interlude | finished | NightElfX05.w3x loads; 0.3 simulated min |
| NightElfX05 | finished | NightElfX06.w3x loads; 1.9 simulated min |
| NightElfX06 | finished, scripted win | NightElfX06Interlude.w3x loads; 2.4 simulated min; rerun with a plan of its own, an escort: the default plan leaves the caravan to die at about 110 s, the map's defeat |
| NightElfX06Interlude | finished | NightElfX07.w3x loads; 0.4 simulated min |
| NightElfX07 | finished | NightElfX08.w3x loads; 1.8 simulated min |
| NightElfX08 | finished | NightElfX08Finale.w3x loads; 2.2 simulated min |
| NightElfX08Finale | finished | back to the menu; 0.3 simulated min |
| OrcX01 | finished, scripted win | back to the menu; 1.7 simulated min; rerun, with its stash plan |
| OrcX02 | finished, scripted win | OrcX03a.w3x loads; 6.1 simulated min; rerun: the stash comes back (#625, fixed by #632); the sweep's build was older |
| OrcX03a | finished | OrcX03b.w3x loads; 4.5 simulated min |
| OrcX03b | finished | back to the menu; 6.9 simulated min |
| UndeadX01 | finished | Undeadx01Interlude.w3x loads; 6.8 simulated min |
| UndeadX01Interlude | finished | UndeadX02.w3x loads; 0.3 simulated min |
| UndeadX02 | finished, scripted win | UndeadX02Interlude.w3x loads; 25.1 simulated min; rerun: the sweep's run, with the old select-then-kill, ended in defeat |
| UndeadX02Interlude | finished | UndeadX03.w3x loads; 0.1 simulated min |
| UndeadX03 | finished | UndeadX04.w3x loads; 2.5 simulated min |
| UndeadX04 | finished, scripted win | UndeadX05.w3x loads; 15.4 simulated min |
| UndeadX05 | finished | UndeadX06.w3x loads; 3.1 simulated min |
| UndeadX06 | finished | UndeadX07a.w3x loads; 2.3 simulated min |
| UndeadX07a | finished, scripted win | UndeadX07b.w3x loads; 10.2 simulated min |
| UndeadX07b | finished | UndeadX07c.w3x loads; 1.3 simulated min |
| UndeadX07c | finished, scripted win | UndeadX07Interlude.w3x loads; 4.0 simulated min; rerun with a plan of its own: it heads for the exit and stops at the first pressure-plate puzzle; a destroy plan loses to the 600 s cave collapse |
| UndeadX07Interlude | finished | UndeadX08.w3x loads; 0.2 simulated min |
| UndeadX08 | finished, scripted win | War3XBonusCredits.w3x loads; 14.0 simulated min |
| War3XBonusCredits | finished | back to the menu; 0.2 simulated min |
| War3XRegularCreditsIce | finished | back to the menu; 0.2 simulated min |

## Custom Maps

Pass `--loose-map` for a disk-resident scenario under the data tree (typically
`data/Warcraft III/Maps/*.w3x`). The auditor still isolates `XDG_DATA_HOME`,
assigns a unique `game_port`, enables `com_fast_forward` / `vid_hidden` /
`+dedicated 1`, and adds `-tft` for `.w3x` (RoC for `.w3m`). Crash and timeout
outcomes are recorded the same way as campaign maps.

```sh
python3 tools/wc3_map_audit.py \
  --data 'data/Warcraft III' \
  --binary build/bin/openwarcraft3 \
  --mpqtool build/bin/mpqtool \
  --jobs 1 --frames 10 --timeout 60 \
  --loose-map 'data/Warcraft III/Maps/DotA v6.83dAI PMV 1.42 EN.w3x'
```

Equivalent Make form:

```sh
make audit-wc3-maps WC3_AUDIT_ARGS="--jobs 1 --frames 10 --timeout 60 --loose-map 'data/Warcraft III/Maps/DotA v6.83dAI PMV 1.42 EN.w3x'"
```

Without `--loose-map`, the enumerator only walks retail campaign members inside
`War3.mpq` / `War3x.mpq`. See [DotA Custom-Map Playability](dota-map-playability.md).

## Campaign difficulty source inventory (Patch 5)

Before interpreting runtime tests, enumerate difficulty-related branches and AI
script references in the *installed* RoC/TFT campaign maps:

```sh
python3 tools/wc3_map_audit.py --difficulty-scan \
  --data 'data/Warcraft III' --mpqtool build/bin/mpqtool
```

Use `--map 'Human*.w3m'` or `--loose-map` to narrow the scan. This mode requires
`mpqtool` and readable map MPQs but **does not** require a compiled game binary,
launch the game, or write profile state. Results are saved alongside the other
map audits as `difficulty-report.json` and `difficulty-report.md`.

The inventory reports source-line references to `GetGameDifficulty`,
`SetGameDifficulty`, `GetDefaultDifficulty`, `SetDefaultDifficulty`,
`SetPlayerHandicap`, `SetPlayerHandicapXP`, AI start calls, and
`CampaignAI`/`CampaignAttackerEx`/`CampaignDefenderEx`/`SetReplacements` helpers.
It also follows literal `.ai` names referenced by startup calls and checks
for map-local overrides before resolving AI scripts in the stock MPQs. Dynamic
script filenames and wrapper-only difficulty checks cannot be resolved by a
static scan; scripts marked **not resolved** need manual investigation.

**This is not a difficulty parity score.** Presence of a branch does not prove
that it ran or that a resulting unit, research, resource, timer, handicap, or
wave behaved correctly. Use the line references to construct focused
Easy/Normal/Hard `wc3_jass_map` or `wc3_bot` tests, then compare with retail
behaviour before changing game logic. In particular, do not invent a global
stat multiplier or hardcode authored waves by map name.

For runtime comparison after the static scan, run bounded map audits on each
level with separate output directories (shown for Human02):

```sh
for difficulty in 0 1 2; do
  python3 tools/wc3_map_audit.py --map Human02.w3m \
    --campaign-difficulty "$difficulty" --frames 1200 --jobs 1 \
    --output-dir "build/wc3-map-audit/human02-difficulty-$difficulty"
done
```

The preference is set before `+map` in each isolated game process. Even three
successful frame-limited runs only establish startup health at the requested
setting; they do not establish that authored waves or objectives are correct.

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
| NightElfX01 (Rise of the Naga) | finished | Own victory. The start is closed by an Elven Gate (`LTe1`) the script creates at 20% life; the plan breaks it, reaches both villages, the waterfall, both Watcher prisons (`DTg1`, `DTg3`) and the Naga town. The harbour lies across water. Units never damage the north prison gate `DTg1`, so the optional "Search and Rescue" quest stays open ([#629](https://github.com/saschb2b/open-work-work/issues/629)). |
| OrcX01 to OrcX02 (Rexxar's stash) | finished | OrcX01 stores the three items the plan puts into the stash (`h003`); OrcX02, started from the menu, gives them back. This was a blocker until the game cache of a campaign map moved to the user folder ([#625](https://github.com/saschb2b/open-work-work/issues/625)). |

Every mission (zone maps such as `OrcX01_02` are played inside their mission's run, so they have no row). NightElf02
is from a rerun: the sweep's run killed Tyrande, because the driver's `select` was taken as a target click, until the
check killed units by number (`unit kill <number>`). "Not yet run" missions follow from the same sweep.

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
| NightElf02 | finished, scripted win | NightElf03.w3m loads; 25.0 simulated min |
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
| HumanX03 | not yet run | |
| HumanX03Interlude | not yet run | |
| HumanX03Secret | not yet run | |
| HumanX04 | not yet run | |
| HumanX04Interlude | not yet run | |
| HumanX05 | not yet run | |
| HumanX06 | not yet run | |
| HumanX06Finale | not yet run | |
| NightElfX01 | finished | Own victory in a run of its own (the question above); NightElfX02 loads. The sweep has not reached it yet |
| NightElfX02 | not yet run | |
| NightElfX03 | not yet run | |
| NightElfX04 | not yet run | |
| NightElfX04Interlude | not yet run | |
| NightElfX05 | not yet run | |
| NightElfX06 | not yet run | |
| NightElfX06Interlude | not yet run | |
| NightElfX07 | not yet run | |
| NightElfX08 | not yet run | |
| NightElfX08Finale | not yet run | |
| OrcX01 | finished, scripted win | back to the menu; 1.7 simulated min |
| OrcX02 | finished, scripted win | OrcX03a.w3x loads; 6.1 simulated min |
| OrcX03a | not yet run | |
| OrcX03b | not yet run | |
| UndeadX01 | not yet run | |
| UndeadX01Interlude | not yet run | |
| UndeadX02 | not yet run | |
| UndeadX02Interlude | not yet run | |
| UndeadX03 | not yet run | |
| UndeadX04 | not yet run | |
| UndeadX05 | not yet run | |
| UndeadX06 | not yet run | |
| UndeadX07a | not yet run | |
| UndeadX07b | not yet run | |
| UndeadX07c | not yet run | |
| UndeadX07Interlude | not yet run | |
| UndeadX08 | not yet run | |
| War3XBonusCredits | not yet run | |
| War3XRegularCreditsIce | not yet run | |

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

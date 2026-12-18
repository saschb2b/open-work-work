# Warcraft III Player AI

## Goal

Implement server-side computer players through Warcraft III's authoritative AI scripts and gameplay paths. The first acceptance target is ROC `Maps/Campaign/Human02.w3m`: the map calls `StartCampaignAI(Player(0), "h02_red.ai")`, and the Blackrock Orc player must execute that script against `Player(1)`.

This is player AI, not unit AI. Blizzard's AI script requests economy, production, defenders, captains, and assaults. Existing construction, training, movement, harvesting, and combat state machines perform the resulting actions.

See [Player AI Postmortem](player-ai-postmortem.md) for the final architecture assessment, evidence from the archived scripts,
implementation lessons, and rules for future work.

## Authoritative Sources

Use these sources in priority order:

1. `Scripts/common.ai` and the requested campaign or melee `.ai` file from the active MPQ set.
2. The map's `war3map.j`, W3I player setup, resource triggers, restrictions, and alliances.
3. Typed SLK/profile rows for costs, prerequisites, food, builders, and producers.
4. Existing server-side construction, training, order, pathing, and fog-of-war APIs.

Do not translate `h02_red.ai` into a C wave table or add map-name checks. `Scripts/orc.ai` is a later melee-AI dependency; Human02 does not load it.

## Verified Human02 Contract

`Scripts/h02_red.ai` directly calls six `common.ai` helpers:

- `CampaignAI`
- `SetReplacements`
- `CampaignDefenderEx`
- `InitAssaultGroup`
- `CampaignAttackerEx`
- `SuicideOnPlayer`

These helpers are not six simple engine directives. Their transitive path starts Blizzard's perpetual `CampaignBasics` and `BuildLoop` threads and reaches production, harvesting, unit counts and costs, captain management, readiness, attack, command, and sleep natives. Human02 therefore requires the campaign economy/build loop and captain behavior; implementing only wave timers is not script compatibility.

`CampaignAI` chooses difficulty once. Each `Campaign*Ex` uses the easy, normal, or hard quantity; the script's final branch gives an unsupported higher difficulty the hard quantity. The Single Player campaign difficulty selector stores `wc3_campaign_difficulty`; for stock ROC/TFT campaign map paths `G_SpawnEntities` seeds `GetGameDifficulty()` from it before map startup, so campaign AI sees the selected Easy/Normal/Hard value unless the map later changes game difficulty itself. Non-campaign maps retain the existing Normal default.

### Defender Requests

| Unit | Easy | Normal | Hard |
|---|---:|---:|---:|
| Headhunter | 1 | 1 | 1 |
| Grunt | 1 | 1 | 2 |
| Raider | 0 | 0 | 1 |

Replacement counts are 0, 1, and 3 for easy, normal, and hard.

### Assault Schedule

`M2`, `M3`, and `M4` are 120, 180, and 240 seconds. `SuicideOnPlayer` adds each delay to a cumulative `sleep_seconds` deadline, starts preparing before that deadline based on missing-unit production estimates, forms a captain, and waits for readiness or timeout. It then calls `SuicidePlayer` and waits for the assault captain to become empty. The values below are nominal deadlines, not unconditional launch instants.

| Wave | Nominal time | Composition by difficulty |
|---|---:|---|
| 1 | 2 min | 2 Grunts; 1/1/2 Headhunters |
| 2 | 4 min | 2 Grunts; 2/2/3 Headhunters |
| 3 | 7 min | 4 Grunts; 0/0/2 Raiders; 1 Headhunter |
| 4 | 9 min | 3 Grunts; 1/1/3 Headhunters |
| 5 | 12 min | 1/1/3 Grunts; 0/0/2 Raiders; 4 Headhunters |
| 6 | 15 min | 4/4/5 Grunts; 1/1/2 Headhunters |
| 7 | 19 min | 2/2/3 Grunts; 0/0/2 Raiders; 3/3/4 Headhunters |

Waves 5-7 repeat with cumulative delays of 3, 3, and 4 minutes. Acceptance tests must check preparation, readiness, timeout, captain-empty waits, and difficulty quantities rather than exact launch timestamps alone.

The map's authored resource setup and recurring resource triggers remain authoritative. Production must pay ordinary costs, but tests must not require the AI to operate without grants that the map intentionally provides.

## JASS-Derived Controller Model

`common.ai` describes the division of responsibility more precisely than a generic planner design would:

- **The script owns policy and scheduling.** `StartThread`, `Sleep`, `BuildLoop`, `CampaignBasics`, and attack functions form cooperative concurrent loops. `BuildLoop` runs every two seconds; `CampaignBasics` runs every five seconds and staggers its first repeated pass by player number. Do not add a second C think scheduler around those loops.
- **Production is an ordered desired-count program.** `SetBuildUnit`, `SetBuildUpgr`, and `SetBuildExpa` append typed requests. `OneBuildLoop` scans them in script order. An unaffordable unit or expansion stops that pass, preserving priority over later requests; an upgrade attempt does not stop the scan.
- **Unit requests are declarative.** `SetProduce(qty, id, town)` asks the engine to move the current count toward a target at any town (`-1`) or a specific town. It is not an instruction to spawn `qty` units immediately.
- **The script performs virtual resource reservation.** `StartUnit` computes the unmet desired count, limits the immediate request to what current virtual gold/lumber can afford, then debits the full unmet amount from the pass-local totals before scanning later requests. Engine actions still perform real payment and legality checks.
- **Counts use equivalence classes.** `TownCountEx` treats upgraded halls/towers and transformed units as satisfying requests for their base form. Native counts must expose the raw facts expected by this JASS helper; C must not add a competing hardcoded substitution policy.
- **Economy assignment is periodically rewritten.** `InitAI` calls `StopGathering`; `CampaignBasicsA` then clears and reapplies desired gold/lumber worker counts per town. When the defense captain is fighting, campaign wood demand becomes zero temporarily.
- **Defense and assault are distinct captain roles.** `ATTACK_CAPTAIN`, `DEFENSE_CAPTAIN`, and `BOTH_CAPTAINS` are explicit. Defender requests persist in `defense_*`; each wave resets and repopulates transient `harass_*` min/max requests. `CaptainInCombat(false)` refers to defense work while attack formation uses `CaptainInCombat(true)`.
- **`SetAssaultGroup(qty, max, unitid)` separates production baseline from formation cap.** Stock `common.ai` stores `qty` in `harass_qty` and `max` in `harass_max`. `BuildAttackers` and `PrepTime` plan against `qty`, while `FormGroup` requests `max` when that many completed units exist, all completed units when the count is between `qty` and `max`, and `qty` when the completed count is below baseline. `qty == 0` makes a type optional: the entry is omitted when none are complete, but existing completed copies may be absorbed up to `max`. Entries append rather than merge, so duplicate rawcodes generate separate additive `AddAssault` requests. Open Work Work's assault backend therefore consumes each `AddAssault(qty, id)` call as **additional** roster demand; persistent `AddDefenders` remains idempotent per-type total reconciliation.
- **Attacks are blocking script procedures.** `SuicideOnPlayer` does not enqueue a fire-and-forget order. It prepares and fills the attack captain, starts the player assault, then yields until combat and captain-empty conditions finish or time out before the script advances.
- **`CommandAI` is a per-player ordered interrupt channel.** `CommandsWaiting`, `GetLastCommand`, `GetLastData`, and `PopLastCommand` support polling and interruptible sleeps. Preserve command/data pairing and determine FIFO versus LIFO behavior from authoritative runtime evidence before implementing it; do not model this as one overwriteable flag.
- **AI mode is native state.** `StandardAI` and `CampaignAI` select different flee, repair, hero, targeting, timed-life, and artillery policies through setter natives. These settings belong to the player AI runtime even when Human02 does not exercise every one. `SetPeonsRepair` now consumes the existing Repair-family autocast path rather than inventing a second repair scheduler: each active bot reconciles owned repair-capable workers to the requested state, including workers created later through JASS `CreateUnit`. The established nearest-valid target scan, normal Repair order, pathing, target masks, costs, and repair rates own the actual work.
- **Alliance capabilities are independent and directional.** Combat/targeting friendship is `ALLIANCE_PASSIVE`; `SHARED_VISION`, `SHARED_XP`, and control flags do not independently make a target friendly. `SetPlayerAlliance` changes only the source player's relation, so Blizzard/map helpers must author the reverse direction separately when they require mutual alliance.
- **Unit-target Move is persistent follow.** Smart on a passive allied unit (after higher-priority interactions such as Repair) and explicit target `move` retain the live unit as `orders->follow_target`. The follower uses its acquisition range as the stand-off distance, auto-acquires nearby hostiles, and resumes the retained follow after combat. Point Move, Attack-Move, Patrol, Stop, and Hold Position replace that default movement goal.
- **Local acquisition is controller-agnostic.** `G_FindNearestEnemy` uses the acquiring unit owner's directional `PASSIVE` relation; it is not restricted to fights where one side is the human slot. This allows an allied computer Hero to defend against another computer player while keeping Neutral Passive out of ordinary acquisition. Neutral-owned units still do not initiate through `ai_stand`.
- **Kill XP honors shared XP.** Nearby living, unsuspended Heroes owned by the killer or covered by the killer player's directional `ALLIANCE_SHARED_XP` participate in one recipient set. The victim's available XP is divided by that set before per-receiver modifiers are applied. Neutral Aggressive victims use `HeroFactorXP` by receiving Hero level; enemy player units do not. `MaxLevelHeroesDrainExp=0` excludes capped Heroes from the divisor, and the receiving player's XP handicap scales the final award. A forced kill against a `PASSIVE` ally awards no Hero XP. If the nearby set is empty and `Misc/GlobalExperience` is enabled, the same eligibility rules are retried without the `HeroExpRange` distance gate.

`Blizzard.j` adds map-facing lifecycle rules:

- `MeleeStartingAI` starts a race script only for slots that are both playing and computer-controlled.
- After melee startup, `ShareEverythingWithTeamAI` grants shared vision, shared control, and shared advanced control between co-allied computer players. Legal action and observation checks must honor these authored alliances when melee support is added.
- `PauseAllUnitsBJ` calls `PauseCompAI` for every computer-controlled slot while separately pausing units. `PauseCompAI` must therefore be harmless when that player has no active AI VM.
- Melee hero items and several other AI-adjacent behaviors remain ordinary map triggers. AI implementation must not absorb responsibilities already owned by `Blizzard.j`.

These functions point to a script-compatible executor with authoritative native services, not a replacement C strategy engine. Utility scoring and search may later complement melee tactics, but they must not reinterpret the campaign script's queue, timing, or captain state.

## VM And Lifecycle Contract

The map VM is `level.vm`. It loads `Scripts/common.j`, `Scripts/Blizzard.j`, and `war3map.j`, and `G_RunFrame` pumps its coroutine queue.

A root from `jass_newstate()` owns independent globals, functions, and coroutines. One serialized AI VM per started computer player is therefore the intended model:

```text
war3map.j StartCampaignAI(player, script)
                    |
                    v
       player-owned AI VM root
  common.j -> common.ai -> requested .ai
                    |
                    v
       player-bound AI native context
                    |
                    v
       authoritative game operations
```

    The root also owns every parsed program and the declaration names borrowed from its AST. `jass_close` must release coroutine stacks and locals first, then globals, functions, types, and finally parsed programs; freeing the AST earlier invalidates borrowed names, while omitting it leaks every AI restart.

Before adding roots, fix and test ownership:

- close the map VM and all AI VMs before level reset and shutdown;
- bind the AI player explicitly while an AI coroutine runs and restore prior context afterward;
- keep VM execution serialized because `jass_host` and several current-context variables are process-global;
- audit declaration/program ownership in `jass_close`, not only coroutine cleanup;
- pause sleeping and runnable AI coroutines without affecting the map VM;
- retain one ordered command/data collection per AI player for `CommandAI` and the `CommandsWaiting` family, with removal order verified before implementation;
- stop AI on restart, player removal, victory/defeat, and map unload.

**When the script runs.** `StartMeleeAI` and `StartCampaignAI` run the new script's `main` up to its first wait
before the native returns (`G_BotRunNow`). After that, `G_BotRunFrame` resumes it each frame through `G_BotStep`.
Both dispatch the triggers of the orders the script gave in that same step (`G_RunEventsNow`). On Plunder Isle,
1.29.2 logged the first `HarvestWood` pass before the map script's next line, then passes at 1.000 and 2.000 s from a
`Sleep(1.0)` loop. Before this, ours ran `main` a frame later and its orders' triggers a frame after that, so every
pass came 0.2 s late (#1230, `t_ai_pass_phase.c`). A C caller of `G_BotStart` (tests, a replacement inside the AI)
still leaves the first step to the next frame.

**Melee AI slot eligibility.** In 1.29.2, calling `StartMeleeAI` for a playing user (controller 0, slot 1)
or an empty user (0, 0) left the player's name and production alone. A playing computer (1, 1) changed its name
in the AI's first statement, before the call returned, and recorded two Footman starts and one completion at
24 seconds. The empty computer controls (1, 0) also produced no AI pass. Before the fix, the native test ran the
marker and trained on the user slots too. `wc3_ai_start_slots.*` covers the gate, training and the separate
campaign and direct starts. The LEFT state and other controller types retain their existing handling.
[#2341](https://github.com/saschb2b/open-work-work/issues/2341)

Do not allocate active AI merely because W3I says `MAP_CONTROL_COMPUTER`. Human02 has several computer slots, but only the player passed to `StartCampaignAI` owns this script. The native call starts or replaces the player's AI; `PauseCompAI` controls it.

## Gameplay Boundary

AI code issues legal game actions; it does not select units, operate menus, synthesize client commands, grant resources, or write movement/combat thinker fields.

Start with narrow shared operations rather than a speculative universal dispatcher:

- extract construction initiation from `build_menu_send_builder` into a builder/building/point operation;
- route menu placement and `IssueBuildOrder*` through it;
- expose training through the existing capability, tech, prerequisite, cost, food, queue, charge/refund, and completion paths;
- wrap existing immediate, point, and target orders with owner and visibility validation;
- return a typed failure reason so script-native state can wait, retry, or report an impossible request.

The menu remains a client adapter. Authoritative state remains in `GAMECLIENT`, entities, and typed metadata.

## Fog Of War

Fog grids are currently updated only for players marked `client_connected`. Add an independent consumer mask or reference count for started AI players; do not fake network connections.

AI may inspect its own and allied state. Live enemy selection and target orders must pass `G_FowPlayerCanSeeEntity`. Remember hidden contacts only as entity number plus last-seen type, position, coarse health, and observation time. Resolve and revalidate an entity immediately before use; never retain a live hidden pointer.

The target player passed explicitly by `SuicideOnPlayer` is authored script data, not an observation leak. Selecting that player's current hidden units would be a leak.

## Implementation Plan

### Phase 0: Executable Contract And Diagnostics

- Add an archive-backed test that creates an AI VM and loads `Scripts/common.j`, `Scripts/common.ai`, and `Scripts/h02_red.ai` from the active archive set.
- Bind `Player(0)`, call the AI script's `main`, and report the exact first unresolved native or runtime error.
- Add `ai_debug` diagnostics for VM lifecycle, native calls, requests, captain state, action results, and timing. Keep detailed traces behind `WC3_DEBUG_AI` or `ai_debug`.
- Verify the Human02 map call, player controllers, target player, difficulty, and resource triggers in ROC and TFT data.

Exit: the unchanged script parses and reaches a deterministic, player-attributed unsupported-native diagnostic. Gameplay is unchanged.

### Phase 1: AI VM Ownership

- Add a fixed `MAX_PLAYERS` array of private AI owners to level state; do not widen network structs.
- Give each started player an independent VM root, requested script name, mode, pause state, and diagnostic counters.
- Load `common.j`, `common.ai`, then the requested script and start `main` as a coroutine.
- Make player binding/restoration explicit around every resume.
- Implement start, replace, pause, resume, stop, level reset, and shutdown.
- Close the existing map VM correctly before `memset(&level, 0, ...)`.

Tests: two AI roots have independent globals and sleepers; map callbacks restore context; pause freezes only the selected AI; replacement and unload leave no runnable coroutine or owned VM.

Exit: two no-op AI scripts can run, sleep, pause, resume, and shut down independently.

### Phase 2: Authoritative Construction, Training, And Orders

- Extract `G_IssueBuildOrder(builder, building, point)` from menu state.
- Adapt `build_menu_send_builder`, `IssueBuildOrder`, and `IssueBuildOrderById` to the shared operation.
- Add an authoritative training entry point around existing queue and payment logic.
- Add player-bound wrappers for immediate, point, and target orders.
- Define reason codes for wrong owner, dead/busy actor, unknown capability, missing prerequisite, insufficient gold/lumber/food, full queue, hidden/invalid target, blocked placement, and unreachable destination.

Tests cover every reason and its successful inverse. Include Human and Orc construction lifecycle tests because Human02 builds Orc structures.

Exit: a computer-owned worker can build and harvest, a producer can train, and a unit can move and attack without selection or menu state.

### Phase 3: AI Native Closure

Implement the transitive `common.ai` surface in executable vertical slices, rerunning the archive-backed script test after each slice:

1. Context and scheduling: `GetAiPlayer`, `Sleep`, `StartThread`, difficulty, command queue.
2. Queries: own unit/town counts, completion state, costs, mines, buildings, upgrades, ignored units, and unit liveness.
3. Economy/production: `SetProduce`, `SetUpgrade`, expansion hooks used by the active path, harvesting, and stop-gathering.
4. Campaign settings: campaign mode, replacement count, flee/repair/chopping flags, timed-life policy, and required setup calls.
5. Captains: create/reset captains, add assault units/defenders, readiness/full/empty/combat/retreat state, guard posts, and home/target operations.
6. Assault: `SuicidePlayer` and the legal orders needed to move the selected captain toward the authored target player.

Use explicit diagnostics for every unresolved native or unsupported semantic. A no-op is acceptable only when authoritative Human02 behavior proves that the call has no observable effect; document the reason at the implementation.

Exit: `CampaignAI` starts both periodic threads, defender requests persist, attack requests fill through ordinary production queues, and the first assault completes through script control flow.

Implemented query subset: `GetUnitCount` and `GetPlayerUnitTypeCount` include live queued/constructing units because `common.ai` compares them against desired totals; `GetUnitCountDone` excludes training and active construction. All three exclude dead entities, except that a Hero in an Altar's revive queue counts as a unit in production ([Hero Revival And New Heroes](#hero-revival-and-new-heroes)). `GetUnitGoldCost`, `GetUnitWoodCost`, and `GetUnitBuildTime` read typed `UnitBalance.slk`; `GetUpgradeLevel` and `UnitAlive` read authoritative tech and entity lifecycle state. `GetHeroId` and `GetHeroLevelAI` expose the temporary Hero rawcode/level context while a `SetHeroLevels` callback executes. The callback is evaluated synchronously in an isolated JASS scratch state and its returned ability rawcode is passed through ordinary `G_HeroLearnSkill`, so candidate-skill, required-level, max-rank, and skill-point rules remain shared with human Heroes. Newly trained and immediately JASS-created AI Heroes receive the callback when ready, and each subsequent level transition invokes it after the new skill point is awarded. `SetPeonsRepair` is reconciled for existing owned units when its policy changes, for units that finish training, and for immediately usable units created through JASS `CreateUnit`. `UpgradeData.slk` provides authoritative base/increment research costs and times. `GetUpgradeGoldCost`/`GetUpgradeWoodCost` expose the next researched level, and `SetUpgrade` now selects a legal owned producer and enters the normal `G_QueueResearch` path, so requirements, payment, queueing, in-progress locking, events, cancellation, and completion stay shared with human research. Expansion planning remains unresolved.

`StopGathering` stops only the invoking bot's units whose active movement belongs to lumber, gold, or wisp harvesting. It releases workers hidden inside gold mines through the ordinary mine-membership lifecycle, preserves carried resources, and leaves unrelated orders and other players untouched. A bounded ROC Human02 run now passes this call and reports `CreateCaptains` as the next unresolved native.

`CreateCaptains` initializes bot-owned assault and defense captain state and discards prior membership when scripts recreate captains. A bounded ROC Human02 run now passes captain creation and reports `IgnoredUnits` as the next unresolved native while translating campaign defender requests into build totals.

`CaptainInCombat(attack)` selects the assault or defense roster and returns true when any live member has a valid `combatentity`; stale, removed, or dead targets are cleared through `unit_affectingcombat`. A bounded ROC Human02 run now passes the defense economy check and reports `AddDefenders` as the next unresolved native.

`AddDefenders(qty, id)` idempotently fills the defense captain from live, completed, owned units of the requested type without stealing members already assigned to either captain. `common.ai` separately owns the production request; the boolean result reports whether the requested roster quantity is currently satisfied. A bounded ROC Human02 run now passes defender assignment and reports `FillGuardPosts` as the next unresolved native.

`InitAssault` starts a fresh forming attack captain without disturbing the defense roster. Each `AddAssault(qty, id)` adds that request to the captain's desired total and idempotently reserves live, completed, owned units of the requested type without stealing defense members; its boolean result reports whether that typed request is currently filled. This matches `FormGroup`, which rebuilds the roster on every retry before testing captain fullness and readiness.

`CaptainGroupSize`, `CaptainIsEmpty`, and `CaptainIsFull` inspect the attack captain and count only live roster members. Fullness compares that count with the accumulated desired total; a fresh zero-desire captain is therefore both empty and full, allowing Blizzard's zero-unit formation path to complete. Dead and removed members remain harmless stale references until the next `InitAssault` rebuild.

`SuicidePlayer(target, check_full)` launches the live attack captain against the target player's valid, visible units, falling back to the bot's staged point when no target is visible. Hidden live units are excluded before nearest-target selection; `S_AttackCanTarget` also rejects hidden targets, so both selection and ordinary order validation enforce player-relative invisibility. With `check_full`, an undersized captain remains forming and returns false so `common.ai` can retry. Once the deadline permits a partial wave, the same native launches any live roster members, records the staged goal when available, marks the captain active, and returns true. `wc3_bot.suicide_player_skips_nearest_hidden_target_for_visible_enemy` covers a hidden nearer enemy and a farther visible enemy; removing the visibility predicate makes it fail by selecting the hidden unit.

### Captain Readiness Provenance

The authoritative reference is the ROC demo `data/Warcraft3demo/Game.dll`, SHA-256
`286823c37a1083e91f07d040e46a9df7af4c4952e01fcbba460589bd4e297654`. It is a PE32 x86 image linked by
Microsoft linker 6.0, timestamped September 14, 2002, with image base `0x6f000000`. The native wrappers are at
`0x6f30f6b0` (`CaptainReadiness`), `0x6f30f700` (`CaptainReadinessHP`), and `0x6f30f750`
(`CaptainReadinessMa`); all call the calculator at `0x6f3122e0`. The wrappers pass `(1, 1)`, `(1, 0)`, and `(0, 1)`
respectively. In this build the first two flags select the same HP result, while the mana wrapper selects mana.

For each selected stat, the calculator sums current and maximum values separately for live heroes and live non-heroes,
computes each aggregate percentage, and returns the lower category. It does not average per-unit percentages. Its
fixed-real divider returns `1.0` when numerator and denominator are equal, including `0/0`, so an absent category and a
category containing only mana-less units score 100%. Conversion to the JASS integer truncates toward zero. In compact
form, with category $c \in \{\text{hero}, \text{unit}\}$:

$$
R_c = \begin{cases}
100 & \text{if } \sum current_c = \sum maximum_c \\
100 \cdot \dfrac{\sum current_c}{\sum maximum_c} & \text{otherwise}
\end{cases}, \qquad readiness = \operatorname{trunc}(\min(R_{hero}, R_{unit})).
$$

Archive `Scripts/common.ai` independently establishes intent rather than the formula: `FormGroup` waits for
`CaptainReadiness() >= 50`, and `CommonSleepUntilTargetDead` retreats at `CaptainReadinessHP() <= 40`. Stock
`common.ai` declares but does not call `CaptainReadinessMa`. Jassbot documents all three declarations as integer natives
present since patch 1.00, but supplies no behavioral comments; do not use that declaration-only page to infer the math.

Reproduce the evidence with:

```sh
shasum -a 256 data/Warcraft3demo/Game.dll
rabin2 -I data/Warcraft3demo/Game.dll
r2 -q -e bin.cache=true -A -c 's 0x6f3122e0' -c pdf -c q data/Warcraft3demo/Game.dll
build/bin/mpqtool -mpq 'data/Warcraft III/War3.mpq' cat Scripts/common.ai | grep -n -C 8 CaptainReadiness
```

`AddGuardPost` stores persistent typed map positions authored by campaign AI and tracks how many replacements each post has consumed against the bot's current `SetReplacementCount` limit. `FillGuardPosts` first reserves completed owned units not already assigned to captains or another post; when no spare exists and that post still has replacements, it requests one ordinary trained unit through `SetProduce`/`SP_TrainUnit`, marks that replacement pending so repeated fill passes cannot duplicate the queue request, and decrements the post budget only after training is accepted. The retail default replacement limit is three until `SetReplacementCount` changes it. Assigned guards contribute to `IgnoredUnits`. `ReturnGuardPosts` preserves valid combat targets and returns idle guards that drift more than the documented 82.006 world-unit tolerance from their authored position. Human02 defines no posts, so its periodic fill/return cycle remains observably empty.

TFT `common.ai` uses JASS `debug call`, `debug set`, and `debug if` statements. The parser preserves the following ordinary statement as an AST node marked `TF_DEBUG`, and release execution skips that node. Parser failures now report the source line and next token, while staged bot loading identifies `common.j`, `common.ai`, or the requested script separately.

`DisplayText`, `DisplayTextI`, `DisplayTextII`, and `DisplayTextIII` are AI diagnostics, not client UI messages. They write one player-prefixed line to `stderr`, decode Blizzard's literal `\\n`, and substitute only the native family's zero to three `%d` values into a bounded buffer; unknown format sequences remain literal. With these diagnostics and `GetUnitBuildTime`, a bounded TFT Human02 run starts `h02_red.ai`, reports its authored wave estimates, and completes 6000 frames without a parser, unresolved-native, or JASS runtime error.

For a campaign AI trace, build with `WC3_DEBUG_AI=1` and set `wc3_ai_trace 1`.
Each Blizzard `DisplayText*` trace then gets a neighboring `WC3_AI_TRACE` record
with simulation time, player, script, current JASS function, and call chain.
This instruments the engine-side display native; it does not modify retail map
or common AI scripts.

For low volume gameplay tracing, build with `WC3_TRACE_AI=1`. It logs accepted
unit production requests and unit queue/completion, upgrade queue/completion,
building start/completion, assault formation progress, scripted wave targets,
explicit attack targets, and when the AI script's `main` coroutine returns. If an
AI coroutine remains yielded, one wait summary per coroutine is printed every 10
simulation seconds with its function, call chain, elapsed wait, and scheduled
wake time. These traces include the simulation timestamp, AI player, and script
path; they do not trace every JASS native or modify retail scripts.
`WC3_TRACE_AI` is separate from the broader `WC3_DEBUG_AI` diagnostics.

Human02's allied Uther patrol is map-trigger driven rather than an engine Patrol order. `Trig_Uther_Patrol_to_01_Actions` and `_02_Actions` issue alternating point `attack` orders; the corresponding region-entry triggers disable themselves, wait 12 seconds with `TriggerSleepAction`, enable the opposite reach/patrol triggers, and execute the next leg. Region conditions identify Uther through `GetEnteringUnit()`, so that native must return `JASSCONTEXT.unit` (the event subject), not `JASSCONTEXT.trigger`. Returning the trigger handle causes the generated `GetEnteringUnit() == <Uther>` condition to fail after the first leg and permanently stops the scripted patrol.

`IgnoredUnits` counts live, matching, bot-owned members across the assault and defense captain rosters. `common.ai` adds this value to desired production because captain members still contribute to `TownCount` after assignment away from town duties. A bounded ROC Human02 run now passes this query and reports `CommandsWaiting` as the next unresolved native.

`CommandAI` appends to a per-player command stack; `CommandsWaiting`, `GetLastCommand`, `GetLastData`, and `PopLastCommand` expose Blizzard's newest-command consumer contract to the bound bot VM. Empty reads return zero, commands remain isolated by player, and pending storage is released on bot replacement or shutdown.

`ClearHarvestAI` starts a fresh assignment pass; `HarvestGold` and `HarvestWood` reserve each live owned worker at most once across that pass. A worker is a unit whose abilities gather the resource, for every race ([gathering](player-ai-gathering.md)). Town IDs are the player's towns in the order their halls (units whose classification list names TownHall, `UNIT_TYPE_TOWNHALL`) were first seen finished, and a town keeps its ID when its hall is lost ([Towns Outlive Their Halls](#towns-outlive-their-halls)). Workers and mines are selected by geometric distance to that town, trees from the town's woodcutting list in turn ([gathering](player-ai-gathering.md#the-woodcutting-list)); workers already carrying either resource return it before taking a new collection order. Missing towns or resources leave the requested quota unfilled rather than borrowing another town. A bounded ROC Human02 run now executes this economy loop and reports `CaptainInCombat` as the next unresolved native.

TFT `Blizzard.j` calls `SetAllItemTypeSlots(11)` and `SetAllUnitTypeSlots(11)` during neutral-building initialization before either campaign map starts. Stock capacities are level defaults propagated to existing units; `SetItemTypeSlots` and `SetUnitTypeSlots` provide per-unit overrides, and later spawns inherit the current defaults. Neutral shops consume `Sellitems` or non-Hero `Sellunits` plus their authored stock fields for shared purchase/restock behavior; Tavern/Hero sales remain separate work. See [Neutral Shops And Mercenary Camps](neutral-shops.md).

`EnableUserUI` is separate from `EnableUserControl` and must not be treated as a gameplay-command authorization gate. Warcraft uses it to suppress UI affordances such as unit/ability/item hover presentation and tooltips; disabling it does not make world selection, point targeting, Smart orders, inventory actions, research, or menu commands inert. Open Work Work records the per-client state for the presentation path, while `EnableUserControl` remains the control/input policy native. Gating `select`/`point`/`smart` on `EnableUserUI(false)` caused campaign fade/filter calls to leave ordinary mouse selection apparently dead after the rebase. Bounded TFT runs can still execute the native without a JASS error; client-side suppression of the corresponding hover/tooltips remains presentation work rather than server command filtering.

World selection itself may be updated before a reserved player slot has completed `ClientBegin` (notably in in-engine tests). In that state `CMD_Select` updates the authoritative selection and marks command presentation dirty, but defers portrait/info/inventory/command-bar serialization until the client is connected. Do not make selection correctness depend on an initialized server UI transport buffer.

Internal engine ownership uses `bot_t`, `level.bots`, and `G_Bot*`. Blizzard's exported JASS names retain `AI` because that spelling is part of the archive script ABI. Campaign/melee mode, replacement count, and the ROC/TFT policy toggles are persisted on each bot for the later production and captain consumers.

### Phase 4: Human02 Completion

- Run `h02_red.ai` unchanged.
- Preserve cumulative deadlines, preparation lead time, 50% readiness check, overdue launch, captain combat/empty waits, replacement count, and repeated waves 5-7.
- Recover through ordinary script polling when workers, producers, or units die, queues fill, placement fails, or resources are temporarily insufficient.
- Stop cleanly on pause, restart, player removal, victory/defeat, and map unload.

Tests assert all defender and wave quantities at easy, normal, and hard; cumulative deadlines; understrength timeout; casualty replacement; and the repeating 5-7 cycle.

Exit: bounded ROC and TFT Human02 runs show Blackrock producing and sending the authored forces toward player 1 with no client input, hidden grants, leaked VMs, or unbounded entity growth.

### Phase 5: AI Fog Consumer

- Decouple fog-grid updates from `client_connected` by registering started AI players as consumers.
- Build visible-opponent and last-seen snapshots from the server FOW query.
- Reject target actions against currently hidden entities while allowing movement toward remembered positions.
- Cover shared vision, lost vision, stale entity numbers, death, and player teardown.

Exit: hidden enemy movement cannot change current AI target data, while ordinary Human02 player-target assaults still navigate toward legal known goals.

### Phase 6: Event Acceleration And Budgets

Blizzard's campaign loops already reconcile counts on bounded two/five-second cadences. Events are an optimization and responsiveness layer, not a Human02 prerequisite.

- Observe game events and harvesting messages without consuming, reordering, or mutating map-trigger delivery.
- Mark affected cached facts dirty and wake only the relevant work.
- Keep script polling as authoritative recovery after dropped or overflowed notifications.
- Add bounded per-resume work and action-rate counters. Preserve script timing; do not impose an arbitrary 350 ms think interval on JASS coroutines.

Exit: event observation changes latency only, overflow self-recovers through polling, and diagnostics show bounded work and action rates.

### Phase 7: Melee And Advanced Tactics

After Human02 is complete:

- implement `StartMeleeAI` with `Scripts/orc.ai`, then other race scripts;
- add scouting, expansion, opponent memory, and utility arbitration only where Blizzard's melee scripts require or benefit from them;
- evaluate richer squad movement or bounded tactical search only at local squad contacts;
- add replayable decision/action traces and repeated evaluation across maps, opponents, and seeds before tuning tactical quality.

This phase is not part of Human02's definition of done.

Full multiplayer melee AI is tracked by [upstream OpenRealm issue #215](https://github.com/corepunch/open-realm/issues/215). A two-player
Booty Bay lobby with an Orc computer slot reaches `MeleeStartingAI`, starts the unchanged `Scripts/orc.ai`, and uses the
same per-player VM as campaign AI. The first confirmed melee-only registration is `SetHeroLevels(function SkillArrays)`:
the callback is retained as VM-owned bot policy rather than eagerly called during `StandardAI` startup. When an AI-owned
Hero gains a level, the callback is evaluated synchronously once per crossed level with `GetHeroId()` and
`GetHeroLevelAI()` set for that Hero/level; its returned ability rawcode enters ordinary `G_HeroLearnSkill` validation.

Which heroes a melee computer trains is `common.ai`'s `PickMeleeHero`: it draws among four heroes per race when
`VersionCompatible(VERSION_FROZEN_THRONE)` and among the first three otherwise, so the Blood Mage, Shadow Hunter,
Warden and Crypt Lord appear only in The Frozen Throne. The edition also sets the melee start in `Blizzard.j`
(`VersionGet() == VERSION_REIGN_OF_CHAOS`: 750 gold and 200 lumber against 500 and 150, the random hero roll, the
twinked-hero limit). The natives answer from `fs_expansion`
([the JASS contracts](custom-map-script-contracts.md#jass), `wc3_version.*`).

TFT melee initialization adds `Amic` to each starting town hall and marks it permanent before race AI starts.
`UnitAddAbility` and `UnitRemoveAbility` therefore maintain per-unit runtime additions and suppressions over immutable
`UnitAbilities.slk` rows; `UnitMakeAbilityPermanent` records which present abilities survive later unit-type changes.
Duplicate adds, absent removes, and permanence requests for absent abilities return false. Runtime skill queries consume
the same overlay, and entity removal, level shutdown, and test resets release its storage.

Each computer slot's AI level comes from the lobby: Custom Game's and the LAN lobby's name popup offers Computer
(Easy), (Normal) and (Insane) (GlobalStrings `COMPUTER_NEWBIE/NORMAL/INSANE`), `lobbySlot_t.difficulty` carries it
(`wc3AiDifficulty_t`, `games/warcraft-3/common/difficulty.h`), and `G_InitMapPlayerSlot` stores it in
`playerScript_t.ai_difficulty`. A game without a lobby (campaign, direct `+map`) plays Normal. `GetAIDifficulty`
returns it as an `aidifficulty` handle; AI-script `MeleeDifficulty()` returns it for the AI's own player on the
`common.ai` integer scale. Do not return the handle payload from `MeleeDifficulty`: the enum values are
`AI_DIFFICULTY_NEWBIE/NORMAL/INSANE = 0/1/2`, while `common.ai` uses `MELEE_NEWBIE/NORMAL/INSANE = 1/2/3`. The
difficulty-dependent behaviour is Blizzard's own: `common.ai` and the race scripts branch on `MeleeDifficulty()`
(`mpqtool -mpq War3x.mpq cat Scripts\common.ai | grep -n MeleeDifficulty` lists the branches); the engine adds
nothing of its own per level. AI difficulty is
independent from map difficulty; do not derive the former from the latter, nor from race or team.
`aidifficulty` is a value-like JASS enum handle and must remain in the VM's payload-comparison type table.
`wc3_bot.melee_difficulty_uses_common_ai_integer_scale`, `wc3_api.ai_difficulty_answers_each_players_lobby_level` and
`process_map_launch.lobby_slots_reach_main_and_only_computer_starts_ai` cover the chain.

AI policy setters are state-only unless a concrete runtime consumer is documented. `SetTargetHeroes` now affects
ordinary automatic acquisition for units owned by a running AI: legal enemy Heroes are a higher-priority category, with
nearest-target selection preserved inside that category. Explicit attack orders are unchanged. `SetSmartArtillery` uses the
same bounded policy hook for siege-capable AI units, prioritizing legal structures before ordinary targets; it does not
change attack masks, ranges, or explicit orders. `SetPeonsRepair` drives the existing data-defined Repair/Repair Generic
autocast path, so authored target categories, alliances, acquisition range, resource costs, and construction-assistance
rules remain authoritative. Existing dirty-policy reconciliation applies changes to current units, and unit-ready handling
applies the policy to newly trained or created workers.

`SetUnitsFlee` steps a unit 189 straight away from the enemy whose attack lands on it under 150 life, and
`SetHeroesFlee` moves a Hero under a third of its life 1200 away ([when a computer's unit steps back](ai-unit-flee.md)). `SetHeroesTakeItems` uses the ordinary pickup order for non-combat Heroes, ranking nearby legal items by
`ItemData.prio`; `SetHeroesBuyItems` attempts the highest-priority affordable, stocked item only when its Hero is already
within an accessible shop's activation range. A Hero checks carried potions and keeps its Town Portal scroll whatever
these two settings say ([Heroes Use Their Items](#heroes-use-their-items)). `SetDefendPlayer` redirects only the defense captain to an actively
attacked, mutually allied player's position and returns it to its authored home after the threat ends. 1.29.2 sends the
computer's idle units to the attacked building or unit itself ([measured](player-ai-captain-measured.md#allied-defence), #1627). `BZ_COMPAT_GUESS`:
flee threshold/radius/cadence, item scan radius/cadence and `ItemData.prio` ranking,
purchase cadence/ranking, allied-defense scan cadence, and first-threat selection are isolated in `g_bot.c`; retail engine
policy for these details is not established. These policies use the normal order, item, and shop systems, preserving their
target, inventory, stock, access, and resource checks.

For #1575 a flat TFT map ran stock `Scripts\human.ai` with a finished Hall, Altar, two Farms, Arcane Vault,
five Peasants, a mine, 50,000 gold and 5,000 lumber. At five-second samples the level-one Paladin stayed
200 from the Vault. The computer's unit count rose from 6 to 13. Through 90.1 seconds there was no
`EVENT_PLAYER_UNIT_PICKUP_ITEM` and slot zero was empty at the end. This supplies no positive purchase
from which to infer the trigger or interval.

#### Flee and item pickup, measured

One run of `tools/parity/probes/ai-flee-pickup.j` in 1.29.2 (Plunder Isle, the Human computer at normal difficulty,
through `tools/oww.py retail`; #584) settles part of the guesses above:

- **Flee.** Each unit 1100-2400 from the computer's start had an enemy Peasant with 20000 life at it, its own life set
  5% lower every 3 s. A Mountain King was first ordered to move at 30% (not 35%), about 1100 away and away from its
  attacker, its hall lying the other way, and to attack again 1 s later, every 2 s down to 5%. A Footman stepped about
  190 back at 35% (not 40%) and attacked again in the same frame. A Rifleman stepped about 180 back from 75% on. None
  walked home, as the engine's units did until [#868](https://github.com/saschb2b/open-work-work/issues/868). Idle Footmen
  held at 10% were all walked to the start, an enemy near or not, so the danger radius is not settled.
- **Flee, measured again** (a second splice, every issued order logged with its distance and its direction; each unit
  of the computer fought by an adjacent Peasant while its life fell 1% every 2 s from 45%): a Footman's, a Knight's
  and a Rifleman's first flee order was a move 189 straight away from the Peasant (cosine 0.99) at 35%, 37% and 39%;
  a Mountain King's at 44% the same, and from 33% down a move 1200 away at each life step. From about 29% each move
  was followed in the same frame by an attack-move, and no unit left the Peasant. Some were also sent toward their
  start (a Rifleman 2751, a Mountain King 1809). The per-type thresholds are one absolute life, 150, measured with
  held life on every hit ([when a computer's unit steps back](ai-unit-flee.md)).
- **Item pickup.** A Potion of Healing created 1000, 800, 500 and 350 from an idle Mountain King near its start was
  ordered taken 0.008 s after it appeared. That is the AI's 1 s tick, not a reaction to the item: the probe's timers
  fire on whole seconds and the tick at x.008, and a Hero that could not reach an item was sent again at x.008 every
  second. One created 650 away while the Hero walked home from the last pickup was never taken in 20 s, though the
  Hero then stood idle about 940 from it. Items 1200, 1500 and 2000 away were left 20 s each; one moved
  (`SetItemPosition`) 1190 away and 20 closer every 3 s was left at 1050 and taken at 1030: 1000 past the Mountain
  King's collision of 32. The engine looks each second (`BOT_HERO_ITEM_SCAN_MS`) within `BOT_HERO_ITEM_RADIUS` (1000)
  of the Hero's edge (`G_BotNearestGroundItem`, `t_bot_item_pickup_reach.c`;
  [#869](https://github.com/saschb2b/open-work-work/issues/869)).

With these startup APIs, bounded TFT Booty Bay launches start all four unchanged race scripts without a JASS runtime
error: `Scripts/human.ai`, `Scripts/orc.ai`, `Scripts/undead.ai`, and `Scripts/elf.ai`. Keep slot type fixed at `2`
(computer) and vary the race argument from `1` through `4` when reproducing the matrix. Blizzard's physical ROC scripts
in `War3.mpq` are internally consistent. In ROC mode `FS_ArchiveFileVisible` hides only `Scripts/*.ai` from
`War3Local.mpq`, whose patched copies match TFT and are incompatible with ROC `common.ai`; localized non-AI files remain
visible. TFT mode retains the ordinary expansion archive precedence. Command tests cover both policies, so do not
register the TFT-only JASS helper `SetSkillArray` as an engine native or disable the whole localization archive.

### AI Native Inventory For Retail Melee Scripts

This inventory is based on the retail TFT `Scripts/common.ai` and the four race libraries (`human.ai`, `orc.ai`,
`undead.ai`, `elf.ai`) extracted from the installed MPQs. It follows calls reachable from each race library's `main`,
including function values passed to `StartThread` and common-library worker loops. The common library declares more
natives than these four scripts use. `StartMeleeAI` is a separate map-facing JASS native which loads a race script; it
is not declared in `common.ai`.

The same 72 `common.ai` native names are reachable for each race. The race libraries vary their calls to common helper
functions, but their reachable native surface is the same. All 72 names are registered in Open Work Work's JASS module.

Campaign scripts reach natives outside this set (`SuicidePlayerUnits`, `AttackMoveXY`, `GetBuilding`, `Unsummon`,
`CreepsOnMap`). Those, the debug natives and the two that stay unregistered (`LoadZepWave`, `GetEnemyPower`) are in
[the natives beyond the melee set](player-ai-campaign-natives.md).

### Alliance Assault Target

Stock `common.ai` uses `SetAllianceTarget(unit)` and `GetAllianceTarget()` to coordinate one shared assault target among
mutually allied melee AIs. Publishing a target stores the common value for the caller and players with mutual
`ALLIANCE_PASSIVE`; publishing `null` clears that shared value. `GetAllianceTarget` returns the stored live unit. These
natives only share target state: Blizzard scripts explicitly form groups and issue `AttackMoveKillA` orders.

Open Work Work implements this coordination contract without minimap signaling or automatic group/order behavior. Other
alliance arbitration and expiration policies remain separate compatibility work.

`RemoveInjuries()` removes dead entries and live attack-captain members below 50% health from that roster, then orders
injured units toward the invoking player's primary town hall when one exists. The AI Editor documents below 50% as
the injured threshold and describes returning injured assault units home or to a healing location. `BZ_COMPAT_GUESS`:
the exact preference between a captain home, town, and nearby Fountain of Health is unresolved; Open Work Work uses the main
town hall and keeps that destination choice inside this behavior.

### Unit Conversion

`ConvertUnits(qty, id)` consumes owned live units of source type `id` through their authored no-target metamorphosis
ability. Stock `common.ai` calls `ConvertUnits(desire, OBS_STATUE)` while satisfying a requested Destroyer count, so the
implementation treats `qty` as the desired final count of the authored target form, counts already-completed target
units first, and converts only the remaining shortfall. The native uses the ordinary spell path rather than directly
rebinding the entity, preserving ability validation, spell events, cooldown/mana handling, and the existing in-place
morph identity.

`BZ_COMPAT_GUESS`: Blizzard does not document the `qty` interpretation directly; deriving it as a desired final target
count comes from the surrounding stock `Conversions(desire, unitid)` helper and avoids over-converting when target-form
units already exist. Open Work Work's generic `CAbilityMetamorphosis` path does not yet model Destroyer Form's retail
gold/lumber/food delta, so that resource-cost parity remains separate ability work rather than special-cased AI-native
accounting.

### Unit Merging

`MergeUnits(qty, a, b, make)` is how a computer player gets Hippogryph Riders, which no building trains. Its one caller
in 1.29.2 is `common.ai`'s `Conversions(desire, unitid)`:

```jass
if unitid == HIPPO_RIDER then
    call ConvertNeeds(ARCHER)   // StartUnit(1, ARCHER) when the player has none
    call ConvertNeeds(HIPPO)
    call MergeUnits(desire,ARCHER,HIPPO,HIPPO_RIDER)
```

`Conversions` returns early once `GetUnitCount(unitid) >= desire`, runs from `SetAssaultGroup`, from every pass of
`FormGroup` (each `SuicideSleep`) and from `BuildDefenders` and `CampaignDefender`, and ignores the native's result.
So `qty` is the rider count that should stand, the script supplies one Archer and one Hippogryph at a time, and the
native is called again every few seconds until the count is reached. The campaign scripts that ask for riders as
defenders and attackers (`o04_teal.ai`, `o05_darkgreen.ai`) research `UPG_HIPPO_TAME` themselves; `elf.ai` only adds
riders that already exist to its melee waves and never researches it, so a melee Night Elf computer makes none.

`G_BotMergeUnits` therefore:

- counts the player's live, finished `make` units, and the pairs already walking to each other
  (`S_CoupleApproach`); the shortfall to `qty` is how many pairs it may still order;
- takes each free `a` unit with its nearest free `b` unit. Free means live, finished, not fighting, not already under a
  couple order, and not a member of an attack wave that has left (captain `ACTIVE` or `RETREATING`); a wave still
  forming at home and the defense captain's units may mount, which is what makes a defender rider out of the
  defender Archer and Hippogryph;
- finds the couple ability from the units themselves (`G_BotFindAbility` over the type's `abilList`, added abilities
  and hero ranks): any Couple procedure whose `DataA` is the partner type and whose `UnitID` is `make`. That is `Aco2`
  on a stock Archer and `Aco3` on a stock Hippogryph, and a map's own unit types or ability copies work the same way;
- orders the pair with `S_CastCoupleWith`, the couple button's own order onto a named partner
  ([Hippogryph Couple](hippogryph-couple.md#couple-instant)). Research (`Requires=Reht`), cooldown, cost and the
  authored `Area` hold as for a player. The unit whose row authors `DataB` (World Editor "Move To Partner": `1` on
  `Aco3`, `0` on `Aco2`) casts, otherwise the `a` unit; who walks is then the casting row's `DataB`, as for a player,
  so with the stock rows the Hippogryph flies to the Archer even when only the Archer carries a couple ability;
- returns whether `qty` units of `make` stand.

The targeted `Acoa`/`Acoh` shape has no approach: such a pair merges only when already inside the ability's `Rng`.
`ConvertUnits` shares `G_BotFindAbility` for its metamorphosis lookup.

`BZ_COMPAT_GUESS`: which units retail's native picks among several candidates (nearest pairs here) and whether it
leaves fighting units alone are not visible in the scripts.

### Threatened Town Query

`TownThreatened()` reports whether any live unit or building owned by the invoking AI is currently the target of a live
hostile unit's active Warcraft attack behavior. The name is misleading: retail-facing `common.ai` documentation records
that the native covers any owned unit/building, and stock melee AI uses it as a global defense gate before launching
attacks and while refreshing `AttackMoveKill` pursuit. Open Work Work therefore does not invent a town radius, base
classifier, or recent-damage timer.

`BZ_COMPAT_GUESS`: retail documentation establishes the broad "any owned unit/building is being attacked" condition,
but not whether the engine latches that state briefly after an attack order or damage event ends. Open Work Work currently
uses the live attack-order state itself; keep that timing choice local to `G_BotTownThreatened` if direct retail capture
later establishes a persistence window. A Footman Frenzy game says the condition is much too wide
([#2908](https://github.com/saschb2b/open-work-work/issues/2908)).

The query requires the attacker to be executing `CAbilityAttack`, to have a live owned monster/building as its current
goal, and to be hostile under the ordinary WC3 alliance/targeting rules. Attack-move waypoints, friendly force-fire,
spell/DoT damage, stale combat links, and an owned unit merely fighting an enemy do not make the town threatened unless
an enemy is actively attacking an owned unit. This keeps `TownThreatened` a read-only AI query; it does not form the
defense captain or issue any orders.

### Towered Target Query

`IsTowered(target)` reports whether a live target is defended by an attack-capable building owned by the target's
player while the target is also in that player's base area. Stock melee AI uses this before attacking an enemy expansion:
without siege support it avoids a hall that is tower-defended. Retail-facing AI documentation also records that custom
attack-capable buildings may qualify and that the defending building's authored attack/acquisition ranges do not control
the query. Open Work Work therefore classifies a defender from ordinary unit metadata (`G_UnitIsBuilding`, enabled attack slot,
non-`ATK_NONE` attack) rather than hardcoded Guard Tower/Cannon Tower/etc. rawcodes.

`BZ_COMPAT_GUESS`: Blizzard does not expose the internal base-proximity or tower-proximity radii. Open Work Work currently uses
1024 world units for each test. Those constants live only in `g_bot.c`; direct retail/native capture can replace them without
changing generic combat range, acquisition, building metadata, or the JASS API. The defending tower is required to share the
target's owner; the invoking AI player's own towers do not make an enemy expansion "towered".

### Zeppelin Purchase

`PurchaseZeppelin()` implements the `common.ai` convenience action for obtaining a Goblin Zeppelin (`nzep`). Retail-facing
native documentation says the call requires one of the AI player's Heroes near a Goblin Laboratory. Open Work Work searches
live Neutral Passive unit shops that sell `nzep`, requires a live owned Hero within the shop's authored `Aneu`/`Aall`
activation radius plus ordinary unit/shop collision reach, then delegates to `G_ShopPurchaseUnit`.

The neutral-unit shop path remains authoritative for stock/restock, resource and food checks, legal exit placement, and
unit ownership. This native does not spawn or grant a Zeppelin directly; without a qualifying Hero/shop pair it does
nothing.

### Creep Camp Query

`GetCreepCamp(min, max, flyers_ok)` searches live `PLAYER_NEUTRAL_AGGRESSIVE` creeps and returns a representative unit
from the nearest qualifying camp. Retail-facing `common.ai` documentation defines camp power as the sum of the
`UnitBalance.level` values of all creeps in that camp; the inclusive `min`/`max` bounds filter that total. When
`flyers_ok` is false, a camp containing a unit whose authored movement type is `fly` is excluded. Stock helpers use
`GetCreepCamp(0, 9, false)` for minor camps and `GetCreepCamp(10, 100, allow_air_creeps)` for major camps.

`BZ_COMPAT_GUESS`: Blizzard does not expose the internal camp-membership structure or grouping radius. Open Work Work groups
Neutral Hostile units into connected components where neighboring creeps are at most 600 world units apart, then chooses
the qualifying component nearest the invoking AI's primary town. If no town exists, the first live owned unit supplies
the search origin. The returned representative is the camp member nearest that origin. Keep this geometry confined to
`G_BotGetCreepCamp` so direct retail/native capture can replace it without changing creep ownership, unit level data, or
assault behavior.

For performance, each query first collects currently live, non-building Neutral Hostile creeps in
ascending edict-number order. Its connected-component search then visits only that compact
candidate set rather than rescanning all unrelated entities after each discovered creep.
An axis-aligned precheck skips exact radial distances for clearly separate creeps.
The list is local to each query: deaths, removals, flight type and unit positions are
observed afresh without a persistent AI cache. Membership radius, transitive grouping,
representative choice, power, flyer filtering and tie/order behavior remain unchanged.
The `wc3_bot.creep_camp_compaction_preserves_transitive_groups_and_live_eligibility`
regression covers live filtering, transitive membership and changing camp state.

### Towns Are Town Halls

An AI town is a completed unit of the player whose classification list (`UnitBalance` `type`, ROC `UnitData`) names
TownHall, which `IsUnitType(u, UNIT_TYPE_TOWNHALL)` also answers (`G_BotTown`, `G_UnitHasClassification`). The
evidence: 1.29.2 `UnitBalance.slk` marks every race's halls TownHall (`htow`/`hkee`/`hcas`, `ogre`/`ostr`/`ofrt`,
`unpl`/`unp1`/`unp2`, `etol`/`etoa`/`etoe`) plus the creep halls `ndh2`, `nntt` and the Corrupted Trees of Life, which
have no Return Resources ability; `common.ai` asks `TownHasHall` and `TownHasMine` separately and calls what
`GetEnemyBase` returns a hall. Towns used to be gold drop-offs: that missed the Necropolis and Tree of Life (their
`Arlm` returns lumber only) and every custom map whose base is a building the map marks TownHall. Footmen Frenzy 9.0
and 5.0 give each player a barracks with `utyp` `mechanical,townhall` and no return ability, and run World Editor AI
scripts whose attack loop needs `GetEnemyBase`: the search found nothing and the computer players never attacked.
`wc3_bot.enemy_base_is_a_town_hall_without_resource_return` covers both; `UnitRemoveType(u, UNIT_TYPE_TOWNHALL)`
takes a unit out of the towns. A mine belongs to the nearest gold drop-off or town (`G_BotMineOwner`), and a town's
mine may be its Haunted or Entangled mine ([gathering](player-ai-gathering.md#towns-and-mines)).

### Towns Outlive Their Halls

A town is a place, and its hall is what stands there. 1.29.2's scripts say so:

- `common.ai`: `MeleeTownHall(townid, unitid)` is `if TownHasMine(townid) and not TownHasHall(townid) then call
  SecondaryTown(townid, 1, unitid)`, and `GuardSecondary` asks `TownHasHall(townid) and TownHasMine(townid)`: the two
  are separate facts about one town. `SecondaryTown` ends in `StartUnit(1, unitid, townid)`, which compares
  `GetTownUnitCount(unitid, townid, false)` with the quantity and calls `SetProduce(1, unitid, townid)`.
- `human.ai`: "need a hall or we can't resource and make more peasants", `if c_hall < 1 and c_peasant_done >= 1 then`
  `MeleeTownHall(0, TOWN_HALL)`, also for towns 1 and 2; every opening build order starts with the same calls, and
  `orc.ai`, `undead.ai` and `elf.ai` have them for their halls.
- `undead.ai`: `harvest_gold(townid)` is `if TownHasMine(townid) then call HarvestGold(townid, 5)` for towns 0 to 3,
  with no look at the hall, and `BasicExpansion(c_mines < 2, UNDEAD_MINE)` stands before `MeleeTownHall(1,
  NECROPOLIS_1)`: a town with a mine and no hall is gathered at and counts in `GetMinesOwned`.

Towns were the standing halls themselves, so a town vanished with its hall and the next one took its ID.
`TownHasMine` was false exactly when the hall had to be rebuilt, `SetProduce` had no town to build at, and a computer
that lost its last hall kept its workers and gold and built nothing for the rest of the game.

`bot_t.towns` (`botTown_t`, `g_local.h`) now holds each player's towns by ID: the hall while it stands, and the
hall's position, which stays when the hall is gone. Every town query brings the list up to date first (`G_BotTowns`,
`g_bot.c`); nothing runs per frame, and the list is kept for human players too, because scripts ask about their
enemies' towns.

- **A lost hall leaves its town.** `TownHasHall` is false (`G_BotTown` returns NULL), the other towns keep their IDs.
- **The site keeps what the town had.** Its mine (`G_BotMineOwner` ranks towns by their sites, so `TownHasMine`,
  `TownWithMine`, `GetMinesOwned` and `GetGoldOwned` go on counting it), its units (`G_BotUnitAtTown`, so
  `GetTownUnitCount` and the town argument of `SetProduce` still pick the barracks beside the ruin) and the centre of
  the build search (`G_BotBuildNearTown`). A request that names no town (`SetBuildUnit`, town `-1`) builds at town 0's
  site, hall or none.
- **`HarvestGold` and `HarvestWood` work at a town without a hall.** The workers nearest the site gather at its mine
  and trees and carry to the drop-off their own ability finds; with no drop-off left a worker stands with its load, as
  after a player's own Gather order.
- **A finished hall that no town knows takes over the nearest town without a hall** whose site is within the build
  search's reach of it (`BOT_BUILD_SEARCH_RINGS` cells of `BOT_BUILD_GRID`, 1024 units on either axis), which is
  where `SetProduce(1, hall, town)` put it; any other new hall is a new town with the next ID. `BZ_COMPAT_GUESS`: how
  near a new hall must stand to be the old town's hall in 1.29.2 is unknown.
- **A Construction Site Indicator is no hall.** The translucent hall a build order leaves at the site is a spawned
  unit of the hall's type; `G_BotIsHall` leaves it out by `SVF_OWNER_ONLY`. It passed for a finished hall while the
  worker walked there.
- **The engine's own searches use the first town that has a hall** (`G_BotMainHall`: home for fleeing and injured
  units, the origin of the enemy-base, creep and expansion rankings, the hall `GetMegaTarget` looks at). That is
  town 0's hall until town 0 loses it.

A [loaded game](save-load.md) keeps town IDs, sites without a hall and the woodcutting rotation. A script that
restarts (`G_BotStart`) starts with a fresh list. A finished Haunted or Entangled mine of the player with no town
within that reach founds a town without a hall, as an Undead expansion begins
(`BasicExpansion(.., UNDEAD_MINE)`, [expansion](player-ai-expansion.md)).
A site keeps its mine, so `TownWithMine()` still answers town 0 after its hall is lost: `human.ai` with an
expansion standing goes on gathering at town 0's mine and carries to the expansion's hall until its build order asks
for the first hall again. Whether 1.29.2's `TownWithMine` skips a town without a hall is not known.
`wc3_bot_town_rebuild.*`
(`games/warcraft-3/game/tests/t_bot_town_rebuild.c`) covers the list, the mine, the counts, the rebuild order through
`SetProduce` and through a script, gathering without a hall and the take-over.

### Buildings That Upgrade In Place

`SetProduce` is asked for a Keep with the same call as for a Barracks, and the building branch of `G_BotProduce`
tries an upgrade before it looks for a worker.

- **Evidence (1.29.2).** `human.ai` calls `SetBuildUnit( 1, KEEP )`, `SetBuildUnit( 1, CASTLE )` and
  `SetBuildUnit( c_watch_done - c_arcane, GUARD_TOWER )`; `orc.ai` asks for `STRONGHOLD` and `FORTRESS`, `elf.ai` for
  `TREE_AGES` and `TREE_ETERNITY`, `undead.ai` for `NECROPOLIS_2` and `ZIGGURAT_2`; `common.ai`'s `UpgradeAll` is
  `SetBuildUnit( TownCountDone(baseid), newid )`. All end in `StartUnit` and `SetProduce(qty, id, town)`.
  `Units\HumanUnitFunc.txt` has `[htow] Upgrade=hkee`, `[hkee] Upgrade=hcas`, `[hwtw] Upgrade=hgtw,hctw,hatw`, and
  `[hpea] Builds=` names none of those targets. Read them with
  `tools/oww.py data cat 'Scripts\human.ai'` and `tools/oww.py data slk UnitData hpea Builds`.
- **What the engine does.** `G_BotUpgradeBuilding` takes the first owned building at the requested town
  (`G_BotUnitAtTown`, as training does; `-1` is any) whose `Upgrade` names the id (`G_ProducerCanUpgrade`) and whose
  `G_GetBuildingUpgradeCommandState` is `BUILD_COMMAND_AVAILABLE`, and calls `G_StartBuildingUpgrade`: the player's
  own command path, so the relative cost, the requirements, the tech limit and a busy building (under construction,
  training, researching, already upgrading) refuse it. `qty` upgrades may start in one request, since no footprint
  is pending; a worker's build stays one per request. With no such building the id goes to a worker as before.
- **Counts.** A building keeps its `class_id` until the upgrade completes, but the AI's counts see it as an
  unfinished unit of the target type from the start (`G_BotUnitCountsAs`, used by `GetUnitCount`,
  `GetUnitCountDone`, `GetPlayerUnitTypeCount` and `GetTownUnitCount`): an upgrading Town Hall is
  `GetUnitCount('hkee') == 1`, `GetUnitCountDone('hkee') == 0` and no `htow`. The scripts need exactly that:
  `TownCountEx(TOWN_HALL, only_done)` adds `GetUnitCountEx(KEEP, false)`, so the hall count survives the upgrade;
  `StartUnit` compares `TownCount(KEEP)` with the asked quantity, so a Keep it could not see would be asked for
  again and a second hall would upgrade; `undead.ai` upgrades one Ziggurat at a time with
  `SetBuildNext( Min(c_zig_done, c_spirit_done+1), ZIGGURAT_2 )`, which only holds if the one in progress counts.
  The hall stays an AI town throughout (`G_BotTown` goes by the classification, not the id).
- **Tests.** `wc3_bot_building_upgrade.*` (`games/warcraft-3/game/tests/t_bot_building_upgrade.c`, script
  `Scripts/test_building_upgrade.ai`): `python3 tools/oww.py test wc3-engine 'wc3_bot_building_upgrade.*'`.

### Hero Revival And New Heroes

A computer player revives a dead Hero through the same `SetProduce` that trained it; `SetNewHeroes(false)` leaves
revival as the only thing a Hero request does.

- **Evidence (1.29.2).** `common.ai` declares no revive native (the word does not occur in the file). The melee
  scripts ask for a Hero only with `SetBuildUnit( 1, hero_id )` (`human.ai`, `orc.ai`, `undead.ai`, `elf.ai`), which
  the build loop repeats on every pass and which ends in `StartUnit` and `SetProduce(qty, id, town)`; `Blizzard.j`
  limits each type to one (`ReducePlayerTechMaxAllowed(Player(index), 'Hpal', bj_MELEE_HERO_TYPE_LIMIT)`), so after
  the Hero died that request can only mean its revival. `n03_purple.ai` says so: its `rebuild_town` has the comment
  `// revive Tichondrius as first priority` above `if GetUnitCountDone(UNDEAD_ALTAR)>0 then call SetBuildUnit( 1,
  TICHONDRIUS )`, and no Altar trains `Utic` (`Units\UndeadUnitFunc.txt`, `[uaod] Trains=Udea,Ulic,Udre,Ucrl`,
  `Revive=1`). What the retail engine does inside the native is not visible; that it revives is read from these
  scripts.
- **`SetNewHeroes`.** Its only caller is `CampaignAI` (`call SetNewHeroes(false)`); `StandardAI` never calls it and
  every melee script trains Heroes, so the state is on until a script turns it off. Every campaign script in use
  that asks for a Hero has that Hero placed by its map for that player and asks for an Altar first: `h05_green.ai`
  and `h05_purple.ai` (`SetBuildUnit( 1, LICH )`, started for players 6 and 3 of `Maps\Campaign\Human05.w3m`, each
  with a placed `Ulic`), `n03_purple.ai` (player 3 of `NightElf03.w3m`, a placed `Utic`). So with new Heroes off a
  request trains no Hero the player does not own, and still revives one it does. `orc03blue.ai`, `orc03teal.ai` and
  `orc03warsong.ai` are not evidence: no map starts them and they call `CampaignAI` with one argument.
- **What the engine does.** The non-building branch of `G_BotProduce` (`games/warcraft-3/game/ai/g_bot.c`) asks
  `G_BotHeroRequest` before it looks for a producer (`BOT_HERO_TRAIN`, `BOT_HERO_REVIVED` or `BOT_HERO_REFUSED`).
  `G_BotDeadHero` looks for a dead Hero of the requested type owned by the player. If there is one, the request is
  its revival: `G_BotReviveHero` offers it to each finished, living Altar at the requested town through
  `G_QueueHeroRevive`, the player's own command ([hero revival](hero-revival.md)), which checks that the Hero has
  dissipated and is in no queue, the revival price, and the queue's free slot, and charges. A hero token pays for no
  revival. While no Altar takes it (none built, corpse still dissipating, price missing, queue full) nothing is
  queued and nothing is trained instead, with or without the type limit; the native still answers true, so the
  build order goes on behind the Hero ([What SetProduce Answers](player-ai-setproduce.md)). With no dead Hero of the type, a Hero type is
  trained only while `BOT_NEW_HEROES` is set; `G_BotStart` sets it.
- **No Tavern awakening (measured, #579).** A computer awakens no Hero at a Tavern, in 1.29.2 or here. The probe
  `tools/parity/probes/ai-tavern-awaken.j` on `(2)PlunderIsle.w3m`, player 2 a Human computer: when its first Hero
  is trained the probe removes its Altar and forbids another (`SetPlayerTechMaxAllowed(..., 'halt', 0)`), gives it
  2000 gold and 1000 lumber, puts up a Tavern in its base beside the Hero, adds one of its Footmen there and kills the
  Hero. The level 1 Paladin stayed dead for the 324 s the probe ran on (it had dissipated, so the Tavern offered it):
  no revive or sale event came, and the gold grew to 5190. An earlier run with the Tavern across the map from the
  base saw the same. `G_BotReviveHero` offers a dead Hero to Altars only, which matches;
  `wc3_bot_awaken.*` (`games/warcraft-3/game/tests/t_bot_awaken.c`) pins it.
- **Counts.** A Hero in a revive queue is `GetUnitCount == 1` and `GetUnitCountDone == 0` (`BotUnitCount` in
  `games/warcraft-3/game/api/api_ai.h`), as a queued trainee is: `StartUnit` computes `have_qty` from `TownCount`,
  which is `GetUnitCount`, and would ask again on every pass otherwise; the melee scripts' `c_hero1_done =
  GetUnitCountDone(hero_id)` stays 0 until the Hero is back. A dead Hero in no queue counts as nothing, which is what
  makes the script ask. `GetTownUnitCount` does not see a reviving Hero; no script asks for a Hero by town.
- **The price `StartUnit` waits for.** `GetUnitGoldCost(hero)` answers the training price (425) for a Hero the player
  owns dead, although its revival costs `goldCost * (ReviveBaseFactor + ReviveLevelFactor * (level - 1))`; 1.29.2
  waits for the same, measured ([What A Computer Pays For Its Hero](player-ai-hero-cost.md#measured-in-1292), which
  also has the free first Hero: 0 while a token is held). Revival needs no free food here; whether retail's does is
  not measured.
- **Reading the evidence.** `tools/oww.py data cat 'Scripts\n03_purple.ai'`; `tools/oww.py data cat war3map.j
  --map 'Maps\Campaign\Human05.w3m'` reads a campaign map out of the archives and shows the `StartCampaignAI` calls,
  and `cat war3mapUnits.doo` (with the same `--map`) holds the placed units (the owner is the `uint32` 37 bytes after a unit's id).
- **Tests.** `wc3_bot_hero_revive.*` (`games/warcraft-3/game/tests/t_bot_hero_revive.c`, scripts
  `Scripts/test_hero_revive.ai`, `test_hero_revive_idle.ai` and `test_hero_revive_campaign.ai`):
  `python3 tools/oww.py test wc3-engine 'wc3_bot_hero_revive.*'`.

### Heroes Use Their Items

A Hero of a computer player whose script runs drinks its healing potions and reads its Scroll of Healing in a fight,
uses its regeneration items between fights, reads its buff scrolls and wands in a fight, drinks its escape potions
or uses its Staff of Teleportation when hurt, and takes a tome with a full inventory. A hit at home can call a
healthy Hero back with Town Portal or the Staff. `G_BotRunFrame` runs the inventory scan in `ai/g_bot.c`.
Hostile damage checks pickup order in `ai/g_bot_hit.c`, then teleports in `ai/g_bot_teleport.c` after damage.
Both require a running computer script.

- **Evidence (1.29.2).** `Scripts\common.ai` declares no native that uses an item, and no race or campaign script
  calls one. What the scripts do is make Heroes own items: `StandardAI` calls `SetHeroesBuyItems(not isNewbie)` and
  `SetHeroesTakeItems(true)`, and `common.ai` keeps `gold_buffer = 0 // usually for potion money`.
  `Units\ItemData.slk` ranks the consumables high in `prio`, the column the take and buy policies rank by (Scroll of
  Town Portal `stwp` 123, Potion of Greater Healing `pghe` 121, Potion of Healing `phea` 74, Potion of Mana `pman`
  66), all `usable=1`. So using them is the engine's part. **When** retail uses one is in no data file or script;
  the moments of the items that restore nothing are measured (below), and every threshold is `BZ_COMPAT_GUESS`,
  defined beside the other guesses at the top of `g_bot.c`.
- **Measured in 1.29.2 (#580).** `tools/parity/probes/ai-hero-items.j` gives a Human computer's first Hero (a
  Paladin, on `(2)PlunderIsle.w3m` under Wine) six items, then a quiet spell at half its life, a fight with four Ogre
  Warriors and a flight at 15%, logging each use with the Hero's life; runs E and F instead put four Ogres beside it at
  20% of its life three times. Six runs:

  | Item | When retail used it |
  |---|---|
  | Scroll of the Beast, Scroll of Protection, Scroll of Speed | 0.4 s, 2.4 s and 0.9 s after a fight began, at full life; Speed also at 20% when ambushed |
  | Wand of the Wind | 0.2 s into the fight, then 1 s and 7 s later: all three charges |
  | Wand of Lightning Shield | 9 s into the fight; its second charge never |
  | Healing Wards | quiet at 55% of its life, in the fight at 81% and 52% |
  | Potion of Invisibility | at 20% with an enemy at it; with Healing and Speed in the same frame |
  | Potion of Invulnerability | at 14% and 15% with an enemy at it, never while invisible |
  | Staff of Teleportation | at 18%, attacked, far from home; not while it had the two potions |
  | Potion of Healing, of Greater Healing | at 20% and 35% in a fight; kept at 50% quiet and through 25 s at 15% with nothing near |
  | Scroll of Healing, Scroll of Regeneration | at 57% and 53%, walking with its army to creep camps |
  | Scroll of Restoration | in the fight at 77% life and 14% mana |
  | Scroll of Town Portal | never: kept through six flights, one invulnerable 1640 from its hall with a ready Staff |
  | Anti-magic Potion, Potion of Speed, Wand of Negation, Wand of Illusion, Staff of Sanctuary | never |

  The use events log the Hero's life after an instant item: the Potion of Healing's 128 became 378. The enemies
  these runs counted were Player 1's only, so "quiet" may have been beside creeps.
- **Restore items, measured in 1.29.2 (#580).** `tools/parity/probes/ai-hero-restore-items.j` (spliced into Plunder
  Isle like the probe above and run through `tools/oww.py retail`; two runs, ri1 and ri2) makes Mountain Kings
  (700 life, 225 mana), Archmages (450, 285) and Paladins (650, 255) for the Human computer, each with one item, and
  sets their life or
  mana lower every 4 s until the item is used; "fight" is a Peasant with 20000 life at the Hero, "quiet" no enemy
  within 800. Each used item went 1.5-1.7 s into its step.

  | Item, its amount | Used | Kept |
  |---|---|---|
  | Potion of Healing, 250 | fight: Mountain King 60%, Archmage 40% (missing 280, 270) | fight: 65%, 45% (245, 248); quiet: 15% for 70 s |
  | Potion of Greater Healing, 500 | fight: Mountain King 25% (missing 525) | fight: 30% (490) |
  | Potion of Restoration, 500 and 200 mana | fight: Mountain King 87.5 life, Archmage 90 | fight: 105 and 101 life |
  | Scroll of Healing, 150 in 600 | fight, alone: 75% (missing 175) | fight: 80% (140); quiet, alone or with three Footmen as hurt: 10% |
  | Healing Salve, 400 over 45 s | quiet: 95%, again when it ran out | an Archmage attacking, 99% to 85% |
  | Clarity Potion, 200 mana over 45 s | quiet: Mountain King 10% mana (missing 203); an Archmage attacking, 25% (214) | 15% (191), 30% (200 less 0.5) |
  | Scroll of Regeneration, 225 in 600 | quiet, with three Footmen as hurt: 45% (each Footman of 420 missing 231) | 50% (Footmen missing 210); alone: 10% |
  | Potion of Mana 150, Potion of Greater Mana 300, Scroll of Mana 100 in 600 | never | 5% mana, fight and quiet; a Paladin with Holy Light and a wounded Footman too |
  | Scroll of Restoration, 300 and 150 mana | never | alone: 10% life, 5% mana, fight and quiet |
  | Healing Wards | a fight with three Footmen as hurt: 15% | alone: 10%; quiet with the Footmen: 10% |

  So the healing potions and Scroll of Healing go in a fight, once the Hero misses the whole amount; Healing Salve
  between fights for an [eligible recipient](ai-hero-potion-hit.md#non-hero-clarity); Clarity whenever the Hero misses its whole mana; a Scroll of Regeneration for a group
  that misses its whole amount; a Potion of Restoration at a number of hit points. Not settled: why the measured
  Paladins of run D drank a Potion of Greater Mana (at 28% life) and read Scroll of Restoration and Healing Wards
  beside an army.
- **Which items.** An item is known by what its ability does in data, never by its rawcode, so a map's own potion
  is used like the stock one. `G_ItemUseCode` (`g_item_order.c`) takes the ability `G_UseItem` would run (the first of
  `ItemData.abilList` that the inventory can use) and looks at its class, the `code` column of
  `Units\AbilityData.slk`:

  | Class | Stock items | Read from the item's own row |
  |---|---|---|
  | `AIhe` ItemHeal | Potion of Healing, Potion of Greater Healing, Health Stone | `DataA`: hit points; drunk as an enemy's weapon hit lands ([measured](ai-hero-potion-hit.md)) |
  | `AIre` ItemRestore | Potion of Restoration | as an enemy's weapon hit lands under `BOT_HERO_LAST_LIFE` (100) hit points ([measured](ai-hero-potion-hit.md)) |
  | `AItp` ItemTownPortal | Scroll of Town Portal | defend an attacked town, targeting its Hall |
  | `AIrg` ItemRegenerate | Healing Salve (`AIrl`), Clarity Potion (`AIpr`), Lesser Clarity Potion (`AIpl`), the Replenishment potions (`AIp1`-`AIp4`), the Replenishment scrolls (`AIp5`, `AIp6`), Scroll of Regeneration (`AIsl`) | `DataA`: life over the duration, `DataB`: mana, `DataE`: Dispel On Attack, `Area`: the scrolls' reach |
  | `AIha` ItemAreaHeal | Scroll of Healing | `DataA`: hit points to each friend in `Area`; read as an enemy's weapon hit lands, for the Hero's own wound ([measured](ai-hero-potion-hit.md)) |
  | `Aroa`, `AIda`, `Alsh` | Scrolls of the Beast and Protection, Wand of Lightning Shield | in a fight, while its buff is not on the Hero: no target, or the Hero |
  | `AIsa` | Scroll of Speed | on a hit from a faster enemy |
  | `Acyc` Cyclone | Wand of the Wind | in a fight, on the enemy the Hero attacks |
  | `AUin` Inferno | Inferno Stone (`AIin`) | in a fight, on the ground where the enemy the Hero attacks stands |
  | `AIfs` Figurine | Book of the Dead, Red Drake Egg, Spiked Collar, Demonic Figurine | on a hit with at least three nearby enemies and at least as many enemies as friends including the carrier |
  | `AIvi` | Potion of Invisibility | on a hostile hit below a third of maximum life, before damage |
  | `AIvu` | Potion of Invulnerability | on a hostile hit at 100 life or less, blocking that hit |
  | `AHmt` Mass Teleport | Staff of Teleportation | defend a town, or with `SetHeroesFlee` escape to the primary Hall when hit at 300 life or less |
  | `Ahwd` Healing Ward | Healing Wards (`AIhw`) | on its own 3 s grid (`G_BotUpdateHealingWards`, `g_bot_ward.c`): in a fight under `BOT_HERO_WARD_LIFE` (80%) of its life, not under a move order, with no ward of its player in reach and no Boar, where it stands |

  The scan uses `bot_item_classes` and tries one item in slot order. Hit items use pickup order in
  `ai/g_bot_hit.c`. In #1651's seated TFT probe, Paladins at 120 life kept Invisibility beside a paused
  Footman until its first hit. A hostile `UnitDamageTarget` from across the map also spent it. Varying
  maximum life from 600 to 1200, retail spent at a third minus 0.1 and kept at a third plus 0.1.
  At exactly 200/600, 250/750 and 350/1050 it kept the potion, but at 300/900 and 400/1200 it spent it.
  The engine uses the strict Hero flee comparison. The equality cases remain open. Invulnerability is
  separate. On a scripted hit at 99, 100 and 101 life out of 800, retail blocked the first two hits only.
  At 600 and 1200 maximum life it also blocked 100 and took 101. A paused Footman 200 away prompted
  no use for 3.3 seconds. A distant hostile `UnitDamageTarget` with attack false spent the potion at 100,
  left the slot empty and delivered zero damage to the target callback. The first Footman weapon hit
  at 95 plus passive recovery also dealt zero. A Peasant with `AInv` gave the same 100/101 results
  and used Invisibility at 265/800 but kept it at 268. Restoration separately went at 99 and stayed at 100.

  **Scroll of Speed (#1652).** In a seated TFT game with an idle melee AI reporting entry, give each
  carrier one scroll and vary `SetUnitMoveSpeed`. Read both speeds and the slot before the hit and
  check the slot inside `EVENT_UNIT_DAMAGED`. Against a Footman at 270, a Paladin at 269 spent it
  and one at 270 kept it. Carrier/attacker pairs 250/200 and 265/265 kept it, 290/350 spent it.
  Archmages at 260/270 and Peasants at 190/270 spent it too. Both a scripted hit and an attack order
  gave those results. Protection, Beast and Lightning Shield stayed through the first isolated hit
  against a lone Footman. With three hostile Footmen ordered to attack at 0.800 s and three
  friendly Footmen beside each carrier, Beast went before the first damage callbacks at 1.400 s
  (Paladin) and 1.460 s (Peasant). Both isolated carriers without friends kept Beast through
  14.400 s. With three paused enemies and scripted damage, Beast and Protection stayed for
  zero through four full-life friends. Protection, Lightning Shield and Wind also saw later
  uses on Peasants in live fights. The exact triggers remain open on #1652.

- **Restore items.** Once a second (`BOT_HERO_ITEM_SCAN_MS`, the take policy's cadence) a Hero wants each amount of
  a carried restore item's row that it misses whole (`G_BotRestoreGain`): a Potion of Healing's `DataA` of life,
  Clarity's `DataB` of mana. It uses the item that gives back the most, the lower slot on a tie, one item a scan; an
  item whose cooldown group runs is passed over, so two healing potions are 20 seconds apart as for a player. When
  an item may go is its row's (`G_BotRestoreValue`), as measured: a healing potion, the Scroll of Healing and the
  Potion of Restoration go on the hit, including hostile `UnitDamageTarget` against an already wounded Hero
  ([measured](ai-hero-potion-hit.md), `G_BotUnitHit`); one a hit ends (`AIrg`'s `DataE`, Dispel
  On Attack, 1 for every stock regeneration item) waits for the quiet after it if it gives life, while one that only
  gives mana (Clarity) goes either way. On a [hostile hit](ai-hero-potion-hit.md#regeneration-on-the-scan-and-on-a-hit)
  Clarity, Replenishment and Scroll of Regeneration check the carrier alone for a whole life or mana deficit.
  Healing Salve has its own targeting rule.
  While a regeneration item runs on the Hero (a status whose `source_ability` is of a dispel class,
  `G_BotUnderItem`) nothing is spent on top of it. Taking and buying still wait for the fight to end. Healing Salve
  uses a shared two-second pass for Heroes and other usable inventories. `G_BotUpdateSalves` orders a cast on
  a wounded unit of the same player, including the carrier. The engine used every restore item under half the Hero's life or a
  quarter of its mana, in a fight or not, until #580's measurement.
- **Area items.** An item whose row has an `Area` and that a hit ends (Scroll of Regeneration, the Replenishment
  scrolls) restores every friend inside it, so it is worth the sum of what they miss whole, and only when
  `BOT_HERO_AREA_ITEM_UNITS` (3) of them do on the scan. In #1651 retail needed two wounded Footmen with an eligible
  carrier or three with a whole carrier. Scroll of Healing, which no
  hit ends, is read on a hit for the Hero alone, as retail's was; a whole Hero kept it while its wounded Footmen
  were hit.
- **Potion of Restoration** (`BOT_ITEM_LAST`) is drunk on a hit under `BOT_HERO_LAST_LIFE` (100) hit points:
  retail's Mountain King and Archmage drank it at 87.5 and 90 though they missed more than it gives long before,
  and a Paladin at 90 on the first hit, never while it only attacked or stood quiet.
- **Town Portal.** `SetHeroesFlee` walks a Hero below 30% life away from an enemy near
  (`G_BotUpdateIndividualFlee`) with its Scroll of Town Portal in its pack, as retail's kept it in all six runs. The
  engine read the scroll at that moment until #580's measurement. The walk order breaks no teleport already begun
  (`G_BotReadingPortal`: a channel of Mass Teleport's procedure, the Staff's included).
  In #1653's seated TFT control, place a Hall at the computer start and give separated Paladins at
  90–240/800 life one Staff or Town Portal each. With and without `SetHeroesFlee(true)`, they kept
  both items for four seconds beside a paused Footman 130 away and eight more after it attacked.
  In a second run with fog disabled and a hostile Shade 220 away, Paladins and Peasants with `AInv`
  kept Town Portal in quiet and under attack. Manual orders at 13 seconds consumed both scrolls
  and brought both carriers to the Hall. Sentry Wards kept both charges until a manual order placed
  a ward and revealed the Shade. At the first sample all four Gem carriers already saw their Shades
  without an item order. The [Gem is passive](inventory-and-items.md).
  The independent Dust control spent one of two charges and revealed a Shade 250 away. The manual
  Wand of Illusion control spent one of three charges and created one illusion of an allied Footman.
  The computer kept both items in separate quiet and attacked scenes through 12.3 s (#1653).
- **Staff on a hit (#1651, #1653).** On TFT Echo Isles, seat a computer, put its Hall at its start
  and check the imported melee script's entry marker. Call `InitAI`, `SetMeleeAI`, enable Hero flight,
  buying and pickup, then `CreateCaptains`. Give separated full-life Paladins one `stel`
  each. At 3.4 s set life to 305 through 296 in descending order and immediately call
  `UnitDamageTarget` from distant paused hostile Footmen (0.1 damage, attack false). At 600, 900
  and 1200 maximum life the 300 carrier started the first Hall channel at 3.51 s and finished at
  6.51 s. At 405 through 396 of 1200 none did. A 25-damage run that crossed the boundary from
  301 started channels at 300 and 299, with only the latter completing. These simultaneous hits
  identify the first eligible life, not a rule for choosing between multiple callers.

  With just one Paladin at 300/600, set its position 300, 1024, 3000 or 5000 east of the Hall
  before the 25-damage hit. In each run `EVENT_PLAYER_UNIT_SPELL_CHANNEL` named the Hall at
  3.48 s and `EVENT_PLAYER_UNIT_USE_ITEM` fired at 6.48 s. The engine used to require an enemy
  targeting the Hero within 800, life below 30% and a Hall farther than 1024. The hit now orders
  the Staff through `G_BotTeleportHit` and leaves the three-second channel alone. Native reports
  item use at channel start. Check the destination as well as the event (`bot_staff_hit.inc`).
- **Town defense (#1653).** The minimal positive script called `StopGathering()` then `CreateCaptains()`
  and slept. Give a Paladin 1200/1200 life and one `stwp`, 3000 east of the Hall. A distant hostile
  Footman's scripted hit on the Hall at 3.4 s started a channel at 3.48 s and consumed the scroll at
  8.48 s. Hitting the Paladin 300 from the Hall also worked at full life. Hitting it 3000 away at
  300 or 301 life left the scroll in its pack. The five-second cast protects against subsequent hits.

  Move a friendly Footman toward the Hall one unit per hit, with 0.6 s between hits. East of the
  Hall, 1077 kept the scroll and 1076 started the channel. South of it, both items gave the same edge.
  In the south runs native started both channels on the 5.2 s hit, retail at 5.34 s. At 11 s
  the Staff carrier was back with its Staff. At 12 s the scroll carrier was back with an empty slot.
  The engine checks distance from the hit unit to the town's Hall for a computer with a defense
  captain home. Tests use `bot_portal_hit.inc` and `bot_staff_defend.inc`. Other Hall sizes, multiple
  ready carriers and the choice between two teleport items have not been isolated.

  At 300/1200 life and 3000 from the Hall, `StopGathering` and `CreateCaptains` alone kept the Staff.
  Adding only `SetHeroesFlee(true)` started the channel at 3.48 s. The flight setting alone left
  the Hero idle. At 300 from the Hall, the two setup calls alone sufficed for defense. The engine
  checks the defense captain's home for both paths. It can still answer under an idle script
  because it assigns a default home at startup when the town has a mine. An explicit walk order
  alone did not reproduce the retail escape. Neither did `SetHeroesFlee(true)` with a bare
  `SetCaptainHome(3, -5184., 2944.)` and no captain creation.
- **Tomes with a full inventory.** `G_BotNearestGroundItem` used to be asked only with a free slot. A tome or rune
  is used up where it is picked up (`G_ItemTypeUsedOnAcquire`), so a Hero with six items still takes one; an item it
  would have to carry stays.
- **How an item is used.** `G_BotUseItem` calls `G_OrderUseItem` (`g_item_order.c`), which the script natives
  `UnitUseItem*` use too ([script item use](script-item-use.md)): the path of a player's inventory click, so charges,
  cooldown groups, target rules and the use events are the same. That path takes the caster from the command
  client's selection and, for a targeted item, opens a target prompt on that client. A computer player's client has
  nobody selecting for it, so the Hero is selected alone for the call, the hall answers the prompt
  (`S_SpellEntityTarget`), a prompt left open is closed (`G_CancelTargetMode`) and the selection is put back.
- **Not used by the item policy.** The Potions of Mana and Greater Mana, Mana Stone, Scroll of Mana and Scroll of
  Restoration: the measured Heroes kept them at any life and mana (below). They pay a heal instead (next item). A
  unit other than a Hero that has an inventory uses the items drunk on a hit, as 1.29.2's Peasants given one did
  ([measured](ai-hero-potion-hit.md)), and nothing on the scan, which no probe has measured for it.
- **Mana items pay a heal** (#580; four retail runs of `tools/parity/probes/ai-hero-restoration.j`; Plunder Isle
  splice, Player 2 a Human computer). Setup: Paladins with 1000 life and 155 mana. The AI learns Holy Light even for
  a Paladin a script makes. Each Paladin carried one item, beside a Knight held at 700 of 1000.

  | Situation | Item |
  |---|---|
  | 5 mana, an enemy Footman hitting the Knight (the Paladin hit too, or not) | Scroll of Restoration, Potion of Mana, Potion of Greater Mana, Scroll of Mana, Mana Stone, Potion of Restoration: each used with the Paladin's order already `holybolt`; Holy Light on the Knight 0.54-0.6 s later |
  | the same, Clarity Potion | kept; nobody lit |
  | 70 mana (Holy Light costs 65), the Knight hit | lit at once; Scroll of Restoration kept |
  | 5 mana, nobody near hit but the Paladin at full life; or the Paladin alone | kept; nobody lit |

  The engine never cast a spell it could not pay for. Now a heal of `ai_cast_heal_if` (Holy Light, Healing Wave,
  Death Coil, Rejuvenation; only Holy Light measured) is still tried in a fight when only its mana is short
  (`ai_cast_short`, `skills/s_ai_cast.c`). It is cast only on the friend an enemy hit last, after the first carried
  item of `ai_mana_items` whose one use covers what is missing (`ai_cast_pay`). Those are the classes `AIma` (DataA),
  `AImr` (DataA), `AIra` and `AIre` (DataB), the six items measured above. The item goes through `G_OrderUseItem`,
  as the item policy's do. Test `t_ai_cast_mana_item.c`.

  Every earlier "kept" (lone Heroes, a mana potion with an idle wounded Footman) had no heal to pay. Run 2 also
  showed the computer's Paladin, with 70 mana, leaving a Knight nobody was hitting unlit for 45 s: a computer's caster
  heals a friend nobody hit only at full mana ([who gets the heal](ai-spell-casting.md#who-gets-the-heal), #1548).
- **Healing Wards and Scroll of Restoration, a lone Hero** (#580, 1.29.2; three runs of `resto.j`, `resto2.j` and
  `resto3.j` on a two-player map, not committed: Player 2 a Human computer under `StartMeleeAI human.ai` with a Town
  Hall and three Peasants, one Paladin at a time with 1000 life and 155 mana and one item, its life held each second
  at a level or let fall under enemy Footmen of 20000 life; every use and cast logged). In 41 scenes of 14 to 70 s:

  | Situation | Healing Wards | Scroll of Restoration (5 mana) |
  |---|---|---|
  | held, a Footman at it | 780, 600, 500 and 300: placed 3, 9, 3 and 12 s in; 800 and 700 (twice): kept 14 s | 400, 700: kept |
  | falling under one Footman | at 775, 776 and 588 (it crossed 776 without one in the last run) | kept to 748 |
  | falling under three or six Footmen | not at 672 in 12 s | kept to 295, 159 and 95 |
  | held, a Peasant at it | 800, 700: kept | 700: kept |
  | quiet | 800, 700, 500: kept, also with three of its Footmen at 200 of 420 beside it | 850, 700, 400; full mana: kept |
  | full life in a fight, three of its Footmen at 200 beside it | kept | full life and mana, five Footmen at 120: kept |
  | fifteen more of its Heroes far away, 700 of 1000 and 5 mana | 800: kept | 700, 400, quiet and in a fight: kept |

  So a ward goes down only in a fight and only under about four fifths of the Hero's life (`BOT_HERO_WARD_LIFE`,
  80%), where the Hero stands; the wait that varied from 3 to 32 s is the timing below. Test `t_bot_items_ward.c`.
  These lone Paladins had learned no Holy Light and had nobody to heal, so the Scroll of Restoration had no heal to
  pay (above).
- **Healing Ward timing** (#580, 1.29.2; `hwd1.j` to `hwd4.j` on a two-player map, not committed, three identical
  runs: Player 2 a computer under `StartMeleeAI`, eight Paladins of 1000 life with the item and no skill points, each
  made a Footman of 20000 life at its fight's start, 5 + 1.3 *i* s in; life held each second at 300, 500, 700 and
  780, twice each; every use, order and buff logged). All 24 uses fell on whole multiples of 3 s of game time, not
  moved by starting the AI at 1.5 s. No use while the Hero's order was a move (the flee legs); none while a live
  ward of the player stood within its 500 reach (Paladin 5 held at 12 s beside Paladin 1's ward of that same point,
  457 away), nor while the Hero had the ward's Boar, which lingered 2.8 to 4.1 s after leaving reach and about 2 s
  after the ward died. A Hero that stood still placed the next 33 s after the last: the 30 s ward, its last Boar
  instance (4 s, renewed every 2 s on the ward's [check grid](regeneration-auras.md#check-grid)), the next point.
  `G_BotUpdateHealingWards` (`g_bot_ward.c`, called each frame from `G_BotRunFrame`) checks those on every frame
  where `level.framenum * FRAMETIME` is a multiple of `BOT_WARD_CHECK_MS`; Boar is
  `S_RegenGridNamedRunning`, a running instance of a regeneration row with a BuffID. It matches 22 of the 24 uses
  and every point held back. The two it misses: Paladin 1 of hwd1 placed wards at 18 s and 33 s while its Boar still
  ran out of reach (`/* TODO: */` in `g_bot_ward.c`). The once-a-second item scan placed the ward from its own
  phase, whenever the Hero's own ward was gone, even on top of another Hero's. Test `t_bot_ward_timing.c`.
  In a seated #1651 control, start the AI at 0.300 s, hold Paladins at 200, 340, 620 and 760 of
  1000 life against one Footman each and move each pair 900 units at 17.500 s. All four placed
  at 3.300 s, had Boar at 18.300 s and placed again at 24.300 s without Boar. Leaving reach
  alone did not reproduce the two exceptions.
- **Summoning and offensive items, measured** (#580; a Plunder Isle splice, a computer Paladin of 1200 life beside
  its start with the items in his pack, every use and order logged). Quiet, 20 s at 40% life: nothing used. A fight
  at full life with three Footmen of 3000 life: the Inferno Stone 0.1 s in, on the fight, then the Wand of the Wind's
  three charges at 1.1, 2.8 and 5.7 s; his life never fell under 99% and the Red Drake Egg, Wand of Negation, Healing
  Wards and Scroll of Restoration stayed for 50 s. A fight from 70% with four Footmen: the Demonic Figurine at 34%
  (18.4 s in), Healing Wards at 28% and again at 24% (22.0 s, 37.0 s), the Spiked Collar at 25% (39.3 s), the Red
  Drake Egg at 38% (59.5 s); the Scroll of Restoration, the Book of the Dead and the third ward never in 60 s. The
  engine uses the Inferno Stone as the Wand of the Wind (`BOT_ITEM_FOE`, aimed at the ground for a point-target
  item: `G_BotUseItemAt`; test `t_bot_items_inferno.c`).
- **Figurines and Book of the Dead** (#580, 1.29.2). Give each script-made Human computer Paladin just one item
  under the melee AI. Place one to four hostile Footmen, Peasants or Knights by each, order them to attack it,
  and hold the Hero at 100%, 60% and 20% for six seconds each. Log `EVENT_PLAYER_UNIT_USE_ITEM`. Against three
  or four the Book went at full life within 0.6 s. Against one or two it stayed throughout. The three other items
  also went at full life against four and stayed against one even down to 10%. Add Priests within 250 of the
  Paladin. Against three Footmen the Figurine went with two Priests and stayed with three, against four it went
  with three and stayed with four, against five it went with four and stayed with five.
  With two Footmen beside the Paladin and a third enemy paused farther out, the last distance that counted was
  531 for a Footman and 532 for a Knight. #1651 repeated this with two stationary enemies at the tested
  distance and one close. Reset the carrier's coordinates immediately before hostile scripted damage,
  since acquisition can move it even with zero acquisition range. The last distances were 516, 531 and
  532 for Peasants, Footmen and Knights respectively. One more unit kept the Book in each case.
  A Peasant carrying the Book also spent at 516 and kept at 517 against Peasants. `G_BotNeedsSummon`
  therefore counts each neighbour to 500 plus its own collision. With three nearby Footmen, reversing
  pickup of a Book and Egg reversed the first use. The newer item always went on the hit.
  The spacing between uses follows `ItemData.cooldownID` (all four share `AIfs`, 20 seconds). The summons live
  longer and still count toward the friendly force. Test `wc3_bot_items_summon.*` shortens the Egg's cooldown.
- **Open.** The inventory path does not ask whether the Hero is stunned, for a player's
  click either.
- **Tests.** `wc3_bot_items.*` (`games/warcraft-3/game/tests/t_bot_items.c`), with potions of non-stock amounts:
  `python3 tools/oww.py test wc3-engine 'wc3_bot_items.*'`. `wc3_bot_items_combat.*`
  (`t_bot_items_combat.c`): the buff scrolls and wands, the escape potion boundaries and the
  Staff under attack and in quiet, Invulnerability kept while
  invisible, Anti-magic and Speed potions kept, a person's Hero using none. `wc3_ai_heal_idle.*`
  (`games/warcraft-3/game/tests/t_ai_heal_idle.c`): a wounded computer Hero uses one Healing Salve charge out of
  combat and waits for it to run; keeps it while an enemy is near and while in a fight, and uses it once both are
  over; drinks Clarity low on mana; reads Scroll of Healing in a fight and not out of one, each friend healed by the
  row's amount; a person's Hero uses none of them. `wc3_bot_items_restore.*` (`t_bot_items_restore.c`): each
  measured moment above, kept a step before it.

### Enemy Base Discovery

`StartGetEnemyBase()` / `WaitGetEnemyBase()` / `GetEnemyBase()` implement the stock asynchronous enemy-base query
contract. Retail-facing documentation requires Start before Get, and unchanged melee AI polls Wait once per second until
it returns false. Open Work Work keeps discovery state per AI player: Start clears any prior result and begins a search, Wait
reports that search as pending until completion, and Get returns only the completed live hostile town-hall result.
Calling Get before Start or while discovery remains pending returns null.

The completed search chooses the nearest live hostile AI town hall to the invoking AI's primary town. If the caller has no
primary town, its first live owned unit supplies the distance origin; without either, stable player/town enumeration wins.
All current town IDs are eligible because retail/community observation describes `GetEnemyBase()` as finding the closest
enemy base, while stock `common.ai` separately gives `GetEnemyExpansion()` higher priority before starting this discovery.
The query is read-only and does not issue captain orders, publish an alliance target, or reveal fog.

`BZ_COMPAT_GUESS`: Warcraft exposes this as an asynchronous search but does not document its exact latency or internal
search algorithm. Open Work Work currently holds the search pending for 1000 milliseconds, matching the stock script's polling
cadence, then performs the deterministic nearest-town query above. Keep the delay and target arbitration confined to the
bot discovery helpers so direct retail/native capture can replace them without changing the JASS API or town bookkeeping.

### Enemy Expansion Query

`GetEnemyExpansion()` returns a live hostile expansion hall using Open Work Work's existing AI town model. Retail
`common.ai` describes it as the enemy expansion base and calls it before asynchronous
`StartGetEnemyBase` / `WaitGetEnemyBase` / `GetEnemyBase` discovery. Open Work Work treats hostile town IDs after the primary
town (`1+`) as expansions. The query does not publish an alliance target, form a captain, issue an attack, or modify
enemy-base discovery state.

`BZ_COMPAT_GUESS`: Blizzard does not publish how this native chooses among several valid enemy expansions. Open Work Work
selects the hostile expansion nearest the invoking AI's primary town, with entity order as a stable tie-break. If the
caller has no primary town, stable player/town enumeration wins. Town IDs are kept when a hall is lost
([Towns Outlive Their Halls](#towns-outlive-their-halls)), so an expansion stays an expansion after its player's
first hall is destroyed; `GetEnemyBase` then finds the same hall, since it looks at every hostile hall.

### Mega Target Query

`GetMegaTarget()` participates only when `SetWatchMegaTargets(true)` has enabled the bot's `BOT_WATCH_MEGA` policy. Stock
melee AI gives this query priority over ordinary enemy-expansion/base discovery, and contemporary analysis describes the
mega target as an enemy main base left vulnerable while its defending army is elsewhere. Open Work Work therefore considers
only each hostile player's primary town hall (`G_BotMainHall(enemy)`, the hall of its first town that has one), never an arbitrary unit.

A main hall is eligible only when it is live, hostile, not `IsTowered`, and has no nearby live non-worker combat unit owned
by that player. Workers carrying the stock/custom `Ahar` harvest command do not by themselves disqualify a vulnerable main.
The native is a read-only selector: it does not publish an alliance target, form a captain, issue orders, or ping the minimap.

`BZ_COMPAT_GUESS`: Blizzard does not publish the internal mega-target defender radius, combat-unit weighting, or arbitration
when several enemy mains are simultaneously vulnerable. Open Work Work currently uses a 1200-world-unit protection radius and,
when the invoking AI has a primary town, selects the qualifying main nearest that town; otherwise stable player-slot order
wins. Keep those choices local to `G_BotGetMegaTarget` so direct retail/native capture can replace them without changing
ordinary enemy-base discovery or captain attack behavior.

`RemoveSiege()` compacts the attack-captain roster and removes live members classified as siege units before the next
melee assault group is assembled. This matches stock `common.ai`, where `InitMeleeGroup()` calls `RemoveInjuries()` and
then `RemoveSiege()` before adding the new assault specification. Removed siege units remain ordinary owned world units;
the native does not issue movement/attack orders or destroy them, leaving artillery policy separate from roster cleanup.
`BZ_COMPAT_GUESS`: Blizzard does not document the native's exact siege classifier. Open Work Work currently treats a unit as
siege when either authored attack slot uses `ATK_SIEGE`. This is data-driven and matches the stock siege-engine combat
profile without baking race/unit rawcodes into AI code, but direct retail/native reverse engineering could reveal an
additional unit-class or weapon-type test. Keep that classifier local to `G_BotRemoveSiege`.

Expansion support follows Blizzard's `common.ai` sequence for all four races: `GetNextExpansion` selects and caches a free gold mine no town stands at; `GetExpansionX/Y`, `GetExpansionFoe`, and `GetExpansionPeon` query that same selected site; `SetExpansion(peon, hallId)` validates the worker and requested building then submits a normal build order at the selected mine. How a mine counts as taken, which worker is the peon, the Haunted Mine that founds an Undead town and the Night Elf entangle are in [expansion](player-ai-expansion.md).

`GetTownUnitCount` is now implemented using the existing stable town IDs and nearest-town ownership rule. It counts
live owned units of the requested rawcode at that town; `dn == false` includes queued training, active construction, and
accepted builder projects, while `dn == true` counts completed units only. Invalid town IDs return zero. A unit is
at the town whose site is nearest, a town without a hall included, matching `SetProduce` town selection.

`UnitInvis(unit)` reports the unit's intrinsic active invisibility through `S_UnitHasInvisibilityState()`. It is
independent of which player can see or detect the unit. Stock `common.ai` checks `UnitInvis(target)` separately from
`IsUnitDetected(target, ai_player)`. The JASS `IsUnitDetected` and `IsUnitInvisible` callbacks use the player-relative
detector/shared-vision helpers described in [Warcraft III Invisibility](invisibility.md#ai-and-jass-queries).

The remaining reachable natives are registered: `AddAssault`, `CaptainInCombat`, `CaptainIsEmpty`, `CaptainIsFull`,
`CaptainRetreating`,
`CaptainReadiness`, `CaptainReadinessHP`, `ClearHarvestAI`, `CommandsWaiting`, `CreateCaptains`, `DisplayText`,
`DisplayTextI`, `GetAiPlayer`, `GetGoldOwned`, `GetHeroId`, `GetHeroLevelAI`, `GetMinesOwned`, `GetUnitCount`,
`GetUnitCountDone`, `GetUnitGoldCost`, `GetUnitWoodCost`, `GetUpgradeGoldCost`, `GetUpgradeLevel`,
`GetUpgradeWoodCost`, `HarvestGold`, `HarvestWood`, `InitAssault`, `MeleeDifficulty`, `MergeUnits`, `SetDefendPlayer`,
`SetGroupsFlee`, `SetHeroLevels`, `SetHeroesBuyItems`, `SetHeroesFlee`, `SetHeroesTakeItems`, `SetIgnoreInjured`,
`SetMeleeAI`, `SetPeonsRepair`, `SetProduce`, `SetSmartArtillery`, `SetTargetHeroes`, `SetUnitsFlee`, `SetUpgrade`,
`SetWatchMegaTargets`, `Sleep`, `StartThread`, `StopGathering`, `TownHasHall`, `TownHasMine`, `TownWithMine`,
`UnitAlive`, `GetTownUnitCount`, `UnitInvis`, `GetNextExpansion`, `GetExpansionFoe`, `GetExpansionPeon`,
`GetExpansionX`, `GetExpansionY`, `SetExpansion`, `GetAllianceTarget`, and `SetAllianceTarget`.

Registration and behavior are separate questions. Remaining policy gaps and the compatibility guesses used by the
current consumers are described above. `StartMeleeAI`, `StartCampaignAI`, and
`GetAIDifficulty` are declared by `common.j` rather than `common.ai`; Open Work Work registers all three, and the startup
functions load the requested player-bound AI script. `CommandAI` is likewise a `common.j` native and is implemented
through the ordered per-player command queue. `Player`, `GetRandomInt`, `VersionCompatible`, JASS control flow, and
`GetGameDifficulty` are ordinary JASS/common.j facilities, not `common.ai` natives.

### Melee Economy And Production

Rivercross proved the following runtime contracts:

- Canonical neutral slots are hostile `12`, victim `13`, extra `14`, and passive `15`. Its two `ngol` mines are owned by
  neutral passive. `IsUnitType(unit, UNIT_TYPE_STRUCTURE)` must classify buildings through `G_UnitIsBuilding`; otherwise
  Blizzard's `MeleeClearExcessUnit` removes both mines during map initialization.
- Town IDs are the player's towns in the order their finished halls (TownHall classification) were first seen, and
  stay with the site when the hall is lost. A mine belongs to the nearest owned gold drop-off or town site, and a
  town has that mine when its site is the nearest.
  `TownWithMine`, `TownHasMine`, `TownHasHall`, `GetMinesOwned`, and `GetGoldOwned` expose those authoritative facts.
- `SetProduce` uses `SP_TrainUnit`, `G_IssueBuildOrder` and, for an id a building upgrades into,
  `G_StartBuildingUpgrade` ([Buildings That Upgrade In Place](#buildings-that-upgrade-in-place)). Its result is
  "the request stands", not "something started" ([What SetProduce Answers](player-ai-setproduce.md)). Non-done counts include accepted `build_project` orders and
  queued/constructing entities so `common.ai` does not duplicate requests; done counts exclude training and construction.
- A `ClearHarvestAI` pass must reserve active matching harvesters before assigning idle workers. Restarting a worker's
  `a_goldmine` move while it is hidden inside the mine resets its mining timer and stalls income. Pending builders,
  active Human construction workers, and hidden training entities are not eligible harvest candidates.
- Queued units are suspended with no movement or animation until revealed. Their `build` field is the queue link, so an
  animation callback on a hidden trainee would sever the producer queue.
- AI structure orders are serialized while one worker has `build_project`, because pending footprints are not baked.
  Candidate sites must also have a direct collision-safe static route from the selected worker. This prevents repeatedly
  accepting a legal footprint across disconnected Rivercross terrain. During execution builders use collision-radius
  flow routing; the larger structure footprint distance remains only the arrival threshold.
- SLK placement predicate `_` means no authored predicate. Treat it like an empty value; continue reporting genuinely
  unsupported placement tokens.

With these rules, a bounded Human ROC Rivercross run repeatedly returns gold and completes five queued Peasants, a
Barracks, and a Farm without a JASS runtime error. Use `WC3_DEBUG_AI` builds for requested/accepted/completed production
and captain milestones; detailed traces remain disabled in normal builds.

### Captain Group-Flee Lifecycle

`CaptainRetreating()` reports whether the **attack captain** is in `BOT_CAPTAIN_RETREATING`. Stock `common.ai` uses this
as an engine-state query in `SleepUntilAtGoal` and `CommonSleepUntilTargetDead`; the defense captain's state does not affect
this native. `SetGroupsFlee(true)` now has an engine-side consumer rather than remaining registration-only state.

The runtime evaluates automatic group retreat when an attack hits a member of the assault captain
(`G_BotCaptainHit` in `g_bot_captain.c`, hooked at the top of `G_BotFleeHit`, which the damage path calls after the
damage), while the captain is `BOT_CAPTAIN_ACTIVE` and `BOT_GROUPS_FLEE` is enabled. It compares health-weighted combat
power for the captain roster with hostile attack-capable units near any captain member. When the enemy's exceeds 1.5
times the captain's, the captain enters `BOT_CAPTAIN_RETREATING` before homeward orders are issued, so the next JASS
event pass observes the state. 1.29.2 turns in the tick a member takes a hit, never when members merely pick targets
and with no persistence delay ([measured](player-ai-captain-measured.md#group-retreat)). Retreat clears
live members' combat targets, sends them toward the authored attack-captain `home`, suppresses
`AttackMoveKill`/`SuicidePlayer`/`SuicideUnit` assault refreshes, and returns the captain to `BOT_CAPTAIN_IDLE` once every
surviving member is home (or the roster is empty).

An attack captain sent at a goal (goal not its home) walks home in the frame the last hostile fighting unit near its
group dies (`G_BotCaptainKilled`, `g_bot_captain.c`, hooked in `unit_die`), as 1.29.2 does without a `CaptainGoHome`
call ([measured](player-ai-captain-measured.md#home-after-a-cleared-goal), #1622).

`InitAssault` rebuilds the attack captain's roster and keeps its home (`G_BotCaptainReset`, `g_bot_captain.c`): a
script calls `SetCaptainHome` once and `InitAssault` before each wave, and 1.29.2 sends each wave back to that home. A
memset there once sent every retreat to map (0, 0) (#1621).

The following values are deliberately `BZ_COMPAT_GUESS` because retail exposes the policy/state but not its internal
battle-strength formula: nearby enemies are collected within 1200 world units of a captain member, Neutral Hostile
creeps only while they fight (1.29.2 left out two idle Murlocs 1080 to 1320 away; radius or idleness, unmeasured); unit power is authored
unit level multiplied by current health fraction (the same sum as 1.29.2's hit points for a force of one unit type); and home
arrival uses a 128-world-unit tolerance. These constants are isolated in `g_bot_captain.c` and `g_bot.c`. Do not replace the comparison with
`CaptainReadinessHP() <= 40`: stock `common.ai` checks the readiness threshold separately from `CaptainRetreating()`, proving
they are distinct escape conditions.

With this lifecycle, every `common.ai` native in the previously inventoried stock melee-AI reachable set has a callback and
the captain-retreat query has a real state producer. Exact retail disadvantage scoring and retreat-home tolerance still need
direct capture; the state-machine boundary no longer depends on those guesses.

1.29.2's retreat, its walk home after a cleared goal and its order events are measured in
[attack captain and allied defence, measured](player-ai-captain-measured.md) (#1621, #1622, #1623).

### Assault Captain Target Orders

`AttackMoveKill(unit)` activates the attack captain and issues a point `AImove` (851988) toward the target's current
position for each member that takes the order. The point listeners run before the AI call returns and see 851988 as the
current order, with the destination in the event point. In the seated 1.29.2 control, all three Footmen received the
point at (100, -340) during the direct call ([#1734](https://github.com/saschb2b/open-work-work/issues/1734)).
In stock `common.ai`, `AttackMoveKillA` calls the native once, then
`CommonSleepUntilTargetDead` calls it again after each three-second `SuicideSleep`, so a moving target is refreshed by the
script rather than by a second C-side pursuit scheduler. Null/dead targets and empty assault rosters are no-ops. The native
does not form the captain; `InitAssault`/`AddAssault`/`FormGroup` remain responsible for roster formation.

Retail-facing documentation also describes an attack-location minimap signal and the surviving group returning after the
target dies. The generic `SetGroupsFlee` retreat lifecycle now consumes captain `home`, but a target simply dying does not
automatically trigger retreat/return-home unless the flee policy has already entered `BOT_CAPTAIN_RETREATING`. The exact
`AttackMoveKill`-specific post-kill return and minimap-signal policy remain unrecovered; do not emulate either by changing
generic attack-move behavior.

#### Multiplayer Test Map

Use [Rivercross by Bernard](https://www.epicwar.com/maps/192650/) as the standard manually downloaded ROC multiplayer
map. It is a 64x64, two-player melee map saved by Warcraft III 1.00 editor build 4448; its 52x52 playable area keeps
startup tests small. Download `(2)Rivercross.w3m` into `data/Warcraft III/Maps/`. The expected SHA-256 is
`d0e539329a6567e7695a130607417fcd052c36388d4e76c58ec6f99302ab3cf0`.

Rivercross is free to download for play, but no redistribution license is published by its author or EpicWar. Credit
Bernard whenever referring to the map, keep the file in the ignored local `data/` tree, and do not commit it or package
it with OpenWarcraft3 without explicit permission. Tests committed to the repository must continue to use
project-authored fixtures under `games/warcraft-3/tests/resources-src/`.

```sh
build/bin/openwarcraft3 -data 'data/Warcraft III' -roc +set vid_hidden 1 \
  +lobby_start 'Maps/(2)Rivercross.w3m' +lobby_config 2 2 Rivercross \
  +lobby_slot 0 1 0 1 1 0 0 1 100 Player +lobby_slot 1 1 1 2 1 1 1 1 100 Computer \
  +map 'Maps/(2)Rivercross.w3m' +com_frame_limit 1000
```

## Verification

Run targeted tests first, then the complete suite:

```sh
make test-wc3-engine WC3_PATTERN='wc3_bot.*'
build/bin/openwarcraft3 -data 'data/Warcraft III' +set vid_hidden 1 +set skip_cutscene 1 +map 'Maps/Campaign/Human02.w3m' +com_frame_limit 6000
build/bin/openwarcraft3 -data 'data/Warcraft III' -tft +set vid_hidden 1 +set skip_cutscene 1 +map 'Maps/Campaign/Human02.w3m' +com_frame_limit 6000
make test
```

For each bounded acceptance run record:

- AI VM start, pause, replacement, and shutdown;
- difficulty and selected defender/attacker quantities;
- map-authored resource changes and AI spending;
- requested, queued, completed, assigned, and lost units by FourCC;
- nominal deadline, formation start, launch time, and captain-empty time per wave;
- failed actions grouped by reason;
- coroutine resumes, native calls, actions, and CPU time per interval.

Do not treat one visually successful run as sufficient. CI assertions use deterministic map/script state; quality evaluation uses repeated runs and reports completion rate, first-assault time, supply-block time, resource idle time, action rate, and CPU time.

## Reference-Derived Decisions

- Quake III `ai_main.c`: reuse explicit per-player setup/shutdown, one frame-owned update, residual scheduling where native C work needs it, and staggered expensive work. Do not port AAS, FPS user-command synthesis, inventory, chat, or a separate bot DLL.
- Blizzard JASS: keep strategy, desired-count queues, cooperative timing, and captain sequencing in scripts. C provides player-bound queries and legal actions; it must not duplicate the script's scheduler or build policy.
- AlphaStar: imperfect information, long horizons, hierarchical actions, and macro/micro separation justify a strict observation/action boundary and fairness metrics. Its learning architecture is out of scope.
- Gym-microRTS: parameterized legal actions and invalid-action masks support typed actions and reason codes. Its full-game results do not establish WC3 partial-observation or multi-map behavior.
- microRTS representation study: local observations improved a preliminary harvesting task. This supports keeping worker execution local, not a claim that local observations are globally superior.
- StarAlgo: duration-aware search is evidence for isolating optional search to squad movement, not for adding search to Human02.
- STARDATA: periodic full-state/action traces and dataset validation motivate replayable diagnostics if learned policies are pursued later.
- BWAPI: visible-state-by-default and a narrow game/AI interface are useful non-cheating boundary patterns.

## Guardrails

- Server authority is absolute; clients only render resulting state.
- Do not widen `playerState_t` or `entityState_t` for private AI state.
- Do not inspect hidden live enemies, fake connected clients, or route through selection/UI callbacks.
- Do not hardcode map names, Human02 behavior, race costs, prerequisites, or production capabilities in C.
- Do not silently skip unresolved scripts, natives, rawcodes, producers, targets, or placements.
- Do not directly manipulate movement/combat thinker fields from player AI.
- Keep execution serialized until JASS host and current-context state are VM-owned.

## Definition Of Done: Human02

1. `StartCampaignAI(Player(0), "h02_red.ai")` creates one player-bound AI VM and executes the unchanged archive scripts.
2. `CampaignAI` runs Blizzard's campaign basics/build loops through the required native surface.
3. Blackrock pays normal costs, uses map-authored resources, maintains defenders/replacements, and produces the difficulty-selected waves.
4. Assault captains follow `SuicideOnPlayer` timing/readiness semantics and attack player 1 through ordinary orders and unit AI.
5. Live enemy targeting obeys server fog of war; remembered contacts contain snapshots, not hidden entity pointers.
6. Pause, replacement, player removal, victory/defeat, restart, and unload release all AI coroutines and state.
7. Fixed-state tests are deterministic; bounded ROC and TFT Human02 runs pass; `make test` is green.

## Diagnostic Commands

```sh
build/bin/mpqtool -mpq 'data/Warcraft III/War3.mpq' cat Scripts/h02_red.ai
build/bin/mpqtool -mpq 'data/Warcraft III/War3.mpq' cat Scripts/common.ai | sed -n '1210,1420p;1770,1900p'
/usr/bin/grep -nE 'BotAIStartFrame|BotScheduleBotThink|BotAISetupClient|BotAIShutdownClient' \
  data/Quake-III-Arena-master/code/game/ai_main.c
# The AI trace build (WC3_TRACE_AI, WC3_DEBUG_AI or both), in a tree of its own so the debug tree stays as it is.
make -j build WC3_DEBUG_AI=1 WC3_TRACE_AI=1 BIN_DIR=build/trace/bin LIB_DIR=build/trace/lib
# What CI runs on every push to keep the trace code compiling: the front end only, in seconds, writing nothing.
make -j check-game check-jass WERROR=1 WC3_DEBUG_AI=1 WC3_TRACE_AI=1
```

`WC3_TRACE_AI` and `WC3_DEBUG_AI` only add code under their `#ifdef`s (one `#ifndef WC3_TRACE_AI` in `g_bot.c` marks
trace-only locals as used), so the default build covers the other side and one check with both flags covers every
trace line. A trace that reads a field of a unit goes through the unit's own accessors; the per-player trace records
(`botAssaultSupplyTrace_t` in `api/api_ai.h`) are plain structs with their own fields, not units.

The archive script and active game data are authoritative when ROC and TFT differ.

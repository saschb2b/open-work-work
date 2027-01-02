# Warcraft III Save/Load

## Channel follow-through save compatibility

Native save version 145 (browser version 5) registers the Channel follow-through
thinker in the serialized C callback roster. A live Channel can resume and end
after loading; earlier versions are rejected by the exact-version guard.
`wc3_save.channel_follow_through_thinker_round_trip` exercises the restored
thinker and its natural completion.

## Status slot indexes

`unitState_t.timed_status_update_mask` indexes `statuses[]` slots with
`level && timestamp`; `unitState_t.status_occupied_mask` indexes all occupied
slots, including permanent statuses. Bit `MAX_UNIT_STATUSES` in the timed mask
validates both indexes. An invalid index makes `G_UnitStatusLevel()` scan all
slots, preserving correctness before the first update and immediately after
load. `unit_updatestatuses()` rebuilds both masks from authoritative status
records; status add/remove/refresh paths maintain them together. Raw/direct
status edits must call `unit_status_invalidate_update_mask()`.

Both fields are `F_IGNORE` / `FIELD_RUNTIME` in the unit-state serializer, so
they are not saved. Status records and simulation-clock deadlines remain
authoritative. Since `unitState_t` uses field-based serialization, adding these
runtime-only fields does not change the save format version.

## Contract

The WC3 game module owns save/load. `GetGameAPI()` exposes `SaveGame` and `LoadGame` callbacks through `server/game.h`. Player-facing menu saves continue to use `gi.SavePath`; untrusted JASS `SaveGame` and `LoadGame` are resolved through `gi.ScriptSavePath` into a **separate engine-owned session sandbox**. Scripted save and load requests are deferred to VM-safe/session boundaries (see Scripted zone saves below).

A quick save and one from the save menu show 1.29.2's "Saving Game..." box for a moment and say nothing after it, as there; one that could not be written says so in the error line ([the box](in-game-menu.md#before-a-save-is-replaced-or-deleted)). Both paths share `menu_save_named`.

`WriteGame()` writes the current game state to a versioned binary file. The file contains:

- `W3SV` magic, the current save format version, canonical map path, the current `sizeof(edict_t)`, entity count, client count, script identity, and native-handle registry counts;
- level frame/time, authoritative Warcraft time-of-day state, map-global camera bounds, and started/script-started flags;
- each client `GAMECLIENT` state, including its `PLAYER` state, JASS settings and dynamically sized `SetPlayerAbilityAvailable` rawcode list, runtime removed/result-presentation state, researched tech, text storage, camera values, messages, and HUD caches;
- each camera target as an entity index;
- the quest and quest-item graph's strings and status flags;
- the fixed point-order waypoint edict ring and its circular allocation cursor;
- one used flag per entity slot and a raw `edict_t` block for used slots;
- sparse lifecycle records for all 29 component pools and ten direct edict pools, written after the edicts, with per-pool counts and owning-edict indexes;
- basic attack projectiles retain their launch-time attack type and owner incarnation, and fixed-point artillery projectiles retain their launch-time attack type and splash profile, in the serialized edict; attack cooldowns persist as simulation-time deadlines and keep elapsing across order changes;
- group membership, trigger enabled state, timer state, weather-effect registry state, unread gameplay events, and a semantic JASS VM snapshot;
- a `W3OK` commit footer and a checksum over the complete preceding payload. Since version 74 the checksum folds native 64-bit words into four FNV-style lanes. The previous byte-wise FNV-1a dominated save/load time at about 6 MB per file.

Every record behind the header goes through `SaveBytes` and `LoadBytes` (`session/save_bytes.h`), which leave the zeros of a long one out. A record is read with the size it was written with, so nothing else marks which of them are coded.

`WriteGame()` removes the destination when any record or footer write fails. `ReadGame()` validates the commit footer, checksum, format, script identity, and quest/group/trigger/timer/event registry counts before mutating clients or entities. A truncated or rejected partial write therefore cannot become a loadable artifact or clear the live world. A header mismatch names the failing field and prints saved versus live counts; do not treat a generic `header mismatch` line as complete.
Quest objects and items are restored in place so the running JASS VM's light handles keep their object identity. Events use `MAX_EVENTS` fixed slots, quests use `MAX_QUESTS` slots, and each quest owns `MAX_QUESTITEMS` item slots; `inuse` marks lifecycle state without moving live pointers during removal. Event references use physical slot IDs, so retired region-event slots may leave holes; the loader checks that a referenced slot is in use instead of assuming active slots form a dense prefix. Map startup recreates every registration `main()` made, also those play retired since (`G_RetireEvent`: the unit was freed, the trigger or timer destroyed, the region removed), and the saved event table restores that retirement, a later registration in the slot included. A region registration the save holds free is always accepted. For any other, the loader tells a retired slot by its handle generation, which retirement moves on (a map load starts every slot at 0): a slot `main()` filled that the save holds free at `main()`'s generation never was retired, so the save is not this `main()`'s and is refused (`dropped live slot N without retiring it`). Until #816 only region events were let through, which refused every save past a unit `main()` had registered events on, such as any Lost Temple game 25 s in. Tests: `t_save_retired_events.c`. Quest state is restored from its fixed slots even when the pre-load active quest count differs. Loading completely reloads the saved map first, then applies state.

The versioned layout retains the authoritative `level.timeofday` record and game-state event condition fields (`state`, `limitop`, `limitval`) and the client removal/pending-result fields used by victory/defeat presentation. Quest and event records are written by the recursive field schema. Counted descriptors write the count followed by the array prefix. Since version 13 the dynamic JASS group registry is written immediately after the level-field stream: every handle ordinal through `level.num_groups` writes `ggroup_t.inuse`, `num_units`, and that many `F_EDICT` indexes. Inactive holes remain serialized so higher live handle ordinals do not shift. Version 14 adds `GAMEEVENT.value`, the scalar callback payload used by research events, and pairs it with JASS snapshot format 3 so a sleeping callback preserves `JASSCONTEXT.eventValue` across save/load. Version 17 adds `GAMEEVENT.point` / `has_point` and pairs it with JASS snapshot format 4 so point-target spell response context survives unread event queues and yielded trigger coroutines. Version 60 appends a disabled-ability count and that many rawcodes after each client record and camera-target index. The list stores `SetPlayerAbilityAvailable(..., false)` state; capacity and pointer remain runtime allocations. Version 90 adds the inline Warcraft player-score counters to `gameClient_t`, so completed training/construction, kills, gathered resources/upkeep, food maxima, item acquisition, and mercenary hires survive save/load. The exact-version reader rejects version 89 and earlier rather than migrating their shorter client layout.

### Browser-only save format

The experimental Emscripten browser build uses this same serializer, with a
separate `W3WB` version-1 header because wasm32 raw edict/client records have
32-bit pointers rather than the native 64-bit layout. Its `F_MMOVE`/`F_CFUNCTION`
slots contain only the 32-bit offset/index; identity hashes are appended after
each raw edict in the exact order of `edict_fields` and consumed as the fields
are fixed up. The native `W3SV` version-136 format, including its in-slot
hashes, is unchanged. The existing version, size and checksum checks reject
incompatible layouts; there is no migration and no native/web interchange.
Browser save files live at `/opfs/oww/user/saves/` on the mounted WasmFS
OPFS backend. The `wc3_save.move_and_c_callback_relocations_round_trip` test
exercises the relocation path under either pointer width. See
[Browser platform](../../platform/browser.md) for persistence and browser
verification limits.

### Save compatibility policy

Save compatibility is deliberately unsupported. Load only the current format version and serialized layout, and reject older or otherwise mismatched saves with a diagnostic. Bump the format version when the serialized layout, callback identity, or meaning changes, including changes that leave `sizeof(edict_t)` unchanged. Do not retain legacy layouts, migration defaults, compatibility aliases, or optional extension records.

Version 227 (browser 87) adds `edict_t.facing` and `turnvel` (#1493, [unit facing](unit-facing.md)): the gameplay
facing, which turns at turnRate and which movement, the prop window and the attack facing test, and the turn speed at
which the drawn facing in `entityState_t.angle` follows it. Both are plain values in the raw edict record.

Version 226 (browser 86) adds `abilityCooldownSet_t.cost` and `fields` (#1509, [ability
levels](reforged-maps.md#ability-levels)): a unit's per-rank entry now holds the mana cost
`BlzSetUnitAbilityManaCost` set beside the cooldown `BlzSetUnitAbilityCooldown` set, and `fields` says which of the
two were set.

Version 246 (browser 106) adds `gameEvent_t.amount` to the queued event's fields, and the JASS context's
`eventAmount` to its snapshot (JASS snapshot version 15) ([damage is a real
number](attack-damage.md#damage-is-a-real-number), #1663): a damaged event still queued, or a handler asleep after
it, keeps the fraction of the damage for `GetEventDamage`. The queued event's `is_attack`, which the field list
never named, is saved too. `wc3_damage_fraction.*_through_a_save` save one of each and read 45.5 after the load.

Version 247 (browser 107) drops the leaderboard's own label and value colours from `gleaderboard_s`:
`LeaderboardSetLabelColor` and `LeaderboardSetValueColor` colour the rows the board has when they are called, as
1.29.2 does, so each row's `label_color` and `value_color` are all that is kept
(`wc3_leaderboard_label_colour.*`).

Version 248 (browser 108) adds `unitOrders_t.build_paid` (#1704, [paying for a building](building-construction/build-cost-at-order.md)):
a worker's pending build order took the building's cost when it was given, and gives it back if the worker never
starts the site. Kept by the raw orders record; `wc3_build_cost.a_paid_order_stays_paid_through_a_save`.

Version 249 (browser 109) adds `research_t.started` (#1720, [completion](research-and-upgrades.md#completion-and-player-state)):
the frame a research was queued or an in-place upgrade began. It gains its first step on the tick after, so it ends
exactly its time later. Kept by the raw component record; `wc3_production_tick.an_upgrades_start_survives_a_save`.

Version 250 (browser 110) grows a texttag's `text` from 96 to 1024 bytes (`MAX_TEXTTAG_TEXT`,
[size and storage](multiboard-and-texttag.md#size-and-storage)); `wc3_texttag_long_text.*`.

Version 251 (browser 111) gives a `morph_end` thinker's `freetime` a meaning (#1830,
[when a Hero morph changes type](spell-cast-phases.md#when-a-hero-morph-changes-type)): a timed Hero morph's way back
has two steps, the free EFFECT at the thinker's `spawn_time` and the turn back at `freetime`, which is 0 before the
first step. Kept by the raw edict record;
`wc3_hero_morph_revert.metamorphosis_turns_back_a_dur_after_its_effect_through_a_save` saves between the two steps.

Version 252 (browser 112) replaces `locustMember_t.next_acquire_ms` with `roam` (#1810, [Locust Swarm](locust-swarm.md#measured-in-1292)):
a locust picks its target at a roam point within `Area` of the caster, as 1.29.2 does, instead of scanning on a
timer. Kept by the raw component record; `wc3_save.locust_swarm_member_target_and_return_credit_survive_save_load`.

Version 253 (browser 113) reads a `Bam2` status's `data` word as `heroabilitystatus_t.pool`, Anti-magic Shell's
absorb pool as a float (#1829, [Anti-Magic Shell](anti-magic-shell.md#data-flow)). Same bytes, new meaning;
`wc3_ams_real_pool.a_save_keeps_a_fractional_pool`.

Version 254 (browser 114) adds `goldMine_t.entered` (#1900, [mining gold](harvest-timing.md#how-open-work-work-paces-a-trip)):
the level time a worker went into the mine, which it leaves the mining duration later; it replaces the worker's
`ent->wait` countdown. A plain value in the raw component record; `wc3_mine_stay.a_save_keeps_the_entry_time`.

Version 255 (browser 115) appends `volcano_rock_launch` and `volcano_rock_land_wait` to the callback roster (#1833,
[Volcano](volcano.md)). Each rock is a thinker: its `goalentity` and `resources` name the wave thinker (by `serial`)
until it leaves, `freetime` is its launch and then its landing, and `damage` is the spell level. The wave thinker no
longer keeps DataD/DataE/DataF in `velocity`, `damage` and `health`. `wc3_volcano_rocks.a_save_keeps_the_rocks`.

Version 256 (browser 116) gives `edict_t.unit_flags` the bit `UNIT_FLAG_SPECIAL_EFFECT` (#2138,
[fog leaks](../../architecture/fog-leaks.md)): `G_SpawnModelEffect` sets it, and a snapshot asks `G_EffectInSnapshot`
for such art instead of treating G_Spawn's player 0 as its owner. An older save's effects lack the bit and would go to
Player 0 through fog again. Kept by the raw edict record; `wc3_fog_effect_leak.*`.

Version 257 (browser 117) lets `clientCamera_t.target_mode` hold `CAMERA_TARGET_SELECTION` (#2201,
[fog leaks](../../architecture/fog-leaks.md)): the follow `camera selected` and `+portraitcamera` start, which ends
once a unit the player does not control leaves its selection. An older save calls that follow `CAMERA_TARGET_FOLLOW`,
a script's, which never ends. Kept by the raw client record; `wc3_camera_follow_fog.*`.

Version 258 (browser 118) renames the status of Sleep's grace from `BUst` to `BUsp`, the second token of Sleep's
BuffID, as 1.29.2 names it (#2156, `sleep-spell.j`). Only `BUsp` makes the target invulnerable now, so a saved `BUst`
would load as a status with no state. Kept by the raw status record;
`wc3_sleep_spell.the_grace_survives_a_save` saves inside the grace.

Version 259 (browser 119) grows `unitOrder_t.order` from 20 to 24 bytes (`UNIT_ORDER_NAME_SIZE`, #1765,
[Ancestral Spirit](ancestral-spirit.md)): the longest stock order names, `ancestralspirittarget` and
`carrionscarabsinstant`, have 21 characters and were refused as order names. Kept by the raw component record;
`wc3_ancestral_spirit_order.a_save_keeps_the_whole_order_name`.

Version 260 (browser 120) grows `inventory_t` to `MAX_INVENTORY` 12 slots and adds its `size`, the slots
`OwwSetUnitInventorySize` gave a unit on a custom map (#2141, [inventory size](inventory-size.md)). The slots keep their
edict fixups, `size` rides in the raw pool record; `wc3_inventory_size.size_and_slot_eight_round_trip`.

Version 261 (browser 121) adds `impaleLift_t.source`, `source_spawn_time` and `damage` (#1811,
[Impale](impale.md)): the damage waits in the victim's lift and lands with it. `source` is an `F_EDICT` fixup;
`wc3_impale_landing.pending_damage_survives_save`.

Version 262 (browser 122) grows a game cache's stored unit (`gameCacheUnit_t`) to `MAX_INVENTORY` slots and adds its
`inv_size` (#2214, [inventory size](inventory-size.md#saves-and-game-caches)): a `gamecache` handle's bytes ride in the
JASS snapshot as a VM-owned payload, so the payload grew. The cache's own file is version 4
([campaign game cache](campaign-game-cache.md)); `wc3_gamecache_inventory.*`.

Version 263 (browser 123) persists the per-unit Day/Night Duration counter, its last update, and the finished fade
in the raw Shadow Meld pool record (#2039, [Shadow Meld](shadowmeld.md#when-it-hides)). It also stores elapsed time
as a double and records whether the clock advanced naturally after the last scripted set (#2347,
[time of day](time-of-day.md#simulation-data-flow)). Tests `wc3_save.shadowmeld*_round_trips` cover both records.

Version 264 (browser 124) stores the signed clock scale in the level fields (#2346,
[time of day](time-of-day.md#scripted-clock-scale)). The zero-initialized value denotes the default rate of 1.
`wc3_save.clock_scale_round_trips` checks that the saved scale drives the clock again after loading.

Version 265 (browser 125) gives each hashtable string entry a presence byte (#1910). An explicitly saved null
has no string payload and still occupies its parent/child slot. Non-null strings, including empty strings, keep
the fixed-size string payload. `wc3_jass_stored_strings.hashtable_null_empty_and_text_survive_a_save` clears the
slots between saving and restoring them.

Version 266 (browser 126) stores each player's removed hero count for training prerequisites in the raw
client record (#1928). After a reload, the next hero still requires the same town hall tier.
`wc3_altar_hero_history.removal_preserves_training_tier_through_save_load` checks the restored order gate and tooltip.

Version 267 (browser 127) saves the registration order of player-state and variable limit events (#2016).
It lets a reused slot keep its place when a write runs subscriptions newest first. The load rebuilds the next
registration's order from the live subscriptions. `wc3_jass_state_event_dispatch.*` covers reuse, nested writes,
and callback timing across a reload.

Version 268 (browser 128) persists whether a whole-table flush retired a JASS hashtable or game cache (#1919).
The level schema records the hashtable flag and the VM snapshot records the flag in its game cache payload.
The [campaign sidecar](campaign-game-cache.md) keeps its existing entry format.
`wc3_jass_flush_tables.whole_flush_state_survives_a_save` checks both retired handles and writable empty handles.

Version 269 (browser 129) uses two bits of `edict_t.unit_flags` for Strength and Intelligence regeneration refreshed
independently during the current `PauseUnit` (#1692). Even a setter call with the original attribute value changes
regeneration. The round-trip `wc3_paused_hero_regeneration.independent_attribute_refreshes_survive_a_save` restores
a Strength-only Archmage, an Intelligence-only Archmage and a base-regeneration control with identical attributes.

Version 270 (browser 130) stores the script's music and UI group attenuations in each raw client record (#1983).
In a 1.29.2 checkpoint, reloading after a reset recovered the two group gains. The engine republishes the restored
gains to the affected client with its music state. `wc3_volume_groups.*` covers the reset and reload separately.

Version 271 (browser 131) stores whether a pending item pickup came from JASS in the unit's raw order state
(#2029). When the inventory fills after restoring that walk, only a player-issued pickup shows a refusal.
`wc3_script_order_feedback.*` walks and reloads both variants, then replaces a scripted pickup with a player order.

Version 272 (browser 132) adds the two typed aura records for measured Devotion and Ancient Janggo timing
([aura timing](aura-targets-and-overlays.md#when-an-aura-helps)).
The provider record retains its first check and contacts. The recipient record retains the active bonus,
ability rank, source identity and expiry even after a source disappears. `edict_t.unit_flags` records which
units `ShowUnit(false)` hid. `wc3_combat_aura_timing.*` reloads before first application and during lingering,
and `wc3_script_hidden_devotion.*` reloads a script-hidden provider and then removes it.

Version 273 (browser 133) stores the JASS timer start sequence and each timer's latest start order and negative
timeout (#1947). Restored ties keep their callback order, and a fresh start after loading follows existing ties.
`wc3_jass_timer_start_order.restored_timers_keep_their_order_before_a_fresh_start` tests the sequence and getters.

Version 274 (browser 134) carries JSVM snapshot version 16, which distinguishes never-assigned locals from
explicitly assigned nulls (#1921). A suspended coroutine resumes with the same assignment state.
`wc3_jass_local_initialization.saving_suspended_locals_distinguishes_null_from_unassigned` exercises both cases.

Version 275 (browser 135) preserves expired JASS group positions as null members (#1968). Saving during the
removal frame writes the pending member as null for reload. Each null uses the existing `F_EDICT` index `-1`.
Group lists can outgrow the live edict table as units are removed and their slots reused. The loader bounds each
list by the remaining payload before allocating it. The round-trip tests retain a null head with a surviving member
and cover a list larger than the edict table.

Version 276 (browser 136) saves the Dreadlord's pending Infernal between SPELL_EFFECT and impact (#1898).
The Inferno thinker's `goalentity` points to the hidden Infernal and `damage` and `resources` retain the summon and
caster lifetime serials. Reloading preserves the handle and landing deadline without firing SUMMON again.
`wc3_spell.inferno_dreadlord_summon_precedes_impact_and_round_trips_save` checks that boundary.

Version 277 (browser 137) stores `goldMine_t.waiting_since` with each waiting worker (#2042). The move state and
remembered mine already persist. The arrival time preserves the order of pending admissions after reload.
`wc3_gold_mine_admission.crossed_arrival_stays_in_order_after_save` saves one worker mining and two waiting.

Version 278 (browser 138) retains the public JASS object ID counter and the public IDs of live groups,
timers and triggers (#1917). The IDs of locations, forces and rects travel with their JSVM payload.
JSVM 17 identifies these handles by public ID and concrete type, including aliases declared as `handle`.
A retired handle in a script variable retains its ID with no host object or payload. Numeric hashtable keys
preserve their values, and a stale group stored as a handle still loads as null. Timer callback generations
are independent of both public IDs and the slot's lifetime serial.

Version 279 (browser 139) stores `unitState_t.death_deadline` with the active authored Death move (#1747).
The deadline uses the saved simulation clock, so a reload during death resumes at the original time. The
move remains encoded through `F_MMOVE`, and the following corpse phases retain their own timers.
`wc3_authored_death_time.reload_in_death_keeps_the_original_deadline` covers the pending move.

Version 280 (browser 140) saves the creation label for each `CreateSoundFromLabel` sound handle (#1962).
The label recovers the authored rate and asset registration after the sound registry is rebuilt. Two labels can
name the same file with different rates. Explicit pitch overrides and active playback remain transient. The
VM-owned handle payload grows while the JSVM 17 encoding remains unchanged.

Version 281 (browser 141) saves the script's ambient-group attenuation in each raw client record (#1983).
After restoring a game, the client receives its own ambient gain with the existing sound-bus command while
its sound preferences still provide a separate multiplier. The scripted music and interface levels remain
independently persisted.

Version 282 (browser 142) keeps each inventory's newest-first item acquisition order in the raw inventory pool record
(#1652). The order stores slot indices alongside the existing slots. Dropping and reacquiring an item or receiving
it in a transfer makes it newest. Rearrangement carries an item's place in that order to its new slot. On a primary
weapon hit, a running AI uses the saved order to decide which potion to try first.

Version 360 (browser 220) saves `playerScript_t.handicap_damage` (`SetPlayerHandicapDamage`) and
`gsound_t.dialogue_keys` (`SetDialogueSpeakerNameKey`, `SetDialogueTextKey`), which
[Reforged's campaign](reforged-art.md#the-campaign) sets.

Version 359 (browser 219) remembers the target of an [attack wave](player-ai-campaign-natives.md#suicideunit-and-suicideunitex).
Only a released unit may have state `BOT_HOMING_SENT`. Its idle order field now holds a player number or −1 for any
enemy. Loading and saving require a unit and a valid target. Older readers cannot interpret this state even though
the record size stayed the same. See `wc3_suicide_units.*` and `wc3_save.rejects_prior_save_versions`.

Version 358 (browser 218) saves the stacked ambient sound regions registered with `RegisterStackedSound`
(`audio/stacked_sound.c`, #3460) and adds `gsound_t.distance_cutoff` so `SetSoundDistanceCutoff` and sound-label
`DistanceCutoff` values survive saves. Carrier edicts for stacked and weather ambient loops are excluded from the
saved edict stream and rebuilt on the next frame from the saved regions and `level.weather_effects`. Regressions:
`wc3_stacked_ambient_sound.stacked_regions_survive_save_and_load`,
`wc3_stacked_ambient_sound.weather_ambient_sound_stacks_fades_and_survives_save`.

Version 357 (browser 217) keeps a shop's script-added stock (`stock_t.added_items`, `stock_t.added_units`) separate from
its own `Sellitems`/`Makeitems`/`Sellunits` (`units/g_stock.c`, #3498), and drops the unused `destructable_t.loot_processed`
flag (#3497). Regressions: `wc3_save.round_trip_shop_stock_and_slots`,
`wc3_shops_and_crates.own_sellitems_survive_remove_and_added_wares_stay_separate`.

Version 356 (browser 216) writes a record of 64 bytes and more without its zeros (`session/save_bytes.c`, #2968), which
makes a save [six to eight times smaller](automatic-saves.md#what-a-save-costs). The header stays raw at the start of the
file, so `G_SaveIsForeign` can tell another version's save from a damaged one. The game's clock for
[automatic saves](automatic-saves.md) is not in a save: it starts again with a load. Regressions:
`wc3_save.a_record_comes_back_as_it_was`, `wc3_save.runs_that_do_not_fit_are_refused`.

Version 355 (browser 215) has the pool of `lastSeen_t` and `visibility_t.recalled`: the
[buildings each player remembers](last-seen-buildings.md#in-open-work-work) in the fog, each as that player last saw it
(#3249). A look is a whole entity state. Its model is named again by its unit type after a load. Regression:
`wc3_last_seen.a_save_keeps_them`.

Version 354 (browser 214) has the pool of `lookAt_t`: what a script [points a part of a unit
at](turret-heads.md#turned-by-a-script) (#2935). The raw entity state has the part and the offset beside `look_at`, 0 in a
save. Regression: `wc3_look_at.a_save_keeps_it`.

Version 353 (browser 213) has the moment a carried item came to its carrier and the moment from which a computer may aim
its next item (#1651). Both say [when a computer uses what it carries](ai-item-rules.md#when-an-item-is-asked). Two clocks
of the old look at the packs are gone. A queued sale of an item names the item now, as that of a unit named the unit, and no
global does. Regression: `wc3_bot_item_notice.a_save_keeps_the_items_beat_and_the_pause`.

Version 352 (browser 212) has the [images and ubersplats a script laid on the ground](script-images.md#in-open-work-work)
(#3164): a list behind the terrain's pathing edits. An image's or ubersplat's handle holds the id of its picture there.
It held the picture's values before, which nothing drew. Regression:
`wc3_script_images.a_save_keeps_them_and_their_handles`.

Version 351 (browser 211) has the [ground that Blight turned to dirt](blight.md#the-ground-under-blight-turns-to-dirt)
(#3092): the cell on each tile's north-east corner of the saved Blight plane, which told the tile's Blight before. The
cell on its south-west corner also says whether the ground there has turned since the Blight came and whether the tile
counts for the [corners that show Blight](blight.md#which-corners-show-blight). The layout is as before. Regression:
`wc3_blight_ground.a_save_keeps_the_dirt`.

Version 350 (browser 210) has `unitOrders_t.target_look`, when a unit in a fight of its own next
[looks for a better target](target-choice.md#when-a-unit-looks) (#1834). Regression:
`wc3_target_choice.a_save_keeps_the_time_of_the_next_look`.

Version 349 (browser 209) has two more values of `ai_difficulty`, 3 for a Hard and 4 for a Master computer. Both play
[`Scripts\OpenWorkWork.ai`](master-computer.md#saved-games) (#3397). The layout is as before. A saved script goes on only
in the same program, so a game with one of them loads only in a version of ours whose script is the same. Regression:
`wc3_ai_master.the_script_goes_on_after_a_load`.

Version 348 (browser 208) no longer has `bot_t.flee_policy_last_scan`. A computer's Heroes [run from a hit](ai-unit-flee.md)
and not on a look every quarter second (#3395). Regressions for the rest of that record:
`wc3_bot_save.a_computers_next_mine_and_home_stand_after_a_load` and
`wc3_bot_save.a_captain_on_its_way_goes_on_after_a_load`.

Version 347 (browser 207) has `construction_t.speed`, how fast a Human building site goes up, and `buildwork_t.look`,
when a helper there next [looks for its first builder](building-construction/human-power-building.md#who-raises-the-building)
(#3355). Regression: `wc3_repair_cost.a_save_keeps_a_sites_speed_and_its_helpers_next_look`.

Version 346 (browser 206) has the army that a computer [keeps at home](player-ai-home-army.md) (#3391). `botHoming_t.state`
knows `BOT_HOMING_LED`, a walk that several were sent on together. `botCaptain_t` has whether its script has sent the captain
to die (`suicide`), whether its town has called it and to which place (`called`, `call`), until when it waits for its units
to set out before it (`late`), and of its enemy whether it fought him before he struck the town (`early`) and whether nobody
could hurt him then (`immune`). `edict_t.call_time` is when a unit last
[called for help](guard-position.md#call-for-help-between-a-players-units). `bot_t.defend_policy_last_scan` and
`defend_player_active` are gone. Regressions: `wc3_home_army.survives_a_save`,
`wc3_captain_step.who_met_him_first_decides_where_they_go` and
`wc3_captain_step.an_invulnerable_attacker_of_the_town_stays_the_enemy`.

Version 345 (browser 205) has `gameClient_t.chat.squelched` and `.hides_signals`, whose chat and minimap signals a
player [does not want to see](chat.md#squelch) (#2969). Regression: `wc3_save.a_squelch_round_trips`. It also has
`unitState_t.hero_row` in place of `hero_order`, and `level.heroes_made`: the numbers that place
[a Hero who changes hands](unit-shortcuts.md#a-hero-who-changes-hands) (#3147). Regression:
`wc3_hero_button_roster.a_new_hero_stands_above_a_given_one_with_a_higher_number`.

Version 344 (browser 204) has `heldOrder_t.own`, which tells the unit's own order that
[a stun interrupts](held-orders.md#what-a-stun-leaves-of-an-order) from one that a script gave it meanwhile (#3368). The
first has only its event raised again when the stun is over, the second is issued. Regression:
`wc3_held_orders.the_interrupted_order_survives_a_save`.

Version 343 (browser 203) has `edict_t.camp_spot`, the place where the creep that began a creep's camp was made, which is
where [the camp's minimap disc](minimap-markers.md#strategic-markers-mines-neutral-buildings-and-creep-camps) stands, and
the camp's name in `campMemory_t` (#3254). The creep that began a camp may be dead or gone at the save, so the units could
not tell the place. Regression: `wc3_minimap_camps.a_camps_place_outlives_its_first_creep_and_a_load`. Each game message
also has the [machines that do not show it](coop-campaign.md#options-of-each-machine) (`messageLine_t.hidden`, #3303).

Version 342 (browser 202) has a mark before `edict_t.animation_request` where a script asked for the rarest, the likeliest
or the first of a clip's [numbered variants](unit-animation-properties.md#numbered-variants) (#3228), and the saved frame
tells which variant plays. Regression: `wc3_clip_variants.a_save_keeps_the_variant_that_plays_and_the_draw`.

Version 341 (browser 201) carries JSVM snapshot version 22, which has all that a sleeping script thread has open: its
functions, blocks, loops and branches, and the calls, assignments and `and`/`or` in whose middle it
[sleeps](jass-timers.md#a-sleep-inside-an-expression), each with the values read so far (#3393). It also says whether a
wait runs on the script clock, which a load had to guess from the statement before the thread's place. A thread had
nothing but its functions' statements before. Regressions: `wc3_jass_sleep_in_expression.*` and
`wc3_jass_player_return.*`, which play each script again with a save and a load before every frame, and
`wc3_jass_sleep_in_expression.a_damaged_thread_is_refused_or_plays_on`.

Version 340 (browser 200) adds the pool of `phoenix_t`, the step of a unit that
[turns into its egg and back](phoenix.md#a-phoenix-turns-into-its-egg), and drops `edict_t.phoenix_hatch_ms`, the
deadline of the second unit that was the egg (#3077). Regression: `wc3_phoenix_egg.a_save_keeps_the_step`.

Version 339 (browser 199) has whom a computer's attack captain [waits for](player-ai-captain-group.md) and whether it has
turned home since its last enemy (`botCaptain_t.strays` and `homeward`, #3389), and whether its side is the
[weaker one](player-ai-captain-measured.md#group-retreat) (`weak`, #3390). `called`, which said that new units had joined
it, is gone. It also has where the computer itself [is at home](player-ai-captain-walk.md#its-home-without-setcaptainhome)
(`bot_t.home`), and `bot_t.expansion` holds the [mine it goes for next](player-ai-expansion.md#which-mine-it-takes), that
mine's number and until when the choice stands (#3392). Regressions:
`wc3_bot_save.a_captain_on_its_way_goes_on_after_a_load`, `wc3_bot_save.a_captain_fights_on_after_a_load` and
`wc3_bot_save.a_computers_next_mine_and_home_stand_after_a_load`.

Version 338 (browser 198) adds `cargo_fetch_think` to the callbacks, one for each transport that
[units wait for](transport-script-orders.md#a-unit-that-sends-itself-aboard) (#3002), and a unit that a script left on
[closed ground](blocked-ground.md) stays there after a load too (#3126). Regressions:
`wc3_transport_fetch.a_save_keeps_the_wait`, `wc3_api.blocked_scripted_reposition_settles_after_save_load`.

Version 337 (browser 197) has [the clocks and the running help](aura-targets-and-overlays.md#when-an-aura-helps) of ten aura
families in the pools of `timedAuraProvider_t` and `timedAuraRecipient_t`, not of two (#3123). A carrier's record keeps
three clocks per family; a unit's keeps what each family gives it until when, and the last sixteen sources that found it
in reach. Regressions: `wc3_combat_aura_timing.save_preserves_first_application_and_recipient_expiry`,
`wc3_aura_families.a_save_keeps_every_clock_and_every_help`.

Version 336 (browser 196) has, after the lifecycle pools, the model and the
[attachment point](effect-attachment-points.md) of every special effect as texts, in the order of the edicts
(`session/save_strings.c`, #3135). The edict holds both as numbers of configstrings, which a load makes anew with the map, so
a loaded aura ring could show another model. An effect whose Death plays on a unit keeps `MOVETYPE_LINK` with an empty
`goalentity`, and its unit is in `s.hover_value` (#3133); an older save has it detached. Regression:
`wc3_effect_sockets.a_load_gives_art_its_model_and_point_back`.

Version 335 (browser 195) has the gold of a Haunted or Entangled Gold Mine in
[its own](haunted-and-entangled-mine-income.md#its-own-gold) `edict_t.resources` (#3338). An older save has it in the
covered mine's and 0 there. `mineOverlay_t.spent` marks a Haunted one that falls apart without gold (#3214). Regression:
`wc3_mine_own_gold.a_save_keeps_a_mine_that_falls_apart`.

Version 334 (browser 194) has `level.fires_out`, the players with a
[fire that a script put out](ability-and-item-effects.md#the-fires-of-immolation), and counts a lit fire's steps from its
lighting, eight a second (#3216). An area spell's mark names the wave that left it, and an Immolation's its kind and rank
(#3202). `phoenix_fire_next_ms` is one clock for each Phoenix Fire of a unit (#3191). `unitState_t.stance_until` is the
end of a [stance that a hit put up](ai-spell-casting.md#stances) (#3234).

Version 333 (browser 193) adds `edict_t.camp_slot`, a creep's place [in its
camp](neutral-creep-guard.md#which-creeps-make-a-camp), whose first living creep leads it (#2139). The byte lies in what
was padding of the raw record. An older save has 0 there for everybody. Regression:
`wc3_creep_camp.the_camp_survives_a_save`.

Version 332 (browser 192) saves both units of a [couple order](hippogryph-couple.md#couple-instant-orders) (`couple_t`,
#3079). Two walking to each other were told apart by a thinker that no save knew. A
[Mirror Image](illusions.md#mirror-image-timing) missile now names the hidden illusion it will show (`goalentity`, for
the Blademaster's the channel's `target`) and its number in `phase` (#3080). A Graveyard's corpses name it as `owner`,
and its thinker's `freetime` is 0 while every place is taken (#3076). Regressions: `wc3_couple_orders`,
`wc3_mirror_image_hidden` and `wc3_graveyard`.

Version 331 (browser 191) has `workCast_t.finished`: a repair whose target was no building site as the work began, which
[ends when the worker next looks at the purse](building-construction/repair-orders.md#payment) (#3274). An older save's
repair would end as its target is whole.

Version 330 (browser 190) saves what a computer is told [of its enemies](player-ai-enemy-targets.md#in-the-engine): whom
a running `StartGetEnemyBase` still has to look at, the nearest so far with the length of its way, and the mega target
of the last look (`botEnemies_t`, #2139). Until then it was one unit and the time at which it was to be known.
Regression: `wc3_bot_enemy.the_search_goes_on_after_a_load`.

Version 329 (browser 189) changes what some fields mean, with the layout as before. A cooldown of an item group carries
the top bit of its code's first byte, [apart from a spell's](shared-orders.md#every-ability-has-its-own-cooldown), and one
whose start and end are equal is a spell a script reset at that moment. A spell's missile and Rain of Fire's burn keep the
rank of their cast (`edict_t.resources`, `edict_t.variation`) and read their
[amount, fraction and all](attack-damage.md#damage-is-a-real-number), from the ability's data. A missile in the air or a
burn of an older save names no rank.

Version 328 (browser 188) has the registrations of `TriggerRegisterDeathEvent` as `EVENT_WIDGET_DEATH`, the event trees,
items and units [now raise for it](widget-death-events.md). The layout is as before, but a registration of an older save
is of the unit's death event, which no tree and no item raises any more.
Regression: `wc3_widget_death_events.a_saved_registration_hears_the_tree`.

Version 327 (browser 187) saves each player's tenths of gold and lumber (`playerScript_t.tenths`): what
[upkeep](food-and-upkeep.md#what-upkeep-takes) left of the last gains beyond whole ones, 0 to 9, which the next gain adds
to (#2139). Regression: `wc3_save.tenths_of_gold_round_trip`.

Version 326 (browser 186) saves the fight of a computer's attack captain: its enemy, where that was last, when its group
struck last, when it took him or turned home, and whether its script sent it away meanwhile
([in the engine](player-ai-captain-fight.md#in-the-engine), #2139). Whether an enemy is in reach is no longer saved.
Regression: `wc3_bot_save.a_captain_fights_on_after_a_load`.

Version 325 (browser 185) has what [hashtables](hashtables.md) hold in the script machine's snapshot (`jtable.c`), table
by table and chain by chain, so a flush after the load frees the numbers in the same order. They had a payload of their
own, which knew an object by its id in the host. A point, a rect, a force, an image or an ability has none, so its entry
came back as null. The level fields keep the `serial` of each hashtable's slot, and each handle number has the moment from
which on an entry gives null for its object (`gone_at`). JSVM snapshot version 21 also:

- writes the own type of an object without a number, so a lightning bolt in a `handle` variable loads. It was null.
- saves `eventid` values, abilities, images and ubersplats.
- takes a value that the return bug put into a variable of another type, and an expression of `And`, `Or` or `Not`. The
  load refused such a save. The expression still loads as null, with a line on stderr.

Regressions: `wc3_hashtable_entries.an_entry_alone_keeps_its_object`, `wc3_hashtable_flush_order.a_save_keeps_the_order`
and `wc3_jass_saved_handles.*`.

Version 324 (browser 184) saves what holds each handle number, the free numbers and those that wait for their step
([when a number is used again](handle-numbers.md#when-a-number-is-used-again), #2897). They come last, after the AI
scripts (`G_JassNumberSnapshot`). Each hashtable entry keeps its handle's number, also where the object is gone. JSVM
snapshot version 20 saves with each number which of its owners the value means, and the numbers a sleeping thread holds.
Regression: `wc3_handle_reuse.a_save_keeps_the_free_and_the_waiting_numbers`.

Version 323 (browser 183) has queued build orders without an indicator, which are not paid and give nothing back, and
keeps the id of a Stop or Hold Position that waits for the exit from a Gold Mine
([ordered inside a Gold Mine](building-construction/build-cost-at-order.md#ordered-inside-a-gold-mine), #3328).
The layout is that of version 322. Regression: `wc3_mine_orders.a_save_keeps_what_was_paid_inside`.

Version 322 (browser 182) adds `unitState_t.form_type` and `form_autocast`, the type a unit turned from last and the
autocast it had on then ([each form keeps its own switch](form-autocast.md#each-form-keeps-its-own-switch), #3324).
Regression: `wc3_form_autocast.a_save_keeps_the_other_forms_switch`.

Version 321 (browser 181) keeps `buildwork_t.gold_wait` and `lumber_wait`, the seconds to a repair's next payment, where
it kept what the repair owed ([payment](building-construction/repair-orders.md#payment), #3322).
Regression: `wc3_repair_cost.a_save_keeps_the_time_to_the_next_payment`.

Version 320 (browser 180) saves the place, pace and target of a computer's attack captain, whether its group is full or
has new members to order, whether it has been out yet and whether it has an enemy in reach
([the captain's walk](player-ai-captain-walk.md), #2139).
Regression: `wc3_bot_save.a_captain_on_its_way_goes_on_after_a_load`.

Version 319 (browser 179) keeps the ability and the buff of a running Divine Shield in its thinker's `class_id` and
`damage` ([a spell that is still on](command-card-layout.md#a-spell-that-is-still-on), #3315).
Regression: `wc3_spell_running.a_save_keeps_a_divine_shield_held`.

Version 318 (browser 178) adds `cargo_t.muted`, an Orc Burrow that lost its attack
([seats and the attack](orc-burrows.md#seats-and-the-attack), #3311).
Regression: `wc3_burrow_seats.a_save_keeps_a_burrow_disarmed`.

Version 317 (browser 177) registers `cargo_leave_think`, a unit on its way out of a hold with the time it is due
([unload](transport-script-orders.md#unload), #3286).
Regression: `wc3_hold_unload_order.a_save_keeps_the_units_on_their_way_out`.

Version 316 (browser 176) saves what a spell without a target still holds: a takeoff's hold (`CAST_RISE` in
`channel_t.phase`), the cast of a burning [Mana Flare](mana-flare.md#its-order), and a `stop` that waits for a hold, a
queued Stop entry with its `order_id` set (#3293).
Regression: `wc3_spell_end_moments.a_save_keeps_a_takeoffs_hold_and_a_flares_order`.

Version 315 (browser 175) saves the attack rate a running cooldown was set for (`unitState_t.attack_rate`), so a change
of that rate still finds its old value after a load ([a swing under way](attack-swing-rate.md#a-rate-that-changes-during-a-swing))
(#3280). Regression: `wc3_save.field_attack_rate_round_trip`.

Version 314 (browser 174) saves the corpses a Meat Wagon still has to let out: `corpse_drop_think` takes the place of
`corpse_cargo_approach_think` in `save_cfunctions`, whose walk is a cast's now
([the wagon's orders](exhume-corpses.md#the-wagons-orders)) (#3215). Regression:
`wc3_corpse_orders.a_begun_unloading_survives_a_save`.

Version 313 (browser 173) saves a begun repair, load or unload and what its last spell events name
([work spell events](work-spell-events.md), `workCast_t`, a new component pool), and whether a worker gave itself the
repair (`buildwork_t.self_given`) (#3201). Regression: `wc3_work_spell_events.a_begun_repair_survives_a_save`.

Version 312 (browser 172) saves the order a stunned unit or a paused unit's `stop` waits with
([held orders](held-orders.md), `heldOrder_t`, a new component pool) (#3218). Regression:
`wc3_held_orders.the_held_order_survives_a_save`.

Version 311 (browser 171) registers `healing_wave_think` and `mana_burn_think`, the thinkers of a Healing Wave or Mana
Burn bolt that has not landed yet ([when the bolt lands](lightning.md#when-the-bolt-lands), #3185). A save made between
the cast and the heal or burn keeps it. Regression: `wc3_bolt_landing.*`.

Version 310 (browser 170) saves the [camp](neutral-creep-guard.md#which-creeps-make-a-camp) each creep belongs to
(`edict_t.creep_camp`, in the raw record) (#2267). It cannot be rebuilt from where the creeps stand, since a camp
outlives its leader. Regression: `wc3_creep_camp.the_camp_survives_a_save`.

Version 309 (browser 169) saves the edict a [building that walked off](moving-buildings.md#what-stays-where-it-was-made)
left its footprint to (`left_footprint_think`) (#3245). A load also reads every building's footprint again from its type.
No save held them, so a loaded game's buildings blocked nobody. Regression: `wc3_moving_building.footprints_round_trip`.

Version 308 (browser 168) keeps 21 [ability levels](spell-book.md#the-levels-of-a-units-abilities) per unit
(`unitState_t.ranks`), a Hero's five skills and one for each ability a script added (#3238). Regression:
`wc3_hero_picks.a_save_keeps_the_levels`.

Version 307 (browser 167) saves the mark of a [rescuable unit](rescue.md), its range and the moment of its next look
(`rescue_t`) (#3175). Regression: `wc3_unit_rescue.half_a_second_after_the_mark_also_across_a_save`.

Version 306 (browser 166) saves that a unit shows [a script's clip](unit-animation-properties.md#clips-from-a-script)
(`UNIT_FLAG_SCRIPT_CLIP`) and the clips queued behind it (`edict_t.queued_animation`, one name to a line) (#3206).
Regression: `wc3_script_clip.a_save_keeps_the_clip_and_its_queue`.

Version 305 (browser 165) keeps a spell's cooldown under the ability's own code instead of its base ability's, as
[every ability has its own cooldown](shared-orders.md#every-ability-has-its-own-cooldown) (#3128). The layout is the same.

Version 304 (browser 164) saves the order in which a script added areas to its regions (`regionArea_t.order`, in place of
`clear`), which decides [whose triggers come first](region-event-order.md) where regions overlap (#3071). Regression:
`wc3_region_overlap.the_order_survives_a_save`.

Version 303 (browser 163) saves where the last look for [units in range](event-filters.md#units-in-range) found each unit
(`edict_t.look`), so that a load raises no event for those who stood there already (#3072). `edict_t.arrival` lost its two
range states.

Version 302 (browser 162) saves two fields of each lightning bolt (#3165, [lightning bolts](lightning.md)): `fade_ms`,
in which its brightness falls to nothing, and `launch`, that its source end is the caster's launch point. Regression:
`wc3_save.lightning_registry_round_trip`.

Version 301 (browser 161) saves a [corpse a script suspended](script-corpses.md) (`AI_CORPSE_SUSPENDED`) and the move of a
Hero's corpse that `CreateCorpse` laid (#3074). Regression: `wc3_suspend_decay.survives_a_save`.

Version 300 (browser 160) saves where a Hero stands among the [Hero buttons](unit-shortcuts.md#hero-roster) once he
changed hands or left an altar, and how many places a map reserved for own Heroes (#3046). Regressions:
`wc3_hero_button_roster.a_given_hero_goes_to_the_end` and `.the_native_sets_the_reserved_places`.

Version 299 (browser 159) saves a Meat Wagon's plague cloud as a [Plague Ward](disease-cloud.md), a unit with a timed
life (#3024). It was an effect that counted its own ten seconds, and nothing ends such an effect of an older save any
more. Regression: `wc3_save.disease_cloud_model_and_ward_round_trip`.

Version 298 (browser 158) saves the trip of each tree in a computer town's
[woodcutting list](player-ai-gathering.md) (#2725). A refill ranks the survivors by those trips.
Regression: `wc3_bot_save.a_towns_wood_list_keeps_its_trips`.

Version 297 (browser 157) saves what [`TownThreatened`](ai-town-threatened.md) answers for: the attacker, how
long the answer still holds, when `CreateCaptains` ran, and whether `SetMeleeAI` and `StopGathering` did. Regression:
`wc3_town_threatened.survives_a_save`.

Version 296 (browser 156) grows each raw entity record by `entityState_t.look_at`, the [target a tower's head points
at](turret-heads.md) (#2900). Only a viewer's copy of the state ever holds a value, so the saved field is 0.

Version 295 (browser 155) adds `level.group_ids` and each unit's `group_id`, the
[ids groups sort units by](group-member-order.md) (#2035).

Version 294 (browser 154) adds `level.player_script_ids`, the [handle numbers](handle-numbers.md) players get when the
script first uses them (#2897). JSVM snapshot version 19 names the owned types `unitpool`, `trackable` and
`defeatcondition`.

Version 293 (browser 153) extends unified consecutive `0x100000+` `script_id` persistence to every remaining
agent handle family (`edict_t` units/items/destructables, `scriptEffect_t`, `hashtable_t`, `region_t`, `event_t`,
`jassDialog_t`, `jassDialogButton_t`, `multiboard_t`, `multiboardItem_t`, `leaderboard_t`, `quest_t`,
`questItem_t`, `timerdialog_t`) plus `level.next_image_id` and `level.next_ubersplat_id`, and bumps JSVM
snapshot version to 18 so `JASS_SNAPSHOT_HANDLE_IDENTIFIED` covers all host, VM-owned (`gamecache`, `sound`,
`camerasetup`, `itempool`), and `boolexpr`/`conditionfunc`/`filterfunc` handles (#1917). Retired unit and
region variables reload with their original public ID instead of null while remaining dead to natives.
`wc3_jass_handle_ids.save_preserves_all_agent_handle_ids_and_continues_sequence`, `wc3_save.rejects_prior_save_versions`,
and `wc3_custom_maps.jass_snapshot_before_per_player_values_is_rejected` verify round-trip and rejection.

Version 292 (browser 152) stores `artillery_t.fixed_splash` on shots in flight. A non-homing
Missile Splash shot shares the saved destination and target identity with artillery but retains
its own damage rules if the target moves. `wc3_tower_splash.keeps_the_aim_point_across_a_save`
checks impact after loading. The version guard rejects native 291, browser 151 and earlier saves.

Version 291 (browser 151) registers `S_ChannelPulseThink` for Death and Decay and Starfall.
Each private helper retains its area and recipient identities and its next simulation deadline
in `freetime`. The area thinker keeps the random state in `variation`. Loading between hits
restores both the outstanding hit and the subsequent sequence. Version 290 (browser 150)
and earlier are rejected. Run `wc3_channel_pulses.*`, `wc3_death_and_decay_marker.*` and
`wc3_save.rejects_prior_save_versions`.

Version 290 (browser 150) saves the detector's contact bits, the latest edict serial at the
scan and the offset from its creation timer to the frame boundary. The next scan follows
from the saved spawn time and offset. Recomputing from current positions would lose a
contact between scans. The header rejects version 289 (browser 149) and earlier.
`true_sight_refresh.inc` reloads before a first scan and after a target has left range.

Version 289 (browser 149) adds five attenuation bytes to each client's volume groups in movement, unit,
combat, spell and fire order. Zero loss gives full gain. ReadGame sends each listener's restored gains
through `G_MusicSyncClient` and the next customized snapshot applies them to loops. The prior version
is rejected by the header check.

Version 288 (browser 148) saves the script effect slots used by globals and hashtables. Each slot
records creation XYZ, the visual edict index and serial, and the final coordinates, time and timer
order at destruction. A retired slot uses `UINT32_MAX` for the index. Loading rejects out-of-range
indexes and previous versions including 287 and 147. Run `wc3_effect_readback.*` and
`wc3_save.rejects_prior_save_versions`. [Effect handles](ability-and-item-effects.md#jass-effect-handles)
explains when a script can still read the final coordinates.

Version 287 (browser 147) persists each text tag's suspension flag alongside permanence in `texttag_fields`.
The tag retains its age and authored velocity while held. The exact-version guard rejects 286 and 146.
Run `wc3_texttag_suspend.*` for script-driven reload and resume and `wc3_save.rejects_prior_save_versions`
for rejection. [Text tag lifetime](multiboard-and-texttag.md#text-tag-lifetime) covers client displacement.

The same version saves `eval_count`, `exec_count`, `destroyed` and `destroyed_at` in `trigger_fields` (#2671).
Disabled triggers still accept direct execution. Destroyed slots retain their retirement time for reuse.
The existing script ID and lifetime serial identify each trigger. On 1.29.2 the load event saw counts
2/2, 1/1 and 0/0 for enabled, disabled and destroyed triggers. Direct calls brought the shared action
total to 4, 5 and 5. `wc3_save.loaded_event_sees_runtime_trigger_counts_and_retired_handles` makes the calls
after initialization, rebuilds the VM and runs `main` again before reading the save. Reading into the
original registry masked missing fields because the old counters were still in memory.

Version 286 (browser 146) stores the [weapon launch amount](attack-damage.md#damage-roll) in the projectile's
existing `damage` field (#2265). Native 285 and browser 145 stored an unadjusted roll including equipment.
The shooter's current buffs cannot recover the launch bonuses, so the exact-version guard rejects those saves.
The victim's defense type and armor still apply on impact after loading.

Version 285 (browser 145) records the event queue's read ordinal before its count and appends player AI state
after Hero names (#2541). Native 284 and browser 144 are incompatible. Even an empty queue needs its ordinal.
On Lost Temple the load trigger registered at 424. Resetting the queue to zero made the dispatcher's
`event_t.since` check skip `EVENT_GAME_LOADED` and later item events.

`ai/g_bot_save.c` replaces the map baseline's bots before the load event. Each active slot binds its saved script
path against common.j, common.ai and the same program identity. AI globals, including script constants, come
from the private JASS snapshot so their initializers and `main` do not run during restoration. Sleeping threads
keep their player, locals and remaining delay. The Hero skill callback binds by name, unit references by edict
index. Native policy includes captains, commands, guard and worker assignments, timers and towns. Other players
can query a slot's towns even without a VM. An inactive slot gets no VM or script-owned worker assignments.

Run `python3 tools/oww.py test wc3-engine 'wc3_bot_save.*'` and `wc3_save.loaded_event*`. A saved player name
alone cannot prove that the AI resumed. The sleeping script must update it at its original deadline, and only
the active computer should drink on a hit without a fresh `StartMeleeAI`.

Version 284 (browser 144) stores [Hero name cycles](hero-death-message.md) after the JASS payload.
Each rawcode records the slot count, cycle number and one used byte per slot. The loader counts unused
slots to resume the draw. Removed and script-renamed Heroes still consume slots, so the live units alone
cannot reconstruct this state. Versions 283 and 143 are rejected by the exact-version check.

Version 283 (browser 143) expands each cargo record from eight passenger references to ten for the
Orc Transport Ship (#2433). The `cargo_fields` fixup walks all ten slots. Native 282 and browser 142
files have shorter records and are rejected, as are all earlier versions. `wc3_ship_capacity.*` checks
the old header, passenger order after reload, unloading and ejection on death.

Version 245 (browser 105) adds `goldMine_t.pace` and `paced_at` (#1674, [mining gold](harvest-timing.md#mining-gold)):
a harvesting worker's factor on its speed for its gold walks, and when it last left the mine with gold, the trip it is
timing. Plain values in the raw component record. `wc3_gold_trip_pace.a_save_keeps_the_pace` saves a paced worker and
checks both come back.

Version 244 (browser 104) adds `unitOrders_t.attack_ordered` ([crowd melee](crowd-melee.md#the-front)): whether a
unit's attack is an Attack order on its target, which keeps it, or a chase the unit began itself, which may take an
enemy clearly nearer. A plain value in the raw edict record. `wc3_crowd_melee.an_attack_order_stays_an_order_through_a_save`
saves an ordered chase and checks the flag comes back.

Version 243 (browser 103) adds `unitOrders_t.follow_goal` and `follow_since` (#1571, [how a follow
trails](order-queue.md#how-a-follow-trails-a-unit-that-moves)): where the followed unit stood at the follow's last
look, and when the follow began, from which its looks come every 0.5 s. `wc3_follow_trail.the_last_look_round_trips_a_save`
saves a settled follow and checks both come back.

Version 242 (browser 102) adds `channel_t.issued` (#1610, [the order of an autocast
cast](autocast.md#the-order-of-an-autocast-cast)): a cast thinker whose cast published its own order (an autocast, a
computer's cast) ends that order at its cooldown instead of repeating as an ordered Heal. Kept by the raw component
record. `wc3_save.autocast_cast_issued_round_trip` saves an autocast Heal in its hold and checks that every later heal
comes under an order of its own.

Version 241 (browser 101) replaces `unitOrders_t.follow_far` with `follow_gap` (#1595, [where a follow
stops](order-queue.md#where-a-follow-stops)): the gap between the collision edges at which a follow of a unit stops,
FollowRange or half the gap it began at. `wc3_follow_stop.the_stop_gap_round_trips_a_save` saves a near follow and checks
the half gap comes back on load.

Version 240 (browser 100) adds the `regenGrid_t` component (id 36; #1579, [the check
grid](regeneration-auras.md#check-grid)): the 4 s instances non-hero `Aoar`/`Aarm` sources gave a unit, and the
sources whose last check found it in reach. `wc3_save.regen_grid_instances_round_trip` saves mid-instance and checks
that the instance runs on and the next check gives no new contact instance.

Version 239 (browser 99) adds `unitState_t.attack_hit_time` (#1589, [attack reaction
delay](attack-reaction-delay.md#an-order-during-the-cooldown)): the moment the last swing reaches its damage point.
An attack order before it drops the swing's cooldown.

Version 238 (browser 98) adds `unitOrders_t.follow_far` (#1571, [where a follow stops](order-queue.md#where-a-follow-stops)):
the follow began beyond FollowRange + 64 of its unit and stops on that line, not at FollowRange.

Version 236 (browser 96) adds `edict_t.facegoal`, `facestep` and `facefrom` (#1568, [SetUnitFacingTimed](unit-facing.md#setunitfacingtimed)):
a unit's timed turn, its goal, the radians each 0.03 s update turns and the call's moment. A `facestep` of 0 is no
turn.

Version 237 (browser 97) adds `unitOrders_t.acquire_held` (#1521, [the hold after an instant
cast](instant-cast-acquire-hold.md)): an instant cast or a toggle ended the unit's order, and it acquires nothing by
itself until its next ordinary order. The raw `unitOrders_t` record keeps it.

Version 234 (browser 94) adds `unitState_t.autocast_scan` (#1247, [the idle scan](autocast.md#the-idle-scan)): the
time of an idle unit's next autocast scan, every 3 s from its creation and moved by each order. 0 reads as the
unit's `spawn_time`.

Version 233 (browser 93) writes `m_unit.c`'s issued-order arrays after the remembered creep camps (#1567,
[order queue](order-queue.md)): for each of the first `num_edicts` entities, the last issued order, its point or
target, its spawn-time key and whether it has ended (`G_WriteIssuedOrders`, `G_ReadIssuedOrders`). A load clears the
entries past that count. Before, every unit's `GetUnitCurrentOrder` read 0 after a load; 1.29.2 read the same move
and patrol before `SaveGame` and after `LoadGame` (`build/probe/savebuild.py`, run saveord2).

Version 230 (browser 90) adds `unitOrders_t.react_end` (#1511, [attack reaction delay](attack-reaction-delay.md)):
the moment an Attack order on a unit acts after its random `ReactionDelay` wait, with the `attack_move_react` move
the unit stands in until then.

Version 228 (browser 88) makes Cluster Rockets a channel (#1386, [Goblin Tinker](goblin-tinker.md#cluster-rockets)):
a `tinker_rockets_think` thinker carries its caster's channel serial, its `class_id` is the cast's code (`ANcs`)
rather than the Engineering variant, and with no waves left its `freetime` is the channel's end.

Version 229 (browser 89) makes Impale a channel (#1387, [Impale](impale.md#simulation-ownership-and-timing)): an
`impale_wave_think` wave carries a `channel_t` with its caster's cast serial, and a wave whose `previous_distance`
reached its `distance` is no longer freed but holds the channel until `DataB` + 0.09 s after it began.

Version 225 (browser 85) changes what `channel_t.point` means (#1485, [trigger
events](spell-cast-phases.md#trigger-events)): a channel at a unit now also keeps the unit's place when the cast
began, with `has_point` still false, because its cut ENDCAST names that place. Before, `point` was 0 unless
`has_point` was set.

Version 224 (browser 84) rosters `mirror_image_think` (#1376, [Mirror Image timing](illusions.md#mirror-image-timing)):
a Mirror Image missile that lands its image, or brings the hidden Blademaster back, `DataD` and its flight after the
effect, so a game saved while the missiles fly still lands them.

Version 223 (browser 83) adds `unitState_t.arrow_order` (#1457, [an arrow ordered at a
unit](spell-cast-phases.md#an-arrow-ordered-at-a-unit)): the order the hero held when the arrow's swing began, which
the arrow's FINISH ends while it still holds, so a game saved between the swing and FINISH still ends it.

Version 222 (browser 82) adds `gmultiboard_s.title_color` (#1408,
[multiboard HUD](multiboard-and-texttag.md#hud)): the colour `MultiboardSetTitleTextColor` gave a
board's title, so a loaded board keeps its white or teal title instead of MultiBoard.fdf's gold.

Version 221 (browser 81) adds `unitState_t.arrow_cast` and `arrow_launched` (#1380,
[an arrow ordered at a unit](spell-cast-phases.md#an-arrow-ordered-at-a-unit)): the arrow cast an attack carries from
its swing to the end of its cooldown, so a game saved in between still fires the arrow's FINISH and ENDCAST.

Version 220 (browser 80) gives a running doodad's `s.flags` the `EF_FRAME_CLOCK` bit (#1317,
[doodad animation](doodad-animation.md#render-rate-frames)); it rides the raw edict record, so a doodad's stand keeps
playing at render rate after a load.

Version 219 (browser 79) adds `movement_t.path_request`, the number of a walker's path request the shared budget has
not served yet (#1228). It is runtime state: loading clears it, and `level.paths`, the budget's counters, is not
saved either, so a walker whose request was pending at the save gets its path on the first tick after loading.

Version 218 (browser 78) adds `edict_t.camp_tier`, the creep camp rank a creep kept from the end of `main()`
(#1096, [minimap markers](minimap-markers.md)); it rides the raw edict record, so a camp keeps its rank across a
load and creeps made after the load stay unranked.

Version 217 (browser 77) saves the creep camp discs players remember after the creeps went (#1197), right after the
FOW exploration: a count, then one `campMemory_t` each (spot, scale, tint, per-player remember bits, tough model,
owner). `WriteGame` first runs `G_RunMinimapMarkers` so a camp cleared in the saved frame is among them; `ReadGame`
makes them again as sourceless markers after `G_MinimapMarkersReset`, and the next frame keeps each for the players
who have not seen its spot. The other minimap markers still come back from the units.

Version 216 (browser 76) saves the script-visible map flags and the direct launch generator's enabled bit,
accumulator and four phases (#1176). Loading continues with the next draw, even after `SetRandomSeed`.
Lobby games and external sessions keep this generator disabled.

Version 215 (browser 75) assigns a bit in `gameClient_t.chat_cheats` to `whoisjohngalt` (#623).
After loading, typing it again switches the saved toggle off.

Version 212 (browser 72) expands each multiboard cell's `value` from 96 to 1024 bytes
(`MAX_MULTIBOARD_VALUE`, [size and storage](multiboard-and-texttag.md#size-and-storage)).
A texttag's `text` keeps 96 bytes, now `MAX_TEXTTAG_TEXT`.

Version 211 (browser 71) adds `playerScript_t.no_creep_sleep` to the saved client. Player state 16 uses the
saved lumber score. The old slots 16 and 25 contain the HUD clock and cursor model, which change each frame.
`wc3_player_state_slots.income_and_sleep_survive_save` checks both values after loading.

Version 210 (browser 70) saves `setup.campaign_session` with the current and default difficulty. The same mission
can start directly or through Campaign. Its path alone cannot restore the [Gameplay options](../../gameplay-and-sound-options.md#in-game-options)
Difficulty row after a load.

Version 209 (browser 69) restores classic player numbering for maps saved before 1.29's World Editor
(w3i editor version below 6060). Their scripts use neutral slots 12-15 again, as in 1.29.2
([player slots](reforged-maps.md#player-slots)).
Nothing in the layout moved.

Version 208 (browser 68) adds `unitState_t.unpaused`: the `level.time` a script's `PauseUnit` last let the unit go,
0 never. A creep's or a computer's idle Holy Light comes on a 3 s beat counted from the unit's creation or from that
release ([ai-spell-casting](ai-spell-casting.md#when-a-unit-gets-its-turn)), so a loaded game keeps it.

Version 213 (browser 73) changes what the saved Blight cells mean (#1029): each 32-unit cell holds its tile's read,
which removing a corner clears for the four tiles round it, and the cell on a tile's south-west corner holds that
corner, which the terrain texture draws. Each cell held its nearest corner's Blight before, so a version 212 raster
read back would be wrong; its size is unchanged.
`wc3_pathfinding.blight_world_state_uses_wpm_seed_and_survives_static_rebuild` round-trips it.

Version 214 (browser 74) saves the player mask `visibility_t.seen` for each remembered building (#1108).
Explored ground alone cannot reconstruct [which buildings a player saw](fog-and-cinematics.md#direct-trigger-reveals).
The sparse pool round trip checks this mask independently of shared sight.

Version 207 (browser 67) changes what a classic map's saved JASS values mean: its script now numbers players as 1.29
does, the neutrals at 24-27 rather than 12-15 ([player slots](reforged-maps.md#player-slots)), so a player id an
older save holds in a global would name another player. Nothing in the layout moved.

Version 206 (browser 66) requires pending issued-order events and their JASS contexts to retain the order ID
and any point at acceptance (#981). Older saves left these fields empty. The queue and coroutine serializers
already store the fields. `wc3_event_issued_order.pending_orders_survive_a_save` reloads before dispatch.

Version 205 (browser 65) counts a JASS timer's `duration` and `remaining` (`gtimer_s`) in tenths of a millisecond,
64 bits wide, where they were 32-bit milliseconds. 1.29.2 runs a periodic timer as often as every 0.1 ms
([the period floor](jass-timers.md#measured-in-1292)), so a loaded timer keeps the tenth it had left; 32 bits of
tenths would hold only 119 hours.

Version 204 (browser 64) adds `event_t.since`: the event queue's `write` ordinal when a trigger event was
registered. An event queued before it never reaches that registration
([a trigger registered late](trigger-events.md#a-trigger-registered-late)), so a loaded game keeps it with the
registration's other fields.

Version 203 (browser 63) adds `edict_t.hurt_time`: the `level.time` of the last damage a unit took, 0 never. The AI's
heal goes to the friend hit last ([who gets the heal](ai-spell-casting.md#who-gets-the-heal)), so a loaded game keeps
it in the raw edict record.

Version 202 (browser 62) adds `movement_t.leg_started`: the `level.time` the unit's current leg began. A group
waits for a member far behind only once its leg has walked 3.5 s
([waiting for a straggler](formation-movement.md#waiting-for-a-straggler)), so a loaded game keeps that clock
instead of starting it again.

Version 201 (browser 61) adds `movement_t.yield_until`: the `level.time` a walker stands until while another of its
owner's walkers steps round it ([walkers standing aside](move-yield.md)). It is saved with the movement record, so a
loaded game keeps a stand that was under way.

Version 200 (browser 60) adds the header's lobby rows (`lobbySlot_t` per player, checked by `lobby_size`) and the
lobby's options: what a multiplayer save's load lobby shows, read without loading the game (`G_GetSaveLobby`,
[multiplayer save and load](multiplayer-save-load.md)).

Version 199 (browser 59) adds the `itvexesme`, `strengthandhonor` and `iocainepowder` bits to
`gameClient_t.chat_cheats`, and `AI_CORPSE_FAST_DECAY` to a corpse's `aiflags`.

Version 198 (browser 58) adds the `warpten`, `pointbreak` and `synergy` bits to `gameClient_t.chat_cheats`.

Version 197 (browser 57) replaces `gameClient_t.cheat_see_all` with `chat_cheats`, a bit for each chat cheat code that
stays on until typed again (`chatCheatFlag_t`: `iseedeadpeople`, `whosyourdaddy`, `thereisnospoon`, `thedudeabides`).

Version 196 (browser 56) adds `gameClient_t.cheat_see_all`: a loaded single-player game keeps the `iseedeadpeople`
chat cheat on ([chat cheat codes](chat-cheats.md)).

Version 195 (browser 55) adds `construction_t.damage`: the hit points a building under construction lost to damage,
which its cancel refund loses ([cancel refund rates](building-construction/cancel-refund-rates.md)).

Version 194 (browser 54) adds `serial` to each multiboard and timer dialog and `level.board_serial`: after loading,
the later created of a board and a dialog still draws on top
([boards and timer dialogs](multiboard-and-texttag.md#boards-and-timer-dialogs)).

Version 193 (browser 53) adds `gameClient_t.chat`: the target a player's Enter chats to, allies, everyone, the
observers or one player, kept raw in the saved client ([chat targets](chat.md)).

Version 192 (browser 52) changes what a Monster Lure ward's `BImo` `next_tick` means: the time of its next pull,
which repeats every Lure Interval; it was parked at the buff's end after the one pull
([Monster Lure](neutral-creep-guard.md#monster-lure)).

Version 191 (browser 51) gives `runtime.flags` two bits, `UNIT_BALANCE_GHOST_VISIBLE` and
`UNIT_BALANCE_NO_BUILD_BLOCK`: a Ghost (Visible) holder lets units through and buildings over it
([invisibility](invisibility.md#aeth-ghost-visible)).

Version 190 (browser 50) adds `channel_t.target`, `point` and `has_point`: a channeling caster keeps its target, which
the `SPELL_ENDCAST` of a cut channel names ([spell cast phases](spell-cast-phases.md#trigger-events)).

Version 189 (browser 49) registers `shockwave_wave_think`: Shockwave's wave travels on a `carrionWave_t` and a game
saved while it is on its way loads with it ([Shockwave](shockwave.md)).

Version 188 (browser 48) adds `channel_t.phase`, `phase_end`, `resume`, `resume_goal` and `resume_goal_spawn_time`:
a spell cast saved while its caster turns, waits out its cast point or holds its backswing loads in that phase, and a
cast that interrupted an attack still puts the attack back ([spell cast phases](spell-cast-phases.md)).

Version 187 (browser 47) adds `laid_out_clients` to each multiboard and leaderboard and
`level.boards_below_timer_clients`: a board first displayed under a timer dialog stays undrawn after loading until a
dialog is hidden, and boards laid out below a dialog stay there
([boards and timer dialogs](multiboard-and-texttag.md#boards-and-timer-dialogs)).

Version 186 (browser 46) adds `clientCamera_t.rotate.center` and `start`: the target orbits the point from where it
was, as 1.29.2 turns it, and the turn stays active after it ends, so a game saved with a turned view loads with it.

Version 185 (browser 45) adds `clientCamera_t.rotate`, the turn `SetCameraRotateMode` starts (yaw, sweep, start and
duration), saved raw with the client; a game saved mid-turn finishes the turn after loading.

Version 184 (browser 44) adds `unitOrders_t.attackmove_origin` and `attackmove_generation`, so an active attack-move
order keeps its authored destination and refreshes its shared waypoint if the 1024-slot waypoint ring wraps during
walking, waiting at an occupied rally flag, or a combat detour. `wc3_attackmove_recycle.save_load_preserves_authored_attackmove_point`
covers a ring wrap and combat resume after loading.

Version 183 (browser 43) adds `edict_t.serial`, the edict's lifetime serial, and `level.edict_serial`, the counter
`G_InitEdict` draws it from. A JASS handle records the serial when it is pushed and stops naming the slot once it
changed, so a removed unit's handle never reaches the unit that took its edict
([the contract](custom-map-script-contracts.md#jass)). The edict record grows by the field; the counter is saved so a
reused slot never repeats a serial a loaded handle holds. A handle whose lifetime ended is written as null, like one
whose slot is still free; the JASS snapshot format is unchanged.

Version 182 (browser 42) adds `gsound_t.ambient` to the JASS snapshot's sound handles, so a `CreateMIDISound`
handle still drives the map's ambient loop after a load, and `unitSounds_t.movement`, the unit's
`MovementSoundLabel` loop. The ambient loop's entity is an ordinary edict found by its flags; it needs no reference
([ambient and movement sounds](../../gameplay-and-sound-options.md#ambient-and-movement-sounds)).

Version 181 (browser 41) gives `unitInfo_t.TurnSpeed` a meaning: the turn speed the unit turns at, taken from
UnitData `turnRate` at spawn and written by `SetUnitTurnSpeed`. The edict layout is unchanged; an older save holds 0
there ([turn speed](group-attack-chase-gaps.md#turn-speed)).

Version 180 (browser 40) drops `gameClient_t.canvas` and `resourceBarCache_t.canvas`, the window class the removed
`ui_canvas` client command reported; the serialized client record is shorter
([UI canvas](../../architecture/ui-canvas.md#no-client-command)).

Version 179 (browser 39) adds `artillery_t.damage_loss`, the share of its damage a line projectile (Storm Hammers,
Impaling Bolt) loses per unit pierced; a flying `mline` missile with a spill distance now carries an artillery
component ([line weapons](attack-damage.md#line-weapons)).

Version 178 (browser 38) adds `unitState_t.weaps_on`, the attack mask a researched `renw` upgrade (Flying Machine
Bombs, Corrosive Breath, Impaling Bolt) gives a unit in place of its type's `weapsOn`
([enabled attacks](research-and-upgrades.md#renw-enabled-attacks)).

Version 177 (browser 37) turns a game client's `message` into a stack of `WC3_MESSAGE_LINES` game messages, each
with its own end time and fade alpha, so several lines show and fade at once as on retail
([game messages](quest-and-message-log-ui.md#game-messages)).

Version 176 (browser 36) widens `playerState_t.stats` to 32 bits, so a game client's record grows: gold and lumber
reach the retail cap of 9999999 ([resource cap](economy-and-unit-presentation.md#resource-cap)).

Version 175 (browser 35) adds `unitState_t.cooldown_sets`, the cooldowns a script set on one unit's ability ranks
with `BlzSetUnitAbilityCooldown`, and `food_t.nofood`, the `SetUnitUseFood(false)` switch; see
[JASS native coverage](https://github.com/saschb2b/open-work-work/blob/main/games/warcraft-3/jass-native-coverage.md).

Version 174 (browser 34) widens every per-player table to `MAX_PLAYERS` 28, the 1.29 layout: players 0-23, the
neutrals at 24-27 (they were 12-15), and one game client per player number. The JASS snapshot moves to format 14 with
it (28 lanes). `wc3_save.players_past_twelve_and_the_neutrals_round_trip` covers player 23 and Neutral Passive.

Version 173 (browser 33) adds the `damagePoint_t` component (id 35) and `damage_point_think` to the callback roster:
a `UnitDamagePoint` with a delay waits on a thinker edict until its `fire_ms`. `wc3_save.unit_damage_point_delay_round_trips`
saves while the hit is pending and checks that it still lands on its target after the load.

Version 172 (browser 32) adds the sight-range passive modifier (`WC3_STATUS_MOD_SIGHT_RANGE_FLAT`, Item Sight
Range Bonus `AIsi`) and gives `reincarnation_think` a second kind of thinker: one whose `class_id` is an Item
Reincarnation (`AIrc`) alias restores that alias's DataB life and DataC mana instead of the Hero revive factors. The
Ankh's charge is spent at death, so a load between death and return finds the item gone and the thinker running.
`retail_item_effect.ankh_brings_the_hero_back_once_with_authored_life_and_mana` and
`retail_item_effect.sight_bonus_item_extends_fog_sight_while_held` save and load in the middle.

Version 171 (browser 31) adds `unitState_t.passive`, the bonuses of held items (attack speed, movement, life steal) as
passive modifiers; see [held item modifiers](status-effects.md#held-item-and-ability-modifiers-save-v171).

Version 170 (browser 30) adds `unitState_t.name`, a unit's own `BlzSetUnitName` text. It is an interned
`F_ANIMSTRING` beside `unitState_t.proper_name` (which `BlzSetHeroProperName` writes), so both are written as text after
the pool record and interned again on load; an unset name and `""` both load as `""`, which shows the type's name.
`wc3_unit_rename.renamed_unit_and_hero_keep_their_names_across_save_load` covers both through `WriteGame`/`ReadGame`.

Version 169 (browser 29) carries JASS snapshot version 13, the VM's return-bug handle table, described with the
JASS snapshot below. `wc3_save.return_bug_handle_ids_round_trip` covers it.

Version 168 (browser 28) stores the pathing cells a script edited with `SetTerrainPathable` (`level.terrain_paths`,
a count and that many `terrainPathEdit_t` records) after the blight state. A load reads `war3map.wpm` again, so
`G_SetTerrainPathEdits` lays the saved edits over it before `LoadGame` rebakes static obstacles; before, Castle
Fight's lane walls were gone after a load. `wc3_save.terrain_pathing_edits_round_trip` covers a blocked cell and a
cell the script opened over an authored wall.

Version 167 (browser 27) adds `event_t.limit_seen`, the state a `TriggerRegisterPlayerStateEvent` subscription last
saw: the event fires when the state enters its limit, so a change made just before a save must still fire after the
load. `wc3_save.player_state_event_baseline_round_trips` covers it.

Version 166 (browser 26) adds `edict_t.script_unit_types_removed`, the classification words `UnitRemoveType` took from
a unit, which `IsUnitType` and the AI's towns now read (`UnitAddType` keeps its own mask, `script_unit_types`). Both
are plain values in the raw edict record. `wc3_save.removed_unit_classification_round_trips` covers them.

Version 165 (browser 25) adds `item_t.phoenix_fire_next_ms[MAX_ITEM_ABILITIES]`: each Phoenix Fire (`Apxf`) alias
an item lists fires on its own clock, kept on the item by the entry's place in its `abilList`, so a cannon keeps its
cooldown across a save and when it changes hands. The item record is a raw component record, so its size changed.
Regression: `wc3_custom_maps.every_carried_phoenix_fire_item_fires_on_its_own_cooldown` (save and load between
volleys; no cannon may fire early).

Version 164 (browser 24) adds `playerScript_t.ai_difficulty`, the lobby slot's AI level that `GetAIDifficulty` and
`MeleeDifficulty` answer, and changes the meaning of `playerScript_t.handicap` from a percentage to the native
multiplier (1.0 = 100%). Neither the lobby slots nor `mapPlayer_t` are saved: the lobby's handicap and AI level live
on in the client record only. `wc3_save.lobby_handicap_and_ai_difficulty_round_trip` covers both.

Version 90 serializes current and default Warcraft III game difficulty as
independent `level.setup` fields. This preserves a temporarily reduced current
difficulty across save/load, without reapplying the archived campaign preference
or overwriting the original default. Version 89 saves are rejected by the
existing exact-version check. `wc3_save.current_and_default_difficulty_round_trip_independently`
exercises Normal / Hard and Insane / Easy snapshots. The transient per-map
restart/ChangeLevel override is session-only and is never persisted.

Version 89 retains the selected entity and its `spawn_time` for ability-owned
entity cursors that execute as point spells. A pending Kaboom approach saves
its `S_SpellTargetApproachThink` callback, `goalentity`, owner and channel
incarnations through the existing serializer. It resumes following the target
after load rather than casting at a frozen click position. Earlier saves are
rejected because this changes the meaning of point-spell approach state.
`wc3_spell.self_destruct_entity_target_survives_save_load` exercises the live
pending approach in ROC/TFT map state, then moves the restored target and
advances the real scheduler through detonation.

The server's map-selection read checks both the format version and entity size before reloading a map. The state reader applies the same guards, validates the existing checksum and reference domains, and requires the current payload to end at the commit footer.

Version 40 added the region registry and region/event context. Its rejection of version 39 saves was intentional; later versions follow the same exact-match policy.

Version 71 persists local Team Resources collapse state in addition to multiboard display suppression by client slot from version 70. Older saves are rejected, following the normal no-migration policy.

Version 72 adds `edict_t.aura_effect_role`, the stable source/recipient identity
of Devotion and Unholy Aura presentation edicts. The role is serialized as
`F_INT` beside `summon_ability`; cache rebuilds use it even after a custom aura
alias has been removed. Version 71 and earlier saves are rejected. The custom
aura removal tests save both live effects, clear the runtime cache, restore,
and remove the skill while a second provider continues supplying the glow.
See [Aura Targets And Overlays](aura-targets-and-overlays.md).

Version 75 includes the persistent `edict_t.ignore_alarm` per-unit flag and rejects version 74 saves. The existing `wc3_save.round_trip_edict_and_player_state` suite now checks suppression survives a save/load.

Version 76 persists texttag presentation readiness and slot generations, alongside the existing text and unit anchor. The `wc3_save.texttag_presentation_state_round_trips` regression checks those fields and the anchor survive save/load; version 75 saves are rejected.

Version 77 persists Wisp tree egress ownership and its local exit target.

Version 78 changes the cinematic portrait byte to a presence flag and stores the complete model index in the existing 16-bit player stat array. Version 77 saves are rejected; the loader does not migrate old portrait state.

Version 74 changes only the footer checksum to the word-wise `SaveChecksum`. Save and load streams also use a 1 MB stdio buffer. Version 73 and earlier saves are rejected.

Version 67 adds `construction_t.duration_ms` so autonomous item-created Tiny Structures resume using their ability-authored build duration, independently of the unit's normal build time. Exact-version readers reject older layouts. `wc3_save.tiny_construction_round_trips_in_roc_and_tft_map_state` covers the `CONSTRUCTION_TINY` type, mid-progress `duration_ms`, and the building's self-linked `build` pointer in both archive variants.

Version 65 makes delayed ability-edict identity snapshots mandatory for owner/target-bound thinkers. Pocket Factory, Graveyard/Exhume production, Stasis Trap, Divine Shield, and Lightning Shield persist `channel->owner_spawn_time` (and Lightning Shield `target_spawn_time`) so a recycled edict slot cannot inherit an older delayed effect. Version 64 saves are rejected rather than loading those thinkers without generation guards.

Version 64 removes redundant Sacrifice/Polymorph `active` and destructable `initialized` fields. Their pool pointer represents ownership directly; Polymorph death releases its inverse record while keeping death presentation. Version 63 saves are rejected because those serialized pool layouts changed.

Version 63 removes the redundant construction `active` flag: the record exists only during construction and is released on completion or stop. Version 62 saves are rejected because the serialized construction layout changed.

Version 62 introduced serialization that writes the complete allocated record for every lifecycle pool, including scalar fields that have no fixup descriptor. Edict pool pointers are cleared from the raw edict record. The loader allocates fresh slots and fixes `F_EDICT` references after all entity records exist. It rejects duplicate owners, inactive owners, out-of-range indexes and invalid pool counts. Version 61's partial field streams and omitted pools cannot be loaded. See [pooled entity state](pooled-entity-state.md) for allocation and access rules.

Version 59 adds guard movement state to the entity record: `guard_position` and one `guard_state` enum (`NONE`, `COMBAT` 2 or `RETURNING` 3; 1 was `IDLE`, a Stop's place, until [#3014](guard-position.md) and loads as no place). The exact-version guard rejects earlier saves because their entity records lack these fields.

Version 41 persists region and region-event handle generations and exhaustion state. This keeps each recycled handle's `GetHandleId` unique during a session and stable across save/load. The exact-version guard rejects version 40 saves as well as earlier versions.

Version 42 persists the unit incarnation (`spawn_time`) captured by unit-bound trigger registrations. This prevents an event from attaching to a different unit when the original edict slot is reused after load. The exact-version guard rejects version 41 saves as well as earlier versions.

Version 32 adds `edict_t.permanent_health_bonus`, the persistent ledger for
research-owned maximum-life effects such as `UpgradeData.slk` `rhpx`. The field
is serialized explicitly and the version/`sizeof(edict_t)` guard rejects older
records rather than allowing shifted edict state. Hero stat recomputation uses
the restored ledger so a later Strength change cannot erase an upgrade-owned
maximum-health bonus.

Version 33 adds `edict_t.projectile_reflected` for basic attack missiles. A
Defend-returned projectile can therefore be saved while travelling back to its
source without becoming eligible for a second reflection after load. The field
is part of the normal edict schema and follows the existing `goalentity` /
`owner` entity-index relocation contract.

The version 3 layout expands the fixed-size `GAMECLIENT` cinematic camera state with target Z offset, near/far clipping planes, and target-controller orientation inheritance. Version 2 saves are rejected because the raw client record layout changed; this prevents older saves from being misread with shifted fields.

The version 4 layout packs the portrait-present flag, `team`, `color`, and `race` as consecutive `BYTE`s (one `NFT_LONG` on the wire); the full portrait model index travels in the existing 16-bit player stat array. Older saves recover portrait indices that fit in the legacy byte. It also drops `PLAYER.camera_bounds` (the rectangle lives on `level`) and writes `level.camera_bounds` with the other level clocks. Version 3 saves are rejected because both the raw `GAMECLIENT` record and the level stream changed.

Version 10 extends the authoritative `level.timeofday` record with the Warsmash-style temporary/false clock (`hour`, `minute`,
remaining simulation ticks, active, initialized), so a loaded save cannot silently resume the canonical day/night cycle while a saved
Moonstone-style override should still be active. Version 11 adds per-slot JASS group lifecycle state so destroyed group slots can be safely recycled and restored. Version 12 expands the raw `GAMECLIENT` snapshot with semantic Warcraft music state (map/default selection, current source, start/seek position, pause state, and music/thematic volumes); version 36 extends that state with session identity and persisted thematic restoration. Version 13 replaces the fixed inline group array with a growable stable-pointer registry and serializes that registry separately, so v12 and earlier saves are rejected rather than being interpreted with the wrong level layout. Version 15 accompanies the natural-creep sleep edict fields. Version 16 adds `level.environment_fog.active` and `.defaults` so scripted distance mist and the `ResetTerrainFog` target survive save/load.
Version 17 accompanies the WC3 `edict_t` vertex-colour fields used by `SetUnitVertexColor`; the changed edict size and format version reject older records instead of interpreting shifted state.
Version 17 also adds dedicated per-unit `abilitycooldowns[]` records so active ability cooldown windows survive save/load without sharing the timed buff/status array. Spell point response context in queued events and the matching JASS snapshot state are part of the same version. Version 18 adds the per-unit Polymorph restoration record (source ability/buff, selected form, original model/scale/movement speed, and active flag), paired with the already-persistent timed buff so an active morph restores correctly after load.
Version 19 adds the ability-owned per-unit Raven Form takeoff state (`fly_height`, rise start/duration, and rise phase) so a save taken during the authored post-morph ascent cannot restore with an invalid altitude transition. `raven_fields` explicitly serializes those four scalar fields; no new edict pointers are introduced.
Version 20 adds race-specific construction lifecycle state and an explicit `F_EDICT` fixup for `construction.worker`; v19 saves are rejected rather than interpreting the expanded raw edict record.
Version 21 adds `mineoverlay.parent` and `acolyte_mine.mine` `F_EDICT` fixups plus overlay income timing/index and Acolyte slot/generation state. The original `Agld` edict remains the finite resource owner for Haunted/Entangled overlays, so those relationships must survive load rather than being reconstructed from proximity.
Version 22 adds neutral-shop stock state: global item/unit slot capacities plus each shop edict's initialized item-stock entries, current counts, and absolute start/replenish deadlines. `stock_fields` bounds `item_count` by `MAX_SHOP_STOCK`; the deadlines use the restored simulation clock, so partially elapsed restock timers resume without rebasing. The expanded `edict_t` layout and format version reject older records instead of interpreting shifted state.
Version 23 adds the fixed TimerDialog registry. Each live slot persists its timer association, title/colour presentation state, and client visibility mask; non-null JASS `timerdialog` values snapshot as stable slot indexes. Layout payloads remain transient, so load invalidates the timer-dialog HUD cache and republishes restored state on the next frame. See [Timer Dialogs And Mission Countdowns](timer-dialogs.md).
Version 24 adds the fixed leaderboard registry, ordered item/style/color state, per-player leaderboard assignment indexes, per-client display masks, and stable JASS `leaderboard` handle IDs. Leaderboard layout payloads remain transient and are republished after load. See [Leaderboards And Counted Objective HUDs](leaderboards.md).
Version 28 extends neutral-shop persistence with initialized `Sellunits` stock entries, current counts, and absolute start/replenish deadlines. `stock_fields` bounds both `item_count` and `unit_count` by `MAX_SHOP_STOCK`, so a partially replenished Mercenary Camp resumes against the restored simulation clock without reconstructing stock from map time. See [Neutral Shops And Mercenary Camps](neutral-shops.md).
Version 29 adds each neutral-shop stock entry's effective `maximum`. Runtime `AddItemToStock` / `AddUnitToStock` overrides can differ
from the object-data maximum, so both item merchants and Mercenary Camps restore that explicit cap instead of recomputing it from SLK
or map object data. The current count and absolute replenishment deadline continue to restore against the saved simulation clock.
Version 30 persists the fixed multiboard, multiboard-item, and texttag registries (including `texttag.unit` via `F_EDICT`) so JASS
scoreboard/floating-text handles relocate by slot index. See [Multiboard And TextTag](multiboard-and-texttag.md).
Version 31 adds the fixed hashtable registry (`level.hashtables[MAX_HASHTABLES]`) and an entry payload written after edicts. A
handle of a unit or an item calls `G_LoadJassHandle` only once restored edict `inuse` bits exist: `SV_Map` runs `main()` first, so
resolving it earlier would see the map baseline and drop script-created units. Hashtable variables relocate through the host
codec. Since version 325 the entries are in the script machine's snapshot, which also comes after edicts.
Version 31 also persists the Human construction `build_preview` edict reference, so an accepted build order's owner-only
Construction Site Indicator survives save/load as an entity-index fixup rather than a process pointer. Older saves are rejected
by the exact-version guard.
Version 32 persists whether the map's `config()` phase completed before `main()`, so a restored map does not rerun that setup phase
or lose the lifecycle state that gates authored player/team/color initialization. It also adds the WC3-owned mutable Blight cell plane immediately after the level-field stream and adds each unit's `blight_growth` alias/current-radius/next-update state to the raw `edict_t` contract. Load requires the saved Blight byte count to exactly match the freshly initialized map Blight grid and restores it before edicts/JASS state, so `SetBlight*` changes and `Abli` expansion progress survive without being reconstructed from nearby buildings. See [Blight](blight.md). Version 31 saves are rejected by the exact-version guard.

Version 32 also adds `edict_s.permanent_invisibility_reveal_until`, the authoritative server-time deadline used by `Apiv` Permanent Invisibility after spawn, attack, or spell-cast reveal. The field is serialized explicitly in `edict_fields[]`; the expanded `edict_t` size and version reject older layouts rather than interpreting shifted entity state.

Version 33 adds the level-owned Warcraft lightning presentation registry (`next_lightning_id` plus active `LIGHTNINGEFFECT` records). Source/target positions, rawcode, colour, start time and optional expiration survive a save, so a live Chain Lightning bolt does not disappear or restart its lifetime merely because the game was reloaded.

Version 34 adds the `lightning` JASS handle domain. `AddLightning` and `AddLightningEx` handles now point at the same stable lightning registry slots used by ability presentation, so movement, colour, destruction, hashtable entries, and active script globals preserve their identity across save/load.

Version 35 adds entity attachment and spawn-generation fields to each lightning registry slot. Ability bolts save their source/target edict indexes and spawn times, then restore those references through the normal `F_EDICT` fixup path. Each outgoing datagram refreshes attached endpoints from the current unit origins; if an edict was freed or its spawn generation changed, that endpoint is detached instead of following a reused slot. The saved coordinates remain available for explicitly positioned JASS lightning.

Version 36 expands the raw `GAMECLIENT` Warcraft music state with per-client session serials/IDs and the thematic restore descriptor. The session ID is the authoritative lifecycle identity echoed by client `music_selected` / `music_finished` acknowledgements, replacing playlist-text/index hashes that could disagree after random initial selection, missing-track fallback, or comma/semicolon normalization. The restore descriptor persists the interrupted source, selected track, pause state, and the client-observed audible millisecond snapshot reported when thematic music begins, so a save taken during a theme can restore the underlying ordinary music session after reload. Version 35 saves are rejected by the exact-version guard because the raw client record grew.

Version 37 adds the timer callback generation/pending fields, expands the bounded event ring, and adds the Undead Sacrifice queue relationship. A queued Shade carries `edict_s.sacrifice` and `sacrifice.worker` is relocated through an `F_EDICT` fixup; the saved worker generation and hidden/paused restoration scalars remain in the raw edict record. This lets a save taken while an Acolyte is hidden inside a Sacrificial Pit resume the same production item and cancel/complete safely instead of retaining a process pointer. Version 36 saves are rejected by the exact-version guard because the timer schema and event ring layout changed. See [Undead Sacrifice](sacrifice.md).

Save format version 45 adds Way Gate destination/activation values and explicit approach state. `orders->waygate_target` and `orders->waygate_goal` use the ordinary `F_EDICT` relocation contract, `waygate_target_spawn_time` guards the target incarnation, and the behavior continues to use the existing `currentmove` `F_MMOVE` relocation. The exact version guard rejects version 44 saves independently of the `sizeof(edict_t)` header check. See [Way Gates](way-gates.md).

Ability-owned temporary summons rely on three already-persisted parts of the edict contract together: the `owner` `F_EDICT` fixup, the scalar `summon_ability` alias, and the raw timed-status record carrying `BTLF` (`timestamp`/`duration_ms`). The save regression suite covers that combined lifecycle so a loaded temporary summon keeps both provenance and its remaining timed-life state; no additional save-format field is required.

Corpse lifecycle (`AI_CORPSE_UNRAISABLE`, `AI_CORPSE_NO_DECAY`, `AI_CORPSE_RESERVED`, and `AI_CORPSE_IN_CARGO`) rides in the already-persisted `aiflags` edict field, while the existing persisted `cargo.units[]`/`cargo.count` links the Meat Wagon to the actual stored corpse edicts. Thus cargo occupancy, corpse identity, decay move/timer, and active corpse-consumer reservation survive save/load without a new format field. Graveyard `Agyd` production uses an ordinary owner-linked thinker plus `freetime`; `graveyard_think` is in the saved callback roster, so its cadence resumes without a format change. See [Corpse Lifecycle, Cannibalize, and Raise Dead](corpse-mechanics.md).


Groups use reusable stable ordinals in a growable pointer table: `level.num_groups` is the high-water mark while `level.group_capacity` is transient allocation capacity. Each `ggroup_t` is separately allocated so growing the pointer table never moves a live handle. `DestroyGroup` releases an ordinal for later reuse; `GroupClear` only clears membership. Live JASS group handles serialize as stable ordinal indexes. See [JASS Groups](jass-groups.md).

Groups, timers, triggers, and event handlers may grow after `main()`. The header accepts a save that has *at least* as many of those objects as the freshly initialized map, then `RestoreRegistrySlots()` allocates the extras. A live count higher than the save still rejects. Quests remain an exact match because they are restored in place.

The current format is process-independent for entity relationships: `F_EDICT` fields and camera targets are written as entity indexes and resolved back to `g_edicts[index]` by `ReadGame()`. Before raw edict records replace the freshly loaded map baseline, `ReadGame()` clears the baseline spatial tree and then links each restored entity exactly once. Client pointers are restored from player slots, player names from inline JASS name storage, and map-player rows from the loaded map plus `PLAYER.number`. Malformed headers, truncated records, and entity indexes reject the load; client pointers are never read from the file as addresses.

Groups, triggers, timers, and events use deterministic handle ordinals. Group objects are dynamically allocated behind a growable pointer table. Membership is stored as entity indexes, with `-1` for expired positions. Each serialized record persists `inuse` so destroyed groups remain distinguishable from live empty groups. Each trigger stores its disabled flag plus action/condition function names so a trigger created after `main()` still has its callbacks after load. Timers preserve their handler name, duration, remaining time, periodic/paused/running flags, and resume relative to the load time. Timer callbacks and timer-expire trigger actions enter the normal coroutine queue and retain `GetExpiredTimer()` context.

Weather effects use the same stable-slot rule. `level.weather_effects[MAX_WEATHER_EFFECTS]`, `next_weather_id`, each slot's rawcode, rectangle, enabled flag, and renderer handle ID are serialized as level state. A non-null JASS `weathereffect` snapshots as its fixed slot index, so globals keep pointer identity across load. `ReadGame()` restores the registry before the JASS snapshot and replays it to connected clients; reconnecting clients also receive the same full weather sync from `G_ClientBegin()`. See [Weather](weather.md).

Event handler registrations store type, subject entity index, trigger index, timer index, region, range, game-state ID, `limitop`, and limit value. The extra condition fields preserve `TriggerRegisterGameStateEvent` time-of-day registrations across save/load. The unread portion of the bounded gameplay event ring preserves event type, subject/source entity indexes, scalar value, optional point target, and the target registration ordinal. Consumed queue entries are not saved. Loads reject queue overflow and unresolved entity or registration IDs.


## Difficulty and zone transition boundary

The campaign preference is an archived client cvar; a running mission owns
independent `level.setup.difficulty` / `level.setup.default_difficulty` values.
The one-shot state used by a scripted RestartGame or ChangeLevel is **not** part
of a game-save snapshot. `SaveGame` followed by `ChangeLevel` stages a transition
only after a successful `WriteGame`, whereas `LoadGame` must restore its own
serialized values. Difficulty level-field serialization and the associated save
format version change remain follow-up work; see [Game difficulty](game-difficulty.md).

## JASS Snapshot

The embedded snapshot starts with `JSVM`, snapshot format version 22, a program-identity hash, mutable-global count, and sleeping-coroutine count. It stores:

- mutable scalar globals and sparse array entries;
- integer, real, boolean, string, code, null, and supported typed-handle values;
- a separate tag for unassigned local values, so a restored coroutine distinguishes them from explicitly assigned nulls;
- shared-handle identity by stable native-domain ID;
- each handle's [number](handle-numbers.md) with which of its owners the value means, also for a retired one, and a separate tag where its living object goes by another number now;
- the numbers a sleeping coroutine holds of its destroyed trigger and removed trigger unit;
- VM-owned handle identity and bounded payloads for sounds, camera setups, rects, locations, forces, game caches, regions, fog modifiers, images, ubersplats, abilities, and converted value objects;
- what [hashtables](hashtables.md#saves) hold, each entry like a variable;
- `boolexpr`, `conditionfunc`, and `filterfunc` handles by semantic JASS function name;
- of each sleeping coroutine the event context, including scalar and optional point spell response data, the wake delay and whether it runs on the script clock;
- its open frames from the lowest up (`jassSnapshotFrame_t`, `jthread.inc`): the kind, the token by its number in a walk through the parsed scripts, what the frame does next and its counters, with a function's name and locals and the arguments a call has read so far.

The snapshot never writes parser pointers, dictionary links, refcount addresses, or `jmp_buf`. A frame's other fields come from the script and from the frames below it. Loading opens each frame as the evaluator had opened it, and refuses one that cannot stand on the frame below it or cannot sleep there. Code values and tokens resolve against the already-parsed program after the identity hash matches. Handles relocate through game-owned codecs for entities (`unit`, `widget`, `destructable`, `item`, `effect`), players, quests, quest items, events, triggers, groups, timers, timer dialogs, leaderboards, multiboards, texttags, hashtables, and weather effects. Safe VM-owned handles serialize their payload and snapshot-local identity so aliases remain aliases after load. Unsupported non-null handle types reject the save with a diagnostic instead of writing an address or silently dropping the value.

Handle encoding dispatches value handles, VM-owned payloads, and function handles before consulting the game host. A failed host lookup means null only for host-owned native domains, such as a removed unit; applying that rule to VM-owned handles would silently replace valid sounds, camera setups, rects, locations, forces, and game caches with null.

The VM snapshot saves each sound descriptor, including its file path and optional creation label. The first
`StartSound` after reload resolves that source in the new registry. It recovers the authored base pitch for a
labeled handle and makes a fresh [random pitch draw](music.md#pitch-on-a-sound-created-from-a-label)
when the row requests one. Explicit pitch overrides and active playback state are lost on reload.

Point-order waypoints follow Quake II's body-queue/TRAIL pattern: 256 classless, collisionless, `SVF_NOCLIENT` edicts are reserved before map entities and recycled as a ring. Its base, count, and cursor live in serialized level state. Consequently `goalentity` and other waypoint references use the ordinary `F_EDICT` index relocation path; there is only one entity pointer address domain.

Saving is allowed only at a VM safe point. `jass_writesnapshot()` rejects a request while a synchronous JASS call or coroutine is actively executing. Yielded `TriggerSleepAction` coroutines are safe and resume from their saved semantic PC after load.

## Field Table

`games/warcraft-3/game/session/g_save.c` keeps `edict_fields[]`, `client_fields[]` and
per-pool schemas synchronized with their declarations. Fixed edict/client records
and each owned pool record are copied as blocks; `field_t` describes pointer fixups,
content serialization and process-owned exclusions. Unit statuses, cooldowns, Hero
progression and weapon profiles live in the entity-owned `unit_state` pool.
Status source pointers require nested fixups; scalar timestamps and incarnation
IDs persist with the raw pool record. Animation request/property strings are
interned content and use `F_ANIMSTRING`, never raw process addresses.

`F` and `TF` describe struct-tag and typedef-backed members. For example, inventory
slots use `TF(inventory_t, slots, F_EDICT, MAX_INVENTORY, FIELD_NONE)`.

- Add every persistent `edict_t` entity pointer to `fields[]` as `F_EDICT`, including array elements and nested fields.
- Use `TFC(type, field, kind, capacity, count_field)` for a bounded typedef-backed array. The descriptor writes and restores `count_field` itself, then processes that many elements; do not map the count separately.
- Persistent movement defaults are part of that rule: Attack-Move/Patrol waypoints and `orders->follow_target` must be encoded as entity indexes rather than raw pointers.
- Do not add process-owned pointers such as path textures, metadata rows, or animations. `WriteEdict()` clears `FIELD_RUNTIME` pointers and `ReadEdict()` rebinds class metadata; spatial links are rebuilt with `gi.LinkEntity`.
- Edict C callbacks (`think`, `stand`, `birth`, `prethink`, `die`, `pain`) use `F_CFUNCTION`, not `F_IGNORE`. Add every production assignment to the versioned `save_cfunctions[]` roster in `g_save.c`; an unrostered pointer fails the save instead of writing an address.
- JASS `F_FUNCTION` remains name-string identity for timers and triggers. Do not overload it with C symbols.
- Add remaining process-owned edict or client pointers to the corresponding runtime-field table so the fixed record copy cannot write an address into the save file.
- When adding a new pointer or changing an existing edict field, update the table and the round-trip test together. A raw pointer omitted from the table can write an address into the save file.
- Keep the table sentinel `{ NULL, 0, 0, 0 }`; all serializer loops stop at `field->name == NULL`.

This follows the Quake 2 `g_save.c` pattern while avoiding Quake 2's old global pointer addresses and unbounded save stream.

## Native Usage

JASS save names are relative virtual names. Patch 1 accepts simple flat slots, `Blizzard\Zones\<filename>`, and `Blizzard\<slot>\<filename>` only. Each player-selected map session uses a private `saves/campaigns/<playthrough-id>/live/` root. Authored JASS `ChangeLevel`/`RestartGame` actions preserve that root; player-started maps and returning to the menu rotate it. A named manual save binds an immutable checkpoint of its script-save scope after the save commits. Loading that save clones the checkpoint into a fresh scope before loading the map; an unbound or invalid save receives a fresh empty scope. Map scripts never receive or choose the physical root, and cannot enumerate or manipulate manual saves or saves from other sessions. Disk-backed `gamecache-*.orcgc` sidecars are likewise under the private `cache/` directory, which JASS save-copy/delete natives cannot address. Valid names use ASCII letters/digits, dot, dash, underscore and internal spaces, at most 64 characters per component. Device names, trailing dots, absolute paths, traversal and extra directory depth are rejected. Existing `.sav` suffixes are preserved, otherwise `.sav` is appended consistently for scripted saves. These rules apply to `SaveGameExists`, `CopySaveGame`, `RenameSaveDirectory`, and `RemoveSaveDirectory` too. Directory operations are limited to `Blizzard\<slot>` and `Blizzard\Zones`; they cannot target the sandbox root or the `Blizzard` parent. Filesystem copying on POSIX uses directory-relative no-follow file descriptors and temporary replacement; the Windows implementation rejects reparse points.

**Patch 5:** player-created manual saves now receive a private, engine-owned
binding to their script-save session after the actual save file is committed.
A player-selected load checks that binding against the manual save contents
and reopens the previously authorized script scope before constructing the
restored map. This also works across application restarts. A save without a
valid binding uses a fresh private scope, preserving isolation but not older
zone snapshots. Bindings are inaccessible to JASS and do not grant access to
other manual saves. The fingerprint is a stale-file check, not a cryptographic
signature against an attacker modifying the user's local save files. This patch established save-scope recovery but did not complete Rexxar travel; later deferred save/load and event-dispatch patches implement that path. Full cross-map rollback after a failed restore and broader storage quotas remain separate limitations.

```jass
call SaveGame("chapter-01")
call LoadGame("chapter-01", false)
```

`LoadGame` completely reloads the saved map before restoring state. The initialized map must have the same JASS program. `main()` recreates the baseline native registries; objects created later in gameplay are allocated from the save and filled from trigger/event/timer records. The JASS natives resolve paths through `gi.ScriptSavePath` (the menu uses `FS_SavePath()`).

## Save/load trigger callbacks (Patch 2)

The game module registers `EVENT_GAME_SAVE` and `EVENT_GAME_LOADED` with the
normal event registry; `GetSaveBasicFilename` is registered as a transient
string native. ESC-menu named/quick saves and the server `save` command call
the optional `game_export.BeforeSaveGame(name)` hook before `WriteGame`, so
synchronous map save handlers can copy Rexxar zone backups into
`Blizzard\<slot>` within the authorized script sandbox. The server calls
`game_export.AfterLoadGame(name)` when normal named-load restoration succeeds,
giving map handlers a chance to restore zone backups. Scripted zone restores
use a separate `AfterScriptLoadGame(name)` callback after the zone snapshot is
applied. Events
run through the JASS event dispatcher and scheduler with the logical basename
available only during this callback. Normal save requests abort on a pre-save
JASS error or exhausted event queue, instead of taking a knowingly incomplete
snapshot. If an event action sleeps, its later continuation cannot use this
transient name; maps should perform file-copy actions synchronously.

### Scripted saved-zone restoration (Patch 4)

`LoadGame(name, doScoreScreen)` now requests a deferred `scriptload`
operation rather than calling `ReadGame()` within JASS. The request uses
`ScriptSaveExists` to confirm that its destination is in the current private
script scope. At the next frame boundary the client/server revalidate the
name, obtain the map from the saved-game checksum/header (`GetSaveMap`),
load that map via `SV_Map`, and restore its snapshot via the standard game
module `LoadGame` callback. This preserves the script scope: unlike a
player-selected manual load, it **does not** call `FS_ResetScriptSaveScope`.
`LoadGame` without an earlier `SaveGame` is also deferred to the frame
boundary.

`SaveAndLoadGameBJ(source, destination, false)` issues `SaveGame` followed
by `LoadGame` from the same callback. A single transient request now writes
and commits the source snapshot at the safe point **before** queuing the
scripted load; invalid, duplicate, or missing destinations and failed source
saves cannot dispatch the load. Pending operations are excluded from the
serialized snapshot. `doScoreScreen` remains presentation-only and is not
implemented.

Normal named player save restoration dispatches `EVENT_GAME_LOADED` without
`MAP_RELOADED`. After a scripted zone snapshot is applied, the server dispatches
the same event with `MAP_RELOADED` temporarily set. This runs the map's
return handler (including transition-cache hero import) while keeping its
ordinary user-load handler gated off; that handler copies backed-up zone files
into `Blizzard/Zones` and could overwrite newer snapshots. The flag is restored
after synchronous event dispatch. Normal named-load behavior is unchanged.

**Remaining limitations:** the map identity/footer are checked before changing
maps, but a damaged payload can still fail during `ReadGame` after replacement.
The server's existing fallback loads a clean destination map, not the previous
source map. A fully atomic cross-map rollback remains subsequent work.
The later named-save checkpoint work addresses scope recovery across restarts
and isolation of disk game caches between manual slots. As with Patch 3, this patch is designed for local session
transitions; verify dedicated-server handling separately.

### Deferred JASS saves and conditional ChangeLevel (Patch 3)

The JASS `SaveGame` native no longer calls the serializer from its active
callback. It validates the name through the restricted `ScriptSavePath` import
and records one transient pending request. At the end of the WC3 simulation
frame, after the active JASS stack has unwound, `G_FlushScriptSave` calls
`WriteGame`. If JASS issued `ChangeLevel` after `SaveGame` in the same frame,
that level change is submitted only after the source save succeeds. Failed,
invalid, or duplicate scripted save requests cancel the dependent transition.
The pending request is **not serialized** into a saved zone, so restoring the
source cannot replay its outgoing map change. A standalone scripted save is
written at the same safe point without switching maps.

All WC3 full-game writes now use a private temporary file in the target
directory, flush the completed checksum/footer, then replace the destination
on success. A failed serializer or I/O operation leaves a previously committed
save in place. POSIX uses a same-directory atomic rename; Windows uses a
replace-existing move. This does not add an application-wide disk quota or
protect against unrelated privileged processes mutating files concurrently.

**Patch 3 scope:** Scripted `LoadGame` was deliberately rejected instead of
calling `ReadGame` within an active JASS frame. Patch 4 subsequently routes it
through the cross-map server loader and keeps the active script namespace.
Scripted zone saves are distinct from the player's named manual save events:
`EVENT_GAME_SAVE` is still dispatched only by the normal save entry points.
Patches 5 and 5a subsequently add restart-safe campaign scope bindings and
per-named-slot checkpoints; Rexxar hero-import fidelity remains unverified. This deferred mechanism captures the state at the simulation safe point,
not necessarily the exact JASS instruction where `SaveGame` was called.



## Quake 2 Lifecycle

`data/Quake-2-master` is the reference. WC3 cannot copy the files 1:1 (one map, embedded JASS instead of cross-level `game.ssv`), but the steps must stay in Q2 order.

| Q2 | This engine |
| --- | --- |
| `SV_Savegame_f` → `WriteServerFile` / `WriteGame` / `WriteLevel` | `save` → `ge->SaveGame` / `WriteGame` |
| `SV_Loadgame_f` → `ReadServerFile` / `ReadGame` | save header supplies the map path |
| `CL_Changing_f`: plaque + `ca_connected` | `CL_BeginLoadingMap` + `CL_RestartRefresh` |
| `SV_Map(..., loadgame)` → `SpawnEntities`, two `RunFrame`s, `SV_CreateBaseline` | `SV_Map` → `G_LoadMap` / `G_StartScripts` (`main()`) |
| `SV_CheckForSavegame`: `SV_ClearWorld` then `ReadLevel` | `SV_LoadGame` calls `ReadGame` immediately (`gi.ClearWorld` then edicts) |
| `SV_Map` ends with `reconnect`; already-connected client sends `new` | `SV_Map` sends loopback `client_connect`; do **not** `CL_Connect` |
| `CL_ParseServerData` → `CL_ClearState` zeros `refresh_prepped` and `image_precache` | `CL_RestartRefresh` zeros prepped flags plus `cl.pics` / `cl.fonts` / `cl.models` because same-map load never changes `CS_WORLD` |

Q2 `ReadLevel` states the contract we hit: SpawnEntities has already run the same way as at save time, the server has cleared world links, then edicts are overwritten and `linkentity` rebuilds the tree. Skipping `ClearWorld` left the baseline area lists pointing at the same edict addresses and hung in `SV_AreaEdicts_r`. Calling `CL_Connect` after that `client_connect` wiped the client netchan and raced the handshake — Q2 never does that on load.

`F_EDICT` / `F_CLIENT` still convert pointers to indexes only at the save boundary. Q2 `F_FUNCTION` stored a process-relative code offset. We split that job: JASS `F_FUNCTION` stores script names, and edict C callbacks use `F_CFUNCTION` (see [C Callbacks](#c-callbacks-f_cfunction)).

## JASS Handles Stay Pointers at Runtime

Do not replace JASS VM `HANDLE` / `LPCJASSFUNC` / `LPEDICT` fields with integers. Q2 keeps `edict_t *` and `think` pointers in memory and remaps them in `WriteField1` / `ReadField`. The VM should do the same.

- Host-owned natives (`unit`, `widget`, `item`, `player`, `quest`, `trigger`, `group`, `timer`, `timerdialog`, `event`, `weathereffect`) snapshot as stable ordinals through `G_SaveJassHandle` / `G_LoadJassHandle`.
- Stale host-owned handles are normalized to null at the save boundary, including handles retained by yielded coroutine/event contexts. Removed units can outlive their edict only as stale JASS pointers; they must not make an otherwise valid save fail. A missing host codec or snapshot I/O failure remains fatal.
- A pointer alone cannot tell a removed unit from the unit `G_Spawn` later put in its slot. `jassref_t.serial` holds the edict's `serial` from when the handle was pushed; a handle whose serial no longer matches its slot is stale, `jass_checkhandle` gives null for it and the snapshot writes it as null, even though `G_SaveJassHandle` would find a live edict there.
- A [hashtable's](hashtables.md) entry has a `jassVar_t` and is written like a variable. One whose object is gone keeps its number, because it holds that until it is removed.
- VM-owned payloads (sounds, rects, locations, forces, game caches) snapshot identity plus bytes.
- `code` / trigger actions snapshot as function names, the analog of Q2 `F_FUNCTION` without a relocated code segment.

Integer handle tables inside the interpreter would duplicate that field table, break light-handle aliasing, and still need a remap step on load. When a new pointer appears on `edict_t` or a native object, add a field/codec entry; do not change the VM's in-memory representation.

HUD FDF trees cache `CS_IMAGES` / `CS_FONTS` slots. Those tables die with `memset(&sv)` in `SV_Map`. `G_LoadMap` memsets the single `hud` accumulator and clears the FDF pool; serialize then re-`ImageIndex`es from names. See [HUD Media Lifetime](hud-media.md).

Version 85 snapshots gameplay fog-of-war exploration per player. On load, `explored` is restored, `visible` is cleared so living revealers can recompute it, and fog rows are dirtied for client resynchronization. The packed-mask build also rebuilds its packed explored mask. Version 84 and earlier saves are rejected by the format-version check. Bot runtime and cinematic filter are not part of the save; alliances are, since version 160. Environmental distance-fog state is serialized since version 16. Client message storage is part of `GAMECLIENT`, but transient presentation lifetimes are not reconstructed. Edict C callbacks persist through `F_CFUNCTION` (see [C Callbacks](#c-callbacks-f_cfunction)); the active `umove_t` is restored by `F_MMOVE` relocation (see [Active Behavior](#active-behavior-f_mmove)). Menu callbacks are code pointers and are reset on load; restoring an active targeting/build submenu requires a semantic menu-state enum rather than raw function addresses. There is no backwards-compatible reader for v12 or earlier saves. Version 9 packs C-callback roster indexes into the edict blob that version 8 zeroed and rebound from class data. Version 10 adds the fixed weather-effect registry, weather handle IDs, the `weathereffect` JASS handle codec, and false-time state to the level stream; after load the authoritative weather set is replayed to connected clients. Version 11 adds per-slot JASS group lifecycle state so destroyed group slots can be safely recycled and restored. Version 12 expands `GAMECLIENT` with semantic music state; the client decoder itself is not serialized, so music resumes from the last JASS-defined start/seek position rather than an exact continuously advancing decoder head. Version 13 serializes the dynamically sized JASS group registry outside the fixed level-field schema while preserving group-handle ordinals. The current music session fields expand the raw `GAMECLIENT` record and therefore use save format version 36; version 35 saves are rejected by the exact-version guard.

The checksum and header preflight protect normal partial/corrupt-file and wrong-map failures before mutation. Record-level semantic validation later in the stream is not fully transactional; do not treat save files as untrusted input until native records are decoded into temporary state before commit.

The saved quest graph occupies fixed `MAX_QUESTS` slots. `header.quests` is diagnostic metadata only: load restores the saved quest slots, so the number of active quests created during map startup may differ from the snapshot. This avoids rejecting valid same-map saves when startup has already recreated a different active quest set. `wc3_save.active_quest_count_may_differ_before_restore` covers this case. `ReadGame` first removes the quests `main()` made: a quest's record holds only the items it has, so an item `main()` gave a quest that the save holds with fewer would stay behind and move every later quest item handle on by one (`wc3_save.a_loaded_quest_keeps_none_of_mains_items`).

Persisted model configstring indexes are invalidated when the map is reloaded. After the lifecycle pools are restored, `ReadGame` runs `RebindEntityModels` on every classed edict to re-register each index from its stable object-data path: an item's `s.model` from `ItemData.file`; a unit's `s.model` from `UnitUI.modelFile`, or from the morph form's `UnitUI.modelFile` while the Polymorph component is attached, in which case its `original_model` is re-registered from the unit's own `UnitUI.modelFile`; and `attack1/attack2.projectile.model` from `UnitProfile.attack[n].art` for missile and artillery weapons. The `wc3_save.*_reregistered_after_load` and `polymorphed_unit_rebinds_form_and_original_models_after_load` tests substitute a per-path model-index callback to verify each restored index was registered from the expected path. A destructable gets its model and its texture from `DestructableData` in the same loop (`G_RestoreDestructableData`, `G_SetDestructableModel`), the [Blight texture](blight.md#trees-and-other-destructables-on-blight) if it is marked. A special effect has no type to ask; its names are in the save since version 336.

`wc3_save.fog_exploration_round_trips_and_visibility_restarts_clear` checks that exploration survives, transient visibility clears, dirty rows request resynchronization, and (when compiled) packed masks match the byte grids.

## Simulation Clock Continuity

`level.time` is the only clock the game may read. Game code calls `G_Time()` (an inline read of
`level.time`); it must not call `gi.GetTime()` directly, because spell-rank parameters named `level`
shadow the global in several skill functions and would silently pick up the wrong symbol.

The server owns the simulation clock, following Quake II's `sv.time` model. `SV_Map` resets the
per-level server state, so `ReadGame` restores the saved time through the generic
`gi.SetGameTime(time)` import before the next server frame. `sv.framenum` is deliberately not
restored: it indexes the snapshot delta ring (`client->frames[sv.framenum & UPDATE_MASK]`) and is
process state, so rewinding it would desynchronise a connected client. `G_RunFrame` then reads the
authoritative server clock:

```c
level.time = gi.GetTime();
```

Every persisted absolute deadline lives in this clock: `edict_s.spawn_time`, `edict_s.freetime`, `unitState_t.death_deadline`,
`edict_s.route->time`, `heroabilitystatus_t.timestamp`, client `camera.start_time` /
`message.end_time` / `cinematic_end_time`, and `level.cinefilter`. A save taken at `level.time = 20800`
must restore the server clock to `20800`; otherwise every deadline would sit ~20.7 s in the future and
units would stall waiting for cooldowns that already elapsed. Symptom seen in the field:
everything stands frozen while one script-controlled unit walks off to a stale waypoint goal.

Do not "fix" this by re-basing individual subsystems at load (the older per-timer
`started = gi.GetTime(); timeout = remaining` rebase). Restoring the server tick covers every
deadline; a per-subsystem rebase silently misses the edict and client-presentation deadlines.

JASS timers deliberately hold **no** clock-absolute state. `gtimer_s` stores `duration` plus a
`remaining` countdown that `G_RunTimers` decrements by `FRAMETIME` each frame, so a timer reloads
with exactly the time it had left and needs no rebase at all. Prefer this shape for any new
persisted deadline.

Regression test: `wc3_save.load_restores_server_clock_onto_saved_time` in
`games/warcraft-3/game/tests/t_game.c`.

## Hero walk / save / load

The serializer already round-trips edict pointers, Hero skill slots, runtime
ability lists, and inventory items. The gameplay contract a player notices is
stronger: a Hero that has walked away from spawn must restore that location
together with learned skills and carried items.

CI covers that contract without retail maps in
`wc3_save.walking_hero_round_trips_abilities_inventory_origin`
(`games/warcraft-3/game/tests/t_hero_saveload.c`). The test learns two Paladin
skills, inserts two charged items, issues `unit_issueorder(..., "move", ...)`,
steps until origin changes while `currentmove` is still `walk`, then
`WriteGame`/`ReadGame` and checks origin, `unit_state->ranks[]`, `unit_state->overrides.added[]`,
inventory class/charges, and that one more walk think still advances.
`wc3_save.hero_audit_*` drives `G_HeroSaveLoadAuditFrame` for hidden-first-Hero,
paused/cinematic wait, and dest-snap retries. The audit saves through
`gi.SavePath("hero-saveload-audit")`, a fixed slot name; the in-engine test
fixture redirects `gi.SavePath` into the per-process `Test_TempPath` directory
because parallel `make test` shards otherwise share one per-user `saves/` file
and a sibling shard's `WriteGame` can land between this process's save and
reload (the hidden-first-Hero test then restored the sibling's walking Hero).

Campaign maps are a local diagnostic, not `make test`. Arm the production
binary with `wc3_hero_saveload_audit=1`; after `G_LoadMap` the game module waits
for a live Hero, issues a short walk, saves, reloads through `WriteGame`/
`ReadGame`, and prints `HERO_SAVELOAD` lines. Isolated per-map processes:

```sh
make audit-wc3-hero-saveload
make audit-wc3-hero-saveload WC3_HERO_SAVELOAD_ARGS='--map Human02.w3m --jobs 1'
make test-wc3-hero-saveload-audit
```

Reports land in `build/wc3-hero-saveload-audit/`. `no_hero` is typical for
credits and some Rexxar sub-areas; it is not a serializer failure. This path
does not call `SV_Map` reconnect; it restores onto the already-loaded map, which
is the same game-module boundary the CI test uses.

The walker must not start during intro cinematic. HumanX03 (Hkal dungeon
pocket), NightElfX01 (Maiev intro start), and OrcX03a (Rexxar intro cliff)
used to issue `move` before Intro_Cleanup teleported the player Hero.
HumanX06Finale picked hidden Kil'jaeden `N000` first. The audit now skips
`RF_HIDDEN`, waits for `!paused` and non-cinematic UI (with a timeout fallback
for finales that stay cinematic), and re-issues if cleanup teleports mid-walk.

`unit_issueorder("move")` returning true does not mean the snapped dest left
the cell; ClosestPathable can fold an 80-unit click back onto the stand-in
cell, then the first think arrives immediately (`stand`, origin unchanged).
The walker retries 80/160/256/512 and eight directions until `goalentity` XY
actually leaves.

Do not teach `skip_cutscene` to unpause, fire ESC skip, or end cinematic; JASS
cleanup owns that. Close-note: tracked by upstream OpenRealm
[#438](https://github.com/corepunch/open-realm/issues/438).

Manual cheats (`sv_cheats 1`): `hero dump` prints the same snapshot line, and
`hero walk [dx dy]` issues a move order from the selected Hero. See
[Campaign Map Audit](map-audit.md) for the sibling startup smoke sweep.

## Active Behavior (`F_MMOVE`)

`edict_s.currentmove` is the running `umove_t` state machine. `monster_think` returns immediately
when it is NULL, so a unit that loads without it does not move, stand, animate, or advance its order
queue — the whole world stands frozen while scripted units walk off to stale goals.

Quake II solves this with `F_MMOVE` and we copy it exactly: every `umove_t` is a file-scope static in
`libgame`, so the pointer is saved as a signed byte offset from an anchor symbol in the same data
segment (`mmove_reloc` there, `umove_reloc` here) and re-added on load.

We add one guard Q2 does not have. A save written by a different build would decode to a wild
pointer, so the unused upper half of the 8-byte pointer field carries an FNV hash of the move's
animation name; `ReadField` range-checks the offset and compares the hash before dereferencing, and
fails the load loudly on a mismatch rather than resuming with a corrupt behavior.

`animation` stays a runtime field: `M_MoveFrame` already rebuilds it via `unit_setmove` when it finds
a NULL animation, so `currentmove` is the only pointer that has to survive.

## C Callbacks (`F_CFUNCTION`)

`F_FUNCTION` is JASS-only: timers and triggers store `jass_functionname` / `jass_functionbyname` strings.
Edict C callbacks cannot use that path; `monster_think`, `G_EffectThink`, and `blight_mine_think` are
C symbols, not JASS names.

`F_CFUNCTION` is the Q2 analog for those pointers. `WriteField1` looks the pointer up in
`save_cfunctions[]` and packs a 1-based roster index plus an FNV name hash into the 8-byte pointer
slot of the memcpy'd edict blob (same packing shape as `F_MMOVE`). `ReadField` restores the function
from that index after the hash matches. NULL stays 0/0. An unrostered pointer fails `WriteGame` with
`C callback %p is not in the save roster`; a bad index or hash fails the load instead of installing
a wild pointer.

The roster indexes and callback names are part of the format. Bump the save version if their identity changes; keep the roster's names aligned with the current implementation instead of retaining old-name aliases. Production assignments retained
by version 10:
`monster_think`, `blight_mine_think`, `G_FreeEdict`, `G_EffectThink`, `G_EffectValidateTarget`,
`blizzard_think`, `flame_strike_tick`, `siphon_mana_think`, `unit_stand`/`unit_birth`/`unit_die`,
and `tree_stand`/`tree_birth`/`tree_pain`/`tree_die`. `idle`/`move`/`run`/`attack` have no
production assignments yet; they still go through `F_CFUNCTION` so a later assignment must be
rostered.

The shared targeted-spell approach callback `S_SpellTargetApproachThink` is also in the roster.
`wc3_items.soul_gem_pending_approach_round_trips_save` verifies that a Soul Gem cast waiting to
walk into range preserves both this callback and its originating item across save/load. Point-target
spells use the same callback and retain their clicked destination while walking into range.

`ReadEdict()` rebinds SLK table rows with `G_BindEntityData` but does **not** call
`G_BindEntityRuntime`. Class defaults would clobber a saved `blight_mine_think`, `G_EffectThink`,
or a valid NULL `think` (finished effect). `G_BindEntityRuntime` remains the spawn/test helper that
installs class-owned unit/destructable callbacks when those pointers have not been assigned yet.

Regression tests: `wc3_save.round_trip_entity_c_callbacks` and `wc3_save.rejects_unknown_c_callback`.

## In-Game ESC Menu Named Saves

`hud/hud_menu.c` binds Blizzard's `EscMenuSaveGamePanel.fdf` and uses the normal writable save directory for single-player named
saves. The transient-window bridge now carries two pieces of client-owned control state needed by that panel:

- `FT_EDITBOX` / `FT_GLUEEDITBOX` serialize as `uiEditBox_t` with a stable FDF control ID and maximum length; the client retains the
  typed text/cursor while the modal is open. Retained edit state is resolved only against the currently prepared transient-window
  layout because frame numbers are local to each layout; the same numeric frame in the gameplay HUD must not inherit the save name.
- `FT_LISTBOX` retains selected-row and scroll state locally. A row may be encoded as `display\thidden-value`; drawing stops at the
  tab while command placeholder expansion returns the hidden value.

Button commands may contain `{ControlName}` placeholders. `client/cl_window.c` expands them at activation from the current edit/list
state and escapes `"` / `\` before forwarding the command. The WC3 panel therefore uses:

```text
Esc -> Save Game -> type name -> menu_save_ask "{SaveGameFileEditBox}" -> menu_ask_yes, when a save has that name
Esc -> Load Game -> select row -> menu_load_named "{<transient list control name>}"
```

The list payload may name an edit target. Selecting a saved-game row copies its hidden basename into `SaveGameFileEditBox`, allowing
the same Save action to overwrite that slot, after [a question](in-game-menu.md#before-a-save-is-replaced-or-deleted), or save an
amended name.

The gameplay Save/Load dialog serializes Blizzard's `EscMenuSaveGamePanel` directly. Its `FileListFrame` is an intentionally empty
placeholder populated by retail code, so Open Work Work instantiates the authored `DecoratedMapListBox` backdrop and scrollbar there, as
1.29.2 does ([the file list](in-game-menu.md#the-file-list)), and adds a native `FT_LISTBOX` state child constrained by its anchors. The panel is hosted inside the shared Esc-menu backdrop, and the FDF remains
the geometry source of truth. The transient client owns list selection, scrolling, and edit state while the
modal is open; gameplay code only fills data, visibility, enable state, and click handlers.

New saves are prefilled with the active map file basename (without extension) and a filesystem/command-safe local timestamp (`NightElf04_YYYY-MM-DD_HH-MM-SS`). If the map path is unavailable, the timestamp alone is used. The value remains an ordinary
editable transient edit box, so the player can replace or amend it before saving.

Each time Save Game opens, the authored `SaveGameFileEditBox`
the edit box is initialized from the current map basename and local wall-clock time as `MapName_YYYY-MM-DD_HH-MM-SS`; the value is only a default and remains editable before
submission. The timestamp avoids characters rejected by the save-path validator.

`FS_ListSaves()` enumerates `.sav` basenames under the directory derived by `FS_SavePath()` and returns a double-NUL list ordered by
filesystem modification time, newest first. Equal modification times fall back to a case-insensitive basename sort for deterministic
ordering. This keeps recently written or overwritten saves at the top even when the player replaces the timestamp with a custom name.
The list is exposed to game modules through `gi.ListSaves`. The WC3 menu only publishes entries for which `G_GetSaveMap()` can read a map identity.
Load Game shows the [automatic saves](automatic-saves.md) before the player's own and opens on the newest of all; Save Game shows only the player's own. The rows are one text of up to 8 KB (`MAX_LIST_FETCH_TEXT`). `UI_SetText` cut it after 1 KB, about 15 saves, until #2968.
Spaces within manually entered save names are preserved in save enumeration and quoted load commands; tests cover directory enumeration and quoted command parsing. The server reads the words of a client's command as the console does (`Cmd_NextWord`, `common/cmd_words.h`). Until #3468 it took a quote for a space, so "Basis one" was written as `Basis.sav`, over the save of "Basis two" (`server_net.a_name_in_quotes_is_one_word_of_a_clients_command`). The basename `quick` is rendered as `Quick Save`, preserving the F6/console quick slot alongside named files.

Menu-entered names are trimmed, optional `.sav` is removed, length is capped to `CMDARG_LEN - 1`, and path/control characters are
rejected. `Quick Save` normalizes back to `quick`. Saving over an existing basename and deleting one
[ask first](in-game-menu.md#before-a-save-is-replaced-or-deleted). Delete removes the selected basename through the filesystem
import and replaces the same unique Save window, preserving modal ownership while refreshing the rows.

Loading remains a session boundary. `menu_load_named` calls `G_RequestLoadGameNamed()`, which queues `MenuAction("load", name)`. The
client resolves the saved map and calls `SV_LoadGame()` on the following frame, after the gameplay-window callback has returned. Do
not call `ReadGame()` directly from an in-game button callback.

The client forwards a `close_window_command` suffix before releasing the modal window, so a save request can execute while
`client_s.modal_flags` still contains the ESC-menu owner. Treat `modal_flags` and `quest_dialog_open` as `FIELD_RUNTIME`: they describe
live client-window ownership, not simulation state. Persisting them can reload a game as paused even though no transient window exists.
The serializer round-trip test asserts that both fields clear on load.

## Console Usage

The server registers Quake 2-style `save` and `load` commands. Save names are relative to the writable save directory and cannot contain path separators:

```sh
build/bin/openwarcraft3 -data "data/Warcraft III" +map "Maps/(2)Rivercross.w3m" +wait +save chapter-01
```

Open the in-game console with the backtick/tilde key and enter `save chapter-01` or `load chapter-01`. For command-line save diagnostics, place `+wait` between the map and `+save` commands so map initialization and `main()` have created the authoritative native registries first. A load invocation can omit `+map`:

```sh
build/bin/openwarcraft3 -data "data/Warcraft III" +load chapter-01
```

`FS_SavePath()` resolves saves below the same per-user directory as config: `$XDG_DATA_HOME/warcraft-3/saves/<name>.sav` on Unix when `XDG_DATA_HOME` is set to an absolute path, otherwise `~/.local/share/warcraft-3/saves/<name>.sav`; Windows uses `%APPDATA%/warcraft-3/saves/<name>.sav`. macOS follows the Unix XDG/fallback rule rather than `~/Library/Application Support`. If no writable per-user data directory is available, config and saves fall back to `share/warcraft-3/config/` and `share/warcraft-3/saves/`. The save filename may not contain `/` or `\`. A multiplayer game saves into `saves/multiplayer/` instead (`FS_MultiplayerSavePath`, `SESSION_SAVE_MULTIPLAYER`), which its panel alone lists: [multiplayer saves](multiplayer-save-load.md).

The ESC Save Game and Load Game panels issue the `menu_save_ask` / `menu_load_named` commands described above. The shipped
config still binds `F6` to `save quick`; `F9` remains the quest log shortcut. Console `save <name>` / `load <name>` continue to use the
same files, so a named ESC-menu save is also loadable from the console and vice versa.

## Verification

Run the serializer round trip against both ROC and TFT test environments:

```sh
make test-wc3-engine WC3_PATTERN='wc3_save.*'
```

The tests cover entity/client fields and pointer fixups, waypoint targets, quests, mutable globals and sparse arrays, code values, native and VM-owned handle aliases/payloads, function handles, group membership, trigger state, paused/periodic timers, direct and trigger timer callbacks, `GetExpiredTimer`, sleeping-coroutine resume, checksum rejection, script mismatch, native-registry mismatch, and triggers/events created after `main()`. Corruption and preflight tests assert that rejection leaves representative live entity state unchanged. ROC and TFT are both executed by the target.

A listen-server Human02 save/load is not covered by dedicated `+test`. Confirm it with a command-buffer replay that reaches `ca_active` after `load quick`:

```sh
# wait-lines omitted; keep enough frames for main() plus a few seconds of play
build/bin/openwarcraft3 -data "data/Warcraft III" -roc -com_fast_forward \
  +set vid_hidden 1 +set r_norefresh 1 \
  +map "Maps/Campaign/Human02.w3m" +exec /tmp/save-load.cfg +com_frame_limit 250
```

The load succeeded when the log contains `WC3 LoadGame: restored` and a later `CL_SendBegin` for the same map, and does **not** contain `header mismatch` or `restoring map baseline`. Repeat with `-tft`.



### Save/Load menu diagnostics

For targeted diagnostics without changing normal behavior, use:

```text
+set wc3_save_menu_debug 1
+set ui_window_debug 1
```

`wc3_save_menu_debug 1` logs each `.sav` basename discovered for the in-game
Save/Load dialog, the resolved path/map header, filtering reasons, the final
list payload, timestamp default, and Save/Load button enable state. Level `2`
additionally logs the authored list control, font metrics, and dimensions.

`ui_window_debug 1` logs the transient client payload for edit boxes and
listboxes, including control IDs, screen rectangles, font resources, item
height, selected row, and the text received over the wire. Level `2` additionally
logs live `SDL_TEXTINPUT` updates and the current client-side edit value/cursor.

For the two current presentation failures, capture both sets of lines beginning
with `WC3_SAVE_MENU` and `UI_WINDOW_DEBUG` after opening Save, typing a few
characters, then opening Load.

### Authored Save/Load presentation

The gameplay Save/Load dialog uses `EscMenuSaveGamePanel.fdf` without C-side geometry overrides. Its save-name edit field receives a
fresh editable date/time default whenever Save Game opens.

Transient edit-box text is client-local while the modal is open. Rendering of the authored edit-box text child must therefore read the
live client edit value, not only the server-supplied initial `STRING` text, so edits remain visible before submission.

The authored selectable list supports wheel, arrow, track, and thumb-drag scrolling by saved-game row.

## Natural creep sleep state

Save format version 15 accompanies the `edict_t` layout addition for natural creep sleep. The mutable `can_sleep` and
`sleeping` booleans are ordinary persistent edict scalars. A sleeping unit's `currentmove` continues to use the existing
`F_MMOVE` relocation path, so the static creep-sleep move is restored through the same ASLR-safe contract as other unit moves.
See [Neutral Creep Sleep](creep-sleep.md).

## Environmental distance fog

Save format version 16 adds the active WC3 environmental terrain-fog state and its reset target (`[TerrainZFog]`) to the level field schema. `ReadGame()` republishes the restored active state through `CS_SCENE_FOG` after the map reload and level-state restore, preventing the client from keeping the freshly initialized map fog instead of the saved scripted value. See [Environmental Terrain Fog](environmental-fog.md).

Channel cast serials, saved origins, and owner/target incarnation stamps are persisted in version 21.
The appended channel thinker callback roster and continuation tests are described in
[ability verification](ability-verification-review.md#dispatch-and-persistence).

Ability helper thinkers may also use the existing `channel_t` pool purely as a save-safe incarnation carrier.
Reincarnation snapshots its Hero owner, Acid Bomb snapshots both caster and victim, Flare snapshots its caster, and the
timed Metamorphosis reversion snapshots the transformed unit before using delayed callbacks. `reincarnation_think`,
`acid_bomb_think`, and `morph_end` are appended to the C-callback roster so saves made while those effects are pending
restore the live callback rather than failing on an unrecognized process pointer. This
does not make those abilities channels and adds no save-schema fields: the existing `owner`/`goalentity` `F_EDICT` links
and `channel->owner_spawn_time` / `channel->target_spawn_time` scalars carry the contract.
Save format version 39 adds the launch-time attack type for basic projectiles.
Version 38 added the launch-time artillery attack type, target masks, splash
radii, and damage factors so in-flight shots retain their impact profile across
save/load.

Save format version 40 adds the fixed region registry and region references in
event registrations. Region handles use stable registry slot IDs in the level
state and JASS snapshot format 6 persists `GetTriggeringRegion()` in yielded
trigger context. Version 41 adds persisted region and region-event handle
generations so recycled slots retain their `GetHandleId` identity after load.
Version 42 persists the edict incarnation captured by unit-bound event
registrations, preventing slot reuse from retargeting an old registration.

Version 43 persists the queued-event subject incarnation (`edict_spawn_time`
and `edict_spawn_tracked`) alongside its edict index, so an unread event is
discarded if its subject slot has been freed or reused. Version 44 persists the
queued-event source incarnation (`source_spawn_time` and
`source_spawn_tracked`) alongside its edict index, allowing dispatch to clear a
stale source without losing an event for a still-current subject.

Version 45 adds per-edict Way Gate destination/activation values plus the
explicit approach target, approach goal, and target-incarnation guard. The two
entity pointers use `F_EDICT` relocation and the live Way Gate move uses the
existing `F_MMOVE` relocation. Version 44 saves are rejected by the exact-version
guard; the `sizeof(edict_t)` header check remains an independent layout check.

Version 46 adds unit-specific forced-visibility reference counts used by
Soul Trap, plus the completed Soul Trap item links. Version 45 saves are
rejected by the exact-version guard; the expanded `edict_t` size is checked
separately before decoding the raw edict records.

Version 48 adds the Entangled Gold Mine overlay's caster relationship.
`mineoverlay.caster` uses the normal `F_EDICT` relocation path, while the saved
caster spawn generation and Entangle ability alias let load restore the same
per-unit hidden/permanent Aent lifecycle without trusting a recycled entity
slot. Version 47 saves are rejected by the exact-version guard; the expanded
`edict_t` size remains an independent layout check.

Version 49 persists whether Aent was already permanent before an Entangle
overlay made it permanent. The final live overlay restores that original value,
including after save/load; version 48 saves are rejected by the exact-version
guard.

Version 50 persists the generation-guarded Tree owner on an Entangled Mine
overlay, alongside the caster relationship. Direct Tree removal can therefore
find and tear down the exact overlay after load without relying on proximity;
version 49 saves are rejected by the exact-version guard.

Version 51 persists Ancient Root/Uproot transition state. Version 50 saves are
rejected by the exact-version guard.

### Cursor target presentation

Version 52 adds a generation to the transient held-item reference in the client
menu. Both fields are cleared by the runtime-field schema, along with the target
callbacks. ReadClient clears cursor mode/image stats; connected clients resolve
their restored race/CustomSkin model against the rebuilt configstrings. A save
made while carrying an item on the pointer cannot restore a stale pointer or icon.
The `wc3_cursor.save_discards_transient_held_item` regression covers this inverse.

Cursor signal overlays and minimap point-routing flags are transient and clear
on load (version 52 client layout). They never serialize an active input overlay.

Version 53 persists each unit's explicit `UnitShareVision` recipient mask.

### Current combat and cargo state

Format 57 writes the current entity struct directly through the normal Quake II field serializer. Attack target incarnation, cooldown/backswing deadlines, per-weapon backswing points and range buffers, and pending Cargo Drop state live in that record. The cargo goal uses the ordinary `F_EDICT` fixup; its initiating rawcode and goal spawn identity remain scalar state. Invalid external pointers on write or unallocated goal indexes on load are rejected.

All format-56 variants, including the former combat/cargo extensions and extensionless files, are rejected. There is no frozen entity projection, optional extension reader, or legacy propulsion-window migration. Explicit zero propulsion windows round-trip as authored runtime state.

Attack cooldown begins at swing start, independently of animation `wait`; it continues elapsing when another order or rooted state pauses the attack callback. A target escaping before damage point cancels the pending hit but does not erase the cooldown. A committed melee hit or projectile launch starts backswing recovery, and a save/load during recovery preserves only the remaining backswing time.

Regression coverage includes prior/future version rejection, map-selection layout rejection, current combat/cargo round-trips, invalid cargo goal references, and payloads with unexpected trailing records. Shared Warcraft III ability lifecycles also have combined round trips for an ability-owned timed summon, a live homing spell projectile (owner/target generations plus movement state), corpse reservation (flag plus owning status marker), an owned attached effect (owner plus target-generation guard), and Flare's caster-bound reveal thinker (callback, point, expiry, and owner incarnation). Far Sight remains covered separately as a player-scoped reveal thinker whose saved lifecycle is intentionally independent of caster identity. The movement suite saves a Zeppelin en route and completes its unload after restoration. Run `make test-wc3-engine WC3_PATTERN='wc3_save.*'` for both ROC and TFT.

### Manual-save script checkpoints (Patches 5 and 5a)

After a successful ESC-menu or console manual save, the engine snapshots the
active script-save scope into a **private, immutable checkpoint** under
`saves/script/checkpoints/<engine-generated-id>/`. It includes exactly the
permitted flat scripted saves, `Blizzard/<slot-or-Zones>/` zone files, and the
`cache/` game-cache sidecars. The engine writes an `ORCSCOPE2` binding in
`saves/script/bindings/` after the checkpoint copy completes; that binding
contains the checkpoint ID plus the player-save file size and fingerprint.
The file name / checkpoint ID is never supplied by JASS. A failed checkpoint
must not publish a binding. The old `ORCSCOPE1` binding format is deliberately
not accepted because it referred to mutable live storage.

Loading a named manual save validates its file fingerprint, reads the private
binding, then **clones the checkpoint into a new, random script scope** before
loading the destination map. It does not continue writing to the original
campaign session or to the checkpoint itself. Loading an older named save
therefore reads its original `Campaigns.w3v` sidecar and saved zones, not later
mutations made while playing a newer slot. Repeat loads create fresh branches,
so evolving one loaded save never modifies either slot's checkpoint. The
original Rexxar `EVENT_GAME_LOADED` handler still owns copying its backed-up
zone files into the active `Blizzard/Zones` directory.

Scripted zone `LoadGame` deliberately does **not** adopt a named-save binding
or create a new scope: it continues within the current campaign's live storage.
After applying the snapshot, its return callback dispatches
`EVENT_GAME_LOADED` with `MAP_RELOADED` temporarily set, so the map imports
travelling Heroes from its transition cache without running the user-load
directory-copy handler. In disk-cache mode, `InitGameCache`
reads committed cache sidecars in the active scope, invalidating in-memory
cache entries when the engine changes scope. The campaign's `Export_All` and
`Import_All` scripts remain authoritative for travelling heroes and their
current quest progression; actual Rexxar integration remains to be tested.

The copy is no-follow and fail-closed on POSIX, rejecting symlinks and special
files. Both platforms enforce a narrow directory shape and a checkpoint limit
of **512 MiB and 2,048 regular files**. These are per-checkpoint safeguards,
not a total disk quota. Newer storage-management work optimizes and reclaims
some of this space as described below.
The storage is engine-owned; host-level tampering or modification is not
cryptographically authenticated. Other limitations include full rollback after
failed cross-map restoration and native compatibility with Blizzard's binary
`.w3z` and `.w3v` formats. The engine's existing versioned save format is used.

### Campaign-owned live workspaces and compact snapshots

#### Lazy manual-save checkpoints

Successful manual saves create campaign checkpoints **only if the active live
workspace already contains at least one persisted script-save or game-cache
file**. Simply starting a map, generating an opaque playthrough ID, resolving
a script filename, or initializing an empty cache does not create a checkpoint.
A normal single-map save therefore produces just its ordinary `.sav` file;
loading or deleting it does not manufacture `script/bindings` or checkpoint
directories. Empty script-workspace directories alone do not require a snapshot. Cache
reads (including `InitGameCache` on ordinary maps) now resolve paths without
creating a workspace or `cache/` directory; only the `SaveGameCache`
write path may materialize that directory. Previously created empty workspace trees
are removed at the ordinary playthrough reset when still owned by that session.

When committed zone saves, scripted save files, or disk-backed cache sidecars
exist, the existing immutable checkpoint and `ORCSCOPE2` binding behaviour is
unchanged. An unreadable or unsafe workspace fails the binding step rather than
silently dropping campaign state. If an existing named slot is overwritten in
a map with no persistent script files, the old `.scope` binding is revoked so
it cannot restore stale campaign data; its previous checkpoint is eligible for
normal orphan cleanup. Existing bound saves remain loadable.


The engine uses a **stable live workspace per playthrough branch**:

```text
saves/
  <manual-slot>.sav
  campaigns/<random-playthrough-id>/live/
    Blizzard/Zones/<zone>.w3z.sav
    Blizzard/<slot>/<zone>.w3z.sav
    cache/gamecache-Campaigns.w3v.orcgc
  script/bindings/<manual-slot>.sav.scope
  script/checkpoints/<random-checkpoint-id>/
    Blizzard/...  (immutable save-time data)
    cache/...     (immutable save-time data)
```

`<manual-slot>` is any name a file can have (`FS_FileComponent`). Until #2968 it had to pass for a script's name too, which
takes no brackets. A save of a map called "(4)..." under the name the panel offers had no binding then, and its load lost
the game cache the map had saved. Regression: `script_saves.a_save_of_any_name_keeps_what_the_script_stored`.

`script/bindings` and `script/checkpoints` retain their existing locations and
`ORCSCOPE2` format, so previously bound manual saves continue to restore from
older, **uncompressed** checkpoints. No migration of the historical live
`saves/script/<id>` directories is attempted. The playthrough ID is generated
and managed by the engine and is never accepted from map JASS. `ChangeLevel`
and scripted cross-map `LoadGame` keep using `live/`; selecting a manual save
creates a fresh writable branch from the chosen immutable checkpoint. This
preserves different save slots even when loading a much older one.

The engine discards its own previous live workspace when resetting the
playthrough scope (new game, return to menu, named manual load), using
no-follow recursive deletion on POSIX and reparse-point checks on Windows.
The underlying save file and immutable named-save checkpoint remain intact.
A named-load request checks that the save has a readable map identity before
abandoning the active workspace. A later payload-validation failure can still
replace the running game and is not yet a transactionally reversible load.
Deleting a manual save also removes its private binding. On POSIX, manual-save
commit/delete opportunistically reclaims up to eight unreferenced checkpoints
older than seven days under a cross-process advisory binding lock. Windows
orphan-checkpoint collection and recovery of abandoned branches after an
abrupt process crash remain follow-up work; never delete unrecognized data.

Each checkpoint reference query opens a fresh binding-directory cursor with
`openat(bindings, ".", ...)`. `dup(bindings)` shares the directory offset and
can leave subsequent scans at end-of-directory, incorrectly treating bound
checkpoints as orphans. The regression
`script_saves.collection_preserves_all_bound_checkpoints_and_removes_orphans`
ages two bound checkpoints and one orphan beyond the grace period, runs
collection, restores both bound saves, and verifies only the orphan vanished.

For each **immutable checkpoint file**, Linux first attempts a CoW reflink.
This shares physical extents while keeping writable files independent; it is
safe even when a writer truncates the live copy in place. When reflinking is

### Native-owned campaign and death state (version 98)

Version 98 serializes `level.campaign_menu_race` (legacy 1..4 or 0 for selector)
and preserves `AI_SCRIPT_EXPLODED` in the existing saved `edict.aiflags` field.
This avoids losing legacy campaign selection and scripted unit death intent
across save/load. `wc3_save.legacy_campaign_menu_race_round_trip` and
`wc3_save.field_script_explosion_round_trip` cover the values. Older saves are
rejected by the existing strict save-version policy.
unavailable (or on Windows), the engine can instead write a level-1 gzip
payload inside an engine-private `ORCPGZ1!` envelope if that consumes fewer
bytes than the original file. The restore path requires a real gzip member
following the private marker, rejecting a malformed marker-only file rather
than accidentally using zlib's transparent raw-read fallback. Restoring
checkpoints expands such files back
into their original uncompressed bytes; legacy plain checkpoint files are also
accepted. The live zone snapshots and manual `.sav` files retain the existing
serializer and checksum format. This is intentionally **not** an on-disk WC3
`.w3z`/`.w3v` format conversion. Compression work is confined to a checkpoint
copy so normal zone transitions need not compress/decompress an entire zone.

Checkpointing remains bounded by 512 MiB of logical contents / 2,048 files;
compressed files are expanded with a corresponding upper bound. Checkpoint
creation may temporarily require extra space, and compression is a fallback,
not guaranteed. On filesystems without reflink support, restores materialize
new live files in full. A separate aggregate quota, explicit storage audit
command, and crash-recovery garbage collector remain future improvements.

### Hero score-screen snapshot and version 95

The Heroes Used column is built from currently owned hero entities when the
score screen freezes the outgoing match. It is not a persisted running counter.
Version 95 removes `heroes_used` from the serialized `gameClient_t::score`
layout; the serializer rejects version 94 and earlier without migration. The
score-screen hero portraits/levels are transient and are not saved. Earned XP
and the existing unit/resource score state still round-trip normally.

### Item death-drop overrides and version 96

Version 96 persists per-item `SetItemDropOnDeath` overrides in the raw edict
record. Version 95 and earlier saves are rejected; save compatibility and
migration are not supported.

### Water base color and version 97

Version 97 persists the `SetWaterBaseColor` RGBA value and republishes it after
load so connected clients restore the authored water tint. Version 96 and
earlier saves are rejected.

### Timed full-map visibility and version 99

Version 99 persists the player-local simulation deadlines for Glyph of
Omniscience. Visibility is recomputed from those deadlines after load, while
the explored map remains in the existing fog exploration payload.

### Restored static pathing (opened gates)

`SV_Map` builds static obstacles from the map's initial entities, before the
saved snapshot is restored. A gate opened or destroyed during gameplay can
therefore appear open after loading while the old, closed gate's cells remain
in the pathfinding grid. `ReadGame` must finish rebinding all saved entities,
restore destructable alive/death footprints using `G_RestoreDestructableData`,
then call `CM_BakeStaticObstacles()` **once** before resuming simulation.
This also updates footprints for other moved/removed structures. Animation is
not the authoritative input for pathfinding; the saved destructable lifecycle
and pathing fields are.

## Local numbered control groups

Manual Warcraft III saves persist the ten local selection groups (0–9) in a
versioned companion file named `<slot>.sav.groups` in the normal user-save
directory. This data is owned by the universal client, not by JASS or the
game-module simulation. Both the `save` command and in-game Save menu write
the companion after the main game save succeeds. The `load` command and
in-game Load menu restore it only after a successful game-state load, following
the normal map-transition reset. Missing or incompatible companion files leave
groups empty (so older saves remain loadable); saved IDs are bounded on read
and checked against live selectable entities when recalled. Double-tap focus
state never survives a load. Scripted zone loads do not restore manual groups.
Deleting a manual save also deletes its companion file. The companion must
travel alongside the `.sav` file when copying saves to another installation.

The `client_groups.save_load_roundtrip` regression uses a `Test_TempPath` home,
so parallel ROC/TFT shards and other worktrees never overwrite a real manual-save
companion. It covers successful restore, missing/truncated companions, and rejected
path traversal, and restores the prior local selection state afterward.

### Item pools and version 100

`itempool` is a VM-owned inline payload, alongside `location` and `rect` in
`jass_snapshot_ownedhandle`. It must bypass the host handle codec: the host owns
entity/registry slots and otherwise encodes this unknown type as null. Version 100
preserves each pool's weights, rawcodes, destroyed flag, and shared identity across
aliases; version 99 and older saves are rejected. The regression
`wc3_api.item_pool_snapshot_preserves_weights_aliases_and_destruction` saves a global
pool and alias, restores them, removes an entry through the alias, then creates an
item through the original. It also checks invalid rawcodes and retired pools.
JASS verification scheduled with `jass_callbyname(..., true)` requires
`jass_runevents` before inspecting its error state; enqueueing alone does not execute
assertions.

## Optional travel records and animation text (version 102)

The entity layout now references `movement`, `orders`, `route` and `wander` pools.
Their schemas retain entity identity and clear process-local route caches on load.
Animation request/queue/property strings are immutable interned text in memory;
`F_ANIMSTRING` clears raw pointers and appends content after each edict, then interns
that content while reading. A save must not depend on the old string arena surviving.
Version 102 rejects older layouts. The network protocol is unchanged.
See [entity and player state](state-review.md) for ownership and regression tests.

## Impact callbacks and Immolation timing (version 122)

Version 122 appends `possession_projectile_death_think` to the callback roster.
Possession's missile remains an edict while its Death sequence plays; saving in
that interval must restore its callback and finish the effect without repeating
ownership transfer. `wc3_spell.possession_apos_takes_over_and_consumes_caster`
round-trips at impact and checks that the missile is freed afterward.

Immolation uses seven substeps per second, independently of authored DataB.
Its persistent status stores the elapsed substep count in `duration_ms` and the
next deadline in `next_tick`; each substep drains DataB/7 mana and every seventh
substep applies DataA damage. Zero drain still advances damage timing. Version
121's variable-rate substep meaning is incompatible and is rejected. The custom
rate regression covers RoC Data11/Data12 and TFT DataA1/DataB1, zero/fractional
rates, toggle-off and continuation after save/load.

`RebindEntityModels` also registers `WPN_ALINE` attack art for both weapon slots,
matching spawn initialization. Numeric model handles from the saving process
must never survive as projectile-model identities in the restored process.
The network wire layout is unchanged; location cursor flags use the existing
player stats delta (`net.location_cursor_flags_round_trip_and_clear`).

The RoC effect and Force of Nature tests explicitly expect missing metadata to
remain unresolved with `COMPAT_WORKAROUNDS=0`; effect assertions never dereference
a missing presentation entity. Endurance Aura likewise expects no inferred
BuffID in strict mode. Run `make test-wc3-engine COMPAT_WORKAROUNDS=0` to verify
both archive variants with those compatibility fallbacks disabled.

## Trained Hero proper names (version 121)

The selected `Propernames` value is stored in `unit_state.proper_name` and survives
save/load independently of the unit profile's comma-separated name list. The field
uses `F_ANIMSTRING`; pool records write and restore nested string values after their
fixed-size record, in schema order. Version 121 rejects saves written with the
incomplete version 120 pool-string layout. `wc3_save.field_trained_hero_proper_name_round_trip`
checks the actual `WriteGame`/`ReadGame` path in Classic and TFT.

## Optional Soul Trap relationships (version 103)

The carrier/target Soul Trap fields now live in the optional `soultrap` pool,
not the raw edict. Its schema fixes `head`, `carrier`, `next` and `item` entity
references and preserves their spawn incarnations, visibility owner and injected
skill flags. Empty records are released by the ability lifecycle. Version 103
rejects older saves; the network wire format remains unchanged. See
[pooled state](pooled-entity-state.md#soul-trap-relationships).

## Unit flags and derived stun (version 104)

The raw edict stores `uint32_t unit_flags` instead of the independent alarm,
invulnerability, pause, pathing and timed-life-pause booleans. Its explicit F_INT
descriptor preserves every bit; ability-owned restore snapshots still store
normalized booleans and change only their corresponding bit on restoration.

The derived `stunned` field is removed rather than serialized as a bit. Loaded
status records supply built-in and explicit STUNNED contributions immediately;
expired records are ignored even before the next status cleanup. Version 104
rejects older saves. Network fields and wire layouts do not change.

## Whole-edict ownership extraction (version 105)

Version 105 moves unit combat/progression/skills/statuses/cooldowns, sound response
state, basic-attack missile state, physical inventory, carried resources and sight
overrides to typed pools. Worker build project/preview fields move into retained
orders; client placement selection moves into transient client menu state. More
independent switches join `unit_flags`; four unused entity callbacks disappear.
Older layouts are rejected. Network structures are unchanged.

New records use the same owner-index and nested-field fixup contract as the older
pools. The loader checks each pool's own capacity, including `MAX_ENTITIES` unit
pools. The initialized move anchor stays beside authored moves instead of being
placed after large pool BSS. Status slot addresses remain stable during gameplay;
source pointers and instance IDs survive load, while runtime Hero shortcut pulses
are cleared. Inventory slots retain entity references; missile reflection/profile,
vision references and carry amounts retain their scalar values.

The regressions cover absent-role queries, release/reuse/reset, every new pool's
round trip, moved field descriptors, all unit flag bits, and pool admission before
allocation. See [the ownership audit](state-review.md#whole-edict-ownership-pass)
for lifetime and retained-base-field decisions.

## Ownership rereview (version 106)

The Wander record now persists its private waypoint's spawn incarnation, so a
reused slot or repeated route serial cannot transfer ownership. Version 106 rejects
older layouts. Build indicators' worker `owner` and retained-order preview pointer
both use existing entity-reference fixups.

`ReadPools` resets all typed pools when any record fails, including partial raw
reads or invalid references. `ReadGame` resets old pools before replacing edicts
and clears all new attachments if entity reading, pool loading or subsequent
hashtable/VM/footer validation fails. It does not dispatch gameplay cleanup through
partially decoded records. Early header/checksum rejection leaves the old entity
world alone; later rejection does not promise level or VM rollback.

Regressions cover a truncated final pool after every earlier pool loaded, and a
checksummed extra payload byte after a valid VM snapshot. Both rejection paths
must leave no typed records attached.


## Frontend Load Saved Game (RoC and TFT)

`Single Player -> Load Saved Game` opens 1.29.2's page `LoadSavedGameScreen.fdf` in both editions (`menu/screens/saved_games.c`,
its frames bound by `menu/generated/load_saved_game_screen.h`): the saves in its [file list](in-game-menu.md#the-file-list) on the
left, the selected save's map in the map pane on the right as the custom game shows it, Load Game and Back. Until #3468 it was a bare
list in the middle of the Single Player screen, with English words. Measured in 1.29.2 on 2026-12-26 at 1024x768 with six saves of
(2)PlunderIsle: the newest is picked as the page opens, a click picks another, Escape goes back to the Single Player menu, and a map
without a preview shows the question mark. 1.29.2 has no Delete here.

What ours adds stands in the page's empty strip under the list, whose lower edge leaves room for one row: Delete, as on the game's own
Save Game page, and how often a solo game [saves itself](automatic-saves.md), with the pop-up at the place and height of View Replay's
Automatically Save Replays. The list's last row, without a picture and not to be picked, says how many saves another version of the
game made (`SaveIsForeign`), or that there are none: the button opens the page with an empty folder too.

The list has the order and the names of the in-game Load Game list (`FS_ListSaves()`), the automatic saves first. The menu module
does not read the folder itself: `menuImport_t` receives bounded engine callbacks for listing basenames, checking a save's map
identity, deletion, and starting the load. Invalid names and saves with unreadable/incompatible headers are not listed. `quick` is
displayed as `Quick Save` without changing its slot identity. A save whose map is not on this computer shows the map's file name and
1.29.2's `UNKNOWNMAP_DESCRIPTION`; a Frozen Throne campaign's seen from Reign of Chaos has only the name, as its archive is mounted
when it is loaded.

The selection stays while the list is read again. Load Game and Delete are disabled without a save, and the page takes no command
while its question is open. Load revalidates the chosen slot before queuing
`MenuAction("load", name)` on the client, which resolves the saved map and
restores it through `SV_LoadGame()` at the next frame boundary. No serializer,
map transition, or console command constructed from a filename runs within the
menu callback. The WC3 menu enables expansion archives for a save targeting a
built-in `Maps\\FrozenThrone\\Campaign` map before it queues the client load,
even if the frontend was opened in RoC mode. Delete first asks with 1.29.2's
`DELETE_MESSAGE` and the save's name; No and Escape keep the save and the selection.
Yes calls `FS_DeleteSave()`, which removes the main `.sav`, its local control-group
companion, and the bound script-save scope; the list is refreshed afterwards.
Back and Escape return to Single Player without loading anything. Save files are shared
across the two frontend editions; they are not copied into separate RoC/TFT
stores. The save/map validation and runtime still determine compatibility.

Manual check in both editions: open Load Saved Game with no saves, create a
named save and a quick save from gameplay, return to the main menu, select each
slot and load, scroll a list longer than 14 rows, cancel deletion, delete a
slot and verify that it disappears. A stale/invalid save must not crash or
start a new map. `menu_saved_games.*` (`games/warcraft-3/tests/test_menu_saved_games.c`) and
`menu_fdf.saved_game*` cover the order, the pane, the rows' measures, invalid and
unreadable-save filtering, Quick Save naming, load dispatch, edition selection, and delete
refresh. They do not exercise archive restoration.

## Optional component attachments (version 107)

Way Gate and Avatar records now attach through `edict_t.components`; their edict
pointer fields are removed. Each concrete payload begins with an exact type ID
and a runtime-only next link. `savePool_t.component` selects list lookup and
attachment instead of an edict member offset. Save writes the type ID, excludes
links, and restores only after decoding and validating the complete record.
Truncated/rejected loads reset all pools and list heads. Earlier versions are
rejected, and the network wire contract is unchanged.
See [pooled state and components](pooled-entity-state.md#optional-components).

## Second component slice (version 108)

Polymorph, Raven Form, Ensnare and the artillery splash profile move onto the
component list with `COMPONENT_POLYMORPH`, `COMPONENT_RAVEN`, `COMPONENT_ENSNARE`
and `COMPONENT_ARTILLERY`. Their `edict_t` members and `F_IGNORE` schema rows are
removed; each payload's field table starts with the runtime `component.next`
exclusion and the pool descriptor carries the exact component ID. The model rebind
after load reaches the Polymorph snapshot through `G_GetPolymorph`, and projectile
impact in `g_phys.c` reads the saved splash profile through `G_GetArtillery`.
Version 107 saves are rejected; the wire format is unchanged.

## Third component slice (version 109)

Sleep, Rally, Sacrifice, Unsummon and Blight Growth move onto the component list
(`COMPONENT_SLEEP`, `COMPONENT_RALLY`, `COMPONENT_SACRIFICE`, `COMPONENT_UNSUMMON`,
`COMPONENT_BLIGHT_GROWTH`). Their edict members and `F_IGNORE` schema rows are
removed. `rally->entity`, `sacrifice->worker` and `unsummon->target` keep their
`F_EDICT` fixups behind the runtime `component.next` exclusion; Blight Growth and
Sleep payloads are scalar. The SC2API observation reads rally state through
`G_GetRally`, and Train checks queued Sacrifice results through `G_GetSacrifice`.
Version 108 saves are rejected; the wire format is unchanged.

## Fourth component slice (version 110)

Shadow Meld, Militia, Hero revival and worker build/repair state move onto the
component list (`COMPONENT_SHADOWMELD`, `COMPONENT_MILITIA`, `COMPONENT_REVIVAL`,
`COMPONENT_BUILDWORK`). `revival->producer` and `revival->queue_next` keep their
`F_EDICT` fixups; Militia's `partner`, `partner_spawn_time` and `returning` remain
runtime exclusions; Shadow Meld and Buildwork payloads are scalar. The production
queue walkers (`ProductionNext`, HUD queue, `Get_Commands_f`) read revival state
through `G_HeroIsReviving` and `G_GetRevival`. Version 109 saves are rejected; the
wire format is unchanged.

## Fifth component slice (version 111)

Ancient Root, the Gold Mine admission record, Haunted/Entangled mine overlays, the
Acolyte slot record, Cargo and Soul Trap move onto the component list
(`COMPONENT_ANCIENT_ROOT`, `COMPONENT_GOLDMINE`, `COMPONENT_MINE_OVERLAY`,
`COMPONENT_ACOLYTE_MINE`, `COMPONENT_CARGO`, `COMPONENT_SOULTRAP`). Every entity
reference inside those payloads keeps its `F_EDICT` fixup (including the
`cargo->units[]` array and the four Soul Trap links) behind the runtime
`component.next` exclusion. `G_InitGoldMine` now attaches through `G_AddComponent`.
Version 110 saves are rejected; the wire format is unchanged.

## Sixth component slice (version 112)

Research, the Food ledger and shop Stock move onto the component list
(`COMPONENT_RESEARCH`, `COMPONENT_FOOD`, `COMPONENT_STOCK`). Research and Food
payloads are scalar; Stock keeps its counted `items`/`units` struct arrays behind the
runtime `component.next` exclusion. The edict schema no longer carries a `stock`
member, which the shop stock round-trip test now asserts. Version 111 saves are
rejected; the wire format is unchanged.

## Seventh component slice (version 113)

The spell Channel record moves onto the component list (`COMPONENT_CHANNEL`).
`channel->source_item` keeps its `F_EDICT` fixup behind the runtime
`component.next` exclusion; the cast serial, owner/target spawn times and origin
stay scalar. Channel is also the last typed pool in the stream, so the truncated
pool test still uses it. Version 112 saves are rejected; the wire format is unchanged.

## Eighth component slice (version 114)

Destructable and Construction move onto the component list
(`COMPONENT_DESTRUCTABLE`, `COMPONENT_CONSTRUCTION`). The construction
`primary_builder` and `worker` references keep their `F_EDICT` fixups; the
destructable pathing textures and drop-set views stay process-owned exclusions and
are rebuilt from object data after load, as before. The destructable section keeps
`DESTRUCTABLE_POOL_CAP`. Version 113 saves are rejected; the wire format is unchanged.

## Ninth component slice (version 115)

Item moves onto the component list (`COMPONENT_ITEM`). The item `carrier`,
`pending_use_carrier` and `soul_target` references keep their `F_EDICT` fixups;
charges, drop ID, user data, the pawnable/droppable/death-drop overrides and the
world/inventory placement remain plain values of the payload. The section keeps
`LIFECYCLE_POOL_CAP`. Version 114 saves are rejected; the wire format is unchanged.

### Runtime link handling

`WritePool` and `ReadPool` clear the `component.next` link of every component
pool record themselves, using the descriptor's component ID, so the per-type
field tables no longer carry a `component.next` exclusion row. The written bytes
are identical to the row-based exclusion (the link was already zero in the file),
so the format version does not change; the earlier slice sections describe the
rows as they were introduced.

## Generated component sections (since version 116)

The component save sections are generated from the `G_COMPONENTS` table in
`g_local.h`, one per row. The ten direct `MAX_ENTITIES` pools are written first
in their previous relative order (`orders`, `movement`, `route`, `wander`,
`unit_state`, `sound`, `missile`, `inventory`, `harvest`, `vision`). The
component sections follow in component-ID order, from `waygate` (1) through
`pillage` (29). Each section's name, record size, capacity, field table and exact component
ID come from its row, and restore allocates through the component registry
(`G_AllocDetachedComponent`) instead of a per-type save allocator. Payload bytes,
ID validation, link clearing and entity-reference fixups are unchanged; only the
section order differs from version 115, so version 115 saves are rejected. The
wire format is unchanged. Version 117 adds the Pillage building ledger and Avatar
original-scale field. Version 118 adds the launch-time attacker incarnation to each
basic attack missile; mismatched earlier versions are rejected.

Version 133 adds per-locust combat state, target reservations, attack deadlines and healing credit. Version 134 adds the Locust Swarm controller's recall flag and bounded recall deadline. Version 135 adds the `AOls` Voodoo Spirits alias and does not change serialized gameplay fields. A save taken during recall restores the same returning members and outstanding heal credit, without resuming release or attacks. The previous versions are rejected by the exact-format check. See [Locust Swarm](locust-swarm.md).

Version 136 extends `attackMissile_t` with `arrow_ability` and `arrow_level` for
Black Arrow attack snapshotting. These fields survive save/load independently
of later caster autocast, mana or ability-level changes; previous saves are
rejected rather than migrated. See [Dark Ranger](dark-ranger.md).

## Retained local navigation scratch (native version 146 / browser version 6)

The WC3 movement pool now has a fixed-capacity, mover-owned multi-turn route
(`movement_t.local_route`) and a path-revision guard for the short heading
resume cache. Both are `F_IGNORE` runtime state. The save envelope version
increases to 146 (browser 6) because the movement pool record size changes. On load the
unit keeps its authoritative orders and world position, but reconstructs
local path turns from the loaded map rather than replaying old turn arrays or
reusing invalid entity pointers. The `wc3_save` round-trip regression checks
that both local-route and resume pointers and validity flags are cleared.

## Follow target identity and corrected route state (native version 147 / browser version 7)

Version 147 extends the serialized order pool with `follow_target_spawn_time`
so a loaded Follow order cannot attach to a recycled entity slot. It also
expands the movement pool with navigation status and fallback identity/revision
fields; these are runtime-only movement scratch, never a separate gameplay
order. The fallback goal pointer, corrected endpoint, navigation status and
retained local A* arrays are cleared on load and reconstructed from the saved
order and current path map. Prior-version saves are rejected by the normal
strict-version check.

## Dynamic route-retry scratch (native version 148 / browser version 8)

Version 148 changes the `movement_t` pool layout for a per-unit idle-body
route retry timer and the temporary dynamic-detour marker. Both are runtime
state (registered `F_IGNORE`, or covered by the ignored `local_route`) and
rebuild from the retained order after loading. They do not serialize live
collider pointers or cached A* nodes. Older pool layouts remain rejected.

## Formation Move metadata (native version 149 / browser version 9)

Version 149 extends the level, movement and queued-order layouts with a
monotonic per-map Move-leg identity, the original group click and each
member's pre-reserved queued destination. The group identity and authored
slots survive save/load so independently activated Shift orders remain
related. The mover's group speed sampling stamps (`group_speed_checked_at`
and `group_speed_checked`) are runtime-only and rebuilt on the first movement
step after loading. As usual, old raw pool layouts are rejected.

### Mid-route movement recovery

PF-06 keeps `movement_t.local_route`, `movement_t.path`, and resume/flow
scratch runtime-only. A mid-route save preserves the committed position,
authoritative Move goal incarnation, queued group legs, and movement order;
`ReadGame()` reconstructs static pathing and the next movement tick resolves a
fresh route. The movement pool layout now includes a transient effective-speed sample;
PF-06 bumps the format version from native 149 to 150 (browser 9 to 10). The sample is reset on load. Regression:
`wc3_save.mid_route_move_rebuilds_transient_path_after_load`.

## Patrol and Follow continuation (native 151 / browser 11)


The existing order pool now retains a single deferred Patrol A/B continuation
and the Follow target's entity incarnation. An active auto-chase retry target
may also survive a load, while its transient unreachable-progress timer is
cleared. No hidden commands are inserted into the existing 16-entry FIFO.
The normal strict version validation rejects earlier pool layouts.

## Resource order handoff (native 152 / browser 12)

The existing per-unit FIFO serializes accepted orders issued during an
ordinary hidden Gold Mine extraction, including entity target slot and spawn
incarnation. Native version 152 adds a resource-goal incarnation and one-shot manual
Return Resources marker to the saved `orders` pool. The mining membership,
remaining extraction timer and carried resources remain owned by the existing
Gold Mine and harvest state; no second suspended-task queue is saved.

Harvest order fields extend native 151 to 152 and browser 11 to 12 after the seven core routing patches and order-continuation work. Exact-version matching rejects earlier save layouts.

Native version 153 and browser version 13 store the waypoint ring serial
as the active Move goal generation. Entity goals retain their spawn-time
identity. The order identity survives navigation resets and save/load.

Native version 155 and browser version 15 save the counted allied and enemy
start-location priorities for each location. The regression
`wc3_save.allied_and_enemy_start_priorities_round_trip` restores both tables.

Native version 157 and browser version 17 add `playerScript_t.left`: a LAN player whose slot was given up after a
lost connection ([LAN rejoin](../../architecture/network.md#lan-rejoin-protocol-29)) stays `PLAYER_SLOT_STATE_LEFT`
after a load. Rejoin tokens are not saved: a loaded game is a new game id. Regression:
`wc3_save.lan_player_left_state_round_trips`.

Native version 158 and browser version 18 add `doodadHero_t.perm_str`, `perm_agi` and `perm_intel`, the Hero's
permanent attribute gains from tomes. `G_HeroApplyLevel` adds them back on every level-up; without them a tome's gain
was lost at the next level. They live in the raw `unitState_t` record, so the record size changed. Regression:
`wc3_item_lifecycle.tome_gains_survive_level_up_and_save_load` (tome, level-up, save, load, level-up).

Native version 159 and browser version 19 add `level.exposed`, a viewer mask per player that `CripplePlayer` sets
when a crippled melee player's reveal countdown runs out
([Melee Cripple Reveal](https://github.com/saschb2b/open-work-work/blob/main/games/warcraft-3/jass-native-coverage.md#melee-cripple-reveal)).
It is a `level_fields` entry, so a revealed player stays revealed to the same enemies after a load. Regression:
`wc3_save.cripple_exposure_round_trips`.

Native version 169 and browser version 29 carry JASS snapshot version 13, which adds the VM's return-bug table after
the globals: a `uint32_t` bucket count (0 when the script never turned a handle into an integer, else
`BZ_JASS_HANDLE_ID_BUCKETS`) and each bucket as a sparse array of handles indexed by handle id, written with the
ordinary value encoder. Pre-1.24 maps (DotA 6.61c, JDay) keep handle ids in game caches and integer arrays and turn
them back into handles after a load; see [the return bug](custom-map-script-contracts.md#jass). A handle held in a
`handle`-typed variable is written with the type it was created with (`jassref_t.type`), because the snapshot has no
encoding for a bare `handle`. Regressions:
`wc3_save.return_bug_handle_ids_round_trip`, `wc3_custom_maps.jass_snapshot_before_per_player_values_is_rejected`
(versions 11 and 12 are refused).

Native version 163 and browser version 23 save each multiboard's cells as a count and that many cells, the shape of
the leaderboard registry below. Cells used to be inline (24 x 12); each board now owns one block of exactly
`rows * cols` (`ARRAY(struct gmultiboardcell_s, cells)`). In `multiboard_fields`, the `F_MULTIBOARD_CELLS` record
follows `rows` and `cols`: the writer puts the count and the cells; the reader checks the count against the saved
`rows * cols` (and that an unused slot has no size), frees the cells the reloaded map's `main()` made and sizes the
board with `G_ResizeMultiboard` before reading its cells. `MAX_MULTIBOARD_CELLS` bounds both a board and a corrupt
count. Regressions: `wc3_save.large_multiboard_round_trips` (29 x 31 cells, an item view into the last cell),
`wc3_save.multiboard_unused_slot_with_a_size_is_rejected`. See
[Multiboard And TextTag](multiboard-and-texttag.md#size-and-storage).

Native version 162 and browser version 22 save the leaderboards as a count and that many boards. The registry was a
fixed array of 32 in `level_locals_t`; it is now a growing list of heap boards (`level.leaderboards`, see
[leaderboards](leaderboards.md)). The `F_LEADERBOARD_REGISTRY` record writes the count and each board's mapped
fields; the reader frees the boards the reloaded map's `main()` made (by their live count, which is why the generic
count read does not store over it), allocates the saved number and reads them in order, so a board's `id` and every
JASS `leaderboard` handle id stay what they were. `MAX_SAVE_LEADERBOARDS` bounds a corrupt count. After the level
read, a player assigned to an index with no live board rejects the load. Regressions:
`wc3_save.leaderboard_registry_round_trips_any_number_of_boards`,
`wc3_save.leaderboard_assignment_to_a_missing_board_is_rejected`.

Native version 161 and browser version 21 save each region's list of areas. A region used to hold at most 16
inline rectangles; it now keeps a growing list (`regionArea_t`: a box and a `clear` flag, so `RegionClearRect` and
`RegionClearCell` are areas too). The `F_REGION_REGISTRY` record writes each region's mapped fields, then its area
count and that many areas; the reader bounds the count by `MAX_REGION_AREAS` and rebuilds the list with
`G_RegionAddArea`. Regression: `wc3_save.region_areas_round_trip` (41 areas, a clear among them). See
[custom-map compatibility](custom-map-compatibility.md).

Native version 160 and browser version 20 add `level.alliances` to `level_fields`. Before, the directional alliance
matrix was not saved: `SV_Map` reran the map's start (`G_InitPlayerAlliances` and the script's `config`/`main`) and
`ReadGame` kept that, so every alliance a script set later with `SetPlayerAlliance` (shared vision, passive, shared
control, a revoked Neutral Passive default) was lost on load. Nothing derived needs rebuilding: fog sight
(`G_FowUpdate`), Team Resources (`G_CanViewTeamResources`), targeting and shared control read the matrix live,
`ReadClient` marks every shortcut bar dirty, `ReadGame` marks every leaderboard dirty (which re-authors the
multiboard below it), and the post-load `G_ClientBegin` rewrites command cards. Regression:
`wc3_save.scripted_alliances_round_trip`.

Native version 154, browser version 14, and JASS snapshot version 11 store JASS
rawcodes as big-endian integers. JASS integers in globals and hashtables carry
no rawcode type marker, so older values cannot be converted independently of
ordinary integers. The exact-version check rejects earlier saves. Engine rawcodes
retain their existing layout, and this change introduces no network wire fields.

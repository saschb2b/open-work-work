# Warcraft III Time Of Day

## Contract

Warcraft III gameplay owns one authoritative daily clock in `level.timeofday`. `games/warcraft-3/game/core/g_main.c` advances that
clock from the active `Misc` data (`Dawn`, `Dusk`, `DayHours`, and `DayLength`); JASS, sight, regeneration, and presentation consume
the same value rather than maintaining independent wall-clock timers.

The generic millisecond `level.time` is the persisted server/game clock used by timers and other systems. `G_RunFrame()` advances
it by `FRAMETIME`; it is not process uptime and is not the Warcraft day phase. Timer deadlines therefore remain valid across save/load.

## Simulation Data Flow

```text
MiscGame data
  Dawn / Dusk / DayHours / DayLength
                |
                v
        level.timeofday
                |
          G_GetTimeOfDay()
        /       |        \
       v        v         v
     JASS    sight/regen  HUD phase stat
```

`G_SetScriptTimeOfDay()` queues a value that scripts can read immediately. `G_RunTimers()` advances the canonical clock
to each timer expiry and then to the frame end. `G_AdvanceDayClock()` applies a queued set before counting that
interval. Previously the set consumed a whole frame and both 50 ms callbacks saw the same value (#2359).
Suspension stops progression but still allows sets. A temporary clock consumes one tick per frame regardless of
how many timers expire.

On TFT Lost Temple, `tools/parity/probes/support-timing.j` reads 17.9 immediately and approximately 17.9025,
17.9050, 17.9075, 17.9100 and 17.9125 in the first five callbacks in both engines. After setting 12 at 1 s,
the next callback reads 12.0025. Limit triggers still dispatch through the frame event queue. For a threshold
of 17.906, 1.29.2 ran the action between callbacks 2 and 3 at 17.905998 and the engine after callback 4 at 17.91.

### Scripted clock scale

`SetTimeOfDayScale(rate)` multiplies the map's authored clock rate. `GetTimeOfDayScale()` reads the last accepted
rate immediately and starts at 1 on each map. A zero request leaves the previous rate in effect. Use
`SuspendTimeOfDay(true)` to hold the clock. Scripts can set the rate during suspension and it takes effect on resume.
The multiplier belongs to the canonical clock and is stored in the save.

On TFT Lost Temple in 1.29.2, `tools/parity/probes/time-of-day-scale.j` measured these one-second advances.

| Request | Getter | Game hours advanced |
| --- | ---: | ---: |
| Default | 1 | 0.05 |
| 0.5 | 0.5 | 0.025 |
| 2 | 2 | 0.10 |
| 0 after 2 | 2 | 0.10 |
| -1 | -1 | -0.05 |
| -0.5 | -0.5 | -0.025 |
| 2 while suspended | 2 | 0 |

Forward progression wraps across midnight and keeps the remaining advance. In reverse, the clock stops at 0
while the negative rate remains selected. `wc3_time_scale.*` runs the frame loop through these cases, and
`wc3_save.clock_scale_round_trips` restores a saved negative rate over a live positive rate.

### Temporary / false time

Warsmash has a second clock state for `AIct` (`itemchangetimeofday`, used by Moonstone-style items). Open Work Work mirrors the inspected
Warsmash contract in `TIMEOFDAY.false_time`:

- `G_SetFalseTimeOfDay(hour, minute, duration)` creates an uninitialized override whose lifetime is stored in simulation ticks;
- the first `G_UpdateTimeOfDay()` initializes it, after which `G_GetTimeOfDay()` returns `hour + minute / 60`;
- while `false_time.active`, the canonical `elapsed` clock does not advance, regardless of the ordinary suspend flag;
- a queued `G_SetTimeOfDay()` retargets the active false clock instead of changing canonical `elapsed`;
- expiry removes the override and exposes the unchanged canonical clock again;
- time-of-day limit events compare the effective value before/after initialization, retargeting, replacement, and expiry just like
  ordinary clock changes.

The false-clock fields are part of save format v10, so saving during an active override preserves both the authored temporary time and
its remaining simulation-tick lifetime.

`games/warcraft-3/game/skills/s_item.c` registers `AIct` and reads its authored `DataA1`, `DataB1`, and `Dur1` values as hour,
minute, and false-time duration. This follows Warsmash's `core/assets/abilityBehaviors/itemSimple.json`; no item-specific clock value
is hard-coded in gameplay.

On the running clock, daylight spans `Dawn + 0.01 <= time < Dusk + 0.01` in game hours. TFT 1.29.2 switched
Shadow Meld, Archer life regeneration, and natural creep sleep together just past 5.01 and 19.01 on Lost Temple.
The `tools/parity/probes/shadowmeld-clock-running.j` probe imports a `war3mapMisc.txt` with `[Misc]`, `Dawn=5` and
`Dusk=19` and runs at 0.05 speed. Archer sight also followed the phase, reading short 2.25 s after the dusk change and wide on
the first daytime sample at dawn. The stock half-speed probe put the two changes at about 6.01 and 18.01 (#2347).
`G_IsNight()` supplies the shared gameplay phase. The elapsed clock uses double precision so repeated frame additions
stay accurate near the hundredth-hour cutoffs.

Scripted jumps use the previous phase (#2347). On TFT Lost Temple the following intervals gave daylight
immediately after a suspended set. The brackets include the endpoint and parentheses exclude it.

| Starting phase | Daylight after the set |
| --- | --- |
| Night before dawn | (6.005, 18) |
| Day | [5.995, 18.005) |
| Night after dusk | [6, 17.995] |

These are offsets from authored Dawn and Dusk. Jumping across the other boundary first removes the margin
at the destination. A sweep from 0, 5.95, 6.05, 8, 12, 17.95, 18.05 and 21 sampled the four margins in
0.00001-hour steps. Chaining sets through the same intermediate hour retained different phases even within
one callback. `timeofday.advanced` still selects the running cutoffs. The setter selects them immediately
when the earlier phase must persist through the next clock step. A false clock keeps its own hour and minute.

`tools/parity/probes/shadowmeld-retarget.j` checks six targets per boundary immediately, after 100 ms suspended
and after 100 ms running. Player 1 needs vision or fog makes the daytime controls read invisible.
`shadowmeld-clock.j` holds each hour for 3.2 s. New and standing Archers, Hide orders, sight, regeneration
and creep sleep all changed together between 6.005 and 6.009 and between 18 and 18.005 in 1.29.2.

## Developer Time-Of-Day Cheats

The `day` and `night` console commands are `sv_cheats`-gated shortcuts. `G_SetTimeOfDay()` explicitly selects
the requested phase at the authored boundaries.

```sh
set sv_cheats 1
day
night
```

They target the middle of the map-authored day and night intervals rather than hard-coding clock values. With stock
`Dawn=6`, `Dusk=18`, and `DayHours=24`, `day` selects 12:00 and `night` selects 00:00. Custom `Misc` data therefore keeps
the cheats inside its own authored phases. The next clock step consumes the queued write, so ordinary time-of-day
game-state events, HUD phase, sight/regeneration rules, and DNC lighting see the same authoritative transition.

The former `wc3_cheat_timeofday_scale` CVar had no runtime consumer and has been removed. Use `day`/`night`
for phase testing. Ordinary progression continues to use authored `DayLength` and `FRAMETIME`; there is no separate
clock-speed cheat.

## HUD Time Indicator

The in-game clock is server-authored through `svc_layout`; `ui.dll` does not construct it.

`G_PublishTimeOfDayPhase()` publishes `G_GetTimeOfDay() / DayHours` into the generic numeric player-stat slot
`UI_PLAYERSTAT_ENV_PHASE` (`stats[16]`). The value is quantized to the existing `USHORT` `playerState_t.stats[]` representation, so no
network struct is widened. `common/msg.c` already transports the `stats[16..17]` pair together. Slot 17 remains
`UI_PLAYERSTAT_CINEMATIC_PORTRAIT_COLOR`; the two must not share a USHORT.

`UI_PLAYERSTAT_ENV_VARIANT` (`stats[23]`) is `0` for the canonical clock and `1` while an initialized false clock is active. It is
transported by the existing `stats[22..23]` pair. The time-of-day `FT_SPRITE` sets `UIFLAG_SPRITE_STAT_SEQUENCE` and stores that
secondary stat index in `frame.value`, allowing the generic layout client to rewrite its explicit `#0` selector to `#1` while
retaining `UI_PLAYERSTAT_ENV_PHASE` as the `@ratio` binding. This reproduces Warsmash's normal sequence 0 / false-time sequence 1
clock presentation without resending the HUD layer.

`UI_WriteConsoleBackdrop()` appends one `FT_SPRITE` under `ConsoleUI` when the recipient's `war3skins.txt` resolves the
`TimeOfDayIndicator` model key. The sprite starts on MDX sequence `#0`, binds its `stat` to the normalized day-phase slot, and binds
its sequence selector to the environment-variant slot. The layout is therefore sent once while ordinary snapshot deltas update both
the phase and false-time presentation state.

The generic layout client interprets a numeric stat binding on `FT_SPRITE` as a normalized animation phase and emits an animation
selector such as `#0@0.500000`. The WC3 MDX renderer consumes the `@ratio` suffix and scrubs the selected sequence directly instead
of advancing it from render time. This same explicit-ratio path also makes existing UI animation selectors such as loading progress
bars deterministic.

This mirrors the important Warsmash ownership rule: the clock model does **not** advance itself. It is a presentation of the
authoritative simulation time.

The dial's sky is a sphere that turns with the `Stand` sequence: frame 0 (midnight) faces the moon, 30000 (noon) the
sun, and the dawn and dusk flashes are material alpha keys at 15000 and 45000. It needs back-face culling to show one
picture ([face culling](../../architecture/model-shader.md#face-culling), #1876).

Natural Neutral Hostile creep sleep is another consumer of this same clock. Eligible idle creeps use `G_IsNight()` and the
MiscData Dawn/Dusk thresholds; they do not maintain an independent sleep timer. See [Neutral Creep Sleep](creep-sleep.md).

### Clock tooltip

Retail Warcraft III stores the clock tooltip in `UI\FrameDef\GlobalStrings.fdf` as:

```text
TIME_OF_DAY_TOOLTIP "Time of Day ( |Cfffed312%s|R )"
TIME_OF_DAY_UBERTIP "This is the current time of day.|N |NThe time of day can affect visibility of units and the use of some abilities."
```

`|Cfffed312` / `|R` makes only the substituted `HH:MM` value yellow. Open Work Work resolves these global-string keys (with the retail
English text as a fallback), replaces the authored `%s` with a client-side `{time}` token, and expands that token from
`UI_PLAYERSTAT_ENV_PHASE` whenever the tooltip is evaluated. The passive listener also carries `DayHours` in `frame.value`, so the
displayed time stays coherent with non-default gameplay constants while the HUD layout itself remains static.

Retail exposes the clock input region separately from the model as a `Day Time Clock Mouse Listener`. Open Work Work mirrors that
structure with an invisible `FT_FRAME` covering the strip between the upper-button bar and resource bar. The existing `FT_SPRITE`
therefore remains render-only; generic passive-frame hover handling owns the standard tooltip.

## Game timer

An optional elapsed-game timer, h:mm:ss, centred under the clock dial (issue #564). 1.29.2 has none; Reforged 2.0
added one, toggled in Options or with `/time`. It is each player's own, on until they turn it off, as the
[owner decided](../../project-decisions.md#beyond-retail) for such additions:

- **The choice.** The checkbox **Elapsed game time** under Options, Interface sets the client's `cl_game_timer`, in both
  Options screens. The cvar is `CVAR_USERINFO`, so the client sends `userinfo cl_game_timer "<0|1>"` before `begin` and at
  each change ([runtime flags](../../architecture/runtime.md#flags)). `/time` typed into chat (any case, alone) flips
  it for the rest of the game and is no chat: no one gets the line and no `EVENT_PLAYER_CHAT` trigger fires. The
  checkbox stays what each game starts with. The game keeps the choice in `game_timer_machines`
  (`hud/hud_game_timer.c`), a bit per [machine](coop-campaign.md#options-of-each-machine) that is never saved, since the
  client sends it again before each begin.
- **The frame.** For a player with it on, `UI_WriteConsoleBackdrop` writes one `FT_TEXT` under the clock (classic
  and Modern HUD alike): the clock strip's width (`TIME_OF_DAY_HOVER_*`, `hud_local.h`), right below its 0.06 height,
  in `ResourceBarGoldText`'s font and shadow. Turning it on or off makes `G_RefreshResourceBar` write the console
  again. Placement through the game-design skill's interface pages: a non-diegetic overlay beside the information of
  the same kind, where the player already looks for the time. While a window or a script's dialog is open it is left out,
  as the HUD under it goes grey ([what an open window changes](pause-and-modal-ui.md#what-an-open-window-changes)): the
  Game Menu's art is see-through, and the time stood in the middle of an Options page's title.
- **Beside a new upkeep tier.** 1.29.2 names it right under the clock for 13 seconds
  ([the notice](food-and-upkeep.md#upkeep)), and the time stood in the middle of its letters. The notice is retail's and
  keeps its place. The timer starts where it ends (`UI_UpkeepNoticeBottom`), and is back under the clock once it has
  faded. Every step of the notice writes the console again, so the two always go out together.
- **The value.** `UI_UpdateGameTimers` (each `G_RunFrame`, after the clock) puts `level.framenum * FRAMETIME / 1000`
  into `UI_PLAYERSTAT_GAME_CLOCK` (`stats[31]`, 32-bit) for those players and 0 for the rest. Simulation frames,
  not wall time: the score screen's game length counts the same, so the timer follows game speed, stands still while
  the server is paused, and a loaded game shows the time it was saved at (`level.framenum` is in the save). The
  client's `UI_STAT_GAME_CLOCK_TEXT` binding draws the stat as `%u:%02u:%02u`, so the layout is sent once.

Tests: `wc3_game_timer.*` (`games/warcraft-3/game/tests/t_game_timer.c`: turned off, the option, `/time`, a save, an open
menu, a new upkeep tier, the in-game checkbox), `client_layout.game_clock_text_is_h_mm_ss` and `client_userinfo.*`
(`client/cl_userinfo.c`).

## DNC Lighting

Warsmash keeps two hidden Day/Night Cycle MDX instances: one for terrain and one for units. Generated Warcraft map scripts call
`SetDayNightModels(terrainDNC, unitDNC)` from `main()`, so the map script already supplies the correct environment-specific assets;
Open Work Work must not invent a tileset-to-DNC filename table. Warsmash holds both instances on sequence 0, scrubs them with the same
`time / DayHours` ratio used by the HUD clock, and uses the **first light** from each model as the base terrain/unit world light.

Open Work Work now follows that ownership contract:

1. `SetDayNightModels` registers both authored paths through `gi.ModelIndex()`. The ordinary `CS_MODELS` pool therefore owns the
   resources and late calls use the existing reliable configstring resynchronization path.
2. The native publishes the resulting model indices through `CS_TERRAIN_LIGHT_MODEL` and `CS_ENTITY_LIGHT_MODEL`; these small
   configstrings contain decimal model indices, not duplicated paths.
3. The generic client resolves those indices to loaded model handles and copies `UI_PLAYERSTAT_LIGHT_PHASE` onto `viewDef_t` without a
   Warcraft include. The game writes the clock's phase there, or noon behind a dialog's dim
   ([JASS dialogs](jass-dialogs.md)); the HUD clock keeps reading `UI_PLAYERSTAT_ENV_PHASE`. `R_SetupEnvironmentLighting` samples sequence 0 of each DNC model and writes evaluated `ENVIRONLIGHT` samples.
4. Terrain consumes `viewDef.terrainLight` through `R_SetDefaultLighting`. Non-portrait MDX entities prepend `viewDef.entityLight`
   before any model-local lights.
5. Missing/unloaded DNC models or DNC models without a light leave `valid == 0`, so the previous fixed terrain/unit lighting remains.
   Portraits keep [a light of their own](unit-portraits.md#portrait-light), the same at every hour in 1.29.2.

### A script that sets no models

A script that never calls `SetDayNightModels` (DotA, protected maps whose `main()` was rewritten, hand-written probes)
is lit with Lordaeron's models in 1.29.2, whatever the map's tileset and its w3i light setting
([#1041](https://github.com/saschb2b/open-work-work/issues/1041)). `G_StartScripts` publishes
`DNCLordaeronTerrain.mdl` and `DNCLordaeronUnit.mdl` (`DNC_DEFAULT_*` in `g_main.c`) through `G_SetDayNightModels`
just before `main()` runs, so the script's own call replaces them. Before, ours published nothing and such a map was
unlit at every hour: DotA's trees stayed bright green at night.

Measured with `tools/parity/probes/default-dnc-tint.j` packed onto DotA v6.83c (Felwood tileset, w3i light 0): an opaque
white cine filter at midnight, retail 1.29.2 windowed at 1280x800, `retail_steps.sh` (this setup reads about 10% brighter
than the 800x600 table in [cine filter](cine-filter.md#the-colour-under-the-daynight-light)):

| `SetDayNightModels` in the probe | 1.29.2 at 0:00 | 1.29.2 at 12:00 |
| --- | --- | --- |
| none | 87, 149, 223 | 255, 255, 255 |
| Lordaeron's | 87, 149, 223 | 255, 255, 255 |
| Felwood's (the tileset's, World Editor's `[TerrainLights]` C) | 72, 186, 173 | 255, 255, 255 |

`wc3_default_dnc` in `games/warcraft-3/game/tests/t_default_dnc.c` checks both configstrings after the frame that starts
the scripts, with and without the script's own call.

See [Environment Lighting](../../architecture/environment-lighting.md) for the engine sample contract.

The DNC light uses the authored MDX color, intensity, ambient color/intensity, attenuation, node orientation, and animated key tracks.
Because the phase advances continuously, dusk and dawn are continuous authored lighting transitions; the binary `Dawn`/`Dusk`
gameplay thresholds do not switch the renderer between hard-coded day/night colors. The terrain and model shaders clamp the final
accumulated light factor to `[0, 1]`, matching Warsmash before texture modulation rather than relying on framebuffer saturation.

### MDX light-track compatibility

Two MDX animation details are easy to miss and materially affect the stock DNC appearance:

- Animated `KGAC` geoset-color keys use BGR components and `MDLX_GetAnimatedColorTrackValue()` converts them to RGB.
  Static `GEOA` base colors are already RGB and `MDLX_GetGeosetAnimationStaticColor()` preserves them. Warsmash's
  `GeosetAnimation` constructor swaps static RGB into its BGR uniform convention, then `MdxShaders` consumes
  `u_geosetColor.bgra`, cancelling that swap. Copying only the constructor's conversion into Open Work Work swapped red
  and blue in static campaign sky/light-beam tints. The animated HUD clock conversion stays intact.
  DNC light `KLAC`/`KLBC` tracks continue through the existing animated-color evaluator. These float-component
  semantics are separate from `PIXEL_BGRA` texture bytes and have no GL/GLES or host-endianness dependency.
- For a global-sequence key track whose first authored key lies beyond the declared global-sequence duration, Warsmash treats that
  first value as a constant. This includes the zero-duration-global-sequence pattern used by DNC-style node rotations. Returning the
  default transform instead leaves a directional light pointing along the unrotated model axis. `MDLX_GetModelKeytrackValue()`
  therefore preserves the first authored key for this case.

These rules belong to the generic MDX animation/light implementation, not to `SetDayNightModels`: ordinary animated model lights
benefit from the same compatibility behavior.

This is the high-confidence terrain/unit DNC base-light contract, not complete Warsmash world-light parity. Remaining gaps include the
separate target DNC model, portrait-light natives/ownership, aggregation of arbitrary scene lights exactly like Warsmash's world light
manager. Real-time shadows (`r_unit_shadows 2`) take their direction from the same evaluated DNC light that lights units, raised
to at least 25° elevation ([model shader](../../architecture/model-shader.md#real-time-shadows)).

## JASS Coverage

Implemented against the authoritative clock:

- `SetFloatGameState(GAME_STATE_TIME_OF_DAY, value)`
- `GetFloatGameState(GAME_STATE_TIME_OF_DAY)`
- `SuspendTimeOfDay`, `SetTimeOfDayScale`, and `GetTimeOfDayScale`
- `TriggerRegisterGameStateEvent` for the time-of-day float state, firing on false-to-true condition entry
- Warsmash-style false-time state used by `AIct` (`itemchangetimeofday`)

Warsmash also registers a non-retail `SetFalseTimeOfDay` helper inside its ability-builder JASS environment. Open Work Work registers the
same host native so an extension script that explicitly declares it can call the simulation operation, but deliberately does not add
that non-retail declaration to the bundled Warcraft `common.j` API.

## Verification

The focused simulation tests are:

```bash
build/bin/openwarcraft3 +dedicated 1 +test 'wc3_time.*'
```

The `wc3_time` coverage includes false-time initialization/expiry, canonical-clock freezing, `SetTimeOfDay` retargeting, HUD variant
publication, and `SetDayNightModels` model registration/configstring publication. `wc3_items` verifies that `AIct` reads the fixture
ability's `DataA1`, `DataB1`, and `Dur1`. Generic client coverage verifies that a sprite can combine a secondary stat-selected `#N`
sequence with its normalized `@ratio` phase and that the environment-variant stat survives player-state deltas. Generic renderer
coverage verifies that sequence-0 DNC light sampling follows a normalized phase and that the default world shader exposes the
environment-light inputs.
`MDLX_SampleFirstLight()` and the shared MDX light evaluator live in `r_mdx_light.c`. The normal renderer unity build discovers that
file automatically, while the standalone `test-renderer-model` target lists it explicitly alongside the
animation/interpolation units. Keep this dependency explicit: these tests intentionally avoid linking the full geoset/render path.
For runtime cheat verification, enable `sv_cheats`, run `day` and `night`, and confirm the HUD clock, DNC lighting, sight,
regeneration, and time-of-day event consumers all follow the new phase.

The generic client tests cover preservation of the player-stat pair containing the environment-phase slot and conversion of a bound sprite
stat into an `@ratio` animation selector. Runtime verification should additionally confirm that the race-specific clock model tracks
JASS time changes immediately, terrain and units transition continuously through dusk/night/dawn, `SuspendTimeOfDay(true)` freezes
both clock and lighting, an `AIct`/Moonstone-style item switches the clock model to its authored false-time sequence then returns to
the frozen canonical phase on expiry, and maps without DNC models retain the legacy fixed lighting.

## See Also

- [Environment Lighting](../../architecture/environment-lighting.md)
- [Fog And Cinematics](fog-and-cinematics.md)
- [JASS Native Coverage](https://github.com/saschb2b/open-work-work/blob/main/games/warcraft-3/jass-native-coverage.md)
- [HUD Media Lifetime](hud-media.md)
- [Server-Authored UI Payloads](../../architecture/ui-payloads.md)


## Shadow Meld consumer

[Shadow Meld](shadowmeld.md) reads the effective phase through `G_IsNight()` for invisibility and availability of
the Hide order. Its per-unit Day/Night Duration counter fills at night and drains in daylight.

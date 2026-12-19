# Alerts, Recent Transmissions, And Minimap Pings

## Contract

Warcraft III location-bearing notifications are local presentation layered over authoritative simulation events. Open Work Work keeps four concerns separate:

```text
simulation event / JASS native
    -> game calls generic gi.MinimapPing
    -> reliable svc_minimap_ping packet
    -> client/cl_minimap.c
       -> temporary minimap indicator
       -> eight-entry recent-alert history
       -> Space recall through the normal camera-position path
```

The server does not move the camera when an alert is emitted, and a ping does not change fog or selection. Recent-alert state is client-local and is not added to `playerState_t`/`entityState_t`.

The wire contract is the existing generic `svc_minimap_ping` message: world position, lifetime, RGBA color, and behavior flags. The packet keeps its existing layout and uses the client's generic marker sizing. The authored alert model name is the server-owned `CS_MINIMAP` configstring, following Quake's `CS_SKY` pattern; `client/cl_minimap.c` loads it through the normal configstring lifecycle. No minimap state belongs to a game UI library.

Ordinary minimap unit/building contacts are not pings. Warcraft III assigns its contact classes to the generic three-bit `EFX_GAME_VARIANT_*` payload in `entityState_t.effect_flags`; shared/client code carries that payload opaquely and the WC3 renderer interprets it. See [minimap markers](minimap-markers.md). A ping is a transient attention event, analogous to `svc_sound`, and therefore does not use the automatic-contact variant or survive save/load.

## Producers

`G_SendMinimapPing()` in `game/world/g_minimap.c` sends only the generic ping packet. The ping model is `MinimapIndicator` from `war3skins.txt`, which retail sets only in `[Default]` (`UI\Minimap\Minimap-Ping.mdl`); `G_PublishMinimapIndicator()` writes it to `CS_MINIMAP` once, from `G_LoadMap`. Writing it per ping broadcast every ping, enemy pings too, to every client ([#2207](https://github.com/saschb2b/open-work-work/issues/2207)). An empty model path leaves the client with its generic colored marker.

The following high-confidence gameplay completions also call `G_SendOwnerMinimapAlert()` and therefore enter recent-alert history:

| Event | Stored location |
| --- | --- |
| construction completes | completed building `s.origin2` |
| unit training completes | completed unit `s.origin2` |
| research completes | researching producer `s.origin2` |

A completion ping is `PingColor` (green) for 1.35 seconds, [measured](#measured-in-1292) for a finished building; training and research share the call and are not measured.

Attack alerts are also produced by the WC3 game module. Every hit on a unit passes `T_DamageInternal` (`s_attack.c`), which calls `G_WC3_AttackAlert()` before it applies the damage, whether a weapon, a splash, a spell or a script dealt it; only a buff's damage over time (`T_DamageTick`) is silent ([measured](#which-damage-alerts)). A qualifying remote alert:

- resolves `AttackNotifyDelay` and `AttackNotifyRange` from the active Misc data (`Units\MiscData.txt`: 30 and 1250), with the same stock fallbacks, and waits [1.25 times the delay, at most 18 seconds](#how-often-an-attack-alerts) before the next alert of its kind;
- leaves the message area untouched for all four attack-alert kinds (own unit, own town, allied unit, and allied town).
  In Lost Temple's `input-alerts.j` stages 3–5, retail showed the chat lines alone, an isolated `KillUnit` produced no
  attack message, and an isolated allied Town Hall hit flashed and pulsed on the minimap without a message
  ([#2073](https://github.com/saschabecker/open-work-work/issues/2073)). Direct positive allied-unit captures in 1.29.2
  ([#2810](https://github.com/saschabecker/open-work-work/issues/2810)) also played `AllyUnderAttackSound` and pulsed red
  converging wedges on the minimap with no `Allyunderattack` text;
- uses the recipient's race/map skin `UnderAttackSound` or `TownAttackSound` for the victim's owner;
- classifies town alerts by authored building status (`G_UnitIsBuilding`) excluding uprooted Night Elf Ancients
  (`!S_AncientHasRootAbility || S_AncientIsRooted`), ignoring runtime `UnitAddType`/`UnitRemoveType(UNIT_TYPE_STRUCTURE)`;
- notifies allies with `AllyTownUnderAttackSound` on allied buildings whenever `owner -> recipient` carries
  `ALLIANCE_HELP_REQUEST` and `recipient -> owner` carries `ALLIANCE_HELP_RESPONSE` (neither `ALLIANCE_PASSIVE` nor
  `ALLIANCE_SHARED_VISION` is required, and both enemy players and Neutral Hostile trigger it);
- notifies allies with `AllyUnderAttackSound` on allied non-buildings (units, workers, Heroes) **only** when
  `owner -> recipient` also grants `ALLIANCE_SHARED_ADVANCED_CONTROL` alongside `ALLIANCE_HELP_REQUEST` /
  `ALLIANCE_HELP_RESPONSE`. Ordinary allies (including computer wave/lane-creep players, Heroes, and `ALLIANCE_SHARED_CONTROL`
  without advanced control) stay silent on non-building hits;
- keeps four independent per-kind cooldowns (own unit, own town, ally unit, ally town);
- emits a `PingAttackColor` (red) ping for 2.8 seconds ([measured](#measured-in-1292)) with `MINIMAP_PING_REMEMBER`, using the recipient's `MinimapIndicator` model, so only notifications which survive range/cooldown filtering enter the existing eight-entry Space history;
- never changes the ordinary minimap contact, fog, selection, or camera position.

The following compatibility choices remain marked in code with `BZ_COMPAT_GUESS` because their full runtime rules still need follow-up work:

1. Retired: which attacks stay silent near the view and near the last alert is [measured](#how-near-an-attack-stays-silent).
2. Retired: all four alert kinds (own unit, own town, ally unit, ally town) are [measured](#ally-and-own-attack-alerts-in-1292) apart.
3. Retired: town classification is [measured](#ally-and-own-attack-alerts-in-1292) as authored `isbldg` excluding uprooted Ancients, unaffected by runtime `UNIT_TYPE_STRUCTURE`.
4. Retired: the attacked signal's colour is `[PingColor] PingAttackColor` and its lifetime is [measured](#measured-in-1292).
5. Retired: which damage alerts is [measured](#which-damage-alerts).
6. Retired: positive allied-unit alerts in 1.29.2 [emit no advisor text](#ally-and-own-attack-alerts-in-1292), and `G_AttackAlertShowAllyUnitAdvisor` was removed.
7. Retired: `UnitIgnoreAlarm` silences no alert ([Unit alarms](campaign-ai-model-cinematic.md#unit-alarms)).

These guesses are confined to the attack-alert call site and `g_minimap.c`; replacing any of them after direct retail capture must not require changes to generic damage or ordinary minimap contact rendering. The generic ping packet intentionally retains its stable position/lifetime/RGBA/flags layout; matching a unit, building, or Hero alert to its WC3 contact footprint would require an approved wire-format change. Hero-revive and building-morph completion alerts remain separate work.

## Measured in 1.29.2

Retail 1.29.2 under Wine, the minimap recorded with `ffmpeg -f x11grab` at 30 frames a second from Xvfb, Echo Isles
with a spliced script: Player 0 recoloured blue (Player 1 brown), a Farm with a 3-second build time (`maptool -objects
... -obj hhou.ubld=3`), a Player 1 Grunt attacking a Footman far from the camera, `PingMinimap` at 1 and 3 seconds,
`PingMinimapEx(..., 3, 255, 255, 0, true)`, and an Alt-click on the world sent through XTest.

| Ping | Colour | Visible | Duration here |
|---|---|---|---|
| A building finished | green, `[PingColor] PingColor=255,0,255,0` | 1.53 s | 1.35 s |
| An attack far from the camera | red, `PingAttackColor=255,255,0,0`, not the owner's blue | 2.95 s, twice | 2.8 s |
| Alt-click (signal) | the pinging player's colour (blue) | 5.13 s | 5 s |
| `PingMinimap(x, y, 1)` / `(x, y, 3)` | green, `PingColor` | 1.2 s / 3.17 s | as given |
| `PingMinimapEx(..., 3, 255, 255, 0, true)` | the given yellow | 3.27 s | as given |

Each ping stays visible about 0.2 s past its duration (the two `PingMinimap` calibrate it), so the durations here are
the visible times less that, in `g_minimap.c`. `PingAdvisorColor` (yellow) and `PingWaypointColor` (white) were not
seen. The same attack alerted again 19.2 to 19.6 seconds after the first in all three runs
([how often an attack alerts](#how-often-an-attack-alerts)).

`wc3_minimap_ping.*` (`games/warcraft-3/game/tests/t_minimap_ping_kinds.c`) holds each kind's colour from a Misc table
of its own and retail's, and its duration; `net.minimap_ping_model_is_drawn_in_the_ping_color`
(`tests/test_net_minimap_ping_tint.c`) the tint.

### The ping's model

`Minimap-Ping.mdl` (war3skins `MinimapIndicator`) has six sequences: `Birth` (0–1333 ms), `Stand` (1500–2333),
`Death` (2500–2833), `AllyPing Birth` (3000–3833), `AllyPing Stand` (4000–4833) and `AllyPing Death` (5000–5333), all
on its four textures `UI\Minimap\ping2/4/5/6.blp` (`mdxtool --info`). Measured 2026-12-13 on a probe map
(`tools/oww.py retail --driver`, 800x600, the minimap shot every 0.17 s): `PingMinimap(x, y, 3)`, then
`PingMinimapEx(x, y, 3, 255, 255, 0, true)`, then a Grunt attacking a Footman far from the camera.

| Ping | 1.29.2 |
|---|---|
| `PingMinimap` | a ring with four dots, pulsing (a wider ring every 0.83 s) from the first frame: `Stand` |
| An attack alert | red wedges converging from the minimap's corners over about 0.5 s around a small ring, then the ring with dots: `Birth`, then `Stand` |
| `PingMinimapEx` with extra effects | a `!`, a circle expanding from it to about the minimap's size over about 0.7 s, then the `!` in a small pulsing ring: `AllyPing Birth`, then `AllyPing Stand` |

The end, measured 2026-12-13 with the minimap recorded at 60 frames a second (`tools/oww.py retail --video
F.mkv --video-crop 160x150+0+450 --video-fps 60`, then the frames counted): 2 s pings of each kind keep their
`Stand` or `AllyPing Stand` for exactly 2.0 s, then shrink and fade out over about 0.2 s (2.18 to 2.23 s visible in
all): the model's `Death` and `AllyPing Death`, whose last 0.1 s is fully transparent. That is the "about 0.2 s past
its duration" above. `PingMinimapEx(..., false)` is the plain ring in the given colour (`Stand`, no `!`, no circle):
only extra effects play the `AllyPing` sequences.

The game says which kind a ping is (`MINIMAP_PING_ALERT`, `MINIMAP_PING_EXTRA_EFFECTS`, which the signal sends too,
protocol 53) and the game's renderer plays the sequences (`wc3_minimap_ping_anims` in
`games/warcraft-3/common/minimap_render.h`, `R_DrawMinimapPing`), each from the ping's start on the client's clock.
The client hands the renderer the ping's end (`drawMinimapPing_t.end_time`) and keeps the slot while
`re.DrawMinimapPing` answers that something is left to draw: the death plays from the end, and a model without one
ends there. The client dropped every ping at its duration until #749. The signal's opening is inferred from the
earlier run's "as the signal ping's birth does"; this probe did not Alt-click. Tests:
`games/warcraft-3/game/tests/t_minimap_ping_sequences.c`, `renderer_game.minimap_ping_fades_out_*`
(`tests/test_renderer_minimap_ping.inc`) and `net.minimap_ping_stays_while_the_renderer_draws_its_end`
(`tests/test_net_minimap_ping_death.c`).

## JASS Minimap Pings

`PingMinimap(x, y, duration)` sends the generic packet in `PingColor` (green, as measured) but does **not** add an automatic recent-alert entry. In a `GetLocalPlayer()` context Open Work Work targets that represented player; with no local-player context it sends the presentation to all connected game clients, matching a native invoked on every retail client.

`PingMinimapEx(x, y, duration, red, green, blue, extraEffects)` transports clamped RGB values and `MINIMAP_PING_EXTRA_EFFECTS`. The generic marker uses the color and adds an outer pulse for extra effects. The authored `Minimap-Ping.mdl` (four plain textures, no team colour) is drawn tinted by the packet color through `drawMinimapPing_t.tint`, as 1.29.2 tints it, in the sequences [its kind plays](#the-pings-model).

## Minimap Projection And Drawing

`refExport_t.WorldToMinimap` is the renderer-side inverse companion of `TraceMinimap`. `R_WorldToMinimap()` calls the same `R_MinimapPointForWorld()` helper used by minimap camera/click projection, so pings and clicks share one world/minimap transform instead of duplicating map-coordinate math in JASS or UI code.

For rectangular Warcraft maps, world-space minimap content must **not** be stretched across the whole square HUD frame. Warsmash computes a centred `minimapFilledArea` using `max(worldWidth, worldHeight)`: the authored minimap texture still fills the complete frame, while fog, units, camera geometry, clicks, and alert pings use the aspect-preserving content rectangle. Open Work Work mirrors that contract through `WC3_MinimapContentRect()` and stores that rectangle in `tr.minimapRect` after WC3 draws the minimap. Without this inset, the alert's world coordinate is correct (so Spacebar recall is correct) but its visual ping is displaced relative to the authored map/fog on non-square maps.

`client/cl_minimap.c` stores up to 16 simultaneously active visual pings. Sixteen is an Open Work Work implementation cap, not a retail Warcraft constant. When all slots are occupied, the oldest active visual ping is replaced. Lifetime uses the normal advancing `cl.time` clock.

`FT_MINIMAP` invokes `CL_LayoutDrawMinimap()`, which first asks the game renderer to draw terrain, fog, entities, and camera bounds, then draws active attention markers. The first client refresh registers `CS_MINIMAP`, and later configstring replacements release and replace its model. When #2207 moved the string to signon, it arrived before the late-update hook and the initial refresh omitted its model. All three ping variants used the fallback and filled the view because its pixel lengths were passed as FDF lengths.

An empty or unavailable model uses the generic colored cross. Its dimensions are converted from window pixels through the UI canvas before drawing. The stable packet carries no marker-size field. With the stock indicator loaded, the game renderer plays its authored sequences and sizes.

On the 1024×768 Lost Temple input probe, the restored ordinary marker has a roughly 31 px inner ring and a
visible outer pulse about 62 px across. The extra-effects opening reaches roughly 112 px across near 0.6 s
in both engines, then fades to the streak before the smaller pulse returns. The scripted attack alert draws
rotating wedges that converge on the attacked point, with an alternate offscreen target showing the same
motion independent of the camera box. The command-to-alert delay still differs in the original stage 3
timing. Registration leaves both the attack trigger and camera recall unchanged.

`MDLX_DrawSpriteTinted()` temporarily replaces `tr.viewDef`. Because minimap pings are drawn after the world, it must restore the previous `tr.viewDef` after its sprite pass; otherwise a post-world sprite can corrupt renderer state expected by subsequent HUD/overlay work.

### Camera outline and portrait view ownership

`R_DrawMinimapCameraRect()` centres an upright rectangle on the camera target. For each viewport corner,
measure the XY displacement from the start of its screen ray (clip-space depth zero) to the target-height
plane. Take the axis-aligned span of those four vectors and centre it on the target, on the scale of the playable
area's overlay. The box is then fitted to the whole minimap picture, not to the overlay, one axis at a time
(`R_MinimapCameraBounds`, `R_MinimapOutlineEdges` in `renderer/r_draw.c`):

- **An axis the view covers entirely** is clamped to the picture. The left line lands on the picture's first column
  and the bottom line on its last row. The right and top lines land one past the picture and are not drawn.
- **An axis the view covers only in part** keeps its true edges. An edge past the picture is not drawn, and the
  sides stop at the picture's border.

At 800×600 the picture covers columns 9..148 and rows 455..593. Row 454 is black.

Measured on 1.29.2 with `tools/parity/probes/outline-edges.j` (#1206), on `maptool -newmap`'s square 64×64 map:

| View | 1.29.2 |
|---|---|
| Camera at each camera bound | Only the three edges on the picture are drawn. No line at x=9, x=148, y=455 or y=593. |
| 10000 away at the centre | Lines on x=9 and y=593 only |
| 10000 away at (−1500, 800) | Only the true right and bottom lines, at x=139 and y=591. No line at x=9. |

Clamping every axis drew each clipped edge on the picture's border, and the top one on the black row 454. A cap at
the picture's size, centred on the target, fits the centre view but puts the off-centre right line at x≈123.

On a letterboxed narrow map (#1199, the seven Shades of #1187 with no `SetCameraBounds`) the view covers the whole
picture on both axes, so retail draws x=9 and y=593, far outside the 2:1 band at y=489..558. With bounds of twice
that size the lines sit at y=484 and 563, inside the picture. 1.29.2 caps `CAMERA_FIELD_TARGET_DISTANCE` at 10000
and we do not yet (#1305).
Using the four absolute ground hits makes the box too wide and pulls it towards the far edge. A ray cut
short by the far clip contributes the vector from the far endpoint back to the eye. There is no grey frame around the minimap
either: retail's minimap meets the console art directly, so `R_DrawMinimapBorder()` was removed. It skips views marked
`RDF_NOWORLDMODEL` or `RDF_NOFRUSTUMCULL`. The selected-unit portrait can render before the minimap, so
`R_RenderFrame()` in `renderer/r_view.c` must restore the previous `tr.viewDef` after a no-world scene, including
the entity-camera early return. World renders retain their new view for later HUD consumers.

The 1.29.2 check is `tools/parity/probes/minimap-outline.j` on Borderlands (#1141). The four Barracks
stay put as distance, rotation, field of view, tilt and target change every three seconds. At 800×600
the default outline spans x=62…95, y=514…533. At 1280×720 it spans x=229…280, y=617…639.
To enlarge the measurement, narrow the displayed world to 5376 units square at 1920×1080.
At distances 825, 1650 and 2475 the differences between opposite line coordinates were 58×25,
129×55 and 200×84 pixels. A quarter turn gave 55×128. Adding 500 to the camera height left the
outline in place. Far clips of 500, 1000 and 2000 gave 34×12, 68×24 and 136×92.

A bounded Human02 trace confirmed the missing outline was caused by the portrait leaving flags `0x2d` and its small
viewport in `tr.viewDef`; the minimap returned before projecting any corners. Minimap clicks still moved the camera.
Restoring the world view produced flags zero and four projected corners, with the outline visible under both ROC and
TFT archives. `git blame` traces the entity-camera early return to `b6349c392`; GL viewport restoration alone did not
restore the renderer's camera state.

`make test-renderer-view` exercises the production frame function with mocked game/GPU passes: authored portrait
cameras, missing model cameras, empty entity-camera scenes, ordinary no-world scenes, and subsequent world frames.
Removing view restoration makes all four no-world cases fail. For visual verification, load Human02 with a bounded
frame limit, skip its intro via `cinematic stop` after connection with cheats enabled, and capture the HUD with a unit
selected. See [renderer view ownership](../../renderer-backend.md#view-ownership).

## How often an attack alerts

`Units\MiscData.txt` says `AttackNotifyDelay=30.0` ("seconds between attack notifications"; `MiscMetaData.slk` row
`ande`, a World Editor gameplay constant a map sets in `war3mapMisc.txt`), yet 1.29.2 alerts again sooner. Measured
2026-12-13 on a probe map (`tools/oww.py retail --driver`, 800x600, the minimap shot every 0.26 s): six Grunts
hitting a paused Footman far from the camera, healed every 0.02 s, with `maptool -misc ... -set
Misc.AttackNotifyDelay=N` for each run. The gaps are between the frames where each alert's converging wedges begin.

| `AttackNotifyDelay` | Gaps between alerts (s) |
|---|---|
| 2 | 2.5 to 3.5, mostly 3.1 |
| 5 | 6.21 to 6.53 |
| 10 | 12.40 to 13.01 |
| 20 | 18.23 to 18.71 |
| 30 (stock, no `war3mapMisc.txt`) | 18.23, 18.65 |
| 50 | 18.16 to 18.62 |

An alert waits 1.25 times the delay, at most 18 seconds (and [3 at least](#how-near-an-attack-stays-silent) at one
place), and comes with the first hit after that: one Grunt, a hit every 1.6 s, alerted every 19.0 to 19.3 s (12
swings). The wait counts from the last alert, so a unit hit without pause alerts again and again. A Farm attacked 5 s
after the Footman alerted at once, and each kept its own rhythm: a unit alert and a town alert wait apart. All four
kinds (own unit, own town, ally unit, ally town) were subsequently [measured
apart](#ally-and-own-attack-alerts-in-1292) (`G_AttackAlertKind`). Why 1.25 and 18 is not known; the code holds them
as `WC3_ATTACK_NOTIFY_DELAY_SCALE` and `WC3_ATTACK_NOTIFY_WAIT_MAX` (`g_minimap.c`). Test:
`games/warcraft-3/game/tests/t_attack_alert_repeat.c`.

### Ally and own attack alerts in 1.29.2

Measured 2026-12-18 across six probe maps (`tools/oww.py retail --fullscreen --size 800x600 --video ... --audio ...`,
cross-correlating recorded audio against `Sound\Interface\Warning\Human\Knight{Unit,Town,Ally,AllyTown}Attack1.wav`
and checking minimap red wedges and HUD message pixels; camera at `(-2200, -2200)`, combat at `(2200, 2200)` unless noted):

| Case | 1.29.2 sound | Red minimap ping | Advisor text |
|---|---|---|---|
| Own Footman / Paladin vs enemy player or Neutral Hostile | `UnderAttackSound` | yes | none |
| Own Farm / Town Hall vs enemy player | `TownAttackSound` | yes | none |
| Ally Footman / Paladin / Peasant vs enemy player, enemy Hero, or Neutral Hostile (all ordinary ally flags including `PASSIVE`, `HELP_REQUEST`, `HELP_RESPONSE`, `SHARED_VISION`, `SHARED_XP`, `SHARED_SPELLS`, `SHARED_CONTROL`, near or far from ally Town Hall) | none | no | none |
| Ally Footman / Paladin with `owner -> recipient` `ALLIANCE_HELP_REQUEST` + `ALLIANCE_SHARED_ADVANCED_CONTROL` and `recipient -> owner` `ALLIANCE_HELP_RESPONSE` (even without `PASSIVE`, `SHARED_VISION`, or `SHARED_CONTROL`) | `AllyUnderAttackSound` | yes | none |
| Ally Footman with `ALLIANCE_SHARED_ADVANCED_CONTROL` but missing `HELP_REQUEST` or `HELP_RESPONSE` | none | no | none |
| Ally Farm / Town Hall / Guard Tower / constructing Farm vs enemy player or Neutral Hostile, with `owner -> recipient` `ALLIANCE_HELP_REQUEST` and `recipient -> owner` `ALLIANCE_HELP_RESPONSE` (with or without `PASSIVE` or `SHARED_VISION`) | `AllyTownUnderAttackSound` | yes | none |
| Ally Town Hall with only `HELP_REQUEST` or only `HELP_RESPONSE` | none | no | none |
| Own / ally Footman after `UnitAddType(u, UNIT_TYPE_STRUCTURE)` | `UnderAttackSound` / none | yes / no | none |
| Own / ally Farm after `UnitRemoveType(u, UNIT_TYPE_STRUCTURE)` | `TownAttackSound` / `AllyTownUnderAttackSound` | yes | none |
| Ally uprooted Tree of Life (`etol` after `unroot`) | none | no | none |
| Own Footman or Ally Farm with `UnitIgnoreAlarm(u, true)` (`UnitIgnoreAlarmToggled == true`) | `UnderAttackSound` / `AllyTownUnderAttackSound` | yes | none |
| `UnitDamageTarget` on own Footman (`attack=true` and `attack=false`) | `UnderAttackSound` | yes | none |

Additional range and cooldown observations from the same probes:

- **Independent cooldowns:** With `AttackNotifyDelay=3.0` (cooldown ~3.75 s), own unit then own town (distance 1000 or 1400),
  own town then ally town (distance 1000, 1400, or 4400), and ally unit then ally town (distance 4400) all alerted 1.4–1.7 s
  apart without waiting on each other. Same-kind second alerts stayed suppressed even at distance 4400.
- **Nearby cross-kind suppression:** When a second alert of a different kind landed 300–350 world units from a recent alert
  (own town then ally town at 350; own unit then ally town at 300), it stayed silent during the active wait, whereas 1000 units
  alerted immediately. [Narrowed down since](#how-near-an-attack-stays-silent).

Tests: `games/warcraft-3/game/tests/t_ally_attack_alerts.c`, `games/warcraft-3/game/tests/t_attack_alert_text.c`, and
`games/warcraft-3/game/tests/t_game.c`.

### Which damage alerts

Measured 2026-12-19 in 1.29.2 at 800x600 (`tools/oww.py retail` with `tools/parity/probes/step-shots-driver.py`) on an
empty map with `[Misc] AttackNotifyDelay=1`: one thing each 5 s happened to a unit of Player 0 far from the view, and a
shot of the minimap showed the red ping or not (`alert-sources.j`, `alert-spells.j` and `alert-ticks.j`). Only weapon
hits alerted here ([#2959](https://github.com/saschb2b/open-work-work/issues/2959)).

| | 1.29.2 |
|---|---|
| `UnitDamageTarget` by an enemy or a creep: 5, 0 or -5, with or without the attack flag, of any type, lethal, at an invulnerable unit | alerts |
| `UnitDamagePoint` | alerts |
| A weapon's hit, the Mortar Team's splash, Thorns | alerts |
| Storm Bolt, Chain Lightning, Frost Nova, Carrion Swarm, Thunder Clap, War Stomp, Cluster Rockets, Fan of Knives, Mana Burn | alerts |
| Blizzard, Rain of Fire, Flame Strike and the ground it leaves burning, Death and Decay, Immolation, Life Drain | alerts, as long as it hurts |
| The cast of Slow, Sleep, Entangling Roots, Shadow Strike, Soul Burn, Acid Bomb, Parasite, Phoenix Fire, Doom, Hex, Banish, Faerie Fire, Purge, Curse, Cripple, Cyclone; Disease Cloud's first touch | alerts |
| The damage over time of Entangling Roots, Shadow Strike, Soul Burn, Acid Bomb, Parasite, Disease Cloud, Phoenix Fire, Doom, Slow Poison and Envenomed Spears | silent |
| The cast of Silence | silent |
| A magical hit on a spell-immune unit; damage by the unit's own player or by Neutral Passive | silent |

Damage over time goes through `S_SpellTickDamage` (`s_human_abilities.c`) here. The binary has one flag for damage
without an alert and one for damage without an alert or an answer (`CBuffLifeDoT`), and both occur: `tick-reaction.j` took the source 1,000 away after a spell landed, put the victim and a friend 250 from it back to idle
and watched what the ticks alone set off.

| Damage over time of | The victim | Its friend |
|---|---|---|
| Soul Burn, Parasite, Slow Poison | goes for the source | stays |
| Entangling Roots | is held | stays |
| Shadow Strike, Acid Bomb | goes | goes (`TICK_ANSWERED`) |
| Disease Cloud | goes | goes; it has the buff itself |
| Envenomed Spears, Phoenix Fire, from a flying source it cannot hit | stays | stays |
| none, but one hit by `UnitDamageTarget` | goes | goes |

The friend came for every one of them here, and a Footman fled from a flying source. Burning Oil, Liquid Fire, Breath of Fire and what Rain of Fire leaves on a unit are treated as
the same class without a measurement of their own. The casts that only lay a buff alert through the
[hit for nothing](status-effects.md#the-hit-for-nothing-before-a-spell) a spell at a unit begins with
([#3103](https://github.com/saschb2b/open-work-work/issues/3103)).

Tests: `games/warcraft-3/game/tests/t_damage_alerts.c`.

## How near an attack stays silent

Two distances silence an attack, both measured to the victim's edge: the distance to its centre less its collision size
(`G_UnitCollision`). Measured 2026-12-19 in 1.29.2 at 800x600 on an empty map (`tools/oww.py retail` with
`tools/parity/probes/step-shots-driver.py`; a shot of the minimap shows the red ping or not).

**From the view.** An attack stays silent within `AttackNotifyRange` of the point the view looks at, and at most 1000
(`WC3_ATTACK_NOTIFY_RANGE_MAX`). `attack-alert-size.j` hit units of four sizes, 4 apart:

| Victim (collision) | range 900: silent at, alert at | range 1250 (stock): silent at, alert at |
|---|---|---|
| Peasant (16) | 916, 920 | 1016, 1020 |
| Footman (31) | 931, 935 | 1031, 1035 |
| Farm (72) | 972, 976 | 1072, 1076 |
| Ancient Protector (144) | 1044, 1048 | 1144, 1148 |

- `attack-alert-range.j` gave the same line for a Footman to the east, north, south, west and north-east, so it is a
  circle. At range 500 it lay between 520 and 540, and at 3000 where it lies at 1250.
- Whether the victim is on the screen does not matter. At range 500 a Footman in plain view 540 away alerted, and at
  1250 one off the screen 1000 to the south did not.

**From the last alert.** For 3 seconds after an alert nothing within 600 of its victim alerts, of any kind
(`WC3_ATTACK_NOTIFY_NEAR_RANGE`, `WC3_ATTACK_NOTIFY_NEAR_TIME`). `attack-alert-near.j` and `attack-alert-gap.j`:

| | Silent | Alerts |
|---|---|---|
| a Footman 1.5 s after a Farm | 628 away | 634 |
| a Farm 1.5 s after a Footman | 670 | 674 |
| a Farm 250 from a Footman, later by | 2.95 s | 3.05 s |

- 3.00 s was silent in one run and an alert in another.
- `AttackNotifyRange` (600, 1250, 2500) and `AttackNotifyDelay` (4, 10) do not change it.
- It also explains the 3.1 s between repeats at `AttackNotifyDelay=2` [above](#how-often-an-attack-alerts), where the
  wait alone is 2.5 s.

`G_AttackAlertCanNotify` (`game/world/g_minimap.c`) checks both for each recipient. Before, only `AttackNotifyRange`
counted, to the centre and with no limit, and one fight beside a building gave a unit alert and a town alert at once
([#2867](https://github.com/saschb2b/open-work-work/issues/2867)). Test: `t_attack_alert_range.c`.

## Recent Alert History And Space

The generic minimap client keeps the latest eight positions from packets carrying `MINIMAP_PING_REMEMBER`. New entries are inserted newest-first and evict the oldest when full.

Space behaviour is:

```text
new alert A, then B, then C
Space -> C
Space -> B
Space -> A
Space -> C  (wrap)
```

If a new alert arrives during traversal, the cursor resets so the next Space goes to that newest alert. SDL key-repeat is consumed without advancing the cursor, so holding Space does not race through the history.

`CL_MinimapKeyEvent()` consumes Space only while recent history exists, then calls `CL_SetCameraPosition()`, preserving local prediction, replicated camera-bounds clamping, and the normal `clc_camera_position` server update. It stores coordinates rather than entity pointers, so a source may die or be removed without invalidating history.

## `SetCameraQuickPosition`

`SetCameraQuickPosition` remains non-moving server-side state in `game/api/api_camera.h`. It records `client->camera.quick_position` and does not move the current camera.

When recent history is empty, WC3's normal `SPACE "cmd quickcamera"` binding invokes `CMD_QuickCamera`. It reads
the server-side quick position when one is set. Otherwise it uses the start location assigned to that player,
which can differ from their player slot. Both use `G_ClientSetCameraPosition()` for the map bounds and normal camera
update. In the Lost Temple replay (#2007), player 0 was assigned to start location 1. Space returned from the
script's 1280/-6832 camera target to the original -6768/-2736 trace (rounded by the probe).

In `input-quick-recall` (#2475) ordinary and flashy script pings leave the quick position at (1984, −6528).
An off-screen attack takes priority at (4528, −5584). After a second quick position is set, all three Space
presses with a pan back between them return to (688, −6336) in 1.29.2. The setter therefore sends a reliable
`MINIMAP_PING_RESET_RECALL` to that seat. It clears the client's recall count and cursor while leaving visible
markers and minimap dragging alone. A later alert begins a fresh history.

`CL_ClearState()` calls `CL_ClearMinimap()` directly to clear active pings, history, and dragging across disconnect/map resets; scripted quick-position state remains server-owned.

## Engine Boundary

Shared additions are intentionally content-neutral: `game_import.MinimapPing` sends `svc_minimap_ping`, `CL_ParseMinimapPing` owns transient state, and `refExport_t.WorldToMinimap` projects a world point through the renderer's current minimap. Warcraft-specific producers, skin lookup, and alert policy remain under `games/warcraft-3/`.

## Known Gaps

- spells that only lay a buff on an enemy, most of which alert at the cast in 1.29.2 ([below](#which-damage-alerts));
- hero-revive and building-morph completion alert policy.

Do not fill these gaps by guessing constants.

## Verification

`tests/test_net.c` covers valid and truncated `svc_minimap_ping` packets. `games/warcraft-3/game/tests/t_game.c` covers owner targeting, duration/color/flags, optional model registration, and the disconnected-client inverse path.

Recommended runtime checks when testing manually:

1. Complete a building off-screen, confirm the minimap indicator, then press Space and verify the camera centres on the building without changing selection.
2. Complete more than eight location-bearing notifications and verify Space walks newest to oldest, retaining only the latest eight.
3. Complete a trained unit and verify the remembered point is the spawned unit location.
4. Complete research and verify the remembered point is the researching building.
5. On a rectangular map, call `PingMinimap` at several known world points and verify the indicator aligns with the authored minimap/fog reveal inside the centred aspect-preserving content area, then verify it expires independently of recent-alert history.
6. Call `SetCameraQuickPosition` with no automatic alert history and verify assignment does not move the camera, then Space recalls it.
7. Verify a ping in fog does not reveal terrain or units.

See also: [Triggered Dialogue](triggered-dialogue.md), [Cinematics And Camera](cinematics.md), [Sound architecture](../../architecture/sound.md), and [Server-Selected Presentation Effects](../../architecture/server-selected-effects.md).

## Interactive signal cursor

`cmd signal` (default Alt+G) pushes a transient signal overlay. A world/entity
or minimap click emits the existing ally ping; Esc/right click cancels without
losing the underlying target or item-drag command. Minimap clicks carry a
generic point-routing flag and do not recenter/drag the camera. Signal cursor
color follows the player's skin-resolved TeamColor image; see
[cursor mode and color evidence](cursor-rendering.md#signal-overlay-and-dynamic-color).

The ping is the pinging player's colour for 5 seconds ([measured](#measured-in-1292)), on its own and each passive
ally's minimap. HUD signal-button wiring remains separate presentation work.

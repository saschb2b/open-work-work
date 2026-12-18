# Command feedback

## Point confirmation

Warcraft point-order acknowledgement uses `UI\Feedback\Confirmation\Confirmation.mdx` as a transient client-local effect. The server emits only the accepted world point and whether the accepted command is an attack-point command; the client reuses the loaded model, grounds it to the WC3 support surface at that point, advances the authored animation by elapsed time, and drops it after the existing one-second confirmation lifetime. Ordinary terrain uses the heightmap; live walkable destructables such as bridges reuse the renderer's `RF_GROUND_CONFORM` path so authored MDX deck geometry can raise the marker above the terrain below it.

- ordinary Move/SmartPoint, Rally point, Patrol, and successful point-target spells use green `(0,255,0)` tint;
- explicit Attack-to-point / attack-move uses red `(255,0,0)` tint;
- entity-target Smart clicks use the separate widget-indicator path described below;
- the confirmation is independent of persistent Rally/waypoint presentation.

In Battle Tanks AI Evolution (#2732), a right-click at screen (800, 440) on a 1280×960 view centred
on (0, −768) picked a tree at (256, −1088). Retail 1.29.2 sent the light tank a Smart point order
at (334.085, −887.688) and showed green arrows. We used to walk toward the trunk with no feedback.
When the [tree click](order-queue.md) produces only point orders, `CMD_Smart` confirms the traced
ground position once for the selection. A worker that accepts the tree still gets the widget indicator.
`wc3_smart_canopy` checks the issued points and the recipient of the single confirmation.

The generic temporary-event IDs append `TE_ATTACK_CONFIRMATION` after the pre-existing event values so existing missile/impact protocol numbers do not change.

### Walkable bridges and elevated surfaces (measured in 1.29.2)

Measured in Warcraft III 1.29.2 (`1024x768`, default camera centered on `(0, 0)`, distance `1650`, AoA `304°`, FoV `70°`) with an elevated curved stone bridge `YT16` (`CityBridgeLarge0`, walkable geoset 1 deck rising from `z = +182.2` to `+280.9` above `z = 0` terrain; `walkable = 1`, `selectable = 0`, `targType = bridge`):

| Action (screen pixel) | Retail 1.29.2 result |
|---|---|
| Right-click on bridge crown `(512, 290)` | `POINT smart (851971)` at `(0.000, -139.778)` — camera-ray hit on the arched deck, green 3-arrow confirmation upright under cursor |
| Right-click on south slope `(512, 384)` | `POINT smart (851971)` at `(0.000, -280.475)` — upright green confirmation at the sloped deck height |
| `M` + click, `A` + click, `P` + click at `(512, 290)` | `POINT move (851986)` / `POINT attack (851983)` (red arrows) / `POINT patrol (851990)` at `(0.000, -139.778)`; Attack-Move falls through walkable bridges instead of targeting the bridge widget |
| Blizzard AoE hover & click at `(512, 290)` | Blue AoE circle drapes over the arched bridge deck centered at `(0.000, -139.778)`; units inside tint green while the bridge surface does not |
| Barracks `Y` + click on bridge at `(512, 384)` | `POINT setrally (851980)` at `(0.000, -280.475)` (`GetUnitRallyDestructable == null`), green arrows + rally flag standing on the deck |

Implementation contract (`#2797`):

- `R_TraceLocation` (`games/warcraft-3/renderer/r_game.c`) traces both terrain heightmap and visible `RF_GROUND_SURFACE` walkable MDX geometry (walkable destructables and `Doodads.slk` `walkable=1` doodads) and returns the closest hit along the camera ray.
- `G_SendPointConfirmation` sends `M_GroundSupportHeight(point)` in the existing `PF_POSITION` `vec3_t`; `CL_BuildConfirmationEntity` preserves `MAX(terrain_z, mc->origin.z) + 8.0f` and `R_ConformGroundSurfaces` lifts it to exact arched deck geometry.
- Single-click `select` on an `EF_GROUND_SURFACE` entity appends `at X Y` with the traced deck point so rejected target-mode clicks (`Attack`, `Rally`, `ItemDrag`) fall back to `on_location_selected` at the clicked deck coordinates; Barracks Smart clicks on walkable bridges also set point rallies instead of widget rallies, and point-rally flags and world items carry `EF_GROUND_CONFORM`.
- `R_ConformGroundSurfaces` marks decals overlapping a walkable surface `supported`, deferring them to the post-entity overlay pass where `R_RenderSupportedDecal` drapes a 12×12 height-sampled grid over the curved deck; `R_W3InCursorArea` skips `RF_GROUND_SURFACE` entities.

Coverage: `wc3_bridge_targeting.*`, `renderer_game.trace_location_prefers_closest_walkable_surface_over_terrain_behind_it`, `renderer_game.bridge_supported_decal_defers_and_conforms_above_bridge_deck`, `client_input.select_click_on_ground_surface_carries_traced_point`, `client_tent.confirmation_carries_walkable_ground_conform_contract`.

## Entity-target Smart confirmation

Retail Warcraft III briefly flashes the selection-circle ring on the widget a successful Smart/right-click target order names: a unit, a building, a tree or another destructable, or an item. This is not `TargetPointConfirm`: Open Work Work reuses the existing `TE_ENTITY_INDICATOR` path already used by JASS `AddIndicator`, so the marker follows the target and owns no simulation state. A worker sent to a tree or a gold mine therefore blinks that tree or mine twice; nothing stays lit while it harvests.

The client owns the ring's timing (`client/cl_tent.c`): it lives 1.1 s and alternates 300 ms on, 300 ms off, starting on, so it shows at 0-300 ms and 600-900 ms. Those are the 1.29.2 constants (below), shared as `ENTITY_INDICATOR_LIFETIME`, `_PERIOD` and `_ON_TIME` in `common/shared.h`.

A tree's ring sits on the ground under its canopy and hardly shows. Retail therefore also tints a targeted destructable's model with `[TargetingColors] SelTargetColor` (stock `255,240,200,0`, A,R,G,B) during the same lit phases, with alpha forced to 255. Between phases it re-applies the destructable's own colour. The colour multiplies the model like `SetUnitVertexColor`, so a green tree turns a darker, yellower green rather than gold. In Open Work Work the Smart command records `{entity, start}` per issuing player in `level.target_tints` (`G_AddTargetTint`, 8 per player as in retail). `G_WriteClientDatagram` then puts `G_TargetTintColor` into that player's per-recipient tint snapshot (`BZ_GAME_DATAGRAM_ENTITY_TINTS`) on lit server ticks. The 300 ms phases fall on 100 ms ticks, and the ring and tint start in the same server frame. The entries are transient presentation: they are not in `level_fields`, so a save or a new map drops them. Units and items get no model tint.

`G_SmartTargetIndicatorColor` reads `[SelectionCircle]` from the already-loaded `UI\MiscData.txt` cache. Warcraft stores these fields as `A,R,G,B`:

| Target | MiscData key | Stock 1.29 colour sent |
|---|---|---|
| unit, own / shared control | `ColorFriend` | `255,0,255,0` -> green, alpha forced to 240 |
| unit, passive ally without shared control | `ColorNeutral` | `255,255,255,0` -> yellow, alpha forced to 240 |
| unit, hostile | `ColorEnemy` | `255,255,0,0` -> red, alpha forced to 240 |
| destructable or item, whoever owns it | `ColorNeutral` | `255,255,255,0` -> yellow `(255,255,0,255)`, authored alpha |

Minimal/test data sets that omit the section use those stock values as the explicit hardcoded fallback. Unit relationship classification stays centralized in `G_SelectionRelation`; Smart feedback must not maintain a second alliance policy.

The acknowledgement is emitted once per accepted player click, only to the issuing player, even when several selected units consume the same Smart command or the command is Shift-queued. Rejected Smart target orders emit no indicator. A click on a walkable destructable (a bridge) whose entity order every selected unit rejects falls back to a ground move at the clicked point; that fallback flashes nothing on the bridge, because no order names it.

### Retail evidence (1.29.2)

Read from `Warcraft III.exe` 1.29.2 (Legacy) by disassembly; RTTI names the indicator record `TargetIndicator`. Warsmash (`War3MapViewer.java`, `MeleeUI.java`) implements neither this flash nor a persistent target ring, so it is no reference here.

| Address | What it does |
|---|---|
| `0x60d5d0` | Adds a widget indicator. An explicit colour argument wins. Otherwise a unit (`+w3u`, type check `0x691440`) takes the relationship colour from `0x5bfcd0` and its alpha byte is overwritten with `0xF0`; an item (`0x6c5350`) or destructable (`0x6d1730`) takes `ColorNeutral` from the world UI's colour block (`+0x454`) unchanged. |
| world UI `+0x420`/`+0x424`, cursor `+0x42c` | An 8-entry ring buffer of live indicators; a ninth replaces the oldest. |
| `0xe8dfd0`, `0xe94568` | Float constants 1.1 (lifetime, s) and 0.3 (blink phase, s). |
| `0x5fbb90` (unit), `0x5fd53d` (other widgets) | The accepted Smart order calls `0x60d5d0` with the target. |
| `0x617570` | Queued waypoint orders also flash their target. |
| `0x627cd0`, `0x627d80` | Order-confirm paths that flash a target (called from `0x63d3e0`, `0x641a90`, `0x643700`, `0x644000`; not all callers attributed). |
| `0x4894d0`, `0x4ae960` | JASS `AddIndicator` and `UnitAddIndicator`. |
| `0x46cdd0`, `0x485b20` | Unit and item casts in `0x60d5d0`; a widget that is neither (a destructable) goes on to `0x60cb10`. |
| `0x60cb10` | Destructables only: takes a ring-buffer slot marked as a tint, saves the model's current colour, sets the model colour to `SelTargetColor` (read by `0x615e90`) with alpha `0xff`, and calls `0x6d2190(1)`. |
| `0x6a2a20` | A destructable's model sprite, `[widget+0x28]`. `SetUnitVertexColor` (`0x4abd10`, applied by `0x66dca0`) writes the same sprite through the same setters, `0x9678d0` (RGB) and `0x967890` (alpha), which shows the tint is the model's vertex colour. |
| `0x619d6e` | Per-frame update of a tint slot: lit phase sets `SelTargetColor` again, unlit phase calls `0x6d2190(0)` and the widget's own colour apply (vtable `+0xb4`). |
| `0x6d2190` | Adds the destructable to, or removes it from, a list at `0x113f2b8` and applies (`0x9667a0(sprite, x, 3, 3, y, 2)`) or removes (`0x9666a0`) a sprite effect looked up by destructable type (`0x6d25f0` on `0x113f2c8`, field `+0x5c`). Items have the same pair in `0x6f6230`. |

Selection does not call `0x60d5d0`, and no code path keeps an order target lit for the length of the order. The ring the owner's retail capture shows around a Town Hall is the hover highlight under the Select cursor, not order feedback.

`UI\MiscData.txt [TargetingColors]` is identical in ROC and TFT: `TargetLightColor=180,0,255,0` colours a spell's area-of-effect target (getter `0x46b1d0`), and `SelTargetColor=255,240,200,0` is the destructable tint above.

### Gaps

- The sprite effect `0x6d2190` (destructables) and `0x6f6230` (items) switch on and off with the lit phases is not reproduced: what `0x9667a0` does with the per-type value and the arguments `3, 3, 2` is not established, so its look is unknown. It may be the more visible part of retail's tree feedback, since the multiplied tint alone only darkens a green tree.
- JASS `AddIndicator` on a destructable would tint it with the explicit colour in retail (`0x60d5d0` passes it to `0x60cb10`); only Smart records a tint here.
- Only Smart flashes its target. Targeted command-card orders (Attack, Repair, Harvest, Follow and targeted spells) that retail may flash through `0x627cd0`/`0x627d80`, and queued waypoint flashes (`0x617570`), are not attributed well enough to wire up.
- A unit flag (`[unit+0x168] & 1`) makes retail use `ColorNeutral` for a non-friendly unit; its meaning is unknown and it is not reproduced.

## Quick Cast

A [Quick Cast](quick-cast.md) cast sends the same `select` or `point` command as the click it replaces, so it gets
the same confirmation and the same error feedback: green `Confirmation.mdx` for an accepted point spell, the click's
error message and sound for a refusal it reports. A refused unit target names no error yet, for the click or Quick
Cast ([#1211](https://github.com/saschb2b/open-work-work/issues/1211)).

## Persistent command-state markers

Rally uses the generic world-indicator protocol documented in [server-selected-effects.md](../../architecture/server-selected-effects.md) and the gameplay/presentation contract in [rally-points.md](rally-points.md). It is rebuilt from authoritative Rally state instead of being kept alive by the original mouse click.

Warsmash-style queued `WaypointIndicator` flags remain unimplemented because the current Open Work Work order model does not yet expose an equivalent queued player-command target list. Internal movement route waypoints must not be rendered as a substitute.

## Validation

When validating manually:

1. Move/SmartPoint should still show the green confirmation.
2. Attack-to-point should show the same model tinted red.
3. Rally-to-point should show a green transient confirmation plus the persistent Rally marker.
4. Patrol and a successful point-target spell should show green confirmation.
5. A successful Smart right-click on an own/shared-control unit should blink its ring green twice.
6. A successful Smart right-click on a passive ally without shared control should blink yellow twice.
7. A successful Smart right-click on a hostile unit should blink red twice.
8. Rejected Smart target orders should show no unit indicator.
9. Unit-target feedback should follow the target and must not spawn `Confirmation.mdx` at a fixed point.
10. A worker right-clicked onto a tree or an item should blink its ring yellow twice, whoever owns it; a Neutral Passive gold mine is a unit and blinks yellow by relationship.
11. The right-clicked tree's model should darken towards yellow-green at 0-300 ms and 600-900 ms, for the issuing player only.

Coverage:

- `wc3_api.smart_target_indicator_*`: the relationship palette with alpha 240 for units, `ColorNeutral` for an own tree and an enemy item, and the stock fallbacks.
- `wc3_api.target_tint_marks_only_destructables_for_their_player`: no tint for a unit, the tint only for the player who issued it, the authored and the stock `SelTargetColor`, alpha forced to 255.
- `wc3_movement.smart_unit_target_sends_classic_relationship_indicator`, `smart_tree_target_flashes_neutral_ring_for_issuing_player_only` (the real `smart` client command on a Harvest worker; one unicast to the issuer) and `smart_walkable_bridge_falls_back_to_clicked_ground_point` (no flash on the fallback).
- `wc3_movement.smart_tree_target_tints_tree_while_ring_is_lit`: the `smart` command, then `globals.RunFrame` and `globals.WriteClientDatagram` tick by tick: the tree's tint is in the issuer's snapshot at 0-200 and 600-800 ms only, never in another player's, never on the worker.
- `client_tent.indicator_lookup_preserves_flash_events_and_hash_collisions`: the 300 ms phases and the 1.1 s lifetime.

```
build/bin/openwarcraft3-tests -data build/tests +dedicated 1 +test 'wc3_movement.smart_*'
build/bin/openwarcraft3-tests -data build/tests -tft +dedicated 1 +test 'wc3_api.smart_target_indicator*'
build/bin/openwarcraft3-tests -data build/tests +dedicated 1 +test 'wc3_api.target_tint*'
```

### Diagnosing it in a running game

`units` lists units only, so a scripted run needs a tree's entity number another way. On LostTemple (TFT, `+map
'Maps/(4)LostTemple.w3m'`), player 0's peasants are 6517-6521 and tree 1084 (`LTlt` at 896,-7360) stands left of the
Town Hall in the start view. `select 6517`, `smart 1084`, then `screenshot 1` on each of the next frames
([scripted play](../../diagnostic-tools.md#scripted-play)). Frame rate varies with machine load, so a single
`screenshot N` easily misses the 300 ms phases. Compare the tree's pixels between frames: the change is a slight
darkening, not a gold glow.

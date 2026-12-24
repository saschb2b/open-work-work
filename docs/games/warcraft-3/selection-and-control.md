# Unit Selection And Control

## Contract

Warcraft III selection is server-authoritative and keeps three decisions separate:

```text
visible/selectable -> relationship presentation -> control authority
```

`games/warcraft-3/game/player/g_commands.c` and `games/warcraft-3/game/player/selectable.c` own the shared policy:

- `G_UnitCanBeSelected(client, ent)` accepts a live `SVF_MONSTER` that is in use, not hidden, not `EF_NOT_SELECTABLE`, and actively visible through `G_FowPlayerCanHoverEntity`.
- `G_SelectionRelation(viewer, ent)` returns friend, neutral, or enemy independently of command authority.
- `G_UnitCanControl(client, ent)` is a pure authority check: it accepts locally owned units and passive allies that grant basic or advanced shared control, independent of fog/hover/selectability state. Active selection/order paths separately reject dead, hidden, and unselectable entities. Reserved neutral owners use the same alliance table; their default state simply does not grant shared control.
- Shared control is the **owner's** grant: `SetPlayerAlliance(owner, viewer, ALLIANCE_SHARED_CONTROL, true)` (Share Units in the owner's Allies dialog) lets the viewer command the owner's units, so `G_UnitCanControl`, `G_SelectionRelation`, `G_UnitCanSpendResources` and `G_CanViewTeamResources` read `level.alliances[owner][viewer]`, as 1.29.2's control test does (`Warcraft III.exe` 0x47f9f0, called as `(owner, viewer)` by the box filter 0x5fa130; [the addresses](selection-rules.md#where-retail-does-it)). The passive test stays on the viewer's side, `G_PlayerTreatsPlayerAsAlly(viewer, owner)`. Until December 2026 the control checks read the viewer's row, so a one-way grant gave the granting player control of the grantee's units; `t_shared_control_direction.c` grants one way only so the two readings differ.
- `G_UnitCanSpendResources` additionally requires advanced sharing for allied production, research, upgrades, construction, revival and their cancellation. See [Team Resources and Advanced Control](team-resources.md) for the covered command paths and known UI gaps.
- Alliance state is directional, matching the JASS `SetPlayerAlliance(source, other, type, value)` contract. `G_SetPlayerAlliance` changes only `level.alliances[source][other]`; callers that want mutual alliance must set both directions. Friend/enemy tests use `ALLIANCE_PASSIVE` specifically—shared vision, shared XP, or shared-control bits by themselves do not make a hostile unit friendly.

`G_InitPlayerAlliances()` establishes Warcraft's map-start defaults before map
script execution. Reserved `PLAYER_NEUTRAL_PASSIVE` (15) receives a bilateral
`ALLIANCE_PASSIVE` relation with every player. Ordinary W3I slots below the four
reserved neutral owners whose `playerType == kPlayerTypeNeutral` receive the same
bilateral passive defaults. `PLAYER_NEUTRAL_AGGRESSIVE` (12), Neutral Victim
(13), and Neutral Extra (14) are not made passive allies by that rule. These are
initial values, not permanent owner-ID exceptions: later `SetPlayerAlliance`
calls may revoke Neutral Passive friendship or ally Neutral Aggressive.

Relationship consumers use `G_PlayerTreatsPlayerAsAlly(source, other)`. The
arguments are deliberately directional: the acting/querying player is the
source and the target unit's owner is the other player. JASS `IsUnitAlly` and
`IsUnitEnemy`, Smart orders, Follow, spell relationship checks, selection-ring
classification, and automatic acquisition use that same direction.

This means a visible foreign unit may be inspected without giving the viewer ownership or order authority.

## Selection Flow

`client/cl_input.c` sends entity numbers through `select`. `CMD_Select` revalidates every candidate server-side; client picking is not authority.

Presentation-only JASS `effect` handles are deliberately outside this widget-selection contract. `G_SpawnModelEffect()` marks their edicts `EF_NOT_SELECTABLE`, which becomes `RF_NOT_SELECTABLE` client-side.  Their MDX still renders, but `R_TraceEntity()` and rectangle selection ignore it so clicks pass through to real widgets or terrain.  This matches the JASS type hierarchy (`effect extends agent`, not `widget`) and prevents tutorial waypoint/special-effect art from intercepting right-click movement.

### Mouse hover ray picking

`renderer/r_trace.c:R_TraceEntity()` asks the active game renderer (`R_TraceModel()`) for each selectable entity's world-ray intersection and tier (`traceHitTier_t`), and picks the highest tier first (`R_TRACE_HIT_MESH` above `R_TRACE_HIT_VOLUME`), breaking ties within the same tier by nearest distance from the ray origin. Hover highlight, left-click selection, right-click Smart orders, and quick-cast targeting (`client/cl_input.c`, `client/cl_quick_cast.c`) all share `R_TraceEntity()`.

#### Through a tree

A tree does not shield what stands behind it ([#3088](https://github.com/saschb2b/open-work-work/issues/3088)).
1.29.2, with the pointer on a tree's crown (`tools/parity/probes/input-behind-tree.j`):

| Behind the crown | Hover | Left click | Right click, or Attack and a click |
|---|---|---|---|
| own or enemy unit | marks the unit | selects it | `smart` or `attack` on the unit |
| item | shows its name | selects it | `smart` on the item |
| nothing | nothing | keeps the selection | a worker chops the tree, others walk to the ground |

With Gather armed the pointer still marks the unit, but the click takes the tree (s17 and s18).

`V_AddClientEntity` sets `renderEntity_t.pointed` for what the pointer marks (`CL_EntityAllowsWorldHover`: units, items,
barrels and gates), and `R_TraceEntity()` takes those before any scenery, whatever the tier and the distance. For a
command that takes trees (`G_CommandTakesTrees`: Gather, or an ability whose targets name `tree`) the game sets
`CURSOR_INPUT_SCENERY` in the cursor's player stat, and `CL_TraceClick` then takes the nearest hit of all. Before, the
crown's mesh took every click. Open: a Quick Cast of Eat Tree on a crown with a unit behind it takes the unit, as the
game only arms the spell once the key has arrived.

Tests: `renderer_view.trace_entity_*`, `client_screen.a_click_stops_at_scenery_*`, `wc3_cursor.gather_*`.

#### Measured in 1.29.2

Live click/hover probes against Warcraft III 1.29.2 and disassembly of `Warcraft III.exe` (`0x60fa40` -> `0x60e770` -> `0x877730` -> `0x966060` -> `0x919840`, tie-breaker `0x60e0f0`, `ReadCLID` `0x90c354`, `IntersectCLID` `0x918520`) establish the exact single-click world picking contract implemented in `games/warcraft-3/renderer/mdx/r_mdx_trace.c`:

- **Both visible selectable `GEOS` triangles and `CLID` collision shapes are tested.** Having `CLID` does not disable `GEOS` picking (stock `HumanTower.mdx` has a `CLID` box only up to `z = 72.5`, while clicking its roof up to `z ≈ 250` hits via `GEOS`). Geosets with the MDX `Unselectable` flag (`selectable & 4`) or zero current geoset-animation alpha are skipped.
- **Direct mesh hits beat collision-volume hits.** Retail's comparator (`0x60e0f0`) ranks any `GEOS` hit (`0x08`, `R_TRACE_HIT_MESH`) above any `CLID`-only hit (`0x04`, `R_TRACE_HIT_VOLUME`) regardless of distance, then compares nearest ray distance within the same tier. `MDLX_TraceModel()` therefore tests visible selectable `GEOS` triangles first and falls back to `CLID` only on a mesh miss.
- **Animated poses are used for both `GEOS` and `CLID`, without `geoset->default_bounds` culling.** `GEOS` vertices are bone-skinned in the current entity pose (guarded only by a conservative model/animation broadphase AABB baked at load in `MDLX_PrepareInstancing()`), so floating/animated custom models or models with zero/stale per-geoset extents remain pickable where they render. `CLID` shapes transform by their animated and bone-parented node chains (`HeroTinker.mdx`, `SeaGiant.mdx`, `OwlScout.mdx`).
- **`CLID` binary layout in 1.29.2:** `0 = Box` (`vec3 min, vec3 max`, 24 bytes; unnormalized `min > max` boxes miss), `1 = Cylinder` (`vec3 base, float height, float radius`, 20 bytes; finite Z-aligned cylinder), `2 = Sphere` (`vec3 center, float radius`, 16 bytes), `3 = Plane` (`float width, float height`, 8 bytes; ignored by ray picking).
- **A mesh is hit only where it stands out of the terrain.** The Gold Mine's rocks go on about 100 units below the ground, and the bare ground in front of the mine counted as the mine. Hovering it on a 20-pixel grid, 1.29.2 and OWW now mark the same points of 100 ([#2769](https://github.com/saschb2b/open-work-work/issues/2769), `tools/parity/probes/input-place.j`).
- **No selection-circle (`ussc`), pathing/collision (`ucol`), `MODL`-bounds, or screen-space tolerance fallback.** Clicking inside a unit's ground selection circle (`ussc`) or `MODL` extent outside its 3D `GEOS` and `CLID` geometry misses in retail 1.29.2 for left-click select, hover highlight, and right-click Smart orders alike (verified on scaled-down `CLID`-less models, buildings, and flying units).

A Prologue02 investigation showed the Orc Great Hall (`ogre`) had no collision shapes and a fallback model radius over 1100 units; the cursor repeatedly hit a distant Great Hall geoset while moving toward the nearby Gold Mine. The mine itself had no collision shapes either. This established that the oversized hover was client MDX fallback geometry, not the mine pathing texture or simulation collision radius.

What a click, a Shift-click and a drag box keep follows retail 1.29.2's rules, in [Click And Box Selection Rules](selection-rules.md): a box keeps only controllable units (own before shared-control ones, structures only when it holds no controllable unit, and then one type of structure), a box over nothing the player controls selects its first unit alone, and a unit the player does not control is only ever selected alone, to inspect it. The authoritative server selection is capped at the [selection limit](selection-limit.md) even though the generic client-side cache remains sized by `MAX_SELECTED_ENTITIES`.

Persistent Hero and idle-worker HUD shortcuts reuse this authority boundary but have a separate retained HUD/cycling lifecycle; see [Persistent Hero And Idle-Worker Shortcuts](unit-shortcuts.md). The [army key](army-key.md), unbound from the start, selects every own unit that walks and has a weapon or mana, without workers, buildings, illusions, units in training or in a transport, and in parts when they are more than one selection holds. Shortcut-driven server selections are mirrored back into the client selection cache with the existing `GameCommand` transport.

Targeted ability callbacks (`menu.on_entity_selected`) are a separate path: a left click completes the pending target action instead of replacing the unit selection.

### JASS selection events

`CMD_Select` publishes Warcraft selection events from the **final authoritative
selection delta**. Newly added members publish `EVENT_PLAYER_UNIT_SELECTED` and
`EVENT_UNIT_SELECTED`; removed members publish the corresponding deselection
events. A drag that resends the same members publishes nothing.

A click on a unit that is already selected (`select N`, or the anchor of a
double-click's `select N sametype ...`) publishes `SELECTED` for that unit again,
with no deselection. Retail does this: X Hero Siege tells players "Double click a
hero to select him", and its script picks the hero only when a second selection
event for the same unit follows the first within 0.3 s.

The player-unit events belong to the **selecting** player, not the unit's owner
(`G_PublishSelectionEvent` sets `gameEvent_t.player`, which `G_ExecuteEvent`
matches against the registered player and `GetTriggerPlayer()` returns). Hero-pick
maps park their heroes for a neutral slot (X Hero Siege: Player 9) and register
`TriggerRegisterPlayerSelectionEventBJ` for each picking player. The unit-scoped
`EVENT_UNIT_SELECTED` keeps the owner as its triggering player. Tests:
`wc3_custom_maps.double_click_picks_a_hero_another_player_owns`,
`wc3_api.client_selection_publishes_selection_events_once_per_delta`.

Do not publish events while `CMD_Select` temporarily clears and rebuilds the
selection list. Doing so would create false deselect/select pairs for units
that remain selected. This event path is
required by campaign tutorial triggers such as Prologue02's `G1_SelectPeon`
sequence before later Peon-training stages can become active.

`SelectUnit` and `ClearSelection` raise the same events (#3200,
`player/script_selection.c`). 1.29.2 ran `SelectUnit(u, true)` twice,
`SelectUnit(u, false)`, `SelectUnit(u, true)` and `ClearSelection()` in one
script and raised selected, selected, deselected, selected, deselected after it
(`tools/parity/probes/silent-events.j`). Like a click, `SelectUnit(u, true)`
raises `SELECTED` for a unit selected already. Ours raises a deselection only
for a unit that was selected, and only for a player with a machine (a connected
client): a slot nobody plays has no selection. Tests:
`wc3_script_selection_events.*`.

`ShowUnit(u, false)` takes `u` out of every selection as the call returns, and
`SelectUnit(u, true)` on a hidden unit selects nothing and raises nothing
(`input-mirror-select.j`, stages 12 and 13, #3351). Ours dropped the unit at the
end of the frame, so `IsUnitSelected` still answered true in the same script.

Still different: 1.29.2's events came about 0.17 s after the script, a network
turn, where ours run in the next event pass. Not measured: whether hiding a unit
raises a deselection (ours raises none), a unit of another
player, `SelectUnit(u, false)` on a unit that is not selected, and whose
player the events name with several machines.

`wc3_quest_debug 1` additionally prints `WC3_QUEST_SELECT` lines for the
authoritative selected/deselected transitions, including player, entity number,
and unit rawcode.

## Focused Unit In A Multi-Selection

Selection membership and focused-unit presentation are separate state. The server
retains one focused entity from the current selection; `G_GetMainSelectedUnit()`
returns that entity while it remains selected, then falls back to the first unit
in canonical Warcraft selection order if the focus becomes invalid.
`G_FocusSelectedUnit()` changes focus without
changing any selection bits. Focus is transient UI/input state and is reset when
map-player state is initialized rather than being added to the save format.

### Which unit is active as the selection changes

The active unit owns the card and the portrait, and the panel marks its type. Measured in 1.29.2 with
`tools/parity/probes/input-ally-panel.j`, stages 20 to 25
([#3330](https://github.com/saschb2b/open-work-work/issues/3330)); the panel's order was Paladin, Footman, Peasant:

| The player's selection | Active |
|---|---|
| Footman, then Paladin and Peasant by Shift-click or `SelectUnit` | the Footman |
| Peasant, then two Footmen by Shift-click | the Peasant |
| The active one is Shift-clicked away | the panel's first |
| A box over several, also with Shift around an earlier unit | the panel's first |
| `SelectGroupBJ`, which clears the selection and selects one after the other | the group's first |

So one unit that joins never takes over, whatever its priority. Of one type the lowest handle acts
([#743](spell-cast-phases.md#channel-options)). `games/warcraft-3/game/player/selection_focus.c` has both rules, for
clicks, scripts and the idle worker's button. Ours went to the panel's first with every change. Not measured: a
Shift-double-click, which counts as a box here, and which unit answers a Shift-click, here the panel's first. The card
of several units frames [what any unit of the active type does](command-card-layout.md#several-units). Tests:
`wc3_active_group.*`.

### Multi-selection ordering

`G_GetOrderedSelectedUnits()` is the shared authoritative ordering path used by
the status panel and default-focus fallback. It reproduces the comparator in
Warsmash `MeleeUI.selectWidgets()`:

1. `UnitData.slk` `prio` / `UnitData_t.priority`, descending;
2. `UnitBalance.slk` `level` / `UnitBalance_t.level`, descending;
3. unit type rawcode, descending in canonical Warcraft `War3ID` byte order.

The third comparison needs an explicit conversion. Open Work Work's `MAKEFOURCC`
stores the first character in the low byte (`'hfoo'` is little-endian in the
native integer), while Warsmash `War3ID` stores the first character in the high
byte before comparing its integer value. Comparing `edict.class_id` directly is
therefore not equivalent; `G_SelectionRawcodeValue()` converts to canonical
Warcraft byte order first.

The sort is stable for equal comparator keys. Open Work Work's authoritative selection
membership is currently only an entity bit per player, so it does not retain the
original click/rectangle insertion order. Equal unit types therefore preserve the
server's deterministic edict scan order rather than Warsmash's original input-list
order. Reproducing that final within-type detail would require retaining selection
insertion order as additional transient state.

The first sorted unit answers a click with its selection sound, as in Warsmash, where
`selectUnits()` chooses `selectedUnits.get(0)` after sorting. Clicking a later
multiselect portrait may still explicitly focus that unit without reordering the
panel.

`FT_MULTISELECT` is one packed frame, but each payload item carries its entity
number and a focused-subgroup flag. `client/cl_scrn.c` hit-tests the authored icon
grid using the frame rectangle plus `uiMultiselect_t.offset`, consumes both mouse
edges over an icon, and sends `focus <entity>` on release. The server validates
that the entity is still selected before accepting the focus change. It then
rebuilds the full focused-selection presentation (info panel, inventory, portrait,
and command card), so focus cannot change only the command card while leaving the
status panel stale.

The focused subgroup follows Warsmash's `RenderUnit.groupsWith()` rule: selected
units with the same unit type (`class_id` in Open Work Work) are marked focused together.
The client draws the active skin's `SelectedSubgroupHighlight` behind those icons.
Selection membership remains unchanged; the concrete clicked unit is still the
focused unit used by focused-unit commands, inventory, and the persistent unit
portrait. The portrait remains visible for multiselections and follows focus; its
live HP/mana bindings follow the same focused entity.

Status changes on a singly selected unit invalidate its info-panel cache. The
normal once-per-frame refresh then reserializes the status icons and timed-status
eligibility; HP, mana, and countdown progress continue through live player-state
bindings without forcing a full panel rebuild every frame. The invalidation uses
an out-of-range entity cache key and is cleared when the panel payload is sent,
preserving the serialized client layout. Multiselection has no status panel and
does not trigger this refresh.

Multiselect portrait clicks also preserve Warsmash's exact-unit second-click
behavior. Clicking a different icon changes the concrete focused unit while
keeping the full selection, even when that icon belongs to the already-focused
unit-type subgroup. Clicking that same exact focused icon again collapses the
authoritative selection to only that unit. The collapse is a real membership
change: the server publishes deselection events for the removed members, mirrors
the one-unit selection through `svc_set_selection`, and uses the normal selection
acknowledgement sound path. Active entity-target commands still take precedence,
so their portrait clicks target the selected unit instead of changing focus or
collapsing membership.

When an entity-target command is active, the same multiselect-icon click is routed
to `menu.on_entity_selected` instead of changing focus. This preserves the
Warsmash behavior where a selected-unit portrait can be used as the target of the
active command. Point-only target modes do not change selection focus from such a
click.

Focused-unit consumers include the command card, inventory use/drop commands and
order-response selection. The complete selection remains authoritative for
multi-unit Smart/Move/Attack-style orders. Inventory presentation follows the
same focused-unit rule; see [Inventory And World Items](inventory-and-items.md).

`Tab` cycles the focused subgroup in the same Warsmash-compatible order used by
the multiselect panel. It advances to the first selected unit of the next unit
type, wraps from the final subgroup to the first, and leaves selection membership
unchanged. A selection containing only one unit type is unaffected. The command
reuses the normal focus refresh path, so subgroup highlight, portrait, inventory,
and command card stay synchronized, and a successful change plays the authored
`SubGroupSelectionChange` UI sound.

Open Work Work still does not reproduce Warsmash's focused/unfocused icon scaling.
That is a presentation gap, not a reason to merge inventory state across the
group.

### Same-type selection

WC3 enables `cl_same_type_select` in its game config. Ctrl+clicking a world unit,
or clicking the same unit twice within 500 ms without Shift, expands selection
to matching units whose entity origins are inside the current rendered world
viewport. The shared client sends the clicked entity as the authoritative type
anchor plus visible candidate entity numbers. It may use snapshot `class_id` as
a bandwidth/candidate-budget pre-filter, but `CMD_Select` resolves the anchor's
current `class_id` server-side, discards candidates of other types, then runs the
ordinary selectability, relationship, ordering, 12-unit cap, event, sound, and
`svc_set_selection` reconciliation paths.

The client deliberately does not treat render models or snapshot `class_id` as
authoritative gameplay state. While a target command is armed, the existing
`select` target path consumes only the clicked anchor; extra `sametype` tokens
and candidates cannot turn a spell target click into a selection change. Same-
type expansion is unshifted: a Shift-click adds or removes one unit instead
([the rules](selection-rules.md)), and Shift-modified target clicks retain the
existing queue path. A drag, ground click, minimap click, or gameplay-UI click
breaks the double-click chain.

## Relationship Presentation

`G_CustomizeEntity` converts `G_SelectionRelation` to recipient-relative entity flags:

| Relationship | Snapshot flag | Ring family |
|---|---|---|
| friend: own, or the owner shares control with the recipient | neither | green |
| passive ally that does not share control with the recipient | `EF_NEUTRAL` | yellow |
| non-passive relationship | `EF_HOSTILE` | red |

The commonly visible reserved neutral player slots are
`PLAYER_NEUTRAL_AGGRESSIVE == 12` and `PLAYER_NEUTRAL_PASSIVE == 15`. Their
usual red/yellow presentation comes from the default alliance matrix, not a
hard-coded color exception, so map scripts can change the relationship at
runtime.

`renderer/r_ents.c` uses the same flags for both hover and full selected circles (`R_RingColor`). The colours are retail's: `games/warcraft-3/renderer/r_game.c` reads `[SelectionCircle] ColorFriend`, `ColorNeutral` and `ColorEnemy` from `UI\MiscData.txt` (A,R,G,B; green, yellow and red at alpha 255 in ROC and TFT alike) once in `R_LoadAssets` into `tr.ring_color`. The selected ring takes the data's alpha; the hover (preselect) ring takes the same colour with its alpha forced to `0x80` (`WC3_HOVER_RING_ALPHA`, retail's preselect circle at `0x665000`; the selected one is `0x6654d0`). `games/warcraft-3/common/selection_circle.h` parses the palette for both the renderer and the game's target flash, so the two cannot drift. A missing `MiscData.txt` is logged and the rings take the stock colours. The cursor follows the same flags: green over a unit that carries neither flag (own or shared control), yellow over `EF_NEUTRAL`, red over `EF_HOSTILE` ([cursor rendering](cursor-rendering.md)); the client never compares owners. The name tooltip under the pointer keeps one colour for every relation, as retail does. Smart/right-click target acknowledgement is separate: it reads the exact `SelectionCircle` palette from `UI\MiscData.txt` (the relationship colour from `G_SelectionRelation` for a unit target, `ColorNeutral` for a tree or item) and sends that colour through the generic transient widget-indicator path; a targeted tree also takes `[TargetingColors] SelTargetColor` as a per-recipient model tint while the ring is lit. Retail lights a harvest or other order target only for that 1.1 s flash; selecting a worker does not light its target. See [Command feedback](command-feedback.md).

What an ally has selected is a broken ring in the ally's colour outside these, one for each ally, for a player who turned
that on ([Ally Plans](ally-plans.md)). `renderer/r_marks.c` draws them from `viewDef_t.marks` after all the viewer's own
rings and at their height (`R_RenderRing`). A program works the dashes out for each pixel, so they have one size in the
world around a Footman and a Town Hall.

## Control Boundary

Never use `FOR_SELECTED_UNITS` for a player-issued multi-unit order. Use:

```c
FOR_CONTROLLABLE_SELECTED_UNITS(client, ent)
```

The controllable filter is used by Smart/SmartPoint, Move, Attack/Attack-move, Stop, Hold Position, Patrol, Repair, Harvest/Return Resources, and Rally target callbacks. `CMD_Button`, `CMD_Research`, inventory use/drop, cancellation, training, and Rally command entry also validate the focused unit before acting.

Entity Smart orders are resolved independently for every controllable selected
unit. One unit rejecting a target must not abort the loop. For example, when a
Footman and a Hero are selected and the player right-clicks a world item, the
Footman may reject that widget while the Hero's inventory accepts it and starts
pickup. The first/primary selected entity is used for focused HUD/response
presentation, not as a capability gate for the rest of the selection. See
[Inventory And World Items](inventory-and-items.md) for the ROC Hero `AInv`
fallback and item lifecycle.

For a live allied unit target that is not consumed by a higher-priority Smart
interaction such as Repair, Smart uses a persistent unit-target Move/follow
order rather than copying the target's current coordinates. `orders->follow_target`
remains the authoritative default movement goal. Follow stopping distance comes
from `Misc.FollowRange` for units. A building is walked up to: the order ends
where the two collision circles touch or beside its blocked pathing footprint
([where a follow stops](order-queue.md#where-a-follow-stops)), so a trained unit
beside its producer has arrived instead of walking back into the blocked centre.
`FollowRange` is loaded through the normal `Units\MiscData.txt` /
`war3mapMisc.txt` chain and is deliberately independent of the follower's attack
`AcquireRange`.
The follower may still auto-acquire nearby enemies using `AcquireRange`, and resumes
following after that combat ends. Point Move, Attack-Move, Patrol, Stop, and
Hold Position replace this persistent follow goal. Explicit target Attack is a
combat detour and may return to the retained follow goal afterward, matching the
Warsmash default-behavior split. This includes Neutral Passive units while their
directional passive alliance remains enabled; revoking that alliance makes the
same unit a Smart Attack candidate instead.

`Get_Commands_f` clears the command card for a selected unit that the local player cannot control. A foreign building may still use the ordinary inspection panel, but its production queue is not serialized to the viewer. Shared-control units retain command-card access.

Selection acknowledgement voices are queued only for controllable selections. Ordinary non-Neutral-Passive foreign selections use the `InterfaceClick` UI sound instead of playing the selected unit's authored `What` response. Neutral Passive critter-specific response rules remain unresolved, so that owner class is not forced through the generic click path.

## Selection Lifetime

`G_UpdateClientSelections` runs immediately after `G_FowUpdate` each server frame. It scans the raw per-player selection bits (not `G_IsEntitySelected`, which intentionally hides already-invalid entities), removes any entry that no longer passes `G_UnitStaysSelected` (`games/warcraft-3/game/player/selectable.c`), then calls `G_SyncClientSelection()`. That helper mirrors the authoritative surviving entity list with `svc_set_selection` and refreshes portrait/info/inventory plus command presentation. The same helper is used after normal `select` filtering, server-driven Hero/idle-worker shortcuts, and immediate death removal, so the client-side current-selection cache cannot retain entities the server discarded.

Consequences:

- an enemy that leaves active vision stops being selected;
- a hidden or newly unselectable unit has its stale selection bit removed, except for the ones below.

### Inside a mine or a transport

Measured in 1.29.2 with `tools/parity/probes/input-mine-select.j`
([#3314](https://github.com/saschb2b/open-work-work/issues/3314)):

| A selected unit goes into | It | And then |
|---|---|---|
| a Gold Mine, whoever owns it | stays selected, with its panel and card | |
| the building it builds (a Peon), whoever owns it | stays selected | |
| an Entangled Gold Mine, an Orc Burrow or a Zeppelin of its player | leaves the selection | if it was the last one, the holder is selected |
| another player's Zeppelin, looked at | leaves the selection | nothing is selected |

- Neither the unit that boards nor the holder raises a selection event.
- The key of a control group selects a builder inside its building, but no miner. Ctrl-click on a worker leaves out one
  of its type that is in the mine.
- A miner takes orders. It comes out with its gold and walks where a right-click sent it; after Stop or Hold Position
  it stands there instead of going back to the hall. Its order stays `harvest` inside, and the new order's event comes
  as it leaves the mine. A building is
  [paid at the click](building-construction/build-cost-at-order.md#ordered-inside-a-gold-mine) and begun outside
  (`wc3_mine_orders.*`).

A Blademaster stays in its player's selection while Mirror Image hides it, and another player's leaves it: see
[While it is hidden](illusions.md#while-it-is-hidden).

`G_UnitStaysSelected` and `G_IsEntitySelected` count a miner and a builder inside (`G_SelectionLastsInside`), and
`G_UnitCanBeSelected`, which clicks, boxes and groups ask, leaves out the miner. `G_SelectHolderOf` selects the holder
that took the last unit. Before, a miner left the selection for a second of every trip, so no order of its player
reached it there, and a unit that boarded left nothing selected. Tests: `wc3_inside_selection.*`.

Death has a stronger immediate path in `unit_die`: it snapshots which players had the unit selected, sets health to zero, clears all selection bits, sets `EF_NOT_SELECTABLE`, releases any held animation frame, and starts the death animation. After death/event bookkeeping it synchronizes every connected affected client. This is necessary because clearing the raw bit before `G_UpdateClientSelections()` means the later revalidation pass cannot discover which client lost membership. The info-panel cache also retains the last non-single selection count so a multiselect that shrinks but remains a multiselect is reserialized instead of leaving the corpse icon behind. The order entry points reject dead units as well, so a corpse cannot be picked or receive a new movement/order that would replace its death animation. `G_ReviveHero` clears `EF_NOT_SELECTABLE` when the persistent Hero edict is revived.

## Known Gaps

Numbered group assignment, Shift+number append, recall, and double-tap camera focus are documented separately in [Control Groups](control-groups.md). Shift order queuing is documented in [Shift Order Queue](order-queue.md); Shift-click and Shift-drag selection in [Click And Box Selection Rules](selection-rules.md), with its remaining differences from retail.

The following are deliberately not inferred by the current implementation:

- Ghost/Ghost Visible still need full invisibility/selectability integration; Shadow Meld, `Apiv`, Sorceress Invisibility, Wind Walk, and ward true-sight use the player-aware visibility path, including owner/shared-vision access and hostile detector-gated selection;
- exact Warsmash within-identical-type insertion ordering (selection membership currently retains only per-player bits, so stable ties use edict scan order);
- exact neutral-shop `Aneu` patron-selection button/indicator and persistent per-player patron state; the current deterministic nearby-patron purchase flow is documented in [Neutral Shops And Mercenary Camps](neutral-shops.md);
- the ring under a unit whose flag at unit `+0x168 & 1` is set: 1.29.2 draws it `ColorNeutral` in place of `ColorEnemy` (both the selected ring at `0x6654d0` and the hover ring at `0x665000`); what sets that flag is not identified;
- the third, `AllyOffset`-sized circle (`[SelectionCircle] AllyOffset=0.2` × `ScaleFactor`) retail draws around a shared-control ally's own selection;
- Neutral Passive critter-specific selection response rules;
- advanced-control UI controls, abandoned-player transitions, and retail Team Resources board layout;

Combat reaction is separate from relationship classification: a unit that
cannot answer a hit runs from it, gated by `canFlee`
([Fleeing a hit](flee-when-hit.md)). A hostile
relationship does not yet imply correct per-weapon attackability for ordinary
units. Destructables now decode `UnitWeapons.targs1` target-name lists, use debris for
Smart/right-click breakables, permit explicit Attack on trees even though stock
weapon lists commonly omit `tree`, and enforce the mask for the remaining
destructable classes; broader unit target-mask coverage remains incomplete. See [Warcraft III Attack Damage](attack-damage.md).

Do not bypass these gaps by weakening `G_UnitCanControl` or by restoring owner checks inside selection itself. Selection and command authority must remain separate.

## Verification

In-engine coverage is in `games/warcraft-3/game/tests/t_api.c` and `t_unit.c` for relationship classification, visible foreign selectability, shared-control authority, dead-unit non-selectability, selection removal, Hero revival restoring selectability, selection/deselection JASS event deltas, same-type server filtering, Warsmash priority/level/canonical-rawcode multiselect ordering, and exact-focused multiselect portrait second-click collapse. Shared `client_input` coverage drives the real click-release path for Ctrl-click and double-click same-type packet generation and viewport candidate filtering. `t_items.c` additionally covers mixed-selection Smart item pickup with a non-inventory unit first in the selection.

Useful targeted commands after building the test binary:

```bash
make test-wc3-engine WC3_PATTERN='wc3_api.*'
make test-wc3-engine WC3_PATTERN='wc3_unit.*'
```

Runtime verification should also cover an enemy walking from visible terrain into fog, Neutral Passive/Hostile circle colours, and attempting Smart/command-card orders while a foreign unit is selected.
For multiselect ordering, drag-select a deliberately mixed group (for example a Hero plus several different unit types) and confirm the status-panel icons remain grouped/sorted by priority, level, then rawcode regardless of entity spawn order; the first sorted unit should own the initial command card and selection response.

# Warcraft III minimap markers

Open Work Work keeps four minimap concepts separate: the authored gameplay minimap,
automatic live entity contacts, transient pings/alerts, and preview-only
`war3map.mmp` icons. This document covers the automatic live contact path.

Contacts map over the playable area, not the whole terrain ([the minimap shows the playable
area](minimap-playable-area.md)). See also [alerts and minimap pings](alerts-and-minimap-pings.md), [team
colors](team-colors.md), [fog and cinematics](fog-and-cinematics.md),
[minimap input routing](../../architecture/shared-input.md#minimap-and-context-click-routing),
[order queues](order-queue.md), [loading and assets](loading-and-assets.md), and the generic
[server-selected presentation contract](../../architecture/server-selected-effects.md).

## Ownership and engine boundary

WC3 gameplay owns contact classification and recipient visibility. Shared engine
code only transports opaque presentation values:

- `entityState_t.effect_flags` bits 13-15 are the generic
  `EFX_GAME_VARIANT_*` payload. WC3 interprets its `0..7` values as
  `wc3MinimapContact_t` in `games/warcraft-3/common/minimap.h`.
- `playerState_t.stats[UI_PLAYERSTAT_GAME_VARIANT]` is the generic local
  game-presentation value. WC3 uses it for the ally-colour filter and exposes
  the semantic alias `WC3_PLAYERSTAT_MINIMAP_ALLY_COLOR` only under
  `games/warcraft-3/`.
- `renderEntity_t.owner`, `renderEntity_t.team`, `renderEntity_t.effect_flags`,
  `viewDef.player`, and `viewDef.game_variant` are generic renderer inputs.
  `client/cl_view.c` copies them without knowing WC3 marker classes or ally
  colour meanings.

This preserves the engine/game boundary in `ARCHITECTURE.md`: no WC3 marker
enum, skin key, or ally-filter meaning belongs in `common/`, `client/`,
`renderer/`, or `server/`.

The wire structs are not widened. The change assigns semantics to three
previously unused `effect_flags` bits and one existing `stats[]` slot; the
entity delta mask and `entityState_t`/`playerState_t` sizes are unchanged.
`tests/test_net.c` round-trips all eight values of the generic three-bit entity
variant.

`G_CustomizeEntity()` chooses exactly one automatic WC3 contact per recipient.
`game_export.IsSnapshotPriorityEntity` lets the game identify visible contacts
that should survive ordinary snapshot saturation; the server keeps those ahead
of non-contact entities while retaining the existing per-frame packet limit.
If prioritized contacts themselves exceed `MAX_PACKET_ENTITIES`, the nearest
prioritized contacts still win.

The contact values are:

- `WC3_MINIMAP_CONTACT_NONE`
- `WC3_MINIMAP_CONTACT_UNIT`, for units and structures alike: `RF_BUILDING`, which the client sets from
  `EF_BUILDING`, picks the building size, so the variant needs no value of its own for it
- `WC3_MINIMAP_CONTACT_CREEP_CAMP` (value 2, which was `BUILDING` until it was folded into `UNIT`; see
  [strategic markers](#strategic-markers-mines-neutral-buildings-and-creep-camps))
- `WC3_MINIMAP_CONTACT_HERO`
- `WC3_MINIMAP_CONTACT_GOLD_MINE`
- `WC3_MINIMAP_CONTACT_GOLD_ENTANGLED`
- `WC3_MINIMAP_CONTACT_GOLD_HAUNTED`
- `WC3_MINIMAP_CONTACT_NEUTRAL_BUILDING`

The marker is presentation metadata, not a second simulation entity. Existing
snapshot/FOW/invisibility filtering remains authoritative. Dead units and units
that remain `RF_HIDDEN` after recipient-specific visibility handling publish no
automatic contact. The WC3 renderer only considers top-level render entities with
a non-zero snapshot entity number, so client-created secondary `model2` draw
entities cannot create duplicate contacts and generic client code need not mutate
the opaque variant.

## Unit-data classification

WC3 object data is evaluated on the game side before the renderer sees a
contact:

- `hideOnMinimap` (`uhom`) controls the ordinary unit/building representation.
- Only a player's Hero (owner below Neutral Hostile, 24) gets the Hero marker. A Hero of Neutral Hostile, Neutral
  Passive or the other two neutral players is an ordinary contact. Probe `mm2.w3m` (BootyBay, fog and mask off,
  six Paladins: Player 1's, Neutral Passive's and Neutral Hostile's, each running and paused): 1.29.2 drew the Hero
  glow only on Player 1's two, paused or not. Hero Arena X's 57 Neutral Passive stall Heroes are small dots in
  1.29.2. Test: `wc3_minimap_neutral_hero.*`.
- `hideHeroMinimap` (`uhhm`) independently controls the dedicated Hero marker.
  With only the Hero marker disabled, the entity falls through to its ordinary
  representation; when the generic minimap display is also hidden, no automatic
  marker is published. This matches the World Editor distinction: the Hero field
  hides the special Hero symbol, while the generic field controls the ordinary
  unit/building/Hero minimap display. Historical editor guidance likewise notes
  that both switches are required to remove a Hero from the minimap completely.
- `neutralBuildingMinimapIcon` (`unbm` / `nbmmIcon`) selects the special neutral
  building contact, and only for a unit of Neutral Passive. Probes `nbm.w3m` and `nbm2.w3m` (2026-12-13, BootyBay,
  fog and mask off): 1.29.2 drew Goblin Merchants and Taverns of Player 1, Player 2, Neutral Hostile and players 13
  and 14 as plain squares in their colours, and the house only for Neutral Passive's; ours drew the house for all.
  BattleShips PRO 1.187's Red-owned shops are red squares there. A player's such unit therefore gets no strategic
  marker either. Test: `wc3_minimap_neutral_building_owner.*`.
- Locust (`Aloc`, which spawn turns into `EF_NOT_SELECTABLE`) removes every contact: Hero, ordinary, and the
  neutral building's strategic marker. Pudge Wars Advanced 1.25's Locust "Lightpost image" (Fountain of Health based,
  `nbmmIcon` 1) shows nowhere on 1.29.2's minimap, not even over never-explored ground on its dark-masked map; ours
  drew four neutral-building icons there before. Test: `wc3_minimap_locust.*`.

Gold-mine classification is data/ability driven. Natural resource mines use the
Gold Mine contact. Overlay mines carrying `Aegm` or `Abgm` select Entangled or
Haunted contacts respectively; a known overlay mine without either racial
ability uses the normal Gold Mine contact.

## Compatibility evidence

The two minimap-hide fields are independently documented World Editor additions,
not names invented by Open Work Work: Warcraft III patch 1.13 added `Stats - Hero -
Hide Hero Minimap Display`, while patch 1.15 later added the generic `Stats -
Hide Minimap Display` field. Preserved patch notes are available at
`https://warcraft.wiki.gg/wiki/Warcraft_III/Patch_1.13` and
`https://liquipedia.net/warcraft/Patch_1.15`. World Editor field documentation
describes the Hero field as hiding the special Hero symbol and the generic field
as controlling minimap visibility; historical editor guidance reports that both
are needed to completely hide a Hero. The resulting Hero-to-ordinary fallback is
covered by Open Work Work's contact-classification tests.

For colour presentation, Blizzard's classic recon documentation describes the
allied-colour minimap toggle making enemies red
(`https://classic.battle.net/war3/basics/recon.shtml`). Contemporary Frozen
Throne beta notes preserved at
`https://forum.dvdtalk.com/video-game-talk/271375-warcraft-iii-expansion-beta-test-printthread.html`
record the minimap relationship palette as self white, allies teal, enemies red,
and creeps black. The screenshot comparison that found
Open Work Work's own contacts should be white is captured as an automated policy test
rather than relying on future manual recollection.

## Marker artwork and asset scope

Live special marker artwork is not hard-coded to file paths. WC3's renderer
loads the Game Interface values after `R_SetMapAssetScope()` has activated the
current map, resolving `war3mapSkin.txt` `[CustomSkin]` before stock
`UI\\war3skins.txt` `[Default]`:

| Contact | Game Interface key |
|---|---|
| Gold Mine | `MinimapResourceTexture` |
| Entangled Gold Mine | `MinimapEntangledResourceTexture` |
| Haunted Gold Mine | `MinimapHauntedResourceTexture` |
| Neutral building | `MinimapNeutralTexture` |
| Hero | `MinimapHeroTexture` |

The renderer reads these text files through its import filesystem, so map
archive precedence remains active. A malformed optional `war3mapSkin.txt` is
diagnosed once; fields that cannot be read then use valid stock `[Default]`
values. A missing/empty field or a resolved path that fails to load is diagnosed
and uses the renderer's visible placeholder texture.
There is deliberately **no** demotion from a missing special icon to an
ordinary unit/building marker: that would hide an asset/data error and violate
the repository's no-silent-fallback rule.

Stock skin textures use the normal pinned texture lifetime. Map-skin overrides
use the renderer's streaming texture cache and are reclaimed on the next map
registration if no persistent renderer consumer has pinned them. INI cache
parses own their table/text allocations; `Stb_IniCacheFree()` releases them.
The fixture MPQ includes all five stock keys and a map-level Hero override.

Loading/game-setup previews remain a different path. Existing
`war3map.mmp` types still use their preview artwork and do not create live
contacts.

## Rendering and colours

`R_DrawMinimap()` draws live contacts after the fog texture and before the
camera outline. The existing world-to-minimap transform is reused, so
contacts share rectangular-map letterboxing with pings, camera projection, and
minimap input.

Contacts queue into one marker batch that draws whenever the texture changes, so painter order holds. A
team-colour texture whose level-zero texels are all equal (`texture_t.solid`; retail's are) is drawn as the white
texture tinted with that colour, which looks the same and keeps every player's contacts in one batch. With four
players in a crowd the batch used to flush at almost every contact, one draw each.

Creep camps draw last, over every other contact (`wc3_minimap_contact_layer` in
`games/warcraft-3/common/minimap.h`, two passes in `R_DrawMinimapEntityMarkers`). 1.29.2 draws a camp's pulsing disc
over the gold mine or neutral building beside it (#1353, `tools/parity/probes/booty-minimap.j` on (2)BootyBay with the
map's own camps, paused, shot every 0.29 s over never-seen ground):

| Mine | 1.29.2 centre pixel |
|---|---|
| no camp beside it, any fog state | 255,255,0 |
| camp beside it, over the disc's pulse | 209,209,0 to 183,183,0; 207,162,0 to 181,111,0; 137,135,0 to 72,70,0 |
| camp beside it, the spot in sight | 255,255,0 (no disc in sight) |

The same probe without the camps drew every mine and both houses full yellow under the dark mask, in sight and in
fog, so neither the mask nor fog dims them. Camps were once drawn first because their disc, then opaque, hid both
Goblin Laboratories (#513); it pulses since #1096 and the icons show through as in retail. Whether a camp disc also
covers a unit's or a Hero's contact is not measured: the camps' discs go when their ground is in sight.

### Ordinary contact colours

For ordinary unit/building contacts:

- the local player's contacts are white in every ally-filter state;
- state `0` leaves non-local contacts in their already-resolved presentation
  team colour (`renderEntity_t.team`), except Neutral Hostile's, which are dark blue (0,0,50);
- states `1` and `2` use relationship colours for non-local contacts: ally teal,
  hostile red, and the neutral player slots (24-27) dark blue (0,0,50).

The white, teal, red, dark blue and the fog share are 1.29.2's `UI\MiscData.txt` `[FogOfWar]` keys, read by
`R_W3SetMinimapColors` (`r_game.c`) at registration with the selection rings:

| Key | 1.29.2 (A,R,G,B) | Drawn for |
|---|---|---|
| `FogColorPlayer` | 255,255,255,255 | the viewer's own contacts |
| `FogColorAlly` | 255,0,255,210 | allies, states `1` and `2`, Classic palette |
| `FogColorEnemy` | 255,255,0,0 | enemies, states `1` and `2`, Classic palette |
| `FogColorCreepNormal` | 255,0,0,50 | the neutral players (`FogColorCreepAllied` has the same value; not told apart) |
| `FogColorFogMaskAlpha` | 192 | a building remembered in fog keeps 192/255 of its colour |

With the **Reforged** Player Colors palette ([team colours](team-colors.md#player-color-setting)) allies and enemies
take its player colours 2 and 0 instead, (26,228,181) and (248,4,2). Not drawn yet: `FogColorResource`
(32,128,128), `FogColorItem` (240,240,0), `FogColorHero` (255,255,128), `FogColorDestructable` (0,160,128),
`FogColorDarkMaskAlpha` 96 and `FogColorBlackMaskAlpha` 0. The same file's `[Minimap]` `MinimapColorBorder`
(60,60,70) draws the band's [edge lines](minimap-playable-area.md#edge-lines). **Look a colour up in the data
first** (`mpqtool -mpq War3x.mpq grep Color "UI\MiscData.txt"`) before
measuring it: the red, the dark blue and the 192 below were measured from shots before they were found here, and our
teal was a palette colour that is not retail's.

A game starts in state `1`. Measured 2026-12-13 in 1.29.2 (#824; probes mm4 to mm6: Farms and paused Footmen of
Players 2, 13, 14, 21 and 9, Neutral Hostile and Neutral Passive, fog off, the state set with
`SetAllyColorFilterState` from arrow keys, PNG shots at 800x600):

| State | Other players | Neutral Hostile | Neutral Passive |
|---|---|---|---|
| at the start, `GetAllyColorFilterState()` 1 | (255,0,0), all enemies here | (0,0,50) | (0,0,50) |
| `0` | their colours: 0042FF, 9B0000, 0000C3, 282828, 959697 | (0,0,50) | (0,0,0), its colour 27 |
| `1` and `2` | (255,0,0) | (0,0,50) | (0,0,50) |

Units and buildings take the same colour. Ours started in state `0`, drew Neutral Passive light grey there (its colour
was forced to 8; `GetPlayerColor(Player(27))` is 27 in 1.29.2) and the neutrals black in states `1` and `2`; Pudge
Wars' Neutral Passive lamps were grey squares where retail drew dark blue ones. Not measured: Neutral Victim and
Extra (25 and 26 keep their black colours in state `0`). Tests: `wc3_minimap_neutral_color.*`,
`renderer_game.minimap_colours_come_from_fog_of_war_data` (`make test-renderer-model`).

In the [startup reveal probe](fog-and-cinematics.md#measured-in-1292) a visible Barracks was (255,0,0)
and both enemy Barracks in fog were (192,0,0). `R_MinimapBuildingColor` samples the snapshot fog grid
at the building centre and applies `FogColorFogMaskAlpha`/255 to the contact's colour. For #1096 lossless DotA 6.83c
pixels gave our ally teal (26,228,181), the Reforged palette's colour 2, against (0,248,208) in the retail capture,
`FogColorAlly` (0,255,210) at the edge of a small dot.

`G_SelectionRelation()` and `EF_NEUTRAL` retain their selection/hover meaning:
an allied player without shared control can still be selection-neutral. The
minimap policy does not treat that flag as a neutral creep. It recognizes
neutral player slots as black, recipient-relative `EF_HOSTILE` as red, and
other non-local owners as teal. `EF_NEUTRAL` is published only for hoverable
entities where its existing world/hover semantics require it. The WC3 renderer
does not reconstruct alliance policy from team numbers.
Hero artwork receives relationship tint when the minimap ally-colour filter is
active. Mine and special neutral-building artwork retains its authored icon
colour.

`SetAllyColorFilterState` is local presentation state stored in
`WC3_PLAYERSTAT_MINIMAP_ALLY_COLOR` (the WC3 meaning of the generic
`UI_PLAYERSTAT_GAME_VARIANT`). `currentplayer` calls affect only that player's
value; calls outside a local-player context update all clients. Values are
clamped to the three WC3 states `0..2`; every player starts a map at `1` (`G_InitMapPlayer`,
[measured](#ordinary-contact-colours)). State `2` currently has the same minimap
result as state `1`; retail's separate world-model recolouring for state `2` is
not implemented by this marker work. The player cycles the same value with the
Ally Color Mode button beside the minimap or Alt-A
([minimap buttons](minimap-buttons.md)).

`Get/SetCreepCampFilterState` reads and sets the per-player camp-marker switch in `g_minimap_markers.c`
([strategic markers](#strategic-markers-mines-neutral-buildings-and-creep-camps)); under `currentplayer` it changes
that player only, outside it every player. It needs no presentation stat: the server simply stops sending the camp
markers to a player who turned them off.

## Strategic markers: mines, neutral buildings and creep camps

From the first frame of a retail 1.29.2 melee game the minimap shows every gold mine, every neutral building
(mercenary camp, shop, fountain) and every creep camp, explored or not. That belongs to the map's dark mask
(war3map.w3i flag `0x0010`, which every melee map sets): on a copy of (2)BootyBay with the flag cleared 1.29.2 drew
none of them over never-explored ground ([never-explored
ground](fog-and-cinematics.md#the-black-mask-and-the-dark-mask)), so a map without the flag has no
markers. Open Work Work authors these in `games/warcraft-3/game/world/g_minimap_markers.c`, once per server frame
(`G_RunMinimapMarkers`).

**What retail ships.** `UI\war3skins.txt [Default]` names a model per marker: `MinimapResource`
(`UI\Minimap\MiniMap-Goldmine.mdl`), `MinimapNeutral` (`MiniMap-NeutralBuilding.mdl`), `MinimapCreepCamp`
(`MiniMap-CreepLoc-Small.mdl`) and `MinimapCreepCampTough` (`MiniMap-CreepLoc-Large.mdl`). The two camp models draw
`UI\Minimap\MinimapIconCreepLoc.blp` (16x16, a grey disc about 8 px wide) and `MinimapIconCreepLoc2.blp` (32x32,
about 19 px), and fade their alpha 1.0, 0.5, 1.0 between 4000 and 6000 ms: a pulse. The skin's
`MinimapCreepCampTexture` and `MinimapToughCreepCampTexture` keys name a `UI\Minimap\MinimapIcon\` folder that holds
no such files in 1.29.2, so the camp art comes from the models' first texture, not from those keys. The grey disc is
tinted by `UI\MiscData.txt [Minimap]`:

| Key | 1.29.2 value | Meaning |
|---|---|---|
| `MinimapMiddleCampThreshold` | 10 | total creep level from which a camp is middle |
| `MinimapToughCampThreshold` | 20 | total creep level from which a camp is tough |
| `MinimapWeakCampColor` | 255,0,200,0 | A,R,G,B: green |
| `MinimapMiddleCampColor` | 255,255,128,0 | orange |
| `MinimapToughCampColor` | 255,220,0,0 | red |
| `MinimapMiddleCampScale` | 1.3 | a middle camp's small disc is drawn this much larger |
| `MinimapCampPulseScale` | 0.5 | not drawn yet (see below) |

All of these are read through `game.config.misc`; a missing key is logged and the markers stay off, there is no
built-in default.

**Which creeps share a disc, and where it stands.** Measured 2026-12-23 in 1.29.2 (#3254;
`tools/parity/probes/camp-disc-rows.j`, `camp-disc-leaders.j` and `camp-disc-sight.j` on 64-tile `-newmap` maps, the
minimap photographed at 1600x1200, where a pixel is 29 units). Each camp that [creeps fight in](neutral-creep-guard.md#camp-assistance-and-target-eligibility)
has one disc, exactly where the creep that began it was made:

| Made in `main()`, along x | 1.29.2's discs |
|---|---|
| Gnolls at 2400, 1600 and 800, in this order or 2400, 800, 1600 | at 2400 and 800 |
| five Gnolls 800 apart from 2400 on | at 2400, 800 and -800 |
| Gnolls at 2400, 2000 and 1200 | at 2400 and 1200 |
| a Gnoll Hut at 2400, then a Gnoll at 1600 | at 2400 |
| a Gnoll Hut alone, a Sentry Ward alone | one for the hut, none for the ward |
| 13 Gnolls within 240 units | two: the thirteenth begins a camp of its own |

The disc stayed at the same place when the creep that began the camp was killed, removed, put elsewhere by
`SetUnitPosition`, sent away or given to a player, and when another one died. Ours chained creeps by their distance from
each other, left the buildings out and drew the disc at the mean of the living creeps' guard positions, which moved as
they died. `G_CreepCampJoin` now gives each creep its camp's place (`edict_t.camp_spot`) beside the camp's name, and
`mm_want_camps` makes one disc per name.

The camp's level is the sum of its creeps' levels (a hero's hero level); at or above the tough threshold it is red
on the large disc, at or above the middle threshold orange on the small disc scaled by `MinimapMiddleCampScale`,
else green on the small disc.

**The rank is set as `main()` ends** (#1096, measured 2026-12-14; `tools/parity/probes/camp-tier.j` and
`camp-tier-spot.j` on 64-tile `-newmap` maps). 1.29.2 drew:

| Camp | Disc |
|---|---|
| 3 Doom Guards made in `main()` | red |
| the same from a 0 s timer started in `main()` | green |
| a Gnoll made in `main()`, 2 Doom Guards from a 1 s timer beside it | green |
| 2 Doom Guards and a Gnoll made in `main()`, the Doom Guards killed out of sight | orange, before and after |
| 3 Doom Guards made and removed in `main()`, 3 more there at 1 s | a red remembered disc under a green one |

So only the creeps standing as `main()` returns are summed, the rank stays when they die, and creeps made later
(even by a 0 s timer, which fires in the same frame) rank weak and add nothing. DotA 6.83c makes its camps from the
script, so they are all green. `G_StartScripts` calls `G_StampInitialCreepCamps` right after `main()`, before
`G_RunTimers`: each creep gets `edict_t.camp_tier`, 1 + its camp's tier then (saved with the edict, save 218). Every
later pass ranks a camp by the highest `camp_tier` among its living creeps, weak if none. Until `main()` returns (and
before the first frame) the levels are summed directly and creeps waiting for their deferred free still count, so a
camp made and removed inside `main()`, even one creep after another, keeps its whole rank in memory. A creep killed in sight does not lower it either: in
`tools/parity/probes/camp-sight-kill.j` both camps lose their two Doom Guards, one in sight and one out of it, and
both show orange once fogged, in 1.29.2 and ours. When the last creep dies or is removed, the disc stays for every player who did not see the spot then
(below). A gold mine's or a neutral building's marker goes when the building dies.

**A camp gone out of sight keeps its disc.** Measured 2026-12-13 in 1.29.2 (#1096; `tools/parity/probes/camp-memory.j`
packed onto `(2)BootyBay.w3m`, a player with no unit, camps of three paused wolves, the game clock printed on
screen):

| Camp | 1.29.2's disc at 111 s |
|---|---|
| made and removed inside `main()` | shown |
| removed, or killed, at 30 s | shown |
| made at 30 s, removed at 31 s | shown |
| removed at 30 s, then shown by a `FOG_OF_WAR_VISIBLE` modifier from 60 to 90 s | gone, and not back under fog |

So the disc stands for the last camp the player knew of, until the player sees the spot. DotA 6.83c relies on it:
its `main()` makes and removes a creep at each camp's spawn rect, so the camps have discs before the first creeps come,
30 s after the pre-game countdown. Ours keeps a marker whose creeps went (`mm_remember`): a bit per player who did not
see its spot, cleared as each one sees it. Creeps made there later begin a camp of their own and draw their own disc
over the remembered one, as in the table above. A creep made since the last rebuild (`edict_t.serial` past the
rebuild's) makes `RemoveUnit` (`G_DeferFreeEdict`) or `G_FreeEdict` run the rebuild before the creep goes
(`G_MinimapMarkersUnitRemoved`), so one made and removed between two frames still marks its camp; a creep waiting for
its deferred free has no disc. Nothing counts as seen before the map's first fog update (`level.fow.updates`):
DotA's `main()` creates and destroys a whole-map `FOG_OF_WAR_VISIBLE` modifier for each base owner after removing its
camp creeps, and what a modifier writes at creation stays in the visible planes until that update, while 1.29.2 kept
the discs (and answers masked to fog queries inside `main()`). The remembered discs are saved (save version 217,
#1197): a load keeps each for the players who had not seen its spot, and seeing it after the load still clears it.
Tests: `t_minimap_camp_memory.inc`.

**A camp in sight has no disc.** Measured in 1.29.2 with a `FOG_OF_WAR_VISIBLE` fog modifier over parts of camps
(2026-12-13, #848: three paused Frost Wolves 300 apart; 2026-12-23, #3254: `tools/parity/probes/camp-disc-sight.j`):

| In sight | 1.29.2's disc |
|---|---|
| nothing | shown |
| the third creep made, or the second | shown; the seen creep is its own dot |
| the place of the first creep, alone or with others | gone |
| that place, the first creep dead, another alive in the fog | gone |
| the first creep, put 2400 units away; its old place in the fog | shown at the old place |
| nothing again (the modifier stopped), the first creep dead, another alive | back, over the explored ground |
| everything, with `FogEnable(false)` (Hero Arena X) | none on the whole map |

So what counts is the disc's own spot (`G_FowPointIsVisible`), not a creep: ours asked for the camp's first creep. Test:
`wc3_minimap_camps.a_camp_marker_hides_while_its_spot_is_in_sight`.

**How it travels.** Each marker is an edict of its own with the marker's skin model, `RF_HIDDEN` and
`EF_NOT_SELECTABLE` (never drawn in the world, never picked), its contact in the variant bits, its size in
`s.scale` and, for a camp, its colour in the per-frame entity tint datagram (`G_WriteClientDatagram`). Snapshot
visibility goes through `G_SnapshotCanSeeEntity` (`globals.CanSeeEntity`): a mine or neutral-building marker is sent
to a player who cannot see the building itself, so the real building's contact takes over once explored (a Neutral
Passive building sent only to be drawn dimmed under the dark mask carries no contact, so the icon is not doubled); a camp
marker is sent to every player whose camp switch is on (default on) and who does not see its spot. No state struct
grew. The renderer draws a
camp from `entity->model`'s first texture, tinted, at the model's own quad times the marker's `scale`
([camp discs take their model's size](#camp-discs-take-their-models-size)).

The variant value 2 meant `BUILDING` before and means `CREEP_CAMP` now. The bit layout is the same and
`BZ_PROTOCOL_VERSION` was not bumped; a client from before this change would draw camp markers as buildings.

**Saves.** The markers are not saved: `WriteGame` writes their slots as unused, and `ReadGame` and `G_LoadMap` drop
the table, so the next frame rebuilds them from the units. The exception is a camp disc remembered after its creeps
went, which the units cannot rebuild: `G_MinimapCampMemory` hands those to `WriteCampMemory` (camp, spot, scale, tint,
remember bits, tough model, owner), after `WriteGame` has run the marker pass once so a camp cleared in the saved
frame counts, and `G_RestoreMinimapCampMemory` spawns them again after the load's reset (#1197). The camp switch is not saved either; a load keeps the
current value, a new map turns it back on.

## Marker size calibration

Open Work Work's WC3 UI uses FDF canvas units, not raw pixels. A prior patch passed
Warsmash-reference pixel values directly to `R_DrawImage()`, which made markers
several UI canvases wide. A later comparison used the inner minimap rectangle in
a retail screenshot and an Open Work Work screenshot to normalize away the different
screenshot resolutions; that comparison showed the corrected first pass still
about twice retail size.

The current screenshot-calibrated FDF sizes are therefore:

| Marker | FDF size |
|---|---:|
| ordinary unit | 0.002 x 0.002 |
| ordinary building (`RF_BUILDING`) | 0.005 x 0.005 |
| creep camp, times the marker's `scale` | its model's quad: 0.012 (weak, middle) or 0.016 (tough) |
| Gold/Entangled/Haunted/neutral special | 0.139375 / 16 = 0.0087, each side (`WC3_MINIMAP_SPECIAL_SIZE`) |
| Hero | 1.13 / the map's tiles, each side (`wc3_minimap_hero_size`) |

`wc3_minimap_marker_size()` and `wc3_minimap_marker_rect()` own the size and
centered-rectangle path used by the renderer. `wc3_minimap.marker_sizes_match_retail_capture_calibration`
locks the values and rectangle geometry into an automated test. These values are capture-derived Open Work Work
calibration, not independently recovered retail engine constants; like-for-like
retail captures may refine them later without changing the snapshot contract.

### Camp discs take their model's size

The camp models are UI-space quads, and their coordinates are UI canvas units: `MiniMap-CreepLoc-Small.mdx`
(weak and middle camps) spans -0.006..0.006 and `MiniMap-CreepLoc-Large.mdx` (tough) -0.008..0.008, in the GEOS
vertices and the geoset extent alike (read with a short chunk walk over the files from `War3.mpq`; `mdxtool --info`
prints only the MODL bounds radius, 0.008 and 0.011). A middle camp's small quad times `MinimapMiddleCampScale` 1.3
is 0.0156, almost the tough one. `R_MinimapModelSize` (`r_game.c`) reads the side from the model's first geoset
extent (`default_bounds.box`), times the marker's `scale`.

Measured for #1096 with DotA 6.83c at 90 s and the `camp-memory.j` probe, in retail's 1024x576 game view, where the
minimap is 159 px wide: the lit core of a weak disc is 4 px and of Roshan's tough disc 7 px. One 0.0155 for both
had matched the tough disc (0.043 of the minimap's width against retail's 0.044) and drawn weak ones 1.4 times too
wide (0.035 against 0.025). Test: `renderer_game.minimap_camp_discs_take_their_models_size` (`make
test-renderer-model`).

### Camp discs pulse

Both camp models blend their one layer (filter mode 2) with a material alpha track. The KMTA is Bézier, with keys
1.0 at 4000, 0.5 at 5000 and 1.0 at 6000 ms, over the model's one sequence, Stand 4000..6000. 1.29.2 plays it, and
every camp on the minimap dims and brightens together. Retail frames of `tools/parity/probes/camp-discs.j`, about 0.8 s apart,
gave green 115, 83, 63, 75, 101, 141, with orange and red keeping step. We drew the disc at full alpha, which made
it look half again as bright as retail's on average and, at a fixed threshold, a pixel or two wider.

`R_MinimapModelAlpha` (`r_game.c`) evaluates the layer's alpha (`MDLX_EvaluateLayerAlpha`) at the Stand loop's frame
for the presentation time and scales the marker's alpha by it. Retail's phase against the game clock is not
measured. Test: `renderer_game.minimap_camp_discs_pulse_with_their_models_alpha`.

### Mines and neutral buildings are 16 texels on 256

The other skin models are quads too: `MiniMap-Goldmine.mdx` spans -0.003..0.003 and `MiniMap-NeutralBuilding.mdx`
-0.006..0.006, with no scale keys. 1.29.2 does not draw these two at those sizes. Its gold-mine disc and neutral-building
house are both about 8.4 px across in a 134 px minimap (at 960 px per UI unit), on maps of 64 to 192 tiles (Footman
Frenzy, Battleships PRO, Hero Arena, the BootyBay probe): their 16x16 textures (`minimap-gold.blp`,
`minimap-neutralbuilding.blp`) drawn texel for texel on the 256-texel map picture, as World Editor's map preview
draws its icons (`BZ_MMP_ICON_SIZE` on `BZ_MMP_CANVAS`). We draw them at `WC3_MINIMAP_SPECIAL_SIZE`, the frame's
0.139375 over 16 (`minimap_special` textures, not the models).

How it was measured: our shot and retail's of the same map have the same scale per UI unit (the spacing of two mines
was 140 and 112 px, 1200 and 960 px per unit), so the same colour threshold on the same texture compares directly. Our
0.0105 drew the house 11 px wide at 1200 px per unit (0.0092) against retail's 7 px at 960 (0.0073), and the mine disc
8.9 px (0.0074) against about 6 (0.0063). The house's outline fills 0.87 of its quad under that threshold, and the
mine's 0.70, so retail's quads are about 8.0 and 8.9 px. The colours to count: R >= 150, G >= 120, B < 90. Test:
`wc3_minimap.marker_sizes_match_retail_capture_calibration`.

Fog does not dim them. In `tools/parity/probes/camp-sight-kill.j`, 1.29.2 drew a Neutral Passive gold mine and a
Goblin Merchant at full yellow (255,255,0 at their brightest pixel) in sight, in explored fog and in ground never seen,
with `FogMaskEnable(true)` too, and so do we. The dimmed BootyBay mines in DotA's shots have another cause.

### The Hero marker follows the map's size

Measured 2026-12-13 in 1.29.2 (#825; probe mm3: one Paladin on copies of one map resized with
`maptool -props -resize` to 32, 64 and 128 tiles a side, PNG shots at 800x600, four 0.3 s apart on each):

| Map | Retail's lit diamond | Ours before (0.014 quad) | Ours after |
|---|---:|---:|---:|
| 32 tiles | 24 px | 10 px | 25 px |
| 64 tiles | 12 px | 9 px | 11 px |
| 128 tiles | 6 px | 8 px | about 7 px |

The diamond's width times the map's width in tiles is constant, 0.768 UI units. It counts the whole terrain, margins
included: the three maps had 20, 52 and 116 playable tiles, which would not give 4:2:1, and in this probe retail showed
the same minimap area on all three while the Hero still shrank. Our `MinimapHeroTexture` lights about 0.68 of its quad,
so the quad is 1.13 over the tiles (`WC3_MINIMAP_HERO_SPAN`, the renderer passing the terrain's larger side). On
Pudge Wars (about 44 tiles with margins) that gives retail's 0.018 lit. The size does not pulse: the four shots on
each map caught it white and in its player's red at one size. Test: `wc3_minimap_hero_size.*`. Not measured: a
map that is not square (ours takes the larger side), and the blink's timing.

`wc3_minimap.ordinary_color_policy_keeps_self_white` likewise records the second
visual regression found during comparison: self contacts must stay white instead
of using the local player's team colour.

## Layering with other minimap systems

The gameplay minimap order is:

1. authored `war3mapMap` image;
2. live fog overlay: explored-but-fogged ground keeps 192 of 255, never-explored ground 96 under the dark mask
   (war3map.w3i flag `0x0010`) and 0 under the black mask, visible ground uncovered (a 1.29.2 probe, see
   [the black mask and the dark mask](fog-and-cinematics.md#the-black-mask-and-the-dark-mask); the 36% this
   used to give fogged ground was measured on dark-masked ground);
3. the band's [edge lines](minimap-playable-area.md#edge-lines) in `MinimapColorBorder`, for a map that is not
   nearly square; nothing goes round the frame itself;
4. automatic entity contacts;
5. camera outline (the bounds of the projected view, see
   [the camera outline](alerts-and-minimap-pings.md#camera-outline-and-portrait-view-ownership));
6. client transient pings/alerts (`CL_DrawMinimapPings`).

Pings are one-shot attention events and do not use the automatic-contact
variant. Scripted `minimapicon` handles will need their own texture/tint,
attachment, lifetime, and fog-state contract rather than reusing these entity
bits.

## Known gaps

The automatic-contact patch intentionally leaves unrelated or insufficiently
verified systems separate:

- ally-colour state `2` does not yet recolour world models;
- Hero pulse timing/alpha is not retail-calibrated;
- the server still has a hard snapshot capacity; if visible minimap contacts
  alone exceed it, the nearest prioritized set is retained;
- `MinimapCampPulseScale` is not used: the camp markers pulse with their models' alpha keys;
- the `>=` thresholds are guesses checked against one retail capture, not recovered from retail code;
- `CreateMinimapIcon*`, `DestroyMinimapIcon`, visibility/orphan lifetime,
  `SetAltMinimapIcon`, and `UnitSetUsesAltIcon` are not implemented as live
  minimap objects;
- minimap waypoints are not implemented;
- exact per-marker dimensions and overlap precedence can still be refined by
  like-for-like retail captures;
- retail persistence of the user's minimap filter preference across map/session
  transitions is not implemented by this server-authored presentation state.

## Verification

Automated coverage is intentionally split by ownership:

- `tests/test_net.c` verifies the generic `EFX_GAME_VARIANT_*` wire packing,
  without WC3 semantic names.
- `games/warcraft-3/game/tests/t_api.c` verifies WC3 contact classification,
  Hero/generic hide behavior, mine variants, hidden/dead suppression,
  recipient relationship publication, ally-filter clamping, and
  `currentplayer` locality.
- `games/warcraft-3/game/tests/t_minimap.c` verifies the screenshot-derived
  marker-size and rectangle path, passive-ally customization through the
  minimap colour policy, fixture-MPQ stock/map-skin lookup, pinned versus
  map-scoped loader selection, placeholder selection, and stock-default
  resolution after an invalid optional map skin. The fixture test exercises
  the production asset resolver and loader selector without creating a GL
  context or calling the renderer's full `R_RegisterMap()` entry point.
- `tests/test_renderer_model.c` calls the production WC3 `R_RegisterMap()`
  against `tests.mpq` and its nested `MapOverlay.w3x` fixture. It verifies that
  the imported Hero texture is cached as streamed, then reclaimed when a second
  map has no override, while stock skin textures stay pinned. The renderer
  texture cache and map-registration function are production code; filesystem
  reads and GL texture loads are test imports, so this checks archive lookup
  and cache lifetime without a GL context or pixel upload.
- `games/warcraft-3/game/tests/t_minimap_camps.c` verifies the strategic markers: mines and neutral buildings
  outside vision, one marker per camp coloured by its total level from `MiscData` values, the tint datagram,
  removal when a camp is cleared or a mine dies, the per-player
  camp switch through `SetCreepCampFilterState`, and that markers stay out of saves and come back after a load;
  `t_minimap_camp_memory_save.inc` that remembered discs survive a load per player and clear on sight after it.
- `games/warcraft-3/tests/test_server_net.c` verifies that a game-prioritized
  minimap contact survives ordinary entity snapshot saturation.

The focused WC3 checks can be run with:

```sh
make test-wc3-engine WC3_PATTERN='wc3_minimap.*'
make test-wc3-engine WC3_PATTERN='wc3_minimap_camps.*'
make test-wc3-engine WC3_PATTERN='wc3_api.customize_entity_*minimap*'
make test-wc3-engine WC3_PATTERN='wc3_api.ally_color_filter_*'
make test-server-net
```

The generic wire round trips remain part of `make test` (`net.game_presentation_variant_stat_roundtrips`
and `net.entity_delta_preserves_game_presentation_variant_bits`).

Visual verification is still required for framebuffer-only properties such as
final texture appearance, overlap, Hero animation/pulse, and future fine-scale
calibration. The automated tests are intended to prevent the two already-found
size and self-colour regressions from returning.

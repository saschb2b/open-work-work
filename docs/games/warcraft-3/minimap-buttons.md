# Minimap buttons

The column right of the minimap holds five buttons, top to bottom: Minimap Signal, Minimap Terrain, Ally Color
Mode, Minimap Creep Display and Formation Movement (the round one). The console art (`ConsoleTexture*`) draws only
their empty sockets; the icons are separate frames.

## Where they come from

- **No FDF.** Neither War3.mpq nor War3x.mpq authors these frames (`mpqtool -data <wc3> grep MiniMap UI` finds only
  `war3skins.txt`, `SkinMetaData.slk` and `MiscData.txt`). They are native frames, written in C by
  `games/warcraft-3/game/hud/hud_minimap_buttons.c` with the console layer (`UI_WriteConsoleBackdrop`).
- **Art** is the `MiniMap*Button*` family of `UI\war3skins.txt`, resolved for the recipient's race through
  `Theme_PlayerString`, so a map skin or race section overrides it. Each state has three keys,
  `<stem>Enabled`, `<stem>Pushed` and `<stem>Disabled`; the formation family spells the pushed key
  `MiniMapFormationOnButtonEnabledPushed`. The stems: `MiniMapSignalButton`,
  `MiniMapTerrainButton{Active,Inactive}`, `MiniMapAllyButton{Active,Inactive,Off}`,
  `MiniMapCreepButton{Active,Inactive}`, `MiniMapFormation{On,Off}Button`. The stock skin names only `[Default]`
  (Human art) for all of them, and War3x.mpq replaces the RoC minimap icons with its own. The textures are 32x32
  icons with alpha and no border.
- **Frames** are `FT_SIMPLEBUTTON` with a `uiSimpleButton_t` payload (normal, pushed, disabled texture): the client
  draws the disabled texture whenever the frame has no click command, so a button without a command shows its
  Disabled art and takes no click.
- **Tooltips** are `GlobalStrings.fdf`'s `MINIMAPSIGNALTOOLTIP`, `MINIMAPTERRAINTOOLTIP`,
  `MINIMAPALLYCOLORTOOLTIP`, `MINIMAPCREEPCOLORTOOLTIP` and `FORMATION_TOOLTIP`, each with its `_UBER` body, sent as
  `tip\nubertip`. They are built once when the console loads (`UI_LoadMinimapButtons`); a missing key is logged
  and that button has no tooltip.

## Geometry

Measured from a 2560x1440 capture of retail 1.29.2 (2400 px per UI unit, the 4:3 area 320 px from the left) by
fitting each 32x32 icon to the picture: every icon is about 54x49 px, its left edge at x 691.

| Button | Left | Top | Width | Height |
|---|---|---|---|---|
| Signal | 0.1548 | 0.4567 | 0.0225 | 0.0204 |
| Terrain | 0.1548 | 0.4788 | 0.0225 | 0.0204 |
| Ally Color Mode | 0.1548 | 0.5008 | 0.0225 | 0.0204 |
| Creep Display | 0.1548 | 0.5229 | 0.0225 | 0.0204 |
| Formation | 0.1548 | 0.5504 | 0.0225 | 0.0204 |

The icons are slightly wider than tall in retail too; they sit inside the console's sockets, not on a backdrop of
their own. The frames stay in the 4:3 area like the minimap; they do not extend into the widescreen margin.

## What each one does

| Button | State shown | Click |
|---|---|---|
| Signal | `MiniMapSignalButton` | `signal`: the minimap signal overlay, as Alt-G ([alerts and pings](alerts-and-minimap-pings.md)) |
| Terrain | `MiniMapTerrainButtonActive`, disabled | none: the minimap always draws terrain; there is no toggle yet |
| Ally Color Mode | by `WC3_PLAYERSTAT_MINIMAP_ALLY_COLOR` | `allycolors`, also Alt-A: minimap (the start), world, players, minimap |
| Creep Display | `MiniMapCreepButtonActive` while camps show, `MiniMapCreepButtonInactive` while hidden | `creepcamps`, also Alt-R: hides or shows this player's [creep camp markers](minimap-markers.md) |
| Formation | `MiniMapFormationOnButton` while formation movement is on, `MiniMapFormationOffButton` while off | `formation`, also Alt-F: turns this player's [formation movement](formation-movement.md) off or on |

The ally filter's art, measured 2026-12-13 in 1.29.2 by setting each state with `SetAllyColorFilterState` (#824):
player colours (mode 0) is `MiniMapAllyButtonOff`, the crossed axes; minimap ally colours (1) is
`MiniMapAllyButtonInactive`, the handshake; minimap and world (2) is `MiniMapAllyButtonActive`, the handshake under a
magnifier. A game starts in mode 1 (`GetAllyColorFilterState()` returned 1), which is why the default button is the
Inactive art. Ours took Inactive for player colours and started in mode 0 until then. The Alt-A order after the start
state is not measured (XTest's Alt+A does not reach the game). The score screen's ally button
(`hud_score_screen.c`) is a different control and keeps its Inactive and Active art.

`G_SetMinimapAllyColor` (game/world/g_minimap.c) is the one writer of the filter: the `allycolors` command and the JASS
native `SetAllyColorFilterState` both go through it. It drops the console cache (`resourcebar.gold = -1`), so the
next `G_UpdateClientResourceBars` pass re-sends the console layer with the new icon; the command re-sends it at
once. Nothing new is saved: the filter is a `playerState_t` stat that was already part of the client record.

The camp switch is `G_SetCreepCampMarkersShown` (game/world/g_minimap_markers.c), written by the `creepcamps` command and
by the JASS native `SetCreepCampFilterState`. Like the ally filter it drops the affected consoles' cache, so a script
change re-sends the button's art on the next frame.

The formation switch is `G_SetFormationOn` (game/g_formation.c), written by the `formation` command; it drops the
affected consoles' cache the same way.

Terrain carries a `/* TODO: */` note in `UI_WriteMinimapButtons`; it becomes a command and a pair of states
(`Active`/`Inactive`) when the feature behind it exists, with its retail hotkey (Alt-T) bound in `share/config.cfg`
next to Alt-G, Alt-A, Alt-R and Alt-F.

## Tests

`games/warcraft-3/game/tests/t_minimap_buttons.c` captures the console layer and checks the five rects, the race
override of the signal art, each state's texture, the commands, the ally tooltip from the fixture's
GlobalStrings.fdf and the absence of an invented one; then the `allycolors` cycle and a script's
`SetAllyColorFilterState` each re-sending the ally icon.

```
tools/oww.py test wc3-engine 'wc3_minimap_buttons.*'
```

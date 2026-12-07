# Start locations nobody placed

Part of the [map editor](../editor.md): [New Map](new-map.md) and the [Scenario dialog](scenario.md)'s Players
page. A player starts where `war3map.w3i` says, and the maker sees and moves that spot as the player's start
location, a placement in `war3mapUnits.doo` ([units and items](units-and-items.md)). Two cases gave a player a
start without the maker placing one, and both went wrong:

- **A new map's player 1** had its start in `war3map.w3i` only, at the map's middle, with no start location: nothing
  was drawn there and nothing could be dragged.
- **A player turned on in the Players page** got a start location at the camera bounds' centre, every one of them
  the same spot, which is also where player 1 starts. In a test of the map the town halls stood in one another.

Now:

| Case | What the map gets |
|---|---|
| File > New Map | A start location for player 1 at the camera bounds' centre, and player 1's `war3map.w3i` start on it |
| A controller given to an empty slot | A start location on the free spot nearest the centre: a start location's side from every other player's start, inside the camera bounds. Player 1 in the middle, the next eight around it, and so on outwards |
| A slot whose start location already stands (a map made elsewhere) | Unchanged: the player starts on it |

A start location's side is its pathing texture's width (the data's `StartLocPathingTexture`,
`PathTextures\16x16Simple` in 1.29.2; `w3UnitTables_t.start`) in pathing cells of 32 world units: 512 for the retail
one, the town hall's four tiles. When
every spot inside the camera bounds is taken the start location goes to the centre, and the log says so.

## What World Editor does

**Unmeasured**, from memory of World Editor 1.29.2 and not from a capture or its data: a new map has player 1's
start location in its middle, and turning a player on in Player Properties places nothing: the maker places each
start location with the Unit palette. `WorldEditData.txt`, `WorldEditLayout.txt` and `WorldEditStrings.txt` hold no
rule for where a start location goes. Placing one for a new player is this editor's own, kept because a player
without a start location starts at the centre in the game all the same; the maker drags it to where it belongs.

## How it is built

`W3_PlaceStart` (`games/warcraft-3/common/w3_scenario.c`), called by `W3_AddPlayer` for the Scenario dialog and by
`W3_NewMap` when its `w3NewMap_t.start` names the start location (`Ed_NewMapOK` passes it; `maptool -newmap` does
not, so its comparison with the retail maps is as it was). It tries the spots a side apart in squares around the
centre, each square's edge after its inside, puts the placement on the pathing grid as every placement is
(`W3_NewUnit`), and writes the grid's spot into the player's `war3map.w3i` start.

In the Scenario dialog the start locations are part of the dialog's one undoable edit; in a new map they are the
map's own, not an edit.

## Checks

`tools/oww.py test commands 'editor.start_locations*'` (`test_editor_startloc.c`), in Reign of Chaos and The Frozen
Throne: File > New Map's map has one start location for player 1 where `war3map.w3i` starts it; three slots turned
into computers and OK give four players, each with one start location on its `war3map.w3i` start, inside the camera
bounds, no two closer than the fixture's start location is wide.

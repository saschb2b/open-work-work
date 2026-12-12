# A map's atmosphere for the AI bridge

Part of the [map editor](../editor.md), for the [live AI bridge](ai-bridge.md).

A map's mood is mostly not its terrain: a forest glade reads as one through green-tinted fog, soft light and still
water. World Editor keeps those on Map Properties' Options page ([map properties](map-properties.md)): the terrain
fog, the global weather, a custom light and sound environment and the water tint, all in The Frozen Throne's format
(war3map.w3i format 25 and later). `ed_atmosphere` sets them from the bridge, one per command, each one undoable edit
of the dialog's kind; war3map.j's config and main follow, as after the dialog's OK.

| Command | Arguments | What it sets |
|---|---|---|
| `ed_atmosphere` | | Replies the five: `atmosphere fog=<style,zstart,zend,density,r,g,b\|off> weather=<id\|off> light=<letter\|off> sound=<type\|off> water=<r,g,b,a\|off>` |
| `ed_atmosphere fog` | `off \| <linear\|exp\|exp2> <z start> <z end> <density> <r> <g> <b>` | Terrain fog (`0x2000`) and its fields: `SetTerrainFogEx` in main. Linear fog fades between the two heights; the exponential styles use the density |
| `ed_atmosphere weather` | `<effectID\|off>` | Global weather over the whole map, a `TerrainArt\Weather.slk` row (`RLlr` Lordaeron light rain, `FDgl` green fog, `LRaa` rays of light, `WOlw` light wind, ...): `AddWeatherEffect` in main |
| `ed_atmosphere light` | `<tileset letter\|off>` | A custom light environment: another tileset's day and night models (`[TileSets]` of `UI\WorldEditData.txt`), `SetDayNightModels` in main |
| `ed_atmosphere sound` | `<EnvironmentType\|off>` | A custom sound environment, a `UI\SoundInfo\EnvironmentSounds.slk` row: `NewSoundEnvironment` in main |
| `ed_atmosphere water` | `off \| <r> <g> <b> [a]` | The water tint (`0x10000`): `SetWaterBaseColor` in config; alpha 255 when left out |

```text
ed_atmosphere fog linear 900 5200 0.5 92 128 90   // a soft green haze that swallows the far forest
ed_atmosphere weather FDgh                         // drifting green fog
ed_atmosphere light C                              // Felwood's darker, greener day
ed_atmosphere water 215 255 235                    // water a touch greener, as bright as before
```

- The choices come from the data, as the dialog's menus do: an id, letter or type the data does not have, a fog whose
  end is not past its start or a colour channel outside 0 to 255 is an error and changes nothing.
- A map in Reign of Chaos' format (war3map.w3i format 18) has none of these fields: the command says so and changes
  nothing. A map made with `ed_newmap` under The Frozen Throne is in format 25 or later.
- The settings show in the game (test-play, a shot of the saved map), not in the editor's viewport, which draws the
  terrain without them.
- The water tint multiplies the water's texture and its depth-made opacity (`SetWaterBaseColor`,
  [water base color](../games/warcraft-3/water-base-color.md)): white is the water as the tileset draws it, and every
  channel below 255 darkens it. A strong colour such as 70 140 110 turns a pond into a dark swamp; keep the channels
  near 255 and lower only the ones to take out. An alpha below 255 shows more of the bed tile through the water.
- Fog colour and water tint are kept in war3map.w3i as blue, green, red, alpha; the command takes and replies red,
  green, blue.

## Code

`games/warcraft-3/editor/ed_ai_atmos.c`: `Ed_Atmosphere_f` opens the map's copies (`Ed_WorkOpen`), sets the one
field, and makes the edit with `Ed_WorkOK` (`S_MAPPROPS`), which rewrites war3map.j's World Editor parts. A new map has
no war3map.j until it is saved; saving generates it from war3map.w3i.

## Checks

`editor_ai_atmosphere.ed_atmosphere_sets_fog_weather_light_sound_and_water_undoably`
(`games/warcraft-3/tests/test_editor_ai_atmosphere.c`, `tools/oww.py test commands 'editor_ai_atmosphere.*'`): on a
new map in The Frozen Throne, the five set from the fixture's own rows (`RLlr`, `N`, `Dungeon`), five edits; choices
the data lacks and bad numbers change nothing; the saved war3map.j sets them; off clears them and undo restores them.
In Reign of Chaos the fixture map's format 18 is refused.

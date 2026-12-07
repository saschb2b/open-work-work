# Random Item Natives

`ChooseRandomItem(level)` and `ChooseRandomItemEx(whichType, level)` return the rawcode of a random item with
`pickRandom=1` in `Units\ItemData.slk`, or 0 when no row matches. They read different level columns:

| Native | Level column | Class filter | Stock range |
| --- | --- | --- | --- |
| `ChooseRandomItem(level)` (Reign of Chaos) | `oldLevel`, World Editor "Level (Unclassified)" (`ilvo`) | none | 0 to 10 |
| `ChooseRandomItemEx(whichType, level)` (The Frozen Throne) | `Level` (`ilev`) | `class`, or none for `ITEM_TYPE_ANY` | 0 to 8 |

Owner: `JassChooseRandomItem` in `games/warcraft-3/game/api/api_misc.h`. Tests: `wc3_choose_random_item.*`
(`games/warcraft-3/game/tests/t_choose_random_item.c`, stock-shaped rows through the real ItemData schema).

- One `G_Rand()` per call, after counting the candidates, so `SetRandomSeed` keeps scripted draws repeatable.
- No level argument is special. A level that no row has (a negative one, 11 and up for `ChooseRandomItem`, 9 and up
  for `ChooseRandomItemEx`) returns 0. No retail script passes `-1` or any other out-of-range level, and `Blizzard.j`
  has no "any level" constant for either native. Open Work Work's own script generator (`w3_jassgen_units.c`) writes
  `-1` for an item-set slot of any level, which therefore draws nothing; what retail returns there is unverified.
- `ChooseRandomItemEx` with `ITEM_TYPE_ANY` (8) keeps `Level`: it is the Frozen Throne native, and its one
  `Blizzard.j` caller, `UpdateEachStockBuildingEnum` (the Marketplace restock), passes a level taken from
  `GetItemLevel` of a dropped item, the classified level.
- Before the fix `ChooseRandomItem` matched `Level` like the Ex native: level 1 also drew the Level 1 permanents
  (`clsd`, `rag1`, `rin1`, `rst1`) beside the four +1 tomes, and levels 9 and 10 returned 0.

## Evidence

The rule above rests on data and on the game executable; the shipped scripts neither confirm nor contradict it.

**Data (1.29.2, `War3.mpq` and `War3x.mpq` carry the same `ItemData.slk`).** 86 rows have `pickRandom=1`; `oldLevel`
spans 0 to 10 and `Level` 0 to 8, and 67 of the 86 differ. `oldLevel` 1 is exactly `manh`, `tdex`, `tint`, `tstr`;
`Level` 1 adds `clsd`, `rag1`, `rin1`, `rst1`. `oldLevel` 9 is `hcun`, `hval`, `mcou`, `ratf`, `rde4`, `tkno` and 10 is
`ckng`, `modt`. In `Units\UnitMetaData.slk`, `ilev` (`Level`) has `maxVal` 8 and `version` 0, and `ilvo` (`oldLevel`)
has `maxVal` 10 and `version` 1 (a Frozen Throne field); `UI\WorldEditStrings.txt` names it
`WESTRING_UEVAL_ILVO=Level (Unclassified)`.

**Executable.** `Warcraft III.exe` 1.29.2 holds the ItemData column names it reads in one run of strings:
`... drop Level pickRandom oldLevel class cooldownID ...`. The game, not only the World Editor, loads `oldLevel`, and
no other runtime consumer of it is known. `World Editor.exe` holds both `ChooseRandomItem( %d )` and
`ChooseRandomItemEx( %s, %d )` as code-generation formats.

```
strings -a "Warcraft III.exe" | grep -n -w "oldLevel\|pickRandom"
```

**Shipped scripts.** Of the 187 map files under `Maps\` and the 150 campaign and test maps in `War3Local.mpq`,
`War3x.mpq` and `War3xLocal.mpq`, one calls `ChooseRandomItem`: `Maps\Scenario\(4)WarChasers.w3m` (a Reign of Chaos
map, script dated 20 February 2003), 215 times, with levels 1 (81 calls), 2 (49), 3 (29), 4 (28), 5 (12), 6 (8),
7 (2) and 8 (6), from its unit item-drop tables. No shipped call passes 9 or 10, so no map breaks under either rule.
`(8)AzureTowerDefense.w3x` calls `ChooseRandomItemBJ(5)` once. Every other map with random drops uses
`ChooseRandomItemEx`, with levels 1 to 8 and `ITEM_TYPE_ANY` only at 1 to 8; no campaign map calls either native.

**Inference.** The Frozen Throne reclassified items (classes, `Level` 0 to 8) and kept the Reign of Chaos level as
`oldLevel` (0 to 10); the class-less native is the Reign of Chaos one, so it reads the column that keeps that
meaning, and the game loads that column for it. Retail behaviour was not observed in a running 1.29.2 game.

To repeat the script scan, extract each map's `war3map.j` with `build/bin/mpqtool -mpq "<map>" cat war3map.j`
(campaign maps first with `mpqtool -mpq War3Local.mpq cat 'Maps\Campaign\Human01.w3m'`) and grep
`ChooseRandomItem(`.

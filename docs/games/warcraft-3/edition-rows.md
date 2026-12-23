# What Reign of Chaos does without

Both editions read the same tables, and a column `version` says whose a row is: 0 for Reign of Chaos, 1 for The Frozen
Throne. 1.29.2 in Reign of Chaos mode has none of the rows with 1
([#3054](https://github.com/saschb2b/open-work-work/issues/3054)). Here a script could make them all, and some stood on
the map with their rawcode as a name.

## Measured in 1.29.2

A map in Reign of Chaos mode (`-classic`) tried every row of the four tables, December 2026:

| Table | Rows | With `version` 1 | 1.29.2 makes nothing of |
|---|---|---|---|
| `UnitData.slk` | 836 | 368 | exactly these (`CreateUnit` is null) |
| `ItemData.slk` | 273 | 142 | exactly these (`CreateItem` is null) |
| `DestructableData.slk` | 247 | 118 | exactly these (`CreateDestructable` is null) |
| `AbilityData.slk` | 799 | 314 | these (`UnitAddAbility` is false), and 19 with 0 that a Footman does not take |

```sh
P=tools/parity/probes/edition-rows.py M=build/parity/edition-rows.w3m
python3 $P $M
python3 tools/oww.py retail "$PWD/$M" --prefix "$PWD/build/retail/wine-roc" --result edition-rows.txt \
  --out build/parity/edition-rows.txt --timeout 300 -- -classic
python3 $P --read build/parity/edition-rows.txt
```

The mode wants a map by its whole path and a Wine prefix of its own. The script's head says how ours runs the map. One
ability is not tried: 1.29.2 ends when a unit gets the Orb of Darkness `AIdf` in this mode.

The Footman has three of the 19, `Aatk`, `Adef` and `Amov`. Six others are the races' build abilities (`AHbu` and the
like). Ours refuses these nine too and gives the other ten: `ACsp AHer Aalr Afih Afin Afio Afir Afiu Ansp Asou`.

`GetObjectName` answers `Default string` for a row with 1. The other columns do not decide it: `InBeta` differs from the
answer for 242 units.

The tables of the map's [data set](../../wc3-data-model.md) can leave such rows out altogether.
`Custom_V0\Units\DestructableData.slk` does. A type that no table lists is refused as well.

## In the engine

`G_KeepEditionRows` (`games/warcraft-3/game/core/edition_rows.c`) takes the rows out of a table as it loads, before its
index is built, so nothing that reads the tables meets them: random items and creeps, shops and the AI included.

- `UnitBalance`, `UnitUI`, `UnitWeapons`, `UnitAbilities` and the profile texts have no such column. Their rows go with
  the unit's `UnitData` row, so `UnitData` loads first.
- A unit that both editions have can list a newer ability: the Footman `Aihn` (Backpack), the Burrow `Arbr`, the Flying
  Machine `Aflk`. Reign of Chaos has no such ability, so its rawcode leaves the unit's list.
- In The Frozen Throne every row stays.

Tests: `wc3_edition_rows.*`, in both editions.

## Open

`UpgradeData.slk` has the column too, with 31 rows of 1. Whether 1.29.2 hides them, and what it does with a placed unit
of a hidden type, is not measured.

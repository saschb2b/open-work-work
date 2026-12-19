# Unit model versions

Nineteen unit types have a second model for The Frozen Throne: the Flying Machine (`hgyr`), Priest (`hmpr`), both Siege
Engines (`hmtt`, `hrtt`), Sorceress (`hsor`), Demolisher (`ocat`), Troll Headhunter and Berserker (`ohun`, `otbk`),
Glaive Thrower (`ebal`), Lich (`Ulic`, `Uktl`), Fel Stalker (`nfel`), seven Murlocs (`nmfs`, `nmmu`, `nmpg`, `nmrl`,
`nmrm`, `nmrr`) and the Draenei Demolisher (`ncat`). Their row in `Units\UnitUI.slk` names one `file`, and its
`fileVerFlags` (the Object Editor's Model File - Extra Versions, object data's `uver`) says which editions have a file
of their own: 1 Reign of Chaos, 2 The Frozen Throne, 3 both. The stock rows hold 0 or 2 in either edition's archives.

## The rule

| Edition played | Flag | File, if the data holds it | Else |
|---|---|---|---|
| Reign of Chaos | 1 | `NAME_V0.mdx` | `NAME.mdx` |
| The Frozen Throne | 2 | `NAME_V1.mdx` | `NAME.mdx` |

- The edition is the one played, `fs_expansion` here: a Reign of Chaos map (`.w3m`) played by The Frozen Throne shows
  the `_V1` models too.
- `umdl` and `uver` are taken from the type after the map's object data. A custom type inherits its base's flags, so a
  map's own model under a Sorceress-based type is still asked for its `_V1` file, an import's as well.
- The portrait belongs to the file that was found: `NAME_V1_portrait.mdx`, or none. `NAME_portrait.mdx` is not its
  substitute.
- Only units have versions. No other table has the column, and the archives hold no other `_V0` or `_V1` models.

`W3_UnitModel` (`games/warcraft-3/common/w3_models.c`) holds the rule. The game asks it through `G_UnitModel`
(`game/units/unit_model.c`) wherever a type's model is registered: the spawn and every change of form, the build
cursor and the building site, Polymorph's and Hex's form, a speaker's portrait (`SetCinematicScene`) and a loaded save.
The map editor and `maptool -models` ask it through `W3_RowModel` ([models in the viewport](../../editor/models.md)). The
client finds the portrait by the model's own name ([unit portraits](unit-portraits.md)).

## Measured in 1.29.2

Measured 2026-12-19 for [#2991](https://github.com/saschb2b/open-work-work/issues/2991) with
`tools/parity/probes/model-versions.j`. 1.29.2 records the files it loads among a map's `Preload` lines, so each type's
models stand after the line that made it. The map has eighteen of the nineteen types and thirteen custom ones, and the
Murloc Huntsman speaks in a cinematic scene without standing on the map.

| Type | Flags | The Frozen Throne | Reign of Chaos (`-classic`) |
|---|---|---|---|
| The stock types | 2 | `_V1` | plain |
| Custom, stock model without a `_V1` file | 2 | plain | plain |
| Sorceress with its flags set to 0 | 0 | plain | plain |
| Custom, stock Priest's model, the Footman's flags | 0 | plain | plain |
| Custom, stock Flying Machine's model | 1 | plain | plain, no `_V0` file exists |
| Custom, stock Lich's model | 3 | `_V1` | plain |
| Import alone, the Sorceress's flags | 2 | plain | plain |
| Import with a `_V1` file and a portrait without one | 2 | `_V1`, no portrait | plain, with the portrait |
| Import with a `_V0` file | 1 | plain | `_V0` |
| Import with both | 3 | `_V1` | `_V0` |
| Import with both | 1 | plain | `_V0` |
| Import with both | 2 | `_V1` | plain |

To repeat it (a `.w3m` target makes the Reign of Chaos map; `-- -classic` starts 1.29.2 in that edition, which the Wine
prefix keeps as `Preferred Game Version` 0 in its `user.reg`, so give that run a `--prefix` of its own):

```sh
python3 tools/parity/probes/model-versions.py build/parity/model-versions.w3x
python3 tools/oww.py retail "$PWD/build/parity/model-versions.w3x" --result model-versions.txt --timeout 120
grep -a 'PR \|mdx' build/retail/model-versions.txt
```

Tests: `wc3_unit_model_versions.*` (the game's callers, both editions), `editor.model_rules_follow_the_game` and
`editor.custom_objects_take_their_base_model` (the rule, a map's `uver`).

# The Inspector of a placed object

The right dock's Inspector shows the selected doodad or unit (regions, cameras and the map overview are
`ed_inspector.c`'s, unchanged). It speaks World Editor's names: the type's name and icon, the owner as the player
World Editor names, and the fields with Unit Properties' and Doodad Properties' labels
([object properties](object-properties.md)). The code is `games/warcraft-3/editor/ed_inspect_unit.c` over the
platform's widgets in `editor/edp_field.c` ([platform](platform.md)).

## The header

The type's icon (the Unit palette's button icon, loaded the first time it shows; doodads have none, as the Doodad
palette lists them by name), the type's name as the palettes show it (a custom type's from the map's object data) and
its id below. Under it World Editor's `WESTRING_UE_EDITITEM` (`&Edit %s`, filled with the name through
`Ed_ObjFill`, which takes the `%s` safely) opens the [Object Editor](object-editor.md) on the type: the tab of its kind
(units, items, destructables or doodads), the type chosen in the tree, opened down to it and scrolled to it, as the
Object Editor's Find does. A start location has no Object Editor kind and gets no button; nor does any object while
the Object Editor cannot open (`Ed_ObjCan`).

## A unit's fields

The section is titled `WESTRING_UNITPROPS` (Unit Properties) and shows what that dialog shows for the unit's kind:

| Field | Label | Shown for | Value |
|---|---|---|---|
| Owner | `WESTRING_OWNER` | units, heroes, buildings, start locations (greyed: the start's player owns it) | A drop-down of player names with their colours, below |
| Hit points | `WESTRING_UPROPS_HITPOINTS` | units, heroes, buildings | Percent, 1 to 100, with Default |
| Mana | `WESTRING_UPROPS_MANA` | a type whose `UnitBalance.slk` row has mana | Points, with Default |
| Level | `WESTRING_UPROPS_LEVEL` | heroes | 1 to the map's maximum hero level |
| Gold | `WESTRING_GOLDAMOUNT` | a type with the Gold Mine ability (`Agld`) | Gold |

An item has no owner field, as Unit Properties shows none. A custom type is looked up by its base's row
(**TODO:** the map's object data may give it other abilities and mana, which the Inspector does not read yet).

### Owner

The drop-down lists the Unit palette's owners, the map's players from `war3map.w3i` and Neutral Hostile and Neutral
Passive, each with a swatch of its colour: the team colour for players, the muted text colour for neutrals. A record
owned by a player none of them is (a neutral that is not listed, a player the map no longer has) is added at the end
under `Ed_OwnerName`'s name for it:

1. the Unit palette's owner of that number;
2. a neutral by its place from `W3_NeutralSlot` (12 in a classic map, 24 in a wide one): `WESTRING_PLAYER_NA`,
   `_NV`, `_NE`, `_NP`;
3. World Editor's name of the player (`WESTRING_PLAYER_00` to `_23`), or that key itself where the strings lack it,
   as the Unit palette shows one;
4. the number, past every slot.

The properties dialog's owner menu and the Outliner's badge ([outliner](outliner.md#the-owner-badge)) use the same
function, so the gold mine of Neutral Passive is Neutral Passive everywhere; before, it was `15` here and `U16` in
the Outliner.

### Default

`war3mapUnits.doo` keeps `-1` (`W3_UNIT_OWN`) where a unit uses its type's own hit points or mana. The Inspector
shows that value muted (100 percent, or the type's mana) beside a Default toggle in place of the `-1`. Turning
Default off stores the value shown, which can then be stepped; turning it on stores `-1` again. The toggle's text is
`WESTRING_EAX_DEFAULT`, the one plain "Default" in `WorldEditStrings.txt`: Unit Properties has no such toggle.

## A doodad's fields

The section is titled `WESTRING_DOODPROPS`. Variation is numbered from 1 to the type's `numVar`, as the properties
dialog's menu numbers it (the file stores it from 0); Life (`WESTRING_DP_LIFE`) shows for a destructable only. The
transform's facing uses `WESTRING_ROTATION` for doodads and `WESTRING_UPROPS_ROTATION` for units.

## Items dropped

Under the fields, units, heroes and buildings and destructables get `WESTRING_UPTAB_DROPTABLE` (Items Dropped), the
page of the properties dialog that edits them, read-only: Properties... opens it. `ed_drops.c` flattens what the record
drops into one list:

- its own sets (Use Custom Item Table) when it has any, each under `WESTRING_UPROPS_DROPTABLE_ITEMSET` and its number;
- else the `war3map.w3i` item table its `dropTable` names (`war3mapUnits.doo` subversion 11, `war3map.doo` version
  8; older files have no such field), under `WESTRING_UPROPS_DROPTABLE_TABLEID` with the table's name, or its number
  where `war3map.w3i` has no table of that number, so the broken link shows;
- `WESTRING_UPROPS_DROPTABLE` with `WESTRING_NONE` for a record that drops nothing.

An item is a row of its chance and its name, the dock's whole width, a long name wrapped. An item's name is the Unit
palette's. A random item is stored as `Y`, its class letter (`i` Permanent to `o` Miscellaneous, `Y` any), `I` and its
level's digit (`/` any level), as `war3map.j`'s `ChooseRandomItemEx` reads it (`w3_jassgen_tables.c`); its name is the
Unit palette's words for it: `WESTRING_RANDOM_ITEM`, the level menu's `WESTRING_LEVEL` and the level (or
`WESTRING_ANYLEVEL`) and the class menu's `WESTRING_ITEMCLASS_*`: `Random Item (Level 2, Any Class)`. A list of more
than 64 items shows its first 64, logged once. The same list gives a [creep camp](creep-camps.md) its drop level.

## One edit per change

A pick in the drop-down, a Default toggle or a step of a number makes a full copy of the record (`W3_CopyRecord`) and
commits it with `Ed_Modify`: one edit, which undo takes back whole and which rebuilds the pathing and shadows a
doodad touches. **TODO:** dragging a number commits one edit for every frame the value moves, as every Inspector field
did before; the drag should end in one.

## A narrow dock

The value column is 60 percent of the dock. When the chosen owner's name or a number with its Default toggle does not
fit there (a long name, a key shown in place of a missing string), the value goes onto a row of its own under its
label instead of being cut.

## Code and tests

- `games/warcraft-3/editor/ed_inspect_unit.c`: the header, the unit and doodad sections and their commits.
- `games/warcraft-3/editor/ed_names.c`: the owner's name and colour, `WESTRING_EAX_DEFAULT` and
  `WESTRING_UE_EDITITEM` (`Ed_LoadNames`, hooked in `ed_we.c`).
- `games/warcraft-3/editor/ed_drops.c`: Items Dropped, an item's name and level.
- `editor/edp_field.c`: `Edp_InspectHeader`, `Edp_PropSwatches`, `Edp_PropIntDefault`.
- `games/warcraft-3/tests/test_editor_inspector_names.c`, in Reign of Chaos and The Frozen Throne: the gold mine's
  owner by name and its gold; the properties dialog naming the same owner; no `-1` anywhere; a footman's owner changed
  from the drop-down and Default turned off, one edit each, both undone; a hero's level and its mana from the
  fixture's `UnitBalance.slk` (222 and 333, values no retail file has); Edit opening the Object Editor on the hero.
- `games/warcraft-3/tests/test_editor_creep_camps.c`: a creep's Items Dropped, a random item and a Ring by name.

```bash
tools/oww.py test commands 'editor.the_inspector*'
```

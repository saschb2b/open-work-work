# Search everywhere (Ctrl+K)

Part of the [map editor](../editor.md).

`Ctrl+K` (or `Ctrl+Shift+P`, or the search field in the top bar) opens the Command Palette. Typing a name finds
anything of the open map by the words the editor shows for it, as Unity Search and Unreal's search do: a unit type,
a placed doodad, a trigger, a variable, a command. Each row shows its kind in a tinted chip, so a mixed list reads at
a glance; Enter (or a click) takes the chosen row, Up and Down move the choice, Escape closes.

Before this page's work the palette matched commands and placed units by their raw label (`hfoo (P1)`), stopped at
256 units and found none of "footman", "gold mine" or a variable's name (issue #541).

## What it finds

| Kind chip | What | Matched by | A pick |
|---|---|---|---|
| `Command` | Every registered command, as `Category: Label` (`File: Save Map`), with its key | the whole text | runs it |
| `Unit type`, `Item type`, `Destructible`, `Doodad type`, `Ability`, `Buff`, `Upgrade` | The Object Editor's objects of all seven tabs, standard and custom, as its tree names them | the name or the four-letter id (`hfoo`; a custom one's detail is `h001 of hfoo`) | opens the Object Editor on that tab with the object chosen and its tree scrolled to it |
| `Placed` | Placed units and doodads, as the [Scene Outliner](outliner.md) names them (`Footman (hfoo)`, `Start Location (sloc)`) | the name and the id in it | chooses it as a click does: the Inspector shows it and the camera goes to it |
| `Region`, `Camera` | The map's regions and cameras by name | the name | the same |
| `Trigger`, `Category` | The triggers by name (with their category's name as detail) and the categories | the name | opens the Trigger Editor with that row chosen, its category opened and the tree scrolled to it (`Ed_TrigReveal`) |
| `Variable` | The global variables, with their type as the Variables dialog names it | the name | opens the Trigger Editor and its Variables dialog with that variable chosen and scrolled to, the filter emptied (`Ed_TrigVarsChoose`) |
| `Field` | Object Editor fields across all seven tabs | object and field names or ids, or a field prefix alone | selects the object, clears old filters and opens the value dialog |
| `Map text` | Nonempty strings in `war3map.wts` | full text or `TRIGSTR_010` | copies the original text, including line breaks, to the clipboard |
| `Setting` | Map Properties pages | terms such as `map name`, `map size` and `prologue` | opens the matching page |

The palette also has the commands World Editor's File menu has and the palette lacked: **Open Map**, **Save Map As**
(with `Ctrl+Shift+S`, the key Unity, Unreal and Windows programs give it; World Editor 1.29.2 has none), and
**Toggle Pathing View** (also `P`). With a map open, type `grid` for the four grid choices or `brush` for the
terrain palette's tools, including ground tiles, shapes and the current shape's sizes. A grid change preserves
Camera Bounds. Selecting a brush again keeps it armed. An empty query lists registered commands only.

## Ranking

`Edp_FuzzyScore` (`editor/edp_cmd.c`) matches the query's letters in order, letter case aside, and scores:

- a letter at a word start: the text's start, after a separator (` .-_:/>\()[]`) or a capital after a small letter
  (`GoldBonus`). A second pass moves a letter to a later word start when its first match neither starts a word nor
  follows the previous match, so "arch" takes the A of "Paladin **Arch**er" rather than the a of "Paladin";
- letters that follow each other in the text;
- the whole query as one run of the text, a space of the query standing for any run of separators ("nahkampf init"
  in "Nahkampf-Initialisierung", "file save" in "File: Save Map"), more at a word start;
- the whole text being the query ("footman" for Footman);
- one point off per 8 characters the text is longer than the query: of two equal hits the shorter name wins.

On top a kind adds a little: a type, a trigger or a variable 4, a region or a camera 2, a command 2, a placed thing 0,
so "kaserne" lists the Barracks type before the placed Barracks of the same name.

## Any number of hits

The list holds the best `EDP_PALETTE_MAX_HITS` (64) rows. A provider adds each hit with `Edp_PaletteAddHit`, which
appends while there is room and otherwise replaces the worst row when the new one scores higher, so a map of 20,000
doodads is searched whole and the best still come first. When more matched than the list holds, its last line says
how many more and to type more.

## How it is built

`ed_search.c` is the palette's provider for the map (`ed_workspace.c` registers it with `Ed_SearchInit`). Its
`open` hook (`edpPaletteProvider_t.open`, which the platform calls as the palette opens) builds one index of the open
map: the Object Editor's objects (each tab listed in turn with `Ed_ObjList`, then the window's own tab, object and
field put back), the placed records through the Outliner's `Ed_OutFormat`, and the triggers, categories and
variables as `Ed_TrigEnsure` reads them. A keystroke then only scores the index, and the platform ranks a query once:
the palette draws twice a frame, and the list is ranked again only when the query changed or the palette opened.

`Edp_PaletteSetQuery`, `Edp_PaletteHits` and `Edp_PaletteTotal` give a test or a script the list a typed query gives.

What the index costs: on a copy of 1.29.2's (2)EchoIsles.w3x (2,491 doodads, 97 units) the debug build indexes 5,511
entries in about 73 ms at each `Ctrl+K`, nearly all of it listing the seven Object Editor tabs; the placed records
take 2 ms and the triggers under 1. Nothing in the document counts edits monotonically (`ed.doc.done` and `count`
repeat after an undo and a new edit), so the index is not kept between openings.

## Tests

`games/warcraft-3/tests/test_editor_search.c`, on the fixture's new map in both editions: the hand types into
`Ctrl+K` and checks the rows and their chips for a unit type and the placed one (Kaserne-R, Kaserne-X), an item type
(Ring), a default trigger (Nahkampf-Initialisierung), a variable it made (GoldBonus), Save Map As and Toggle Pathing
View, and that each pick opens what it should; `Ctrl+Shift+S` opens Save As. Its platform test checks the ranking
rules above and that a provider's best hit among 1,000 comes first.

To look at it on a map, [scripted control](scripted-control.md) drives the palette as a hand does, on a copy of the
map in a scratch home: `ed_key ctrl+k`, then `ed_type "gold mine"`, then `screenshot` (written under the working
folder's `screenshots/`); `ed_key Return` takes the best row.

## Finding a field

Type `footman gold` or `hfoo ugol` and press Enter to edit Gold Cost. A field name prefix of three or more
characters or a four-letter field id also works on its own. Add the level or variation after a repeated field,
as in `RXhw greq 3` on the test map. The list shows the field id at the right. Each kind has a text chip and
a symbol so colour is optional.

`ed_search_fields.c` uses each indexed object's tab, id, base and use flags. It checks metadata and levels
without changing the active Object Editor tab or building an index of every possible level. The longest matching
object prefix leaves the rest of the query for the field. The hit keeps the metadata row and level until Enter,
when `Ed_ObjEditField` checks the current object again. `ed_search_extras.c` reads map texts and brush names at
query time. Text rows preview one line and identify the copy action by string number.

Run `python3 tools/oww.py test commands 'editor_field_search.*'` to exercise these destinations on both pathing
maps. The fixtures include translated labels, three upgrade levels, a nonexistent fourth level and a match on
the second line of a map string. The click test picks the field id at the right edge.

`editor/edp_palette.c` draws a result as one clickable row with a full-width selection highlight. Icons fit
inside the kind badges, sized independently of the row height. The widest badge in the results sets the start
of the aligned names. Detail text keeps its own space on the right, and hovering a clipped name shows it in full.

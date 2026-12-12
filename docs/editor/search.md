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
| `Trigger`, `Category` | The triggers by name (with their category's name as detail) and the categories | the name | opens the Trigger Editor with that row chosen |
| `Variable` | The global variables, with their type as the Variables dialog names it | the name | opens the Trigger Editor and its Variables dialog |

The palette also has the commands World Editor's File menu has and the palette lacked: **Open Map**, **Save Map As**
(with `Ctrl+Shift+S`, the key Unity, Unreal and Windows programs give it; World Editor 1.29.2 has none), and
**Toggle Pathing View** (also `P`). An empty query lists the commands only, not every object of the map.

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

## Not yet

From issue #541, still to do:

- Object fields ("Footman › Gold Cost" opening the value dialog) and the map's texts (`war3map.wts`).
- Settings ("map name" to Map Properties' page), the brush tools and the Grid as commands; an icon on each row.
- A picked variable is not yet chosen in the Variables dialog, and a trigger in a category the tree shows closed stays
  hidden: both need a hook in the Trigger Editor's own files.

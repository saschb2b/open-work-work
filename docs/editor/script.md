# Script

Part of the [map editor](../editor.md), milestone M5: the map script (built).

A map whose triggers read and whose script World Editor wrote opens in [the Trigger Editor](triggers.md) instead;
this window is for a script of another form (written by hand, pasted, optimised) and for a map whose trigger files
do not read.

The Module menu (`WESTRING_MENU_MODULE`, after Advanced) shows the map's `war3map.j` (or `scripts\war3map.j`) in the
Trigger Editor's window: Trigger Editor (`WESTRING_MENU_MODULE_SCRIPTS`, F4) opens it between the toolbar and the
status bar, titled `WESTRING_MODULE_SCRIPTS`, with the label `WESTRING_CUSTOMSCRIPT_TEXT` over the text and the line
numbers beside it; Close Module (`WESTRING_MENU_CLOSEMODULE`) or its close box shut it, and closing the map does too.
A map without a script whose triggers do not read gets an empty `war3map.j` when the window opens; the map stays
unchanged until something is typed or pasted in, and a save writes [the generated script](map-script.md) into a
script still empty. [New Map](new-map.md)'s map, whose triggers read, opens in the Trigger Editor.
While the caret is in the text, the plain keys that type or edit (Delete, the layers' letters) are the text's; Ctrl
shortcuts stay the editor's, so Ctrl+Z is the editor's Undo, never Nuklear's.

**Closing it by key** (beyond World Editor, whose Trigger Editor is a window of its own beside the main one; this one
covers the whole view): Escape closes the window when no menu and no dialog is up, with the caret in the text or not
(`Ed_ScriptEscape`, asked by `Ed_Shortcut` before the viewport's own Escape, so a selection or a chosen brush stays),
and F4, like the Module menu's item, closes the window it opened (`Ed_CmdScriptsToggle`). A function key is no
text, so F4 and F6 work with the caret in the text too. Nothing is lost: the text is the document's script from the
frame it is typed. Escape keeps its order: a menu or drop-down first, then a dialog's Cancel
([Escape](escape.md)), then the script window
(`editor.escape_and_f4_close_the_script_window`, `test_editor_scriptkeys.c`).

**TODO, what this window stands in for:** World Editor 1.29.2 never shows `war3map.j`. Its Trigger Editor lists the GUI
triggers of `war3map.wtg` and the custom script code of `war3map.wct`, and writes `war3map.j` from them at every save.
The editor writes the generated parts of the script from the map's files ([M6](map-script.md)) and shows the
triggers of a map with World Editor's script in [the Trigger Editor](triggers.md); for any other map this window
edits the script itself; the label is the one World Editor puts
over the map's custom script code.

- **The bytes as they are.** The text is `war3map.j`'s bytes, unchanged. World Editor ends many lines with CR LF
  (the section banners, `function ... returns nothing`), so the editor's font bakes U+000D, NotoSans' empty glyph
  (`ed_glyphs`, `ed_main.c`): left out, the font's fallback drew a `?` at each of those line ends. The gutter counts
  `\n` as `jass_check` counts lines, so an error's line is the gutter's.
- **One edit per run of typing.** The window's text is the document's script: a change goes into `war3map.j` on the
  frame it is typed. The first change of a run makes an edit (`CMD_SCRIPT`, `edScriptCmd_t`: the bytes it replaced
  and their replacement, after the common start and end), which grows while the caret moves only with the typing. A
  caret moved by mouse or arrow key, Undo or Redo, a save, test-play, Validate, closing the window or the map ends it.
  The Edit menu names it `WESTRING_UNDO_MODIFY_TRIGGER` (**TODO:** not compared with World Editor's Undo). Whatever
  else changes `war3map.j` (Map Properties and the Scenario dialog, for World Editor's generated parts: `CMD_PROPS`)
  calls `Ed_ScriptReload` after its edit and its Undo and Redo, so the window and the document never hold two copies:
  without it, the window's old text read as typing and put the old script back. A map opened or closed shows its
  script from the top (the scroll is reset with the window).
- **The check** is `jass_check` (`games/warcraft-3/jass/jcheck.c`): the VM's own parser over `Scripts\common.j`, then
  `Scripts\Blizzard.j`, then the map's script, each against the declarations of those before it, without running it.
  The bases are the map's own when it imports them, else the edition's archives' (The Frozen Throne finds
  `War3x.mpq`'s first). A base the data lacks is one `UNKNOWN` error, so a script never passes unchecked. The errors
  are World Editor's compile errors, named as `WESTRING_SCRIPTERR_<name>` in `UI\WorldEditGameStrings.txt`:

  | Code | When |
  |---|---|
  | `SYNTAX` | a line no other code fits, such as a statement outside a function |
  | `EXP_THEN`, `EXP_ENDIF`, `EXP_ENDLOOP`, `EXP_EXTENDS`, `EXP_FUNCTION`, `EXP_STATEMENT`, `EXP_VAR_NAME`, `EXP_FUNC_NAME` | the parser's first error in a script: it stops there |
  | `EXP_TYPE` | a type no declaration names |
  | `UNDECLARED_IDENTIFIER` | a name used before or without its declaration |
  | `REDEFINITION` | a type, global, native or function declared twice |
  | `ARG_COUNT` | a call with more or fewer arguments than the function takes |
  | `UNKNOWN` | the check could not run |

  A reserved word of JASS (`code`, `handle`, `integer`, `real`, `boolean`, `string`, `nothing` and the grammar's
  words such as `set`, `loop`, `null`) as the name of a parameter, local or global is `EXP_VAR_NAME`, as a function's
  name `EXP_FUNC_NAME`; a base type still names a type. The parser used to take them, so the map KGS TD, whose script
  named a parameter and a local `code`, passed the check and played here, while Warcraft III 1.29.2 did not compile
  its script and showed its lobby without player slots. The game's own VM parses with the same rule, so such a map
  fails here as it does in retail (`test_editor_script_keywords.c`). To compare a script with retail's stricter
  compiler, `pjass.exe` ships with Reforged in `_retail_/x86_64/JassHelper/` and runs under Wine:
  `wine pjass.exe common.j Blizzard.j war3map.j` (it also checks types, which `jass_check` does not). Retail itself
  answers too: `Warcraft III.exe -window -loadfile "Maps\Sub\x.w3x"` (a path under the install) under Proton's
  `files/bin/wine` on a hidden `Xvfb` server, with frames grabbed by `ffmpeg -f x11grab`, shows such a script as an
  empty error box and a good one in game. Outside Proton's launcher, its `d3d9.dll` needs the `libvkd3d*.dll` from
  `files/share/default_pfx/drive_c/windows/{system32,syswow64}` copied into the prefix, else the game reports it
  cannot initialize DirectX (`-opengl` does not avoid that).

  It runs on File > Validate Map Triggers (`WESTRING_MENU_VALIDATE_MAP_TRIGGERS`; **TODO:** where World Editor puts it
  is its code's), before Save and Save As when `war3map.j` changed, and before Test Map (Ctrl+F9); once per change of
  the script. World Editor's answer to a script that passes is its code's (its data has no such string); the editor
  shows an OK toast, or names the changed triggers the script was not written from
  ([the trigger check](trigger-check.md)). Validate Map Triggers and the AI bridge's `ed_validate` first write `war3map.j` from triggers
  changed since the last write (`Ed_MapScriptSave`, as a save does): they checked the script as it was, said ok to
  custom code calling a function nothing defines, and the save then refused the map
  (`editor_validate_triggers.*`, `games/warcraft-3/tests/test_editor_validate_triggers.c`).
- **Nothing is saved while it fails.** A save shows the errors and leaves the file as it was, with
  `WESTRING_ERROR_CANTSAVE` in the status bar; Test Map shows them and starts nothing, with
  `WESTRING_ERROR_TESTABORTED_SCRIPTERRS`. An unchanged script is not checked: a map opened and saved stays
  byte-identical, whatever its script.
- **ScriptErrorDialog** as `UI\WorldEditLayout.txt`'s `[ScriptErrorDialog]` places it, titled `WESTRING_SCRIPTERRORS`:
  the map's name (`NameLabel`), the count (`InfoLabel`: `WESTRING_COMPILE_ERROR_SING` or `_MULT`, `%d` the number), the
  list of messages (`List_Pos`, `ListH`; an error in `common.j` or `Blizzard.j` names its file first; a row names the
  symbol and the trigger or custom script code line it comes from, [the trigger check](trigger-check.md)), the chosen
  error's script with its line marked, and from the bottom left `WESTRING_SCRIPTERRORS_LINE` (`LineLabel`) and the line
  (`LineText`); OK at `[OKCancelButtons]`' right place. OK shows the window at the error's line, the caret at its start,
  the text taking the keyboard. **TODO:** the script view between the list and `BottomH` is the editor's reading of the
  gap the layout leaves there; World Editor 1.29.2's dialog is not compared.
- **GUI triggers.** A map with `war3map.wtg` and `war3map.wct` keeps both byte for byte. Its first change in the
  window shows, once per map, that World Editor would write `war3map.j` again from them:
  `OWWSTRING_WARNING_GUITRIGGERS` from the editor's own `UI\OpenWorkWorkEditStrings.txt`
  (`games/warcraft-3/share/UI/`, World Editor's data has no such message), in a box as wide as `[StringDialog]`.

Found in 1.29.2's data and maps:

- `[ScriptErrorDialog]` is the same in all four archives: `Dlg_Size=400,375`, `Border=5`, `BottomH=28`,
  `NameLabel_Pos=5,5` and `_Size=390,16`, `InfoLabel_Pos=5,22` and `_Size=390,16`, `List_Pos=5,40`, `ListH=120`, and
  "relative to bottom left" `LineLabel_Pos=5,20`, `_Size=30,16`, `LineText_Pos=35,21`, `_Size=50,16`.
- `War3.mpq` and `War3x.mpq` hold the same `Scripts\common.j` (178,677 bytes) and `Scripts\Blizzard.j` (452,936);
  `War3Local.mpq` and `War3xLocal.mpq` hold neither.
- The menu, window, count and line strings are in `UI\WorldEditStrings.txt`; `WESTRING_SCRIPTERRORS` and the 52
  `WESTRING_SCRIPTERR_*` messages in `UI\WorldEditGameStrings.txt`. The German `War3xLocal.mpq` lacks
  `WESTRING_SCRIPTERR_UNDECLARED_IDENTIFIER`, `_REDEFINITION` and `_RETURN_TYPE` (the editor shows the key, logged).
- `maptool -script` checks all 374 maps of the install with no error: the 187 under `Maps` outside `Maps\Download`
  (`.w3m` against `War3.mpq`, `.w3x` against both), the 150 campaign maps in `War3Local.mpq` (44), `War3x.mpq` (53)
  and `War3xLocal.mpq` (53), and the 37 downloaded maps, about half a second each.

| File | What it does |
|---|---|
| `games/warcraft-3/editor/ed_script.c`, `ed_script.h` | The window, a run of typing as one edit (`CMD_SCRIPT`, `Ed_ScriptApply`, `Ed_ScriptReload`), the check (`Ed_ScriptCheck`, `Ed_ScriptReady` before a save or test), ScriptErrorDialog and the GUI-trigger warning; `[ScriptErrorDialog]` through a DDX schema |
| `games/warcraft-3/jass/jcheck.c`, `jass_api.h` | `jass_check`: sources in order, the first `max` errors with their source and line; `jass_checkname`: a code's `WESTRING_SCRIPTERR_` name |
| `ed_ui.c`, `ed_doc.c`, `ed_we.c` | The Module menu, Validate in the File menu, F4; the edit's undo and redo, the check before `Ed_Write`, the window closed with the map; the strings and the layout |
| `games/warcraft-3/share/UI/OpenWorkWorkEditStrings.txt` | The editor's own strings, for what World Editor's data has no text for |
| `tools/maptool_script.inc` | `maptool -script`: the check over a map; `-j FILE` puts another script in its place, `-save` writes the map only when it passes |

```bash
build/bin/maptool -script "Maps/(4)LostTemple.w3m" -data War3.mpq                    # script ...: 0 errors
build/bin/maptool -script "Maps\Campaign\Human01.w3m" -mpq War3Local.mpq -data War3.mpq
build/bin/maptool -script Launch-direct.w3m -data War3.mpq -j edited.j -save Launch-script.w3m
```

- **Checks.** In `make test-commands` (`test_editor_script.c`), by keyboard and mouse in both editions:
  `editor.script_is_typed_undone_and_saved_as_maptool_saves_it` (Module > Trigger Editor or F4, a click and Home, a
  timer trigger typed as one edit, a click ending the run and a second edit, Undo by the menu item named Modify
  Trigger and Redo, Validate passing, Save As writing exactly the bytes of `Maps\Launch-script.w3m`);
  `editor.script_errors_show_at_their_line_and_block_saving` (a broken function: ScriptErrorDialog's count, message,
  line and gaps per edition, a second row chosen in Reign of Chaos, OK going to the line, Test Map and Save As
  refused with World Editor's messages, Undo back to a save identical to the map);
  `editor.script_of_a_map_with_gui_triggers_warns_once` (the Codec maps: the warning once, `war3map.wtg` and
  `war3map.wct` kept); `editor.script_strings_and_layout_follow_the_edition`;
  `editor.jass_check_finds_world_editors_errors_at_their_lines`. The editor's fixture archives hold their own
  `Scripts\common.j` and `Blizzard.j` (`resources-src/EditorData/War3/Scripts`), cut to what the fixture maps call;
  The Frozen Throne's `common.j` adds `FrozenThroneFixtureNative`, so a script calling it passes there only.
  `process_map_launch.script_edited_map_runs_its_trigger` (`make test-wc3-map-launch`) plays
  `Launch-script.w3m`, which `maptool -script -j -save` makes at fixture time from the same edit
  (`tools/wc3fixturegen.py script`): half a second in, its timer trigger gives player 1 3,217 gold.
- **Not yet.** Editing GUI functions in [the Trigger Editor](triggers.md), which this window stands in for. The check covers the declarations and the
  parser's errors; World Editor also checks types (`ARG_TYPE`, `TYPE_MISMATCH`, `RETURN_TYPE`, `NEED_RETURN`,
  `SET_CONST`, `NOT_ARRAY` and more of its 52 codes), so a script it refuses for a type error passes here (**TODO**).
  The script view in the dialog shows one error's lines; find and replace, word wrap and syntax colouring are not
  there.

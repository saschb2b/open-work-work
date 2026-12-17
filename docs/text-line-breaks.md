# Text line breaks

Where drawn text (game messages, quests, dialogs, multiboards, tooltips, every `R_DrawText`) starts a new line, and
why a carriage return is one of those places (issue #427).

## What 1.29.2 does

`Warcraft III.exe` 1.29.2 reads text one token at a time (the function at `0x7ea100`; find it again with
`objdump -d -M intel "Warcraft III.exe"` and the `cmp eax,0xa` / `cmp eax,0xd` / `cmp eax,0x7c` run). After decoding
one UTF-8 code point:

| Code point | Token |
|---|---|
| `\n` (U+000A) | line break |
| `\r` (U+000D) | line break; a `\n` right after it is read into the same break |
| `\|` | an escape: the next character picks it (`\|n`/`\|N` line break, `\|c`, `\|r`, ...) |

So `\n`, `\r` and `\r\n` are each one line break, `\n\r` is two, and a CR never draws a glyph.

The text keeps its CR bytes until it is drawn: JASS string literals keep them (`StringLength` counts them), and so do
`war3map.wts` strings. World Editor writes CRLF everywhere, so multi-line strings carry `\r\n`. Fight Of Characters3
9.1a's opening message is `"...패치사항을\r\n알고싶다면 F9를 눌러보세요.|r\r\n\r\n|c00ff8040*영웅 선택 제한시간 (60초)|r\r\n\r\n"`;
its quests (`CreateQuestBJ`) carry CRLF too.

## What the engine does

- `renderer/r_font.c` `line_break_len()` answers the bytes a break takes at a position (`\r\n` and `|n`/`|N` two,
  `\r` and `\n` one, else 0). `process_text` (layout and drawing), `measure_line_width` (centred and right-aligned
  lines) and `will_word_fit` (a word's trailing spaces stop at a break) all use it, so the three agree.
- Before, only `\n` and `|n` broke a line: each CR drew the font's `.notdef` box at the line end, also on the blank
  lines between messages, and widened its line by the box's advance.
- Nothing strips the CR earlier: the JASS VM and the string loaders keep the bytes as retail does.
- Game-side line counters already treat CR as a break: `UI_IsSingleLineText` in
  `games/warcraft-3/game/hud/hud.c`. The client's `SCR_LayoutRect` measures through `re.GetTextSize`.

## Trigger strings keep their lines

A `war3map.wts` string is every byte from the line after its `{` to the line break before the first line that starts
with `}`, its own CRLF or LF line breaks and blank lines included, as 1.29.2 draws them: Sheep Tag 8.0's credits
(`STRING 115`, eight CRLF lines) show as eight lines in retail. Two readers keep it so: the game's
`CM_ParseStrings` (`games/warcraft-3/common/world_strings.inc`) and the menu's `UI_ParseTrigStrings` (`games/warcraft-3/menu/menu_map_data.c`),
which match the editor's exact `WTS_Read` (`games/warcraft-3/common/w3_mapfiles.c`). Both used to append the lines
with nothing between them and skip blank lines, which ran a map's lines and paragraphs together. Tests:
`wc3_trigstr_lines.*` (in-engine) and `menu_trigstr_lines.*` (`tools/oww.py test menu`).

## Tests

`tools/oww.py test renderer-font 'renderer_font_line_breaks.*'` (`tests/test_renderer_font_line_breaks.c`): CRLF,
blank CRLF lines, lone CR, `\n\r` and word wrap past a CR, against the same text with `\n`. Its font is built in
memory by `tests/test_font_build.h`, as for the other font suites; CR is its empty `.notdef`, which still advances.
Where word-wrapped text breaks between line breaks is [Text line breaking](text-line-breaking.md).

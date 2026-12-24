# Text line breaking

Where word-wrapped text (`DRAW_WORD_WRAP`: quest texts, game messages, tooltips) starts a new line, as 1.29.2 does,
and how that was measured. Chinese and Japanese are written without spaces; before
[#424](https://github.com/saschb2b/open-work-work/issues/424) such a line stacked one character per line.

## The rule

1.29.2 breaks a line only at a space (and at `|n`, `\n`, `\r` or `\r\n`: [Text line breaks](text-line-breaks.md)):

1. A word that does not fit the rest of the line moves, whole, to the next line.
2. A word wider than a whole line breaks after the character that crosses the line's end: a character that begins
   inside the line stays on it, even where it ends past it ([#906](https://github.com/saschb2b/open-work-work/issues/906)).
3. No character is a break point of its own. Han, kana, Hangul, `。`, `，` and `「` count as letters, so Chinese and
   Japanese wrap by rule 2: at any character, with no kinsoku (a line may start with `。`).

## In the engine

`R_WrapBefore` in `renderer/r_font.c` decides before each glyph. A word is measured whole where it starts
(`will_word_fit`: the word and the spaces after it): after a space, a line break, the game's icon tag (`<Icon,N>`,
[angle brackets in text](text-angle-brackets.md)) or a colour code (`|c`, `|r`), since `will_word_fit` stops at a
`|`. Inside a word each glyph is checked alone, by where it begins, so each glyph is measured at most twice. `process_text` (drawing and `R_GetTextSize`) and `measure_line_width` (each line's own width
for centred and right-aligned text) use the same function.

Before #424 the engine measured the rest of the word at every glyph: a word wider than the line went one glyph per
line until its rest fitted. Before #906 it moved the crossing glyph to the next line, so a size 20 text tag held 11
letters of a long word where 1.29.2 holds 13.

## Cut at the wrap

With `DRAW_CUT_AT_WRAP` (a text frame whose `uiLabel_t.flags` has `UILABEL_CUT_AT_WRAP`) a line ends where it would
wrap: the rest of it, up to its next `|n`, is not drawn or measured, while colour codes there still take effect. A
`|n` still starts a line. A cut line has its first glyph only where it fits, so a label with no room draws nothing
(a leaderboard squeezed below a timer dialog shows its values alone, [#521](https://github.com/saschb2b/open-work-work/issues/521)),
and a cut word ends before its first glyph that does not fit whole, where wrapping keeps the crossing glyph (a
leaderboard cuts "WWWW..." at its first letter that does not fit); plain wrapping keeps a line's first glyph whatever
the room, so it always advances. 1.29.2's leaderboard draws its
labels and title that way
([leaderboards](games/warcraft-3/leaderboards.md#hud), [#496](https://github.com/saschb2b/open-work-work/issues/496)).
`process_text` sets its `cut` state at the wrap and clears it at the line break; `renderer_font_cut_at_wrap.*` tests
it.

With `DRAW_KEEP_CROSSING` too (`UILABEL_KEEP_CROSSING`) a cut line ends where a wrapped one would, after the glyph
that crosses its end, and that glyph is drawn whole: 1.29.2 cuts the text of a multiboard's cell so
([the cells](games/warcraft-3/multiboard-and-texttag.md#hud), [#2987](https://github.com/saschb2b/open-work-work/issues/2987)).
`renderer_font_keep_crossing.*` tests it.

## In the middle of a box

A text with `FONT_JUSTIFYMIDDLE` stands where 1.29.2 puts it: a line takes one em, the whole pixels nearest to its font's
height, around its middle, and its baseline lies on a whole pixel of that em, at the share the font's `hhea` ascent has
of its ascent and descent. FRIZQT ascends 965 of 1000 units and descends 250, so that is 0.794: a line of 20 or 22 px has
its baseline 6 px below the middle, one of 30 px 9. `R_MiddleBaseline` in `renderer/r_font.c` does it.

Ours centred the font's line box, 1.215 em of FRIZQT, so such a text stood 1 px lower at 20 px and 2 px at 22 and 30.
Measured at 1600x1200, 2000 px a UI unit, on the scenes of [#2987](https://github.com/saschb2b/open-work-work/issues/2987)
(rows of light ink, from the screen's top):

| Text | 1.29.2 | Ours before | Now |
|---|---|---|---|
| `Menü (F10)` | 14 to 27 | 15 to 28 | 14 to 27 |
| The gold beside its icon | 15 to 28 | 16 to 29 | 15 to 28 |
| A leaderboard's title | 106 to 116 | 108 to 118 | 106 to 116 |
| A multiboard's cells | 128 to 141 | 129 to 143 | 128 to 141 |
| A script dialog's title | 400 to 414 | 403 to 417 | 401 to 415 |

`renderer_font_middle_line.*` holds the baseline. Texts at the top of their box follow another rule, which is not
measured: chat lines stand 3 px lower here than in 1.29.2, the names in the info panel 4 to 6.

## At most n lines

With `drawText_t.maxLines` (a text frame whose `uiLabel_t.flags` carry `UILABEL_MAX_LINES(n)` in their high byte) the
text ends where its line n+1 would start, wrapped lines counted: nothing after it is drawn or measured. 1.29.2's
loading screen draws twelve lines of a map's loading text that way
([the loading screen's texts](games/warcraft-3/loading-screen.md), [#516](https://github.com/saschb2b/open-work-work/issues/516)).
`process_text` counts lines at each `|n` and wrap; `renderer_font_max_lines.*` tests it.

## How 1.29.2 was measured

Retail 1.29.2 (enUS) under GE-Proton's Wine in a private prefix, on `Xvfb :93 -screen 0 1280x800x24`, started with
`"Warcraft III.exe" -window -graphicsapi OpenGL2 -loadfile 'Z:\path\probe.w3m'` from the installation folder, and
captured with `ffmpeg -f x11grab -video_size 1280x800 -i :93 -frames:v 1 shot.png` (`xwd` is not installed). The
probe is a copy of `Maps/(2)BootyBay.w3m` whose `main` starts a timer that calls `DisplayTimedTextToPlayer`; pack it
with `build/bin/maptool -script copy.w3m -data War3.mpq -j probe.j -save probe.w3m`.

| Message | Where retail broke it |
|---|---|
| `Hello world ` + the alphabet three times | `Hello world` alone, then the word, broken where it overflows |
| `Hello world ` + the alphabet twice | `Hello world`, then the whole word |
| `a:` + eight ten-letter groups, `AAAAAAAAAABBBBBBBBBB...` | inside the sixth group, between its ninth and tenth `F` |
| the same groups with `甲`, `あ`, `한`, `。` or `「` between them | at the same letter: no break point at any of them |

Where the break falls inside a long word (#906) comes from `tools/parity/probes/message-long-word.j`: four game
messages, each one word of 120 `W`, 300 `i`, 120 `M` or 300 `l`, at 1280x720 (`tools/oww.py retail MAP --size
1280x720 --fullscreen --driver "sleep 30; ffmpeg ... -frames:v 1 shot.png"`). The last glyph of each first line
begins at x 818 (`W`, 17 px a step), 823 (`i`, 4 px), 815 (`M`, 16 px) and 823 (`l`), and the `W` and `M` lines end
at 832 and 827, past the `i` line's 826. So the line's end lies between 823 and 827 and each line keeps the glyph that
begins before it: had the crossing glyph moved on, the `W` line could not end past the `i` line. Text tags break the
same way: their long words keep a glyph that begins at 226-235 px of a 236 px line
([text tag layout](games/warcraft-3/multiboard-and-texttag.md#text-tag-layout)).

The enUS client draws no CJK in map text. `MasterFont` and `MessageFont` are `Fonts\FRIZQT__.TTF`, which has none of
these characters, and retail drops them with no advance. They are still in the string, so a break point at any of
them would have shown in the last row. This assumes the localized clients break lines with the same code: the
rule lives in the executable, not in the fonts.

`，`, `Ж` and `€` between the groups moved the break one letter later. Retail advances those missing glyphs slightly
backwards (the first line held 60 letters in 483 pixels instead of 59 in 480), so the break still fell at the first
letter that overflowed.

What did not make retail draw CJK (a localized client would):

- `chatsupport` (`HKCU\Software\Blizzard Entertainment\Warcraft III\Misc`, 4 = Simplified Chinese) changes the chat
  font only, not game messages.
- `[Default] MessageFont=Fonts\dfst-m3u.ttf` in the map's `war3mapSkin.txt` is ignored for game messages.
- Typing CJK into the chat box: XTest key events with Unicode keysyms do not reach the game under Wine, and
  `WM_CHAR` posted into the game (through Frida) arrives as `?`, or as single GBK bytes under `LC_ALL=zh_CN.UTF-8`.

## Tests

`tools/oww.py test renderer-font 'renderer_font_wrap.*'` (`tests/test_renderer_font_wrap.c`): unspaced Chinese and
kana, an over-long Latin word, a word moved whole and then broken, and right-aligned lines of a broken word;
`renderer_font_long_word.*` the crossing glyph, kept by wrapping and dropped by a cut line. The
fonts are tiny TrueType files built in memory by `tests/test_font_build.h`, as for the other font suites.

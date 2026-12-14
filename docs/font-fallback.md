# Font fallback

How text draws a character its own font has no glyph for, such as Hangul or Han in a Korean or Chinese map, whose
skin font `Fonts\FRIZQT__.TTF` (`MasterFont` in `UI\war3skins.txt`) has Latin only. Before this, such text drew as
`.notdef` boxes (issue #411).

## What 1.29.2 has

- `War3.mpq` ships five extra faces beside `FRIZQT__.TTF`. Four are East Asian; `UI\MiscUI.txt` (in
  `War3Local.mpq`, `War3x.mpq` and `War3xLocal.mpq`) lists them under `[ChatFonts]`:

  | Key | Display name | File | Face | Has |
  |---|---|---|---|---|
  | `ChatFont0` | Default | `Fonts\frizqt__.ttf` | Friz Quadrata | Latin only |
  | `ChatFont1` | Japanese | `Fonts\tt5500m_.ttf` | SquareGothicMd BT | kana, 6682 Han |
  | `ChatFont2` | Korean | `Fonts\DFHeiMd.ttf` | DynaFont Hei | 2350 Hangul (KS X 1001), 4620 Han |
  | `ChatFont3` | Traditional Chinese | `Fonts\dffn_b31.ttf` | DynaFont | 13068 Han (Big5) |
  | `ChatFont4` | Simplified Chinese | `Fonts\dfst-m3u.ttf` | Song Light | kana, 6763 Han (GB2312), 30844 glyphs |

  `NIM_____.ttf` and `THOWR___.TTF` are not in the list.
- Retail shows the list as the Options screen's **Chat Support** menu (`ChatSupportMenu` in the Gameplay panel,
  hidden when `ChatFontEnabled=0`): the player picks one face. `Warcraft III.exe` names no font but `FRIZQT__.TTF`;
  every other face comes from this list.
- There is no Chat Support setting: the Gameplay page hides that row with retail's other dead rows
  (`games/warcraft-3/menu/screens/options_gameplay_sound.c`).

## What the engine does

A deliberate superset: every listed face is a per-glyph fallback, so the text reads without a setting.

1. At `M_Init` the menu module (`UI_LoadFontFallbacks`, `games/warcraft-3/menu/menu_fonts.c`) reads `ChatFont1` to
   the last `ChatFont<X>` of `[ChatFonts]` and hands them to `re.SetFontFallbacks` in the file's order. A data set
   without the section logs `UI_LoadFontFallbacks: UI\MiscUI.txt names no [ChatFonts]` and clears the list.
2. The renderer (`renderer/r_font.c`) builds a run per text: its own font, and only when the text has a
   non-ASCII character the font lacks, the fallbacks at the same size (`R_LoadFont`, loaded on first need) and the
   **pick**, the fallback that has most of the missing characters; a tie goes to the face with more glyphs.
3. Each character draws from its own font if that has the glyph (ASCII always does), else the pick, else the first
   fallback that has it, else the own font's `.notdef` box. A fallback glyph is moved onto the own font's baseline.

The pick keeps one word in one face: Song and SquareGothic both have 中, but only Song has 汉, so "中汉" draws in Song
rather than half in each. Short texts of shared characters ("中国") go to the broadest face, Song, which is what
longer Chinese texts pick too. Korean picks DynaFont Hei, the only face with Hangul; Big5-only characters pick
DynaFont.

All sizes of one font file share one copy of its data (`font_t.borrowed`), so the 6 MB Song face is read once. Fonts
are released only all together at renderer shutdown. A fallback that does not load is logged once
(`R_LoadFont: fallback font ... did not load`) and skipped.

## Code points and glyph pages

Text is UTF-8. `utf8_to_codepoint` (`renderer/r_font.c`) decodes it into code points U+0000..U+10FFFF: a stray
continuation byte, a sequence cut short (by the next character or by the text's end) and one past U+10FFFF each
decode as one U+FFFD, and a cut-short sequence stops before the byte that cut it, so decoding never reads past the
terminator.

Glyphs bake 256 at a time into a page per font, keyed by the whole code point `>> 8` (`R_GetGlyphSet`). A font holds
its page slots one Unicode plane at a time, allocated when the plane draws its first glyph, so text in the Basic
Multilingual Plane costs one plane, and emoji and CJK Extension B (U+20000 on) draw their own glyphs from fonts that
have them. Before, the page index was taken modulo 256, so U+1F600 drew U+F600's glyph
([#425](https://github.com/saschb2b/open-work-work/issues/425)).

## Line breaking

Chinese and Japanese, written without spaces, wrap as 1.29.2 wraps any word wider than a line: before the first
character that does not fit ([text line breaking](text-line-breaking.md)).

## Tests

- `tools/oww.py test renderer-font 'renderer_font_fallback.*'`: tiny TrueType fonts built in memory
  (`tests/test_renderer_font_fallback.c`) cover the fallback, the pick, per-glyph mixing, a missing file and a tie.
- `tools/oww.py test renderer-font 'renderer_font_codepoints.*'`: code points above U+FFFF draw their own glyph, never
  the BMP glyph their page used to alias, and malformed UTF-8 draws one U+FFFD per bad sequence
  (`tests/test_renderer_font_codepoints.c`). Both suites build their fonts with `tests/test_font_build.h`.
- `tools/oww.py test menu 'menu_fonts.*'`: `[ChatFonts]` parsing (`games/warcraft-3/tests/test_menu_fonts.c`).

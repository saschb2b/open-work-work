# Colour codes in text

How the text renderer (`renderer/r_font.c`) reads `|c` and `|r` in text it lays out.

## What is a code

`|cAARRGGBB` colours the text after it, `|r` returns to the text's own colour. The renderer ignores the code's
alpha byte where it is `00` (maps write `|c00rrggbb` everywhere) and scales it by the text's own alpha, so fading
text fades its coloured words too.

`colour_code_len` decides what is a code, for both the line measurer (`measure_line_width`, used to centre and
right-align lines) and the layout that draws (`process_text`), so a line measures what it draws. A `|c` (or `|C`)
is a code only when eight hex digits follow it. Anything shorter is plain text: `Gold|c`, `|cff` and `|cffffff`
draw their characters.

## Why

Before [#1070](https://github.com/saschb2b/open-work-work/issues/1070) the layout stepped ten bytes past any `|c`
without checking that ten bytes remained, so a string ending inside a code moved past its NUL and read, and drew,
whatever memory followed it.

## What 1.29.2 does

Unmeasured: what retail draws for a `|c` with fewer than eight hex digits after it is not known. Drawing it as
text is this renderer's choice, the same one the map browser's description cleaner (`common/mapsite.c`) makes.

## Tests

`tests/test_renderer_font_colour_codes.c`: texts ending in `|c`, `|cff` and `|cffffff` with more glyphs after the
NUL draw and measure only their own characters, and a whole `|cffff0000` still colours up to `|r`.

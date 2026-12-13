# Text glyph spacing

How far apart 1.29.2 sets the glyphs of a line, and how that was measured. Issues
[#905](https://github.com/saschb2b/open-work-work/issues/905) and [#953](https://github.com/saschb2b/open-work-work/issues/953):
the renderer stepped every glyph by its advance, so FRIZQT text ran 5-10 % wider than 1.29.2's.

## The rule

1. A label steps by the width of the glyph bitmap. Round the on-screen em to the nearest pixel, scale the glyf
   table's `xMin` and `xMax` to that em and round each to 1/64 pixel (26.6 fixed point). The step is then
   `ceil(right) - floor(left)`. The renderer draws that box
   from the pen. Its advance and side bearings play no part: FRIZQT's `1` advances 640 of 1000 units but its ink spans
   282, `I` 200 for 304.
2. A glyph without an outline, a space, steps by its advance floored to whole screen pixels.
3. A pair in the font's `kern` table moves closer by the kern: `AV` -79, `LT` -75, `17` -128 of 1000.

So digits are no longer one width: `11111 / 11111` is much narrower than `10000 / 10000`, which is what the
portrait's cut-off follows ([portrait hit points](games/warcraft-3/portrait-hit-points.md)).

## In the engine

`R_LoadGlyphSet` in `renderer/r_font.c` rewrites each baked glyph when its page is baked: `xadvance` becomes the
glyf box width (`stbtt_GetGlyphBox`) at the page's scale, `glyphSet_t.ink` keeps the box's `xMin` and `xMax` in
baked pixels, and `xoff` moves left by `xMin`, so the box starts at the pen. `textRun_t.subpixels` converts those
edges to units of 1/64 pixel at the rounded em. This reproduces the [portrait digit steps](games/warcraft-3/portrait-hit-points.md#the-texts-size)
without running font hinting instructions. `tests/test_renderer_font_spacing_pixels.c` checks both measurement
and drawn positions with synthetic boxes. `R_RunAdvance` rounds the box out to
whole screen pixels, or floors the advance of a glyph whose box is empty, with `textRun_t.pixels`, the screen pixels
per baked pixel that `R_TextRun` takes from `tr.drawableSize` and `R_UISceneRect`. With no screen yet (the font
tests), the box is not rounded and an advance floors to a baked pixel. So a text's width follows the screen's
resolution, as 1.29.2's does. `R_RunAdvance` then adds the font's kern (`stbtt_GetCodepointKernAdvance`), not
rounded, for the glyph that follows when both come from the same font; a colour code or a line break between two
glyphs ends the pair. Measuring, wrapping and drawing all step through
`R_RunAdvance`, so they agree. Tests: `tests/test_renderer_font_spacing.c` (`renderer_font_spacing.*`), with a kern
pair in the in-memory test font (`tests/test_font_build.h`).

The rule is the renderer's, so it holds for every font and every text: text tags, frames, tooltips, chat. Only
FRIZQT was measured.

## Measured in 1.29.2

`tools/parity/probes/texttag-spacing.j` draws white text tags at sizes 12, 20 and 30, one string per row: a glyph
repeated, kerned pairs repeated, and `H H H H H H`. Size 20 at 1280x720, ink from the left edge of one glyph to the
next, against the box at 0.03283 px per font unit, the scale the steps fit:

| Text | Step | Box rounded out | Ink box | Advance |
|---|---|---|---|---|
| `H` | 24 | 24 | 22.5 | 26.0 |
| `o` | 19 | 19 | 18.1 | 20.7 |
| `I` | 8 | 8 | 6.6 | 10.0 |
| `A`, `M`, `W`, `F` (earlier run) | 26, 33, 34, 14 | 26, 33, 34, 14 | 24.8, 31.2, 32.7, 12.8 | 25.2, 32.9, 32.9, 15.4 |
| `i`, `l` (earlier run) | 6, 6 | 7, 6 | 5.7, 5.7 | 8.4, 8.3 |
| space, after `H` | 8 | none | none | 8.6, floored 8 |

Game messages say the same at another size. `tools/parity/probes/message-long-word.j` shows four messages, each one
word of 120 `W`, 300 `i`, 120 `M` or 300 `l`; their steps are 17, 4, 16 and 4 px. Rounding the box out fits all four
at one scale (0.01537 to 0.01616 px per unit); rounding its width to the nearest pixel, or up, or each edge to the
nearest pixel, misses two of them at any scale.

Kerned pairs, as one period of the pair repeated, with the steps rounded out:

| Pair | Period | Without kern | With the whole kern | Share of the kern 1.29.2 applies |
|---|---|---|---|---|
| `17` `71` | 21 | 28 | 20.7 | 0.96 |
| `AV` `VA` | 42 | 49 | 43.9 | 1.38 |
| `LT` `TL` | 34 | 36 | 33.5 | 0.81 |
| `11` `11` | 12 | 20 | 9.4 | 0.75 |

A kern of one or two pixels lands as anything from none to twice it: 1.29.2 rounds the kerned place too, which
the engine does not (#1016). #905's size 15 steps from `A` to `I` (20 14 17 17 13 9 19 18) are the ink boxes at one
scale (20.0 14.2 16.3 17.2 12.9 10.3 18.1 18.1), each within 1.3 pixels.

The engine's size 20 tags at 1280x720 step `H` 24, `o` 19, `I` 8 and `H H` 32, as 1.29.2's; stepped by the box
alone, without rounding, `I` and `H H` were 6.8 and 31.4, and by the advance all four were 26.5, 21.0, 10.2 and
34.8.

## Differences that remain

- 1.29.2 kerns `11` by less than the table at small sizes: about 0.68 of it at size 20, 0.57 at size 12, and at the
  portrait's size (`11111 / 11111` 54 px wide, 58 by the box alone) hardly at all. Here every size kerns in full,
  so a run of `1`s is a few pixels narrower. Other pairs follow the table
  ([#1016](https://github.com/saschb2b/open-work-work/issues/1016)).
- A glyph draws its ink from the pen, where 1.29.2 draws its bitmap there, so the ink sits up to a pixel left of
  1.29.2's; the steps, and so a line's width, are the same.

## How it was measured

```bash
D=$(python3 -c "import sys; sys.path.insert(0,'tools'); import oww; print(oww.data_dir())")
build/bin/maptool -newmap -data "$D/War3.mpq" -data "$D/War3x.mpq" -data "$D/War3xLocal.mpq" -save flat.w3x
build/bin/maptool -script flat.w3x -data "$D/War3.mpq" -data "$D/War3x.mpq" -j tools/parity/probes/texttag-spacing.j \
    -save spacing.w3x
python3 tools/oww.py retail spacing.w3x --size 1280x720 --fullscreen --timeout 120 \
    --driver "sleep 30; ffmpeg -loglevel error -y -f x11grab -video_size 1280x720 -i \$DISPLAY -frames:v 1 spacing.png"
```

Read each row's ink columns (a pixel is ink when its darkest channel is above 128): a glyph's left ink edge is its
pen position, so the distance between two glyphs' left edges is the step. At size 30 a row is longer than a text
tag's wrap width and wraps onto itself; use sizes 12 and 20. FRIZQT's glyf boxes, advances and kern pairs come
from `Fonts\FRIZQT__.TTF` in War3.mpq.

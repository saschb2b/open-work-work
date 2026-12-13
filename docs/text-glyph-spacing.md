# Text glyph spacing

How far apart 1.29.2 sets the glyphs of a line, and how that was measured. Issues
[#905](https://github.com/saschb2b/open-work-work/issues/905) and [#953](https://github.com/saschb2b/open-work-work/issues/953):
the renderer stepped every glyph by its advance, so FRIZQT text ran 5-10 % wider than 1.29.2's.

## The rule

1. A glyph steps by its ink box, the glyf table's `xMax - xMin`, and draws that box from the pen. Its advance and
   side bearings play no part: FRIZQT's `1` advances 640 of 1000 units but steps 282, `I` steps 200 for 304.
2. A glyph without an outline, a space, steps by its advance.
3. A pair in the font's `kern` table moves closer by the kern: `AV` -79, `LT` -75, `17` -128 of 1000.

So digits are no longer one width: `11111 / 11111` is much narrower than `10000 / 10000`, which is what the
portrait's cut-off follows ([portrait hit points](games/warcraft-3/portrait-hit-points.md)).

## In the engine

`R_LoadGlyphSet` in `renderer/r_font.c` rewrites each baked glyph when its page is baked: `xadvance` becomes the
glyf box width (`stbtt_GetGlyphBox`) at the page's scale and `xoff` moves left by `xMin`, so the box starts at the
pen. A glyph whose box is empty keeps its advance, floored to a baked pixel as before. `R_RunAdvance` adds the
font's kern (`stbtt_GetCodepointKernAdvance`) for the glyph that follows when both come from the same font; a
colour code or a line break between two glyphs ends the pair. Measuring, wrapping and drawing all step through
`R_RunAdvance`, so they agree. Tests: `tests/test_renderer_font_spacing.c` (`renderer_font_spacing.*`), with a kern
pair in the in-memory test font (`tests/test_font_build.h`).

The rule is the renderer's, so it holds for every font and every text: text tags, frames, tooltips, chat. Only
FRIZQT was measured.

## Measured in 1.29.2

`tools/parity/probes/texttag-spacing.j` draws white text tags at sizes 12, 20 and 30, one string per row: a glyph
repeated, kerned pairs repeated, and `H H H H H H`. Size 20 at 1280x720 (about 0.035 px per font unit), ink from
the left edge of one glyph to the next:

| Text | Step | Ink box | Advance |
|---|---|---|---|
| `H` | 24 | 24.0 | 27.7 |
| `o` | 19 | 19.3 | 22.1 |
| `I` | 8 | 7.0 | 10.6 |
| `A`, `M`, `W`, `F` (earlier run) | 26, 33, 34, 14 | 26.5, 33.3, 34.9, 13.7 | 26.8, 35.1, 35.1, 16.4 |
| `i`, `l` (earlier run) | 6, 6 | 6.1, 6.1 | 9.0, 8.8 |
| space, after `H` | 8 | none | 9.1 |

Kerned pairs, as one period of the pair repeated:

| Pair | Period | Without kern | With the whole kern | Share of the kern 1.29.2 applies |
|---|---|---|---|---|
| `17` `71` | 21 | 27.5 | 19.7 | 0.84 |
| `AV` `VA` | 42 | 49.3 | 43.9 | 1.35 |
| `LT` `TL` | 34 | 36.3 | 33.7 | 0.90 |
| `11` `11` | 12 | 19.7 | 8.4 | 0.68 |

Steps are whole pixels: 1.29.2 rounds each glyph's place, so a step is the box width give or take a pixel, and a
kern of one or two pixels lands as anything from none to twice it. #905's size 15 steps from `A` to `I`
(20 14 17 17 13 9 19 18) are the ink boxes at one scale (20.0 14.2 16.3 17.2 12.9 10.3 18.1 18.1), each within
1.3 pixels.

## Differences that remain

- 1.29.2 kerns `11` by less than the table at small sizes: about 0.68 of it at size 20, 0.57 at size 12, and at the
  portrait's size (`11111 / 11111` 54 px wide, 58 by the box alone) hardly at all. Here every size kerns in full,
  so a run of `1`s is a few pixels narrower; the portrait's shown and dropped texts stay as 1.29.2's, since its
  cut-off separates the same way with or without the kern. Other pairs follow the table
  ([#1016](https://github.com/saschb2b/open-work-work/issues/1016)).
- Steps here are not rounded to whole screen pixels, so a glyph sits up to a pixel from where 1.29.2 puts it.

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

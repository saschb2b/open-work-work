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
2. A glyph without an outline, a space, steps by its advance floored to whole screen pixels. Ours steps a wide
   glyph, Chinese, Japanese or Korean, that way too ([wide glyphs](#wide-glyphs)).
3. A pair in the font's `kern` table moves closer by the kern at the rounded em, truncated toward zero to whole
   pixels: `AV` -79, `LT` -75, `17` -128 of 1000, so `17` at a 13 px em moves -1 pixel, not -1.66 or -2.
4. Some pairs then move by whole pixels of their own, by character code and in every font: `11` sits one pixel
   wider, even in a font with no kerns ([the pair table](#the-pair-table)).

So digits are no longer one width: `11111 / 11111` is much narrower than `10000 / 10000`, which is what the
portrait's cut-off follows ([portrait hit points](games/warcraft-3/portrait-hit-points.md)).

## In the engine

`R_LoadGlyphSet` in `renderer/r_font.c` rewrites each baked glyph when its page is baked: `xadvance` becomes the
glyf box width (`stbtt_GetGlyphBox`) at the page's scale, `glyphSet_t.ink` keeps the box's `xMin` and `xMax` in
baked pixels, and on a screen `xoff` is 0, so the bitmap, the box rounded out to whole pixels, starts at the pen
([how glyphs are rasterized](#how-glyphs-are-rasterized)); with no screen `xoff` moves left by `xMin`, so the box
starts there. `textRun_t.subpixels` converts those
edges to units of 1/64 pixel at the rounded em. This reproduces the [portrait digit steps](games/warcraft-3/portrait-hit-points.md#the-texts-size)
without running font hinting instructions. `tests/test_renderer_font_spacing_pixels.c` checks both measurement
and drawn positions with synthetic boxes. `R_RunAdvance` rounds the box out to
whole screen pixels, or floors the advance of a glyph whose box is empty, with `textRun_t.pixels`, the screen pixels
per baked pixel that `R_TextRun` takes from `tr.drawableSize` and `R_UISceneRect`. With no screen yet (the font
tests), the box is not rounded and an advance floors to a baked pixel. So a text's width follows the screen's
resolution, as 1.29.2's does. `R_RunAdvance` then adds the font's kern (`stbtt_GetCodepointKernAdvance`), not
truncated toward zero in screen pixels at the rounded em (`textRun_t.subpixels`), for the glyph that follows when both
come from the same font, then the pixels the game names for the pair; a colour code or a line break between two
glyphs ends the pair. With no screen the kern stays fractional and the game's pairs do not apply. Measuring, wrapping
and drawing all step through `R_RunAdvance`, so they agree. Tests: `tests/test_renderer_font_spacing.c` (`renderer_font_spacing.*`), with a kern
pair in the in-memory test font (`tests/test_font_build.h`); `tests/test_renderer_font_kern_pairs.c`
(`renderer_font_kern_pairs.*`) checks the truncation and the game's pairs.

### How glyphs are rasterized

A glyph page is rasterized at the screen's em in whole pixels, the em the steps above round to, and each glyph draws
texel for screen pixel on whole pixels (`get_screenrect`), as 1.29.2 rasterizes at the screen's size.
`glyphSet_t.pixels` names the screen a page was baked for, and `R_GetGlyphSet` bakes it again when the window or
the mode changes. The bitmaps' offsets and atlas boxes are in those texels; `xadvance` and `ink` stay in baked
pixels, so measuring and wrapping do not depend on the bitmaps. With no screen yet a page bakes at the font's own
size, `FONT_SCALE` times the requested size.

Pages used to be baked at `FONT_SCALE` times the requested size on every screen and scaled by the GPU's bilinear
filter. A size 10 tooltip baked 20 px tall drew 12 px tall at 720 lines, so the sampling skipped texels and thin
strokes broke up, a Song face's Chinese most of all, and every text was soft above 1080 lines
([#1429](https://github.com/saschb2b/open-work-work/issues/1429)). Test: `tests/test_renderer_font_raster.c`
(`renderer_font_raster.*`) draws at two screen sizes and checks each quad is its bitmap's size, on whole pixels.

Small text is darkened, as FreeType, Skia and DirectWrite darken stems: an anti-aliased stroke under a pixel wide
covers no pixel fully and drew grey and thin. `R_LoadGlyphSet` raises each texel's coverage by the power
1/`FONT_DARKEN_GAMMA` (1.6) at a 12 px em and below, fading to none at 36 px; full and empty texels keep theirs, so
boxes and steps do not change. `+set r_font_darken 0` turns it off for pages baked after it is set. This is for
reading, not measured in 1.29.2.

### Wide glyphs

A wide glyph, one Unicode gives East Asian Width W or F (`r_wide_codes`: Hangul, CJK punctuation, kana, ideographs,
Yi, the full-width forms), steps by its advance floored to whole screen pixels, as a space does, and draws at its
side bearing. Its font sets it on a whole em, ink and gap: stepped by its ink box, Chinese ran together and `，` and
`。` took 2 or 3 pixels ([#1429](https://github.com/saschb2b/open-work-work/issues/1429)). This is for reading;
1.29.2's Chinese client is not measured. Test: `tests/test_renderer_font_wide.c` (`renderer_font_wide.*`).

### Own spacing for the launcher

The rule above is 1.29.2's and belongs to the game's texts. The launcher is an app's interface in Noto Sans: stepped
by its ink boxes, "ll", "il" and "ni" ran together and "f a" stood apart
([#2958](https://github.com/saschb2b/open-work-work/issues/2958)). A text drawn with `DRAW_OWN_SPACING`
(`client/tr_draw.h`) steps by the font's advance and kern, neither rounded, draws each glyph at its side bearing and
ignores the game's pair table. `CL_SetupDrawText` in `client/cl_setup.c` sets it for every launcher text, measured or
drawn; nothing in the game does.

Unrounded steps put the pen between pixels, so these texts have their own pages (`font_t.own_planes`,
`R_BakeOwnGlyphs`): stb_truetype's oversampling makes each bitmap `OWN_TEXELS` (4) times as wide, every texel the
coverage of the whole pixel around it. `get_screenrect` moves the pen to the nearest quarter pixel and adds the
bearing, and the GPU then samples one texel per pixel, the glyph as if rasterized at that place. The baseline stays on
whole pixels. Tests: `tests/test_renderer_font_own_spacing.c` (`renderer_font_own_spacing.*`) and
`launcher.text_is_drawn_and_measured_with_its_fonts_own_spacing`.

Measure a text in the scene it draws in. A page is baked for one screen size, so a width taken in another scene bakes
the page again, and the next draw bakes it back: the launcher's labels did that in every frame.

### The pair table

The pixels a pair gets beyond its kern are game data, not renderer code. `re.SetKernPairs` takes `kernPair_t` rows
(`client/tr_public.h`: first and second code point, pixels) and applies them to every font. Warcraft III's rows are
`ui_kern_pairs` in `games/warcraft-3/menu/menu_fonts.c`, handed over by `UI_SetKernPairs` from `M_Init`; the only row
is `{ '1', '1', 1 }`. Test: `games/warcraft-3/tests/test_menu_kern_pairs.c`.

### Text tags

A text tag does not step at its own size. `UI_SetKernPairs` also calls `re.SetTextStepReference` with the 0.05 tag's
font size (30, `UI_TEXTTAG_STEP_HEIGHT` in `menu_fonts.c`), and `CL_FloatingTextLayout` draws each tag with
`DRAW_REFERENCE_STEPS` and `drawText_t.stepEm`, the tag's exact em (height × 600), which `TE_TEXT_TAG` carries since
protocol 70 because the font size rounds it (size 20 is height 0.046: font 28, 33.6 px at 720 lines, where 1.29.2 uses
0.046 × 720 = 33). `R_RunStep` takes each glyph's combined step (`R_RunAdvance`: box rounded out, truncated kern, the game's
pair) from the reference font at the screen's pixels, then scales it by the tag's em in whole screen pixels over the
reference em in whole screen pixels and rounds. A glyph from a fallback font, and the pair across it, steps by the
plain rule. Measuring, wrapping and drawing all step through `R_RunStep`. Tests:
`tests/test_renderer_font_reference_steps.c`, `client_tent.a_floating_text_steps_from_the_reference_size`,
`menu_kern_pairs.text_tags_step_from_the_005_tag`. The game's own "+10" steps the same way since #2139, to its font's em.

The bitmap must fit the same small em. A Battle Tanks label at 0.0085 on a 960-line screen
steps at 8 pixels. Its requested font size is 5, which `R_LoadFont` used to raise to 9, giving
14-pixel glyphs that overlapped. Keep the requested size in the font cache and let the glyph
loader enforce the one-pixel minimum. `renderer_font_small_tag` checks both the ink and the pen step.

The reference em is round(0.05 × screen lines): 30, 36, 38, 40 and 54 px at 600, 720, 768, 800 and 1080 lines. The
kern triples measured at those five heights all follow from it, so the reference height scales with the screen and is
not 36 px fixed.

The renderer uses the plain rule for frames, tooltips and chat. The retail measurements below use
FRIZQT except for the synthetic font control.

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

A kern of one or two pixels lands as anything from none to twice it: these are tags, which scale whole steps from a
reference height ([below](#separating-the-base-step-from-the-kern), [in the engine](#text-tags)). #905's size 15 steps from `A` to `I` (20 14 17 17 13 9 19 18) are the ink boxes at one
scale (20.0 14.2 16.3 17.2 12.9 10.3 18.1 18.1), each within 1.3 pixels.

The engine's size 20 tags at 1280x720 step `H` 24, `o` 19, `I` 8 and `H H` 32, as 1.29.2's; stepped by the box
alone, without rounding, `I` and `H H` were 6.8 and 31.4, and by the advance all four were 26.5, 21.0, 10.2 and
34.8.

## Separating the base step from the kern

Run the map recipe below with `tools/parity/probes/kern-pairs.j` at 1280x720 and 1024x768. The multiboard title
uses the portrait's MasterFont at 0.011. The tags below it show sizes 30, **reference height 0.05**, 24, 20, 18,
15, 12, 10, 9, 8 and **height 0.011 / 0.6** in that order. The selected Footman shows the same six ones as the
title's last sample. The probe also signals `step-ready.txt` for `tools/parity/probes/step-shots-driver.py`.

Measure D between the left stems of the two Hs in each cell. Neither digit kerns with H in either direction.
Subtract D(HH) from D(H1H) or D(H7H) to get the digit's isolated step. Subtract D(HH) and both isolated steps
from each pair's distance to get the signed adjustment. All values are pixels. The first ten rows are 1280x720,
the last two 1024x768.

| Sample | HH | H1H | H11H | H7H | H17H | H71H | Base 1 | Kern 11 | Kern 17 | Kern 71 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 0.05 | 26 | 37 | 44 | 45 | 52 | 53 | 11 | -4 | -4 | -3 |
| 8 | 9 | 13 | 16 | 16 | 19 | 19 | 4 | -1 | -1 | -1 |
| 9 | 11 | 16 | 19 | 19 | 22 | 23 | 5 | -2 | -2 | -1 |
| 10 | 12 | 17 | 20 | 21 | 24 | 25 | 5 | -2 | -2 | -1 |
| 12 | 14 | 20 | 24 | 25 | 29 | 29 | 6 | -2 | -2 | -2 |
| 15 | 18 | 26 | 31 | 31 | 36 | 37 | 8 | -3 | -3 | -2 |
| 18 | 22 | 31 | 37 | 38 | 44 | 44 | 9 | -3 | -3 | -3 |
| 20 | 24 | 34 | 40 | 41 | 47 | 49 | 10 | -4 | -4 | -2 |
| 24 | 29 | 41 | 49 | 50 | 58 | 59 | 12 | -4 | -4 | -3 |
| 30 | 36 | 51 | 61 | 62 | 72 | 73 | 15 | -5 | -5 | -4 |
| 0.011 / 0.6 | 10 | 14 | 17 | 17 | 20 | 20 | 4 | -1 | -1 | -1 |
| Title | 11 | 16 | 20 | 19 | 23 | 23 | 5 | -1 | -1 | -1 |
| Title 1280x720 | 10 | 14 | 17 | 17 | 20 | 20 | 4 | -1 | -1 | -1 |
| Title 1920x1080 | 14 | 20 | 24 | 25 | 29 | 30 | 6 | -2 | -2 | -1 |

At 720 lines, the 0.05 tag is 36 px high. Its steps for H, 1 and 7 are 26, 11 and 19. The first digits
in 11, 17 and 71 step 7, 7 and 16. For each requested tag height in screen pixels, round the height first,
then multiply each **combined** step by that integer divided by 36 and round to the nearest pixel. This predicts
all 54 distances for sizes 8 through 30. Size 20 gives a 33 px height and a repeated 17 period of 6 + 15 = 21.
The label follows the [rule](#the-rule) instead. Its em is 0.011 of the 0.6-high screen in whole pixels: 13, 14
and 20 px at 720, 768 and 1080 lines. FRIZQT's `11`, `17` and `71` kern -162, -128 and -93 of 1000. Truncated toward
zero, that is (-2, -1, -1) at 13 px, (-2, -1, -1) at 14 px and (-3, -2, -1) at 20 px. Add one pixel to `11` and you
get exactly the measured kerns. Rounding to the nearest pixel would give -2 for `17` at all three sizes.
D(H111111H) is 29, 36 and 40 there, all predicted. The engine's title matches every visible sample at 1280x720
and 1920x1080: H7H, H17H, H71H and H111111H (the day clock covers the first three).

**Control for the font.** A generated MasterFont with identical rectangular digits and letters A through F
(1000 units per em, x 157 to 439, y 0 to 700, advance 640) isolates the pair from glyph geometry. Set every
pair to -162, import the font via `war3mapSkin.txt` under `[CustomSkin]` and show `00    01    10    11    17    71    BB`
in the title. At 1024x768 each pair covers 7 ink columns except 11, which covers 8. At 1920x1080 the counts
are 8 and 9. With all kerns zero and the cmap entries of 1 and B swapped, the 1024x768 counts are 9 and 10.
The extra pixel follows the character pair even with no font kern. A global kern multiplier cannot explain it.

## Differences that remain

- Our glyphs are rasterized by stb_truetype, which runs no hinting instructions; whether 1.29.2's rasterizer runs
  them is not measured. `dfst-m3u.ttf`'s `gasp` table asks for grey scale without grid fitting at every size, so its
  Chinese should differ least.
- Wide glyphs step by their advance and small text is darkened, both for reading
  ([wide glyphs](#wide-glyphs), [how glyphs are rasterized](#how-glyphs-are-rasterized)); 1.29.2's Chinese client
  is not measured.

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

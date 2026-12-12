# The loading screen's texts

How a map's loading-screen title, subtitle and text are laid out, how 1.29.2 lays them out, and why custom maps'
texts once overlapped (#516). The loading lifecycle and art selection are in
[loading and assets](loading-and-assets.md#loading-screen-ownership).

## Where the texts come from

`UI_WriteLoadingLayout` (`games/warcraft-3/game/hud/hud_loading.c`) fills `Loading.fdf`'s frames from `war3map.w3i`:

| Frame | Text | FDF (1.29.2 `UI\FrameDef\Glue\Loading.fdf`) |
|---|---|---|
| `LoadingTitleText` | loading-screen title, else the map's name | `StandardTitleTextTemplate` (0.015), Width 0.36, TOPRIGHT at (-0.025, -0.295) of the screen, centred |
| `LoadingSubtitleText` | loading-screen subtitle | `MasterFont` 0.024, Width 0.36, TOP to the title's BOTTOM, 0.003 down, centred |
| `LoadingText` | loading-screen text | `StandardValueTextTemplate` (0.013), Width 0.36, TOP to the subtitle's BOTTOM, 0.01 down, left-justified |

The custom panel shows when the map has a loading-screen model or a campaign background number (`w3i` background
not -1); otherwise the melee panel (minimap, map name, player rows) shows. None of the three frames has a Height, and
every template is `FontJustificationV JUSTIFYMIDDLE`.

## What 1.29.2 does

Measured on Sheep Tag 8.0, Cube Defense 5.2, Troll And Elves 9.0 VN, Footman Frenzy 5.0 and two probe maps (1.29.2, `-window`
1920x1080 on a 2560x1440 Xvfb, 1800 px per FDF unit; the probe is the one in
[retail camera tracing](retail-camera-tracing.md#a-scripted-probe-on-a-hidden-display), started with
`-loadfile <map>` and read at the "PRESS ANY KEY TO CONTINUE" prompt):

- **A TEXT frame without a Height is as high as its text wrapped at its Width.** A subtitle that wraps (Troll And
  Elves, two lines) pushes the text down by a line; the text always starts 0.01 under the subtitle's last line.
- **The text grows downwards from its top.** Sheep Tag's first text line is 0.353 under the screen's top in 1.29.2
  and in OWW after the fix; 11 lines step 0.0128 (OWW 0.0133).
- **The text shows at most 12 lines, wrapped lines counted; the rest is dropped.** Troll And Elves' 14 lines end
  after line 12 ("Map By ..."). Two probe maps (Cube Defense with `maptool -props -set "loadText=Line 01\r\n...Line 20"`,
  one with a 1-line, one with a 4-line `loadSub`) both show Line 01 to Line 12, ending at different heights: a line
  count, not a height. The title and subtitle have no cap (four subtitle lines all show). Nothing clips the text at
  the loading bar: with the 4-line subtitle lines 9 to 12 are drawn over it.
- Island Defense 2.8.5c does not load in 1.29.2 (an error dialog); it is no reference.

## The bug and the fix

The client laid a TEXT frame with a width out at the height of its unwrapped text (`re.GetTextSize` without
`DRAW_WORD_WRAP`) but drew it wrapped (`layout_text()`), centred vertically in that box. A loading text with *n*
`|n` lines and *w* wrapped ones got the height of *n*, and its extra lines spilled *w*/2 lines up over the subtitle
(Cube Defense, Island Defense, Footman Frenzy); a wrapping subtitle overlapped the text the same way (Gem TD). The
fix measures any TEXT/STRING frame that has a width wrapped at that width (`SCR_LayoutRect`, `client/cl_layout.c`),
so a frame hung under it moves down. Test: `client_layout.text_with_a_width_is_as_high_as_its_wrapped_lines`
(`games/warcraft-3/tests/test_client_text_wrap_height.c`).

The 12-line cap has no FDF key, so `UI_LoadHudLoading` sets it on `LoadingText`'s label: `UILABEL_MAX_LINES(12)` in
the high byte of `uiLabel_t.flags` (protocol 43), which the client hands the renderer as `drawText_t.maxLines`
([at most n lines](../../text-line-breaking.md#at-most-n-lines)). Tests: `wc3_loading.loading_text_draws_at_most_twelve_lines`,
`client_layout.label_line_cap_reaches_the_renderer`, `renderer_font_max_lines.*`.

OWW's text is larger than 1.29.2's (an owner decision: readability over retail), so a text wraps into more lines than
in 1.29.2 and runs further down; positions and widths still come from `Loading.fdf`.

## Capturing the loading screen

`+screenshot N` on the command line is deferred until the map has loaded and then discarded, so it never sees the
loading screen. Start the map with `+set cl_loading_wait 1 +set com_cmdfile <file>`, wait until the log says
`Loading: ready, waiting for acknowledgement` (heavy maps take 30 s or more), then write `screenshot 1` into the
command file, and `quit` into it after the picture is written.

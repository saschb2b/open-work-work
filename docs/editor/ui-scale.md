# UI scale

Part of the [map editor](../editor.md): how the [shell](shell.md) is drawn on a high-density screen. Code:
`games/warcraft-3/editor/ed_scale.c` (`Ed_Scale`, `Ed_Scaled`), `ed_font.c` (`Ed_DevicePixels`, `Ed_FontFrame`,
`Ed_SnapVerts`), `ed_gl.c` (`EdGL_Scale`, `EdGL_Density`, `EdGL_Render`), `ed_view.c` (`Ed_Trace`). Tests:
`games/warcraft-3/tests/test_editor_scale.c`, `test_editor_font.c`.

## Editor pixels

The editor lays out in editor pixels, World Editor's at 100%: `WorldEditLayout.txt`'s sizes, the 13-pixel font
(`ED_FONT_SIZE`), the bars' heights. Each is drawn at `ed.scale` window pixels, so at 200% every part is twice its
size and the map keeps the window's full resolution.

| Where | In |
|---|---|
| `ed.window`, Nuklear's layout and input, overlays, `Ed_Project` | editor pixels: the window's size divided by `ed.scale` (`Ed_Frame`) |
| SDL's pointer events | window pixels, divided on the way in (`Ed_Scaled`: `x` and `y`; `xrel` and `yrel` stay window pixels, so a slow drag at 200% does not round to nothing; the pan, `ed_pan.c`, follows the pointer's place) |
| `re.TraceLocation`, `re.TraceEntity` | window pixels: `Ed_Trace` (also the pan's grab, `ed_pan.c`) and `Ed_PickModel` multiply on the way out |
| Nuklear's projection and scissor | device pixels, the drawable's: `EdGL_Render` projects the drawable's size over `Ed_DevicePixels` editor pixels, not `ed.window`, which is rounded down to whole editor pixels and at 150% put no texel on a device pixel |
| Scripted control | window pixels: `ed_move` and `ed_click` take them, `ed_state` reports `window=`, `scale=` and `pointer=` in them ([scripted control](scripted-control.md)) |

## Sharp text

Text is drawn texel for device pixel. Three things make it so (`ed_font.c`):

- **The bake follows the device pixels.** `Ed_DevicePixels` is `ed.scale` times `EdGL_Density`, the drawable's
  pixels per window pixel (`SDL_GL_GetDrawableSize` over `SDL_GetWindowSize`: 2 on a Retina Mac and under SDL's own
  Wayland driver at 200%, 1 on X11 and on Windows). The font is baked at `ED_FONT_SIZE` times that and laid out at
  `ED_FONT_SIZE`. Baked at `ED_FONT_SIZE * ed.scale` alone, as it was, a Retina screen stretched a 13-pixel atlas
  over 26 pixels. Nuklear sizes a glyph by `handle.height` over the baked height, and the bake (`EdGL_FontDone`)
  writes the baked height into `handle.height`: it is set to 13 after the bake. Set before, every text was measured
  at twice its width.
- **It is baked again when that changes.** `Ed_FontFrame` runs before each frame's UI and bakes a new atlas when the
  ratio moved by more than `ED_FONT_RETOL`, logged as `editor: font baked again for 2 device pixels per editor pixel`:
  the window moved to a monitor of another density. The layout stays in editor pixels; a text's width moves only
  by the baked advances' rounding at the new size.
- **Glyph corners land on whole device pixels.** Nuklear's baker keeps the ascent's fraction in a glyph's top, and
  the layout's places are fractional at 125% or 150%, so its quads fell between device pixels and `GL_LINEAR`
  blurred them, a little even at 100%. `Ed_SnapVerts` rounds every textured vertex of the converted frame (glyphs,
  icons, pictures) to the nearest device pixel; a vertex with the null texture's place is a shape's, whose corners
  anti-aliasing chose, and keeps them. `pixel_snap` stays off: rounding each advance to a whole pixel spread words
  unevenly at 150% ("Mi ne"); the pen keeps its fraction and each glyph goes to the nearest pixel. Vendored Nuklear
  stays verbatim: `nk_font_config` and the vertex buffer are the editor's.

The minimap (`EdGL_Picture`) is mipmapped: its 256-pixel picture drawn over 192 at 100% shimmered with `GL_LINEAR`
alone. At 200% it is magnified from 256 pixels and stays soft: `W3_BuildMinimap` builds the saved
`war3mapMap.blp`'s size, shared with the game.

## Where the scale comes from

`Ed_Scale` at Init, logged as `editor: UI scale 2`, clamped to 1 to `ED_MAX_SCALE` (4):

1. The `ed_scale` cvar when set: `openwarcraft3 -editor +set ed_scale 1.5`.
2. Else the desktop's, `EdGL_Scale`:
   - **X11**, including X programs under GNOME or KDE on Wayland (SDL2 runs as an X program there): the `Xft.dpi`
     resource over 96. GNOME and KDE write 192 at 200%. It is read through the `libX11` SDL already loaded
     (`XOpenDisplay`, `XResourceManagerString`), so `libeditor` links no X library. No `Xft.dpi`: 1, logged.
   - **SDL2's display DPI is not the scale.** `SDL_GetDisplayDPI` gives the panel's physical DPI (261 on a 2880x1920
     13-inch panel the desktop runs at 200%), not the desktop's choice.
   - **Wayland (SDL's own driver), macOS and Windows: 1.** Each hands a drawable larger than the window, which
     `EdGL_Density` measures and the projection and the font follow ([sharp text](#sharp-text)); on Windows through
     `SDL_HINT_WINDOWS_DPI_SCALING` ([display scaling](../windows-build.md#display-scaling)).

To see it: `xrdb -query | grep dpi` names the desktop's DPI; the editor's log line names the scale it took.

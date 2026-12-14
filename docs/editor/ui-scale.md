# UI scale

Part of the [map editor](../editor.md): how the [shell](shell.md) is drawn on a high-density screen. Code:
`games/warcraft-3/editor/ed_scale.c` (`Ed_Scale`, `Ed_Scaled`), `ed_gl.c` (`EdGL_Scale`, `NK_SDL_WINDOW_SIZE`),
`ed_view.c` (`Ed_Trace`). Tests: `games/warcraft-3/tests/test_editor_scale.c`.

## Editor pixels

The editor lays out in editor pixels, World Editor's at 100%: `WorldEditLayout.txt`'s sizes, the 13-pixel font
(`ED_FONT_SIZE`), the bars' heights. Each is drawn at `ed.scale` window pixels, so at 200% every part is twice its
size and the map keeps the window's full resolution.

| Where | In |
|---|---|
| `ed.window`, Nuklear's layout and input, overlays, `Ed_Project` | editor pixels: the window's size divided by `ed.scale` (`Ed_Frame`) |
| SDL's pointer events | window pixels, divided on the way in (`Ed_Scaled`: `x` and `y`; `xrel` and `yrel` stay window pixels, so a slow drag at 200% does not round to nothing; the pan, `ed_pan.c`, follows the pointer's place) |
| `re.TraceLocation`, `re.TraceEntity` | window pixels: `Ed_Trace` (also the pan's grab, `ed_pan.c`) and `Ed_PickModel` multiply on the way out |
| Nuklear's projection and scissor | the drawable: the backend asks `NK_SDL_WINDOW_SIZE` for the window's size, and the editor answers with `ed.window` (a local change to the vendored backend, [vendored dependencies](../vendored-dependencies.md)) |
| Scripted control | window pixels: `ed_move` and `ed_click` take them, `ed_state` reports `window=`, `scale=` and `pointer=` in them ([scripted control](scripted-control.md)) |

The font is baked at `ED_FONT_SIZE * ed.scale` and laid out at `ED_FONT_SIZE`, so its glyphs are sharp. Nuklear
sizes a glyph by `handle.height` over the baked height, and the bake (`EdGL_FontDone`) writes the baked height into
`handle.height`: it is set to 13 after the bake. Set before, every text was measured at twice its width.

## Where the scale comes from

`Ed_Scale` at Init, logged as `editor: UI scale 2`, clamped to 1 to `ED_MAX_SCALE` (4):

1. The `ed_scale` cvar when set: `openwarcraft3 -editor +set ed_scale 1.5`.
2. Else the desktop's, `EdGL_Scale`:
   - **X11**, including X programs under GNOME or KDE on Wayland (SDL2 runs as an X program there): the `Xft.dpi`
     resource over 96. GNOME and KDE write 192 at 200%. It is read through the `libX11` SDL already loaded
     (`XOpenDisplay`, `XResourceManagerString`), so `libeditor` links no X library. No `Xft.dpi`: 1, logged.
   - **SDL2's display DPI is not the scale.** `SDL_GetDisplayDPI` gives the panel's physical DPI (261 on a 2880x1920
     13-inch panel the desktop runs at 200%), not the desktop's choice.
   - **Wayland (SDL's own driver), macOS and Windows: 1.** Each hands a drawable larger than the window, which the
     backend already maps; on Windows through `SDL_HINT_WINDOWS_DPI_SCALING` ([display scaling](../windows-build.md#display-scaling)).

To see it: `xrdb -query | grep dpi` names the desktop's DPI; the editor's log line names the scale it took.

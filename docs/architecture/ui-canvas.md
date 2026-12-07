# UI Canvas: Window Geometry, Widescreen, and Resizing

## Contract

The UI canvas is the engine layer between SDL window geometry and everything drawn in authored UI units.
`client/cl_canvas.c` owns it; nothing else queries the window to decide where UI goes.

| Value | Meaning | Owner |
|-------|---------|-------|
| `UICANVAS.scene` | Full UI scene in authored units (`UI_BASE_WIDTH` x `UI_BASE_HEIGHT` or wider). The renderer maps it onto the whole drawable (`re.SetUIScene` / `R_UISceneRect`). | client canvas |
| `UICANVAS.root` | Server-authored HUD root (`SCR_LayoutSceneRect`). Equal to the scene except under `UI_CANVAS_EXPAND_CENTER`, where it is the authored 4:3 area centered in the scene. | client canvas |
| `UICANVAS.window` | Logical window size the canvas was resolved from; `SCR_ScreenToUI` maps pointer pixels through it so a frame never mixes an old scene with a new window. | client canvas |
| `UICANVAS.policy` | `UI_CANVAS_STRETCH`, `UI_CANVAS_EXPAND` or `UI_CANVAS_EXPAND_CENTER`; resolved by `CL_GameCanvasPolicy()` (WC3: always `EXPAND_CENTER`). | per-game client hook |
| `UICANVAS.chrome` | `UI_CANVAS_STANDARD` or `UI_CANVAS_WIDE`: wide exactly when scene area exists beside the root. Reported to the game with the `ui_canvas` client command. | client canvas, mirrored in `client_s.canvas` |

`common/ui_canvas.h::UI_ResolveCanvas(window, policy)` is the single resolver. Aspects at or below `UI_MIN_ASPECT`
keep the authored scene (narrower windows squash it, as retail does). Wider windows stretch it (`STRETCH`) or widen it
to `UI_BASE_HEIGHT * aspect` (`EXPAND`, `EXPAND_CENTER`). Types live in `common/shared.h`; the game default is
`UI_CANVAS_POLICY` in `games/warcraft-3/common/ui_constants.h` (WC3: `EXPAND_CENTER` for every data version).

### One policy for every data version

Retail 1.29.2 (Legacy) and later `UI\FrameDef\UI\ConsoleUI.fdf` author `ConsoleTexture05`/`ConsoleTexture06` tiles anchored
`TOPLEFT,-0.256,0` / `TOPRIGHT,0.256,0` (and the same at the bottom): they hang 0.256 outside the 4:3 root on each
side and reach about 2.19:1. Classic archives (1.2x) author none of them. Classic data used to be stretched to avoid
black margins beside the console (the complaint behind PR #497), which distorted the whole 4:3 HUD. Now the world
fills the space beside the console for every data version (below), so `CL_GameCanvasPolicy()` in
`games/warcraft-3/common/world_w3.c` returns `EXPAND_CENTER` without reading any file: the HUD is never stretched.
`CL_CanvasResolvePolicy` still runs at `CL_CanvasInit` and in `CL_RebuildMenu` (`menu_restart`) for games whose
policy depends on the mounted data.

### The world shows beside the console

Owner decision (2026-12-07): on a window wider than 4:3, the map shows beside the centred console, down to the
window bottom, instead of wall art. Repeating the retail side tiles (and, for classic data, a pillar of
`ConsoleTexture01`) out to the window edges was built and rejected: it blocks the view with texture.

- **The game never sends the extension tiles.** `UI_CollectConsoleWideChrome` still collects the 05/06 children
  of `ConsoleUI` into `hud.console_wide[]`, and `UI_WriteConsoleBackdrop` hides them for every client, so their
  deferred images are never registered. The top resource bar therefore ends with the 4:3 HUD as well.
- **The world view fills the window with the camera image's framing.** `V_RenderView` (`client/cl_view.c`) keeps
  the camera image `viewport = {0, 0.22, 1, 0.76}` (the area above the console), sets `scissor` to the whole window
  and adds `RDF_FILL_SCISSOR`. The renderer (`R_FillScissor` in `renderer/r_view.c`) premultiplies the projection
  with the clip-space remap from the viewport's NDC to the scissor's and draws into the scissor, so every world point
  lands on the pixel the plain view gave it. The client keeps the (viewport, projection) pair for picking, hover
  projection and the selection marquee; inside the renderer `tr.viewDef` holds the widened pair, which traces the
  same rays. `tr.view_image` keeps the camera image for the minimap's camera outline.
- **The HUD root keeps its black bands.** `SCR_DrawWorldMask` (`client/cl_scrn.c`), between the world and the HUD,
  fills the root's columns above and below the camera image black, so the console's transparent holes show no
  terrain. At 4:3 the root is the whole scene and the frame looks as it always did.
- **The marquee clamps only over the console.** `SCR_LayoutClampSelectionRect` takes the camera image's bottom
  (`viewport.y`) as the line and clamps against console frames in the marquee's columns, so beside the console a
  drag runs to the window bottom.

`ui_canvas` and the `UI_CANVAS_WIDE` class still reach the game and still re-author the console on a class change,
but nothing in the WC3 console depends on the class any more.

### Glue screens are pillarboxed

The widened canvas is for the in-game console. Retail 1.29.2 shows every glue (main-menu) screen as a 4:3 picture
centred in a wider window, black beside it, and the WC3 menu module does the same without a separate canvas policy:
`UI_PillarboxRect(scene)` (`games/warcraft-3/menu/menu_local.h`) is the centred `UI_BASE_WIDTH` box of the pushed
scene, and

- the menu's layout root (`root_rect` in `menu_render.c`) is that box; unanchored frames start at its top-left;
- `UI_DrawGlueScene` gives the background camera that box as normalized viewport and scissor (its aspect is then
  4:3) and draws both authored sprite layers at its left edge;
- `UI_DrawPillarbox`, last in `M_Refresh`, fills the two side bands black, cropping the sprite layers' outer chains;
- pointer mapping (`UI_GetSceneRect`, `SCR_ScreenToUI`) keeps the whole scene, so clicks need no translation.

Under `STRETCH` the scene is already the 4:3 box and nothing changes. Before this, the glue was widened with the
canvas: the right sprite layer moved by the extra width and the panel chains reached the window edges (commit
`2539339e`); captures of retail at 2560x1440 show the pillarbox instead.

## Data Flow

```text
SDL window event ──► CL_WindowEvent ──► re.WindowChanged (drawable resync at R_BeginFrame)
                                    └─► CL_CanvasWindowChanged ──► UI_ResolveCanvas ──► re.SetUIScene
CL_Frame ──► CL_CanvasFrame(cl_realtime): resample (vid_apply, silent resizes), settle timer, ui_canvas commit
SCR_ClearLayer / CL_WindowRoot / SCR_DrawLoadingLayout ──► SCR_LayoutSceneRect() == canvas.root
SCR_ScreenToUI, SCR_ProjectWorldPoint, cinematic fade, SCR_UICanvasWidth ──► canvas.scene
menu UI_GetSceneRect, glue sprite layers ──► renderer->GetUISceneRect() (the pushed scene) ──► UI_PillarboxRect (4:3 glue box)
CL_SendBegin ──► CL_CanvasWriteChrome ──► clc_stringcmd "ui_canvas N" ──► "begin"
G_ClientCommand "ui_canvas" ──► client_s.canvas ──► G_RefreshResourceBar re-sends LAYER_CONSOLE
UI_WriteConsoleBackdrop ──► UI_SetHidden(hud.console_wide[i], canvas != WIDE) ──► UI_WriteFrameWithChildren
```

### Resizing without remounting

Layout is solved every frame from the retained `svc_layout` blobs against the live canvas, so an interactive resize
re-lays out continuously and nothing is torn down mid-drag. The only state that must not flap is what the server
authors: `CL_CanvasFrame` commits `canvas.settled` after the window size has held for `CL_CANVAS_SETTLE_MS`
(250 ms) and forwards `ui_canvas <class>` only when the settled class differs from the one the connection already
sent and the connection is `ca_active`. The timer starts at the first frame boundary that observes a new size
(`canvas.stable`), so a size that flips and flips back inside one SDL poll pass never restarts it and silent
resizes (`vid_apply`) are timed the same way as event-driven ones. Resizes within one class (16:9 to 16:10) cost no
round trip. Zero-sized windows (minimized, not yet mapped) keep the previous canvas. `UI canvas: <policy> policy` on
stderr records the resolved policy at start-up and after an edition switch.

The begin handshake is the exception: `CL_CanvasWriteChrome` commits the live window and writes `ui_canvas` on the
reliable channel immediately before `begin`, so `ClientBegin` authors the console for the window the client actually
has and a fullscreen transition still settling at startup does not cost a second authoring.

### Hidden chrome and memory

`UI_LoadHudConsole` collects the `ConsoleUI` texture children whose skin key is `ConsoleTexture05`/`06` into
`hud.console_wide[]`, and every `UI_WriteConsoleBackdrop` hides them. Their skin keys are also the only keys
`UI_LoadTexture` registers lazily: parsing the FDF stores the key behind a handle `>= HUD_DEFERRED_IMAGE_BASE`
(`hud.deferred_key[]`) and `UI_LiveImage` would resolve it through `UI_ThemeImagePath` and `gi.ImageIndex` only when
such a frame is written. Since none is, the tiles never enter `CS_IMAGES` and no client precaches them.
`UI_ImageKey` returns the key for either handle range.

## Schema

`ui_canvas <class>` is a reliable `clc_stringcmd` handled by `CMD_UICanvas` in `games/warcraft-3/game/g_commands.c`.
`<class>` is the `UICANVASCLASS` integer; anything outside `0..UI_CANVAS_CLASS_COUNT-1` or non-numeric is rejected
with a stderr line. `client_s.canvas` is runtime-only (`F_IGNORE` in `client_fields[]`); a reconnecting client
reports it again before `begin`. `client_s.resourcebar.canvas` caches the class the console was last authored for.

## Diagnostic Workflow

```sh
# HUD centred, the world beside it; drag the window across 4:3 and back.
build/bin/openwarcraft3 +set vid_native 1 +set vid_fullscreen 1 +map Maps\Campaign\Orc03.w3m
# 32:9 without such a monitor: a visible window on a virtual 3840x1080 screen (vid_native is ignored while hidden).
env -u WAYLAND_DISPLAY xvfb-run -a -s "-screen 0 3840x1080x24" \
  tools/oww.py shot "Maps/(2)BootyBay.w3m" --visible -- +set vid_native 1 +set vid_fullscreen 1
# Classic data on a 1.29+ install: import a ConsoleUI.fdf without the 05/06 tiles into a map copy (the map archive
# is read first), then shoot it from a scratch home folder.
build/bin/maptool -imports "$WC3DATA/Maps/(2)BootyBay.w3m" -set file=classic/ConsoleUI.fdf \
  -set 'path=UI\FrameDef\UI\ConsoleUI.fdf' -save home/warcraft-3/Maps/ClassicBootyBay.w3m
tools/oww.py shot Maps/ClassicBootyBay.w3m --size 2560x1440 --home home
```

Evidence: `Video: drawable size changed` lines from the renderer, one `ui_canvas` command per settled class change
(`+set ui_layout_debug 1` shows the replaced `LAYER_CONSOLE` payload), and no 05/06 tile configstring at any size.

## Known Pitfalls

- Do not compute the scene from `re.GetWindowSize()` or `tr.drawableSize` anywhere else; the drawable can round to a
  slightly different aspect than the logical window and the two would disagree about the class at exactly 4:3.
- `DrawFill` rectangles use authored UI-scene coordinates, while the debug console's `DrawCharScaled` uses window pixels.
  Convert console panel dimensions through `GetUISceneRect()` before filling; passing a pixel height directly can exceed
  the 480-unit scene on 1080p windows and darken the entire screen.
- Hidden frames are skipped by `UI_WriteFrameWithChildrenSizedToText`; the gate must run before every console write
  because the FRAMEDEF tree is shared by all recipients.
- `SV_Begin_f` assigns a missing edict, but `ui_canvas` needs one: it is sent after the configstring pages, which already
  assigned it in `SV_Configstrings_f`.
- `Cmd_ForwardToServer` prints "Unknown command" below `ca_active`; the canvas never calls it earlier.

## Low-resolution font placement

At a physical SDL drawable size of at most 960×600, `renderer/r_font.c` rounds the
**text-run origin** to the drawable pixel grid (respecting `R_UISceneRect()`).
It preserves the original font sizes, advance widths, line height, wrapping,
UI alignment, glyph geometry, and linear texture filtering.

Do **not** snap the position of each individual glyph: at 640×480 it changes
letter spacing nonuniformly. Do **not** enable nearest-neighbour sampling for
the 2× antialiased font atlases: downsampling with `GL_NEAREST` removes coverage
antialiasing and produces jagged, broken strokes on tiny WC3 HUD text.

The compatibility cvar `+set r_font_lowres_sharp 0` disables this small
text-origin adjustment for A/B comparison; it no longer switches texture
sampling. The default is enabled only at <=960×600. The feature cannot add
detail that is absent from very small physical glyphs; further readability
improvements may require different font hinting or size and should be evaluated
separately rather than changing UI art filtering.

## Verification

- `tests/test_ui_canvas.c`: resolver matrix for all policies and aspects; renderer keeps the pushed scene and rejects empty rects.
- `games/warcraft-3/tests/test_client_canvas.c`: pointer/layout/renderer agreement under every policy, retail console edge
  capture, world projection, settle-gated commits, activation, begin ordering, policy re-resolution, zero-sized windows.
- `games/warcraft-3/tests/test_client_canvas_ultrawide.c`: the world mask covers only the HUD root's bands at 32:9 and
  the full width at 4:3, waits for a `RDF_FILL_SCISSOR` view, and a marquee beside the console is not clamped.
- `tests/test_renderer_fill_scissor.c`: a `RDF_FILL_SCISSOR` view lands every world point on the client's pixel and
  keeps `tr.view_image`; a plain view is drawn as given.
- `games/warcraft-3/tests/test_menu_fdf.c::glue_is_pillarboxed_to_four_by_three`: glue background viewport, sprite layers, layout root and black side bands under both WC3 policies.
- `tests/test_net.c` cinematic fade and `UIFLAG_EXTEND_WIDESCREEN_X` under the centered policy.
- `games/warcraft-3/game/tests/t_canvas.c`: deferred tile registration, console authoring that never sends the
  extension tiles to either class against the fixture `TestUI/FrameDef/UI/ConsoleUI.fdf` (retail 1.30 layout) with
  per-race skin tiles, `ui_canvas` validation, and the
  re-send through `globals.RunFrame()`. `t_game.c` save round-trip proves the class is runtime-only.
- Gap: the actual on-screen drag behaviour on X11/Wayland compositors is a platform property; a bounded launch as above
  is the only way to see the intermediate frames of a live drag.

See also: [ui-system.md](ui-system.md), [client-windows.md](client-windows.md),
[hud-media.md](../games/warcraft-3/hud-media.md), [cinematics.md](../games/warcraft-3/cinematics.md).

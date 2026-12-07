# UI Canvas: Window Geometry, Widescreen Chrome, and Resizing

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
side. Classic archives (1.2x) author none of them. Widening the canvas with classic data used to leave black margins
beside the console (the complaint behind PR #497), so classic data was stretched instead, which distorted the whole
4:3 HUD. Now the game fills the sides for classic data too (below), so `CL_GameCanvasPolicy()` in
`games/warcraft-3/common/world_w3.c` returns `EXPAND_CENTER` without reading any file: the HUD is never stretched.
`CL_CanvasResolvePolicy` still runs at `CL_CanvasInit` and in `CL_RebuildMenu` (`menu_restart`) for games whose
policy depends on the mounted data.

### Classic data gets sides from its own art

The 1.2x console art has no seamless wall: `ConsoleTexture01` is the minimap frame, a button column and then one
pillar (stone, wood, a tree trunk, bone) before the arch; tiles 02 to 04 are holes for the portrait, info panel and
command card. When `UI_CollectConsoleWideChrome` finds no 05/06 tile, `UI_SpawnClassicConsoleSides`
(`games/warcraft-3/game/hud/hud_console.c`) spawns four `FT_TEXTURE` children of `ConsoleUI` from the
`classic_sides[]` table, all showing the parsed `ConsoleTexture01` image (so the recipient's race still picks the art):

| Side | Texels of `ConsoleTexture01` | Size | Anchor |
|------|------------------------------|------|--------|
| top | one resource-bar slot, u 0..1/3, v 0..0.125 | 0.0853 x 0.032 | `TOPRIGHT` to the root's `TOPLEFT`, mirrored `TOPLEFT` to `TOPRIGHT` |
| bottom | the pillar, u 356/512..420/512, v 0.3125..1 | 0.032 x 0.176 | `BOTTOMRIGHT` to `BOTTOMLEFT`, mirrored `BOTTOMLEFT` to `BOTTOMRIGHT` |

They join `hud.console_wide[]` with `UIFLAG_REPEAT_WIDESCREEN_X`, so they are class-gated like the retail tiles and
repeat to the window edges. Mirroring is a `TexCoord` whose `min.x` exceeds `max.x`; the client keeps the negative
uv width through the repeat. The pillar repeats every 0.032, which reads as a colonnade; the Orc pillar is a tusk.
Retail 1.29+ data never takes this path.

### Side tiles repeat to any aspect

The retail tiles stop at about 2.19:1; a 21:9 or 32:9 window would show the world (black below its scissor) beyond
them. Their art is seamless (each race's `UITile05`/`06` is a wall whose left edge continues its own right edge), so
the game writes them with `UIFLAG_REPEAT_WIDESCREEN_X` (`UI_CollectConsoleWideChrome`), and the client, for any
`FT_TEXTURE` carrying that flag:

- widens the laid-out rect from its inner edge (the one facing the HUD root's centre, `SCR_LayoutRepeatsLeft`) to
  the scene edge it faces (`SCR_LayoutRepeatOutward` in `client/cl_layout.c`); a rect that already reaches that edge
  keeps its authored size, so up to 2.19:1 nothing changes;
- draws copies of the authored image, each its authored width, from the inner edge outward, and cuts only the
  outermost copy, keeping the part next to its neighbour (`SCR_DrawRepeatedOutward` in `client/cl_scrn.c`). Nothing
  is stretched: every copy shows one image per authored width.

The widened rect also takes input, so the console edges stop clicks at the window edges at every aspect. The flag
names no game: any game can mark seamless side chrome with it.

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

### Class-gated chrome and memory

`UI_LoadHudConsole` collects the `ConsoleUI` texture children whose skin key is `ConsoleTexture05`/`06` into
`hud.console_wide[]`. Each `UI_WriteConsoleBackdrop` hides them unless the recipient's `client_s.canvas` is wide, so a
standard client never receives those frames. Their skin keys are also the only keys `UI_LoadTexture` registers lazily:
parsing the FDF stores the key behind a handle `>= HUD_DEFERRED_IMAGE_BASE` (`hud.deferred_key[]`) and `UI_LiveImage`
resolves it through `UI_ThemeImagePath` and `gi.ImageIndex` the first time a wide client's console is written. Without
this, parsing `ConsoleUI.fdf` would put the tiles into `CS_IMAGES` for every session and every client would precache
them. `UI_ImageKey` returns the key for either handle range.

Once a wide client has written the console, the `CS_IMAGES` slots stay occupied until the next level (see
[hud-media.md](../games/warcraft-3/hud-media.md)); switching back to a standard window removes the frames but not the
registrations, and in multiplayer every client precaches art registered for any client.

## Schema

`ui_canvas <class>` is a reliable `clc_stringcmd` handled by `CMD_UICanvas` in `games/warcraft-3/game/g_commands.c`.
`<class>` is the `UICANVASCLASS` integer; anything outside `0..UI_CANVAS_CLASS_COUNT-1` or non-numeric is rejected
with a stderr line. `client_s.canvas` is runtime-only (`F_IGNORE` in `client_fields[]`); a reconnecting client
reports it again before `begin`. `client_s.resourcebar.canvas` caches the class the console was last authored for.

## Diagnostic Workflow

```sh
# Widescreen data: HUD centered with extension tiles; drag the window across 4:3 and back.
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
(`+set ui_layout_debug 1` shows the replaced `LAYER_CONSOLE` payload), and 05/06 tile configstrings appearing only after
the first wide console write.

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
- `games/warcraft-3/tests/test_client_canvas_ultrawide.c`: side tiles repeat to both edges at 32:9 with every copy
  unstretched, the cut copy keeps the part next to its neighbour, tiles keep their authored rect up to 2.19:1, and
  the default policy centres the root and repeats a mirrored classic tile.
- `games/warcraft-3/game/tests/t_canvas_ultrawide.c`: the retail side tiles are written flagged for wide clients only;
  a classic `ConsoleUI.fdf` (served through `gi.AccessAsset`) gets four side tiles from `ConsoleTexture01`.
- `games/warcraft-3/tests/test_menu_fdf.c::glue_is_pillarboxed_to_four_by_three`: glue background viewport, sprite layers, layout root and black side bands under both WC3 policies.
- `tests/test_net.c` cinematic fade and `UIFLAG_EXTEND_WIDESCREEN_X` under the centered policy.
- `games/warcraft-3/game/tests/t_canvas.c`: deferred tile registration, per-class console authoring against the fixture
  `TestUI/FrameDef/UI/ConsoleUI.fdf` (retail 1.30 layout) with per-race skin tiles, `ui_canvas` validation, and the
  re-send through `globals.RunFrame()`. `t_game.c` save round-trip proves the class is runtime-only.
- Gap: the actual on-screen drag behaviour on X11/Wayland compositors is a platform property; a bounded launch as above
  is the only way to see the intermediate frames of a live drag.

See also: [ui-system.md](ui-system.md), [client-windows.md](client-windows.md),
[hud-media.md](../games/warcraft-3/hud-media.md), [cinematics.md](../games/warcraft-3/cinematics.md).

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
| `UICANVAS.full_width` | `true` when `ui_hud_mode=1` and the widened scene reaches `UI_CANVAS_FULL_WIDTH_MIN_W` (`0.83`), enabling edge-docked HUD islands and skipping `SCR_DrawWorldMask`. Reported to the game via `ui_hud 0|1` only when active or changed. | client canvas, runtime-only in `hud_t` |

## Modern Full-Width HUD (`ui_hud_mode`)

`ui_hud_mode` (`CVAR_ARCHIVE | CVAR_UI`, default `0` = Classic, `1` = Modern) switches between the retail centered 4:3 console and a full-width, edge-anchored three-island layout (the **Modern HUD** checkbox on Options, Interface, in both the main menu and the in-game `F10` pause menu).

- **Canvas resolution (`common/ui_canvas.h::UI_ResolveCanvasMode`)**: when `ui_hud_mode == 1` and the widened scene width reaches `UI_CANVAS_FULL_WIDTH_MIN_W` (`0.83`), any base policy upgrades to `UI_CANVAS_EXPAND_CENTER` and sets `canvas.full_width = true`. Narrower aspects (≤4:3) fall back cleanly to `full_width = false`. Classic mode stays client-only and forwards nothing on connect or resize.
- **Open battlefield gaps (`client/cl_scrn.c::SCR_DrawWorldMask`)**: `RDF_FILL_SCISSOR` already renders the live 3D world across the full window with exact classic framing; under `canvas.full_width`, `SCR_DrawWorldMask` returns early so the battlefield fills the gaps between the HUD islands.
- **Server-authored split chrome (`games/warcraft-3/game/hud/`)**:
  - **Top row**: `UpperButtonBar` + `ConsoleTexture01`/`02` pin to physical top-left; `TimeOfDayIndicator` stays centered on the 4:3 root; `ResourceBar` + `ConsoleTexture02`/`03`/`04` pin to physical top-right.
  - **Bottom row**: Minimap, the 5 minimap buttons (`hud_minimap_buttons.c`), and `ConsoleTexture01` (`u = 0..0.8125`) pin to physical bottom-left; Portrait + Info Panel + Inventory + `ConsoleTexture01..03` slices stay centered on the 4:3 root; Command Card + `ConsoleTexture03`/`04` (`u = 0.3242..1`) and tooltips pin to physical bottom-right. Dark `Black32.blp` backings paint behind each island's inner wells before the `ALPHAKEY` console art.
  - **Board column**: the multiboard and leaderboard hang under the resource bar, flush with its right edge, so they follow it from the 4:3 HUD's edge (Classic, retail 1.29.2) to the physical right edge (`UI_WriteBoardColumn`, [multiboard placement](../games/warcraft-3/multiboard-and-texttag.md#hud)); the timer dialog stays at the physical edge in both.
  - `CMD_UIHud` keeps the choice runtime-only as a bit per machine in `hud.modern` (cleared when the machine leaves, `G_ForgetMachine`, so `gameClient_t` and the save format hold nothing of it; [two machines of a co-op player](../games/warcraft-3/coop-campaign.md#options-of-each-machine) each have their own) and dirties `LAYER_CONSOLE`, `LAYER_COMMANDBAR`, `LAYER_PORTRAIT`, `LAYER_INFOPANEL`, and `LAYER_INVENTORY`.

The canvas never leaves the client: the server authors the same HUD for every window, and the client lays it out
against its own canvas.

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

- **The game never sends the extension tiles.** `UI_HideConsoleWideChrome` hides the 05/06 children of
  `ConsoleUI` once, when `UI_LoadHudConsole` loads the console, so no console write carries them and their deferred
  images are never registered ([below](#hidden-chrome-and-memory)). The top resource bar therefore ends with the 4:3
  HUD as well.
- **The world view fills the window with the camera image's framing.** `V_RenderView` (`client/cl_view.c`) keeps
  the camera image between the view blend edges (0.02 to 0.47 from the top in UI units), sets `scissor` to the whole window
  and adds `RDF_FILL_SCISSOR`. The renderer (`R_FillScissor` in `renderer/r_view.c`) premultiplies the projection
  with the clip-space remap from the viewport's NDC to the scissor's and draws into the scissor, so every world point
  lands on the pixel the plain view gave it. The client keeps the (viewport, projection) pair for picking, hover
  projection and the selection marquee; inside the renderer `tr.viewDef` holds the widened pair, which traces the
  same rays. `tr.view_image` keeps the camera image for the minimap's camera outline.
- **The HUD root keeps its black bands while a console is shown.** `SCR_DrawWorldMask` (`client/cl_scrn.c`),
  between the world and the HUD, fills the root's columns above and below the camera image black, so the console's
  transparent holes show no terrain. It draws only while `LAYER_CONSOLE` (the console art and the upper bar, which
  WC3 writes on that layer) is authored and not hidden: a full-screen observer camera (`TV_HIDE_HUD`) and a replay
  watched through a computer's perspective, which has no HUD ([replays](replays.md#computer-players), #1344), see
  the entire world. It keyed on `LAYER_BACKGROUND` until then, a layer WC3 never writes, so the computer's
  perspective drew black boxes where the console would be. At 4:3 the root is the whole scene and the frame looks as
  it always did. While `LAYER_CINEMATIC` is shown the bands span the whole window, in the modern HUD too, because the
  [cinematic bars](../games/warcraft-3/cinematics.md#cinematic-bars) are see-through and reach both sides.
  Tests: `test core 'client_canvas_mask*'` and `'client_cinematic_bars.*'`.
- **The view blend covers the world beside the bars.** A dialog's dim, a cine filter and a fade draw over the whole
  scene, so no corner beside the console or the upper bar stays lit
  ([cine filter](../games/warcraft-3/cine-filter.md#beside-the-bars)).
- **The marquee clamps only over the console.** `SCR_LayoutClampSelectionRect` takes the camera image's bottom
  (`viewport.y`) as the line and clamps against console frames in the marquee's columns, so beside the console a
  drag runs to the window bottom.

Until this design the client reported a presentation class (`UI_CANVAS_STANDARD`/`UI_CANVAS_WIDE`) through a
settle-gated `ui_canvas` client command, and the game sent the extension tiles to wide clients only. Once no client
received them, the class changed nothing and was removed ([what is left](#no-client-command)).

### Glue screens fill the window

Retail 1.29.2 centres a 4:3 menu between black bars. Open Work Work uses the full window for all pre-game
screens in both editions, independently of `ui_hud_mode`. The console keeps its own layout policy.

- `UI_DrawGlueScene` in `games/warcraft-3/menu/menu_glue_scene.c` shows more scenery on either side until
  the camera reaches the [limits of the background model](../games/warcraft-3/main-menu-rendering.md#camera-field-of-view-issue-41).
  Only the background crops on wider displays. The UI always uses the full scene.
- The two panel models contain 4:3 coordinates. Leave the left sprite at the scene origin and move the right
  sprite by `scene.w - UI_BASE_WIDTH`. This preserves button and chain proportions throughout each transition.
- `UI_DrawFramesInScene` in `menu_render.c` solves anchors against the whole scene on each draw. The stock
  `MainMenuFrame` and `OptionsMenu` roots use `SetAllPoints`. Keep that in test fixtures too. A fixed width
  on either root would leave right-anchored controls behind when their panel moves.
- Modal dimming covers the root and the dialog stays centred. Mouse, gamepad and `uidump` share the same
  scene and solved rectangles. No additional pointer offset is needed after a resize.

## Data Flow

```text
SDL window event ──► CL_WindowEvent ──► re.WindowChanged (drawable resync at R_BeginFrame)
                                    └─► CL_CanvasWindowChanged ──► UI_ResolveCanvas ──► re.SetUIScene
CL_Frame ──► CL_CanvasWindowChanged: resample (vid_apply, silent resizes)
SCR_ClearLayer / CL_WindowRoot / SCR_DrawLoadingLayout ──► SCR_LayoutSceneRect() == canvas.root
SCR_ScreenToUI, SCR_ProjectWorldPoint, cinematic fade, SCR_UICanvasWidth ──► canvas.scene
menu UI_GetSceneRect, glue sprite layers ──► renderer->GetUISceneRect() (the full pushed scene)
UI_LoadHudConsole ──► UI_HideConsoleWideChrome (05/06 hidden once) ──► every UI_WriteConsoleBackdrop skips them
```

### Resizing without remounting

Layout is solved every frame from the retained `svc_layout` blobs against the live canvas, so an interactive resize
re-lays out continuously and nothing is torn down mid-drag, and nothing goes to the server: a drag across 4:3 costs
no round trip. `CL_CanvasWindowChanged` runs on every SDL window event (before the same poll pass delivers the mouse
events that hit-test against the canvas) and once per client frame, which catches sizes that change without an
event (`vid_apply`, platforms that resize silently). Zero-sized windows (minimized, not yet mapped) keep the previous
canvas. `UI canvas: <policy> policy` on stderr records the resolved policy at start-up and after an edition switch.

### Hidden chrome and memory

`UI_LoadHudConsole` hides the `ConsoleUI` texture children whose skin key is `ConsoleTexture05`/`06`
(`UI_HideConsoleWideChrome`); `UI_WriteFrameWithChildren` skips hidden frames, so no console write carries them.
Their skin keys stay deferred: `UI_LoadTexture` stores the key behind a handle `>= HUD_DEFERRED_IMAGE_BASE`
(`hud.deferred_key[]`) instead of calling `gi.ImageIndex`, and `UI_LiveImage` would resolve it through
`UI_ThemeImagePath` and `gi.ImageIndex` only when such a frame is written. Since none is, the tiles never enter
`CS_IMAGES` and no client precaches them. The deferral is also how the hide finds the frames: `UI_IsWideChromeKey`
on `UI_ImageKey` of the frame's handle. The same deferred table serves the per-race EscMenu keys, which do resolve
at write time. `UI_ImageKey` returns the key for either handle range.

### No client command

The client sends nothing about its window. Until the 05/06 tiles stopped being sent for every client, a
settle-gated `ui_canvas <class>` `clc_stringcmd` reported `UI_CANVAS_STANDARD`/`UI_CANVAS_WIDE` before `begin`
and after each resize, the game kept it in `client_s.canvas` and re-sent the console when it changed. All of it is
gone. A client from before the removal still sends `ui_canvas`; the game ignores it as any unknown command
(`G_ClientCommand` finds no row), and a current client against an older server leaves that server's class at
standard, which since the tiles stopped being sent draws the same console. No wire field changed, so the protocol
version stayed 35. Removing the two fields shortened the serialized `gameClient_t`, so the save version moved to
180 (browser 40).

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

Evidence: `Video: drawable size changed` lines from the renderer, no `LAYER_CONSOLE` re-send while resizing
(`+set ui_layout_debug 1` shows layout payloads), and no 05/06 tile configstring at any size.

## Known Pitfalls

- Do not compute the scene from `re.GetWindowSize()` or `tr.drawableSize` anywhere else; the drawable can round to a
  slightly different aspect than the logical window and the two would disagree about where the root sits at
  exactly 4:3.
- `DrawFill` rectangles use authored UI-scene coordinates, while the debug console's `DrawCharScaled` uses window pixels.
  Convert console panel dimensions through `GetUISceneRect()` before filling; passing a pixel height directly can exceed
  the 480-unit scene on 1080p windows and darken the entire screen.
- Hidden frames are skipped by `UI_WriteFrameWithChildrenSizedToText`. The FRAMEDEF tree is shared by all
  recipients, so hiding the 05/06 tiles once at load hides them for everyone; a per-recipient gate would have to
  run before every console write.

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
  capture, world projection, a resize across 4:3 that sends the server nothing, policy re-resolution, zero-sized
  windows.
- `games/warcraft-3/tests/test_client_canvas_ultrawide.c`: the world mask covers only the HUD root's bands at 32:9 and
  the full width at 4:3, waits for a `RDF_FILL_SCISSOR` view, and a marquee beside the console is not clamped.
- `tests/test_renderer_fill_scissor.c`: a `RDF_FILL_SCISSOR` view lands every world point on the client's pixel and
  keeps `tr.view_image`; a plain view is drawn as given.
- `menu_fdf.glue_fills_the_canvas_and_docks_each_panel_to_its_edge` checks the viewport, scissor, sprite layers,
  root and absence of side fills. `tools/oww.py test menu 'menu_widescreen.*'` covers live resizing, clicks and dialogs.
- `tests/test_net.c` cinematic fade and `UIFLAG_EXTEND_WIDESCREEN_X` under the centered policy.
- `games/warcraft-3/game/tests/t_canvas.c`: the 05/06 tiles deferred and hidden at load, console writes that never
  send them against the fixture `TestUI/FrameDef/UI/ConsoleUI.fdf` (retail 1.30 layout) with per-race skin tiles,
  and an old client's `ui_canvas` ignored through `globals.RunFrame()` (no console re-send, no tiles).
- Gap: the actual on-screen drag behaviour on X11/Wayland compositors is a platform property; a bounded launch as above
  is the only way to see the intermediate frames of a live drag.

See also: [ui-system.md](ui-system.md), [client-windows.md](client-windows.md),
[hud-media.md](../games/warcraft-3/hud-media.md), [cinematics.md](../games/warcraft-3/cinematics.md).

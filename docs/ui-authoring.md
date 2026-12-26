# UI Screen Authoring

For campaign loading and asset diagnostics, see [WC3 loading and assets](games/warcraft-3/loading-and-assets.md).

## FDF-Driven Layout

- In client/UI code, never define or hardcode UI elements, layout coordinates, textures, frame names, or control structures that can be read from FDF. Parse and reuse the actual FDF frames/templates, then bind dynamic data into those frames.
- WC3 game code has access to the FDF parser and uses it for frames that exist in War3.mpq (e.g. building detail, resource bar, quest dialog). Native runtime controls with no MPQ frame geometry, such as the portrait, command-card buttons, minimap content, and tooltips, use compact proxy frames serialized via `UI_WriteProxyFrame`.
- Keep proxy-frame buffers as compact wire schemas, not copies of runtime structs. See [Server-Authored UI Payloads](architecture/ui-payloads.md).

### No project-owned FDF

There are no project-owned FDF files under `share/UI/FrameDef/`. Every FDF frame used by OpenWarcraft comes from the War3.mpq
archives. The authoritative source for any frame's geometry is always the MPQ FDF, never C code and never a project overlay.

When you need a frame that exists in the MPQ, load it with `UI_EnsureFDF` and generate a binding header with `fdfbindgen`
(see [fdfbindgen in the UI rules](https://github.com/saschb2b/open-work-work/blob/dev/.claude/rules/ui.md#fdfbindgen)). Examples: `InfoPanelBuildingDetail.fdf` for the building-detail HUD sub-panel; `QuestDialog.fdf`
for the quest window; `MapListBox.fdf` for a list-box control reused by campaign and multiplayer screens.

`fdfbindgen` reserves space for the `_H` suffix even at its maximum prefix length. Duplicate-name
suffixes and frame-type copies fail with a diagnostic if they exceed their destination buffer;
they must not silently truncate generated identifiers. Run `python3 tests/test_fdfbindgen.py`
after building the tool to check the name boundaries.

For runtime controls that have no FDF geometry in War3.mpq — portraits, command buttons, minimap content, tooltip payloads — construct a
small proxy frame in C. Warsmash ships a project-owned `UI\FrameDef\SmashUI\UnitPortrait.fdf` to describe its portrait geometry;
that file is not a retail MPQ source and must not be introduced as an Open Work Work data dependency. Open Work Work's portrait remains a runtime
proxy, with its coordinates kept in parity with the reference runtime layout.

### Text shadows

1.29.2 counts `FontShadowOffset` in screen widths and heights, not in UI units: 0.002 lies 3 pixels right and 2 down at
1600x1200 and 2 by 2 at 1024x768, 0.001 lies 2 by 1 at 1600x1200 (a dialog's title, a leaderboard's title and rows,
[#2987](https://github.com/saschb2b/open-work-work/issues/2987), `tools/parity/probes/input-board-places.j`).
`UI_SHADOW_OFFSET` (`games/warcraft-3/common/ui_constants.h`) turns the FDF's value into UI units and its upward Y down,
for `UI_FrameText` in the menu and for `SCR_GetDrawText`, which gets the value in `uiLabel_t.shadowx/shadowy`. Taken as
UI units, 0.002 lay 4 by 4 pixels off and a title stood in front of its own ghost. A text 1.29.2 makes in code has the
shadow its code gives it: black at (0.001, -0.001) for the rows of both boards (`UI_BoardRowLabel`).

The shadow keeps campaign titles legible when the right edge of a wide window places them over bright scenery.

### Passive FDF tooltips

`UI_WriteTooltipFrame` sets the shared tooltip label's font size and line advance from
`UI\MiscUI.txt` → `[FontHeights]` → `ToolTipDesc` (0.011). Without the advance, the client's default
label spacing puts wrapped lines about 20 pixels apart at 1024×768. Retail steps 14 pixels.
With `tools/parity/probes/input-cards.j`, hover the second bottom button at `s43` (Liquid Fire)
and the first at `s65` (Cannibalize). The descriptions occupy six and two lines respectively.
The single label still uses the same advance between sections, where retail leaves extra space.

`uiFrame_t.tooltip` is a generic hover contract, not a command-button-only field. Persistent HUD hit testing treats a frame with non-empty tooltip text as hoverable even when `onclick` is empty; this is required for passive FDF labels such as the WC3 resource bar. Do not add fake click commands merely to make a frame hoverable. `FT_TOOLTIPTEXT` remains the shared presentation proxy. When multiple visible HUD layers serialize that presentation frame, the client draws it only in the layer/window that owns the current hovered source.

For the WC3 resource bar, `ResourceBarGoldText`, `ResourceBarLumberText`, `ResourceBarSupplyText`, and `ResourceBarUpkeepText` are the stable named anchors. The retail resource icon textures are unnamed, so bind passive resource help to the named FDF value frames rather than creating project-owned icon geometry. Gold/Lumber/Food resource `Tip` headings use the generic `{value}` marker; `SCR_GetTooltipText()` expands it from the hovered frame's current `Stat` display value, preventing a server-authored layout packet from freezing an older amount while replicated playerstate continues to change. The descriptive `Ubertip` remains driven by Warcraft `GlobalStrings.fdf`. Upkeep prefers split `RESOURCE_UBERTIP_UPKEEP_INFO[_WOOD]` rows, preserves a base body that already contains tier ranges, and generates a gameplay-data-backed fallback legend if neither representation supplies one. See [WC3 food and upkeep](games/warcraft-3/food-and-upkeep.md).

The same passive-frame contract applies to the WC3 selected-unit status strip. Runtime `FT_SIMPLEFRAME` status icons carry
`Bufftip` / `Buffubertip` text but no click command, and `LAYER_INFOPANEL` must serialize an `FT_TOOLTIPTEXT` presenter so the
client can draw that tooltip in the layer that owns the hovered icon. Do not make buff icons fake command buttons just to obtain
hover behavior. See [WC3 economy and unit presentation](games/warcraft-3/economy-and-unit-presentation.md).

### Backdrop repeats

How often a BACKDROP's border and background repeat, read from 1.29.2's builder (`Warcraft III.exe` 0x87ac80) and
checked against shots of the cinematic bars, a script dialog, the Game Menu and the boards
([#2978](https://github.com/saschb2b/open-work-work/issues/2978)). `R_DrawBackdrop` (`renderer/r_backdrop.c`) follows
it for the HUD and the menus alike. With c for `BackdropCornerSize`:

| Piece | Where | Repeats of its strip |
|---|---|---|
| Corner | c × c in its corner, never made smaller | 1 |
| Top or bottom edge | c high, between the corners | width / c − 2, not rounded, starting at the right end |
| Left or right edge | c wide, from 0.95 c below the top to 0.95 c above the bottom | height / c − 2, from the top |
| Tiled background | the frame less `BackdropBackgroundInsets` | the whole frame's size / `BackdropBackgroundSize`, else / c |

- **A frame thinner than its border keeps the border's size.** `CinematicTopBorder` is 0.0275 high with c = 0.04, so its
  lower edge starts above the window. Clamping c to half the frame squashed its stones to a thin line.
- **The texture's size in pixels does not count.** Edges took the texture's height / 1000 as their repeat, rounded up,
  which gave a script dialog three long stones between its corners where 1.29.2 has four.
- **A background without a size keeps mip level 0.** It is drawn far below its size, and the stock `editbox-background.blp`
  of the boards has alpha 191 in level 0 and 153 in the smaller ones, so the boards came out too light.

Tests: `test renderer-model 'renderer_backdrop.*'`.

### TextLength semantics

WC3 FDF `TextLength` is layout geometry, not merely a character limit. When a text frame has no explicit `Width`, its implicit width
is `TextLength` multiplied by the active font's space-glyph advance. `uiFrame_t.textLength` therefore belongs to the retained UI wire
contract and must survive `MSG_WriteDeltaUIFrame` / `MSG_ReadDeltaUIFrame`; the client resolves the final width with its registered
font metrics. Falling back to the current string's natural width breaks right-aligned resource fields because their right anchor stays
correct while the left edge moves with the number of digits.

Single-line FDF text with no authored `Width`/`Height` uses the declared FDF font size as its layout line-box height. The renderer's
glyph bounds are drawing metrics and may be shorter; using them as layout height causes chained labels to drift vertically. Conversely,
when an FDF frame has an authored `Width` or `Height`, that dimension remains authoritative even if both opposing anchors are present.
On the Y axis WC3 preserves the bottom anchor and lets an authored-height frame extend upward; only an auto-sized axis stretches between
its opposing anchors. This is required by `SimpleInfoPanel.fdf`, whose `0.03125` damage/armor frames are deliberately taller than the
`0.030125` runtime wrappers they are attached to.

The command card's 4x3 grid, the item slots and the two kinds of buttons at the left edge are runtime control coordinates
rather than FDF-owned layout. Their numbers are measured
([size and place of the buttons](games/warcraft-3/command-card-layout.md#size-and-place-of-the-buttons)).

## Screen Controller Conventions

- In `games/warcraft-3/menu/screens/*.c`, prefer `UI_FRAME(...)` and `UI_CHILD_FRAME(...)` for readability and FDF-name coupling.
- Use `UI_FindChildFrame(...)` when it is clearly shorter or cleaner than introducing temporary macro-bound locals.
- In the menu, `SetAllPoints` stores a null anchor target. Resolve it against the current parent after binding or
  cloning. Only a root fills the scene. The lobby summary uses this twice, for the display inside its container
  and for each right-aligned value inside its label. Check both rectangles in `menu_lobby_summary.*`.
- Avoid excessive pointer null-check noise in screen controllers. Prefer one scene-level readiness gate (early return) over repeated per-widget checks.
- If a required root frame is missing, fail fast for that screen and skip further scene setup/update work.
- Keep frame names data-driven by FDF; avoid hardcoded lookup strings when macro-based lookup can use the frame identifier directly.
- A screen that clones frames once and keeps the pointers in a static struct (the map browser, the Internet game
  list, the LAN list's and Create Game's map lists and panes, `LAN_Cloned`, the lobby's player rows) must check its
  clone is still alive
  before using it: `CL_SuspendMenu` runs `M_Shutdown` when a game starts,
  and `UI_ClearTemplates` zeroes every frame. Build again when the clone's root no longer holds the name it was given,
  clearing the stale pointers and restoring what the player chose (popup entries); a test opens the screen, runs
  `M_Shutdown` and `M_Init`, and opens it again. Checking the screen's root alone is not enough: the reload often
  puts it back in the same frame, which hid the lobby's lost rows (`test_menu_lobby_after_game.c`). State the player
  chose before the screen loads (the lobby's save to load) lives apart from the struct that is cleared.

## Game-Authored HUD

ConsoleUI and its resource, command, inventory, and information panels are authored by
`games/warcraft-3/game/hud/`. The game parses FDF and emits `svc_layout`; the generic client draws and interacts
with those frames. Dynamic fields use replicated state bindings or updated server-authored frames.
In-game dialogs use `svc_window`. Do not create ConsoleUI controllers or player-state callbacks in the menu library.
See [the exclusive menu/HUD boundary](architecture/ui-system.md).

In a 1024×768 TFT run on 1.29.2, selecting an Archmage and calling `PauseUnit(u, true)` emptied the command
grid while the portrait and inventory stayed visible. Selecting a Footman and then the paused Archmage gave
the same empty grid. Resuming the selected Hero restored all six buttons. `G_PauseUnit` invalidates the
viewers' cards on each transition and `Get_Commands_f` clears the layer for a script pause. This measurement
says nothing about orders issued by scripts.

The Footman had a blank line under its name. The Abomination showed the Undead classification there.
`WriteSimpleUnitHeader` uses `SimpleClassValue` for this line after timed status and Hero text take precedence
([what it says](games/warcraft-3/unit-class-line.md)).
Check `tools/oww.py data slk UnitBalance uabo type` and `tools/oww.py data cat Units/UnitGlobalStrings.txt`.
Both editions provide `[Categories]` → `UndeadClass`. Run `tools/oww.py test wc3-engine 'wc3_selection_hud.*'`.

The idle Arcane Tower on Lost Temple (TFT 1.29.2, 1024×768) keeps Stop unlit and Feedback lit before and
after `SetPlayerTechResearched(Player(0), 'Rhse', 1)`. The passive indicator list in `hud_unit.c` needs
both Feedback profiles. `tools/oww.py data cat Units/HumanAbilityFunc.txt` gives the tower's `Afbt` its
own art and `Buttonpos=3,2`. Reveal and Magic Sentry still follow research. Run
`tools/oww.py test wc3-engine 'wc3_hud_matched.*'`.

## stb_fdf.h Pattern

- `stb_fdf.h` is the shared declarations-only header for FDF types (`FRAMEDEF`, enums, bind macros) and API declarations (`UI_ParseFDF`, `UI_DrawFrames`, etc.).
- Parser implementation stays in `menu_fdf.c` (has `mi` dependency for MPQ asset loading). `stb_fdf.h` provides shared types + declarations so both modules see identical structs without circular includes.
- Generated binding headers in `generated/` map FDF field names to struct member offsets via macros like `bind_<fieldname>`. Use `fdfbindgen` tool to regenerate from MPQ source FDF files.

## DDX-Style Schema Tables Across Layout Engines

The Warcraft III layout engine follows the single-header DDX-style schema table architecture:

| Game | Header | Schema Tables | Role |
|---|---|---|---|
| **Warcraft III** | `games/warcraft-3/common/stb_fdf.h` | `items[]`, `classes[]` (`FDF_F` macros) | Parses `.fdf` frame templates into `FRAMEDEF frames[]` |

The parser defines the format grammar as data (table of names, offsets, types, flags/callbacks) and dispatches in one generic loop without manual `if`/`else` ladders.

## Native Map-Info Preview Placement

Retail `UI/FrameDef/Glue/MapInfoPane.fdf` leaves the `MinimapImage` and metadata-row anchors to
native runtime placement. Its sprite has an intrinsic size of `0.13125`, while the decorative
`MinimapImageBackdrop` is `0.183125` and supplies its own center anchor. Preserve these authored
proportions and anchor metadata when laying out the native pane.

The full pane (Custom Game's `Skirmish.fdf` container, `0.234375 x 0.2875`) follows a retail 1.29.2
capture at 2560x1440 (issue #42), in pane units from the pane's top-left:

| Item | Placement |
|---|---|
| Player icon + map name (+ seal) | one row, centred as a group, `0.0117` below the top; the name frame has width 0 so it takes its text's width, the icon and the seal hang off it at the FDF's `0.0025` gaps |
| Preview | authored `0.13125` image, top `0.0327` below the pane top, centred (measured from (2)BootyBay's `war3map.mmp` gold mines; `0.03125` drew it 3.5 px high) |
| Metadata rows | first at `0.174`, pitch `0.0148`; each label row spans the pane, label left-justified, value right-justified on the same row |
| Description | label `0.0075` below the last row and as tall as its `0.013` font (retail sizes a lone text line to its font); text `0.002` below it, pane width, down to the pane bottom |

**Player badge.** The map list and lobby use `LAN_CountMapPlayers` for `MaxPlayersValue`. Count the W3I User slots
even when the host assigns a computer to one. In 1.29.2 the WarChasers badge reads 4 with the host observing.
Dungeon Denizens (player 11) is a Computer slot and still has its own row and team. `GameSetup_CountPlayers`
includes that row for team selection. Suggested Players comes separately from `playersRecommended`.
Check with `python3 tools/oww.py test menu 'menu_lobby_badge.*'`.

**Blizzard seal.** `AuthIcon` shows for a map whose MPQ strong signature verifies: the last 260 bytes are `NGIS` and a
2048-bit RSA block that Blizzard's Warcraft III map key must decrypt to the SHA-1 of the map and its upper-case file
name ([strong signatures](fs-loading-architecture.md#strong-signatures); `SFileVerifyStrongSignature` in `common/mpq.c`,
read into `mapInfo_t.strongSigned` by `UI_ReadMapInfo`, which keeps the answer per path, size and modification time, and
`CM_ReadMapInfo`). A forged, renamed or changed map shows none. Every screen sets it through `UI_ShowMapInfoAuth`
(Custom Game, the LAN screens; the map browser always hides it), because the FDF leaves the frame shown. The FDF's
`bnet-blizzard.blp` is only the blue logo: retail draws `UI\Widgets\Glues\Icon-Map-Blizzard.blp`, the logo on a scroll,
one of four map-authentication icons in `War3.mpq` (`Icon-Map-Blizzard-Community`, `Icon-Map-Authenticated`,
`Icon-Map-AuthentificationFail`) that no data file names. `menu_fdf.map_pane_shows_the_blizzard_seal_for_signed_maps`
and `mpq_compression.strong_signature_verifies` cover it.

**Map size.** The size row names the first `UI\WorldEditData.txt` `[MapSizes]` band (largest area in cells,
`NumSizes` rows `SizeNN=<area>,<WESTRING key>`) that holds the W3I playable width x height, labelled from
`WorldEditGameStrings.txt`: nine bands from Tiny (6600) to Legendary, so (2)BootyBay is "Extra Small" (German "Sehr
klein"). A key missing from the string table shows as the key.

**Description text.** `StandardSmallTextTemplate` is `0.011` in `War3.mpq`/`War3x.mpq` but `0.010` in the German
`War3Local.mpq`/`War3xLocal.mpq`, which override `StandardTemplates.fdf`; read the locale archive before comparing a
capture's glyph size. Retail steps wrapped glue text one font height per line (24 px at 1440 for `0.010`);
`menu_text_size.c` scales the renderer's line box (FRIZQT's ascent + descent, 1.215 font heights) down to the FDF size
(`UI_FontLineScale`). Retail's glyph advances are wider than stb_truetype's, so its lines wrap a word earlier.

`UI_ShowMapPreview(image, preview)` fills `MinimapImage` on every map-info screen (Custom Game, LAN, map
browser). A generated `<map>\war3mapMap.*` sets `UIFLAG_MINIMAP_PREVIEW` with the map path as text, and
`UI_DrawSprite` hands it to `renderer->DrawMinimap`, the loading screen's static preview, which draws the
`war3map.mmp` gold mines, neutral buildings and start locations as retail does. `war3mapPreview.tga` and a map site's
picture stay plain textures. A W3I `hide_minimap_in_preview_screens` map passes `""` and the frame is hidden.
`menu_fdf.map_preview_draws_generated_minimap_with_its_icons` covers the three cases.

The generated `war3mapMap.blp` is opaque in retail: its black letterbox fills the cover's opening (`MinimapCover3.blp`
is transparent from texel 82 to 429 with a soft black edge, so the bars run to the metal). The file is a JPEG BLP
with `alphaBits` 0 whose fourth band is still ~1 in the letterbox ((2)BootyBay: rows 0-69 and 185-255); blended, the
panel showed through above and below the map strip. `r_blp1.c` keeps that band for other JPEG BLPs, so the renderer's
minimap (`draw_minimap_image` in `games/warcraft-3/renderer/r_game.c`) draws the texture opaque on every preview
screen and in game. `renderer_game.minimap_draws_war3mapmap_opaque_in_preview_and_game` covers both paths.

Menu TEXT frames wrap only at an explicit `Width` (`UI_TextFrameSize`); width 0 sizes the frame to its
text, so a description anchored on both sides draws one clipped line. Give it the pane's width instead.

`LocalMultiplayerJoin.fdf` and the lobby allocate a compact pane height of `0.223125`: rows start at
`0.163`, there is no description, and the preview and border are fitted proportionally into the slot
above the rows. Both sizes are computed from the authored template (`MapInfoPane_Load`), not from the
clone: Game Setup lays the pane out at the compact height when it binds it and at the custom-game
height afterwards, and scaling the clone's own size kept the compact preview for good. No replacement
FDF is loaded. `menu_fdf.map_preview_fits_compact_and_full_panes` covers both sizes, the compact-then-full
regrow and repeated layout.

Capture the settled browser with `+menu_multiplayer +screenshot 120 +com_frame_limit 135`, using
`-vid_hidden 1` for a hidden window, in both ROC and TFT. Very early screenshots capture the glue
opening animation with the panels still offscreen and cannot verify the final layout.

## Main-Menu Version Text

Retail 1.29.2 prints its build (`1.29.2.9231`) in the bottom-right corner of the main menu, in both RoC and TFT.
No FDF holds that text: `MainMenu.fdf` (War3x.mpq, War3xLocal.mpq) and `StandardTemplates.fdf` have no version frame;
the only "Version" frames are the replay dialog's `ReplayNetVersion`/`GameNetVersion`. The game draws it itself, so
`MainMenu_InitVersionText` (`menu/screens/main_menu.c`) builds it as a native text frame:

| Property | Value | From |
|---|---|---|
| Font, size, colour | `StandardTitleTextTemplate`: MasterFont `0.015`, white | `UI_InheritFrom`; the digits are 25 px tall at 1440p in both |
| Anchor | `BOTTOMRIGHT` of `MainMenuFrame`, offset `-0.01, -0.0007`, right/bottom justified | ink 0.014 from the menu's right edge, baseline 0.003 above its bottom |
| Text | `mi.version`, the executable's `BZ_VERSION` ([updates](updates.md#the-version)) | `dev` in a local build |

It hangs on `MainMenuFrame`, so it follows the window's right edge and leaves with the right-hand glue panel.
Our MasterFont sets digits wider than retail's (`1.29.2.9231` is 190 px against 152 px at 2560x1440), so the text
starts further left. The edge inset and baseline match retail. To compare against the retail capture, build with
`OWW_VERSION=1.29.2.9231`. `menu_fdf.main_menu_prints_version_in_bottom_right_corner` covers the frame, and
retail's captures show it on the main menu only.

## Console Diagnostics: `uidump` and `click`

Glue screens (libmenu, `games/warcraft-3/menu/menu_uidump.c`) expose two console commands so tests and bug reports name
frames instead of screen coordinates. They act on the menu frame table only; the in-game HUD (`svc_layout` `uiFrame_t`)
carries frame numbers, not names, so it is not covered. Both need the menu to be active.

| Command | Effect |
|---------|--------|
| `uidump [filter]` | One line per frame whose name contains `filter` (case-sensitive), written to stderr (`game.log`) and the console. |
| `click <name>[#n] [button]` | Move, press and release at the frame centre. `button` is `1`/`left` (default), `2`/`middle`, `3`/`right`. |
| `type <text>` | The text as if typed into the focused edit box (`click` the box first); scripts fill search and name boxes with it. |

`click` and `type` exist only when the process starts with the environment variable `OWW_UI_TEST=1` (exact value). The check runs
once when the menu library registers its commands. It is deliberately not a cvar: the command buffer can be fed from other
sources than the local console, and a cvar can be set from it. `uidump` is read-only and always registered.

In-game windows (`svc_window`) carry frame numbers, not names, so `click` cannot reach them. With the same
`OWW_UI_TEST=1`, the client registers `click_at <x> <y>`: a move, left press and release at window pixels, pushed as SDL
events through the normal input path. Read the pixel from a screenshot of the same window size. Open a window the way a
player does (`cmd menu`, then `cmd wc3_menu_options`, then the page): opening a page directly leaves the Esc menu's root
frame unsized, and the window then takes no clicks. The same gate registers the editor's scripted-input commands
(`ed_click x y right`, `ed_press`, `ed_key ctrl+a`, `ed_type`, ...), which `tools/oww.py shot --do` uses
([input scripts](running-the-game.md#input-scripts)).

### Output format

```text
UIDUMP screen=<name|-> window=<W>x<H> scene=<x>,<y>,<w>,<h>
UIFRAME id=<index> name=<Name> type=<FDF type> fdf=<file|-> parent=<Name|-> visible=0|1 enabled=0|1 interactive=0|1 hit=0|1 text="<escaped>" tex=<path|-> rect=<x>,<y>,<w>,<h> px=<x>,<y>,<w>,<h>
UIDUMP end n=<count>
```

- `rect` is in scene units: 0..0.8 x 0..0.6 for a 4:3 canvas, wider in x under an expanding canvas policy
  (`docs/architecture/ui-canvas.md`). `px` is the same rectangle in window pixels, computed from the live scene and window.
- `visible=1` means the frame was laid out in the last draw and has no hidden ancestor. Undrawn frames print `rect=- px=-`.
- `hit=1` means the centre rounds to a pixel inside the window and that pixel hits this frame.
- `fdf` is the file being parsed when the frame was created (`UI_FrameSourceFile`); runtime-created frames print `-`.
- `text` is truncated at 120 characters; `"`, `\` and newlines are escaped.

### Click rules

`click` goes through `M_MouseEvent` (MOVE, DOWN, UP), the function the client calls for real pointer input while the menu owns
input, at the pixel of the frame centre. It never clicks through: the result line is `UICLICK ok name=<n> id=<i> px=<x>,<y>
button=<b>` or `UICLICK fail name=<n> reason=<r>` with `not-found`, `hidden`, `not-laid-out`, `disabled`, `not-interactive`,
`outside-window`, `obscured-by:<Name>`, `input-refused` (screen transition running), `no-window` or `bad-arguments`. Screens keep their frames, so
one name can exist several times: a bare name picks the topmost clickable one (and warns if there are several), `Name#2` picks
the second in frame-table order. Names must fit in the frame-name field and ordinals cannot exceed the frame-table size.
The command does not move the SDL cursor and sends no key events, so keyboard and gamepad
focus are unaffected.

### Verification

`games/warcraft-3/tests/test_menu_fdf.c` (`uidump_*`, `click_*`) covers the line format, the click pixel at 1280x800, 1920x1080,
a 1600x700 expanding canvas and an expand-center canvas, refusals, duplicate names and the environment gate.
To drive a real game process by frame name (`uiwait`, `uiclick`, shots), give `tools/oww.py shot` an input
script ([input scripts](running-the-game.md#input-scripts)); `tools/parity/scenarios/` holds some.

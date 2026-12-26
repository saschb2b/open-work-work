# UI System Architecture

OpenWarcraft3 uses a client-side UI library with a clear split between **menu/glue screens** (drawn by the game's UI library) and the **in-game HUD** (server-authored layout sent via `svc_layout`). This follows the Quake 3 pattern where the UI is a separate library with its own import/export function table.

## Module Boundary

`menuImport_t` provides filesystem, renderer, sound, and glue command services. `menuExport_t` exposes only
`Init`, `Shutdown`, `Refresh`, `KeyEvent`, `TextInput`, `MouseEvent`, and `UpdateLobbySetup`.
There is no player/selected-unit state or gameplay resource-resolution API.

The game authors HUD and in-game dialogs through `svc_layout` and `svc_window`. The client binds replicated state,
renders frames, and handles focus/input. WC3 resolves skin keys through `UI_ThemeImagePath` using `ui_current_client`
before publishing concrete `CS_IMAGES` paths.

## Exclusive Presentation

`CL_MenuActive()` permits glue presentation only outside an active or loading world. It gates screen drawing,
keyboard/text/mouse input, lobby updates, and engine-wrapped menu commands. `key_dest` selects focus within the
permitted presentation mode; setting it to `key_menu` cannot activate glue over a world.

`CL_BeginLoadingMap()` transfers input to gameplay and marks the loading state. `SCR_DrawScreenField()` draws the
loading layout while loading, world plus game-authored layouts while active, and glue while disconnected or in a
pre-game lobby. Main-menu mouse events are consumed before gameplay layout handlers. Disconnect restores the
normal menu command path. In-game pause/options dialogs remain game-authored windows.

The library stays loaded, but `CL_BeginLoadingMap` calls its Shutdown lifecycle once to release glue resources.
Disconnect/return-to-menu calls Init again; repeated map loads do not double-shutdown. An explicit unloaded/ready/
suspended state also keeps dedicated clients out of this lifecycle. The engine command table retains callback
pointers to the loaded library. Actual DLL unloading would additionally require command unregistration and reload
support; it is unnecessary for exclusive execution.

## History and Regression

`240e1a02` (2026-05-20, “Migrate to client-side UI architecture (Phase 8)”) introduced `UpdateUnitUI` in `ui/ui.h`.
It survived the move/rename to `client/menu.h`. `70d45169` (2026-09-04, “remove game state imports from menu ABI”)
introduced `UpdatePlayerState`, replacing pull access with pushed gameplay state rather than removing the dependency.
`78e61d5b3` introduced menu-based HUD image resolution. These predate the PR 420 null-check change.

The old authoring documentation endorsed ConsoleUI inside the menu, contradicting AGENTS.md. The boundary rule
also had an exception clause. Both are corrected: gameplay UI has no menu-library exception.

The screen regression sets `ca_active` together with `key_menu`: previously it called menu.Refresh; now it draws
only the game path. The inverse verifies disconnected glue drawing. `CL_ParseUnitUI` consumes the legacy wire
shape with a diagnostic to preserve packet alignment, never populating a menu. Legacy named `svc_ui_window`
messages are diagnosed; current windows use `svc_window`.

Run `make test`, `python3 tools/menu_boundary_audit.py`, and `python3 tools/engine_boundary_audit.py`.
UDP tests require local socket access. No interactive game launch is required for these dispatch contracts.

## Screen Controllers

Each menu screen is a `uiScreen_t` struct (`games/warcraft-3/menu/menu_screen.h`):

```c
typedef struct uiScreen_s {
    LPCSTR name;
    BOOL (*load)(void);                                      // load FDF, bind frames
    void (*init)(void);                                      // post-load setup
    void (*shutdown)(void);                                  // cleanup
    void (*refresh)(int msec);                               // per-frame update; msec: this frame's milliseconds
    void (*draw)(void);                                      // render frames
    void (*key_event)(int key, BOOL down);                   // keyboard input
} uiScreen_t;
```

Example — main menu controller:

```c
uiScreen_t mainMenuScreen = {
    .name = "main",
    .load = MainMenu_LoadScreen,       // parses FDF, binds named frames
    .init = MainMenu_Init,             // wires click handlers, loads 3D models
    .shutdown = MainMenu_Shutdown,
    .refresh = MainMenu_Refresh,
    .draw = MainMenu_Draw,             // renders 3D background + frame tree
    .key_event = MainMenu_KeyEvent,
};
```

Screen switching via `UI_SetScreen()` calls `screen->shutdown()` on the old screen, then `screen->load()`, `screen->init()` on the new one.

## Menu Commands

Navigation is command-driven — buttons in FDF files have `OnClick = "menu_game"`, and the button event handler calls the central menu command dispatcher. The registered commands (24 total) include:

| Command | Effect |
|---------|--------|
| `menu_main` | Main menu |
| `menu_game` | Single-player menu |
| `menu_lan_refresh` | Refresh LAN game list |
| `menu_lan_pick <path>` | The next map list load (the Create screen opening, `menu_lan_refresh`) opens that map's folder and selects it, as the map browser does after a download; scripts name a map by path rather than by a row number that depends on the install's other `Maps` folders |
| `menu_startserver` | Create LAN game |
| `menu_lobby_leave` | A LAN guest's Cancel and Escape: back to the LAN game list |
| `menu_disconnected` | The client ended the session: a LAN guest's closed lobby opens the LAN list with a box, anything else the main menu's box |
| `menu_options`, `menu_options_<page>`, `menu_options_apply`, `menu_options_cancel` | Options, one of its pages, and its two ways out ([Options pages](../options-pages.md#in-the-main-menu)) |
| `menu_ingame` | Release the standalone menu screen with `UI_SetScreen(NULL)` |

Leaving a LAN lobby's screen for any other screen ends its session (`disconnect`): for a host that ends the server,
so the game leaves every LAN list ([leaving a LAN lobby](network.md#leaving-a-lan-lobby)).

The startup command comes from the `cl_start_menu` cvar; Warcraft III ships `menu_main`.

## FDF Layout System

FDF (Frame Definition File) is the layout format inherited from Warcraft III. The parser lives in `stb_fdf.h` (shared types and declarative dispatch) and `menu_fdf.c` (host-side I/O for MPQ loading).

### Frame Types

`FRAMEDEF` is a master struct with typed sub-structs for each frame type:

```c
struct uiFrameDef_s {
    FRAMETYPE  Type;          // FT_BUTTON, FT_TEXTURE, FT_BACKDROP, FT_DIALOG, ...
    UINAME     Name, TextStorage, OnClick;
    LPCSTR     Text, Tip;
    FLOAT      Width, Height;
    COLOR32    Color;
    BOOL       inuse, hidden, disabled;
    // Type-specific data:
    struct { ... } Points;    // anchor points (TOPLEFT→BOTTOMRIGHT base frame)
    struct { ... } Texture;   // Image, Image2, TexCoord
    struct { ... } Backdrop;  // Background, CornerFlags, EdgeFile
    struct { ... } Font;      // Name, Size, Color, Justification
    struct { ... } Button;    // Normal/Pushed/Disabled textures
    struct { ... } Slider;    // Layout, MinValue, MaxValue, StepSize
    // ... more sub-structs
    DWORD ui_flags;           // UIFLAG_PRESSED, UIFLAG_HOVERED, UIFLAG_VISIBLE
    void (*event_handler)(LPFRAMEDEF, menuMouseEvent_t, FLOAT, FLOAT, int32_t);
    void (*draw)(LPCFRAMEDEF, LPCRECT);
};
```

A static global array `frames[MAX_UI_CLASSES]` (4096 entries) holds all live frames.

### FDF Parsing

The parser is table-driven — FDF class tags map to handlers, and properties map to struct field offsets with type-specific parsers:

```c
static fdf_parse_class_t classes[] = {
    { "Frame",       Frame },
    { "Texture",     Texture },
    { "String",      String },
    { "Layer",       Layer },
    { "IncludeFile", IncludeFile },
};
```

Classes spawn child frames and recurse. Properties like `Width`, `Height`, `SetPoint`, `Text`, `Font`, `File`, `BackdropBackground` are resolved by a dispatch table that writes to `&frame-><offset>`.

### Frame Loading Order

At init, FDF files are loaded from MPQ in dependency order:

```
GlobalStrings.fdf → EscMenuTemplates.fdf → EscMenuMainPanel.fdf →
StandardTemplates.fdf → MainMenu.fdf → SinglePlayerMenu.fdf →
CampaignMenu.fdf → DialogWar3.fdf → MapListBox.fdf → MapInfoPane.fdf →
StandardTemplates.fdf + BattleNetTemplates.fdf + ScriptDialog.fdf →
LocalMultiplayerJoin.fdf → LocalMultiplayerCreate.fdf → TeamSetup.fdf →
PlayerSlot.fdf → GameChatroom.fdf → Loading.fdf
```

### Generated Bindings

FDF frame references are resolved into typed C structs by the `fdfbindgen` code generator. For `MainMenu.fdf`:

```c
typedef struct MainMenu_s {
    LPFRAMEDEF MainMenuFrame;
    LPFRAMEDEF WarCraftIIILogo;
    LPFRAMEDEF SinglePlayerButton;
    LPFRAMEDEF MultiPlayerButton;
    // ... all named frames from the FDF file
} MainMenu_t;
```

`MainMenu_Bind()` calls `UI_FindFrame("MainMenuFrame")` and `UI_FindChildFrame()` to resolve every named frame reference into a pointer.

### Frame Drawing

`UI_DrawFrames()` is called by screen controllers. It renders in three passes per segment:

1. **Pass 1**: Model-based sprites (`FT_SPRITE`)
2. **Pass 2**: Controls (textures, text, buttons, backdrops, sliders, etc.)
3. **Pass 3**: Hover highlights

`UI_DrawFrameOne()` dispatches by frame type:
`FT_DIALOG` → `UI_DrawBackdropWithColor`, `FT_TEXTURE` → `UI_DrawTexture`, `FT_TEXT/STRING` → `UI_DrawText`, `FT_BUTTON` → `UI_ButtonDraw`, `FT_MODEL` → `UI_DrawPortrait`, `FT_TEXTAREA` → `UI_TextAreaDraw`.

### Glue TEXTAREA

`games/warcraft-3/menu/menu_textarea.c` draws a glue `TEXTAREA` such as GameChatroom's `ChatTextArea`, the LAN
lobby chat (issue #524). A screen adds a line with `UI_TextAreaAddText(frame, line)`, which calls `stb_fdf.h`'s
`UI_AddText` (the line as given, no string-table lookup; past `TextAreaMaxLines` the oldest go) and then fits the
`TextAreaScrollBar` to the wrapped lines.

- **Lines:** word-wrapped, `TextAreaLineHeight + TextAreaLineGap` apart (0.0115 for the chat), inside `TextAreaInset`
  and left of the scrollbar's width. `ChatTextArea`'s 0.094375 shows 8 whole lines; it keeps 128.
- **Scroll:** the scrollbar's value is the number of lines below the view, so its minimum (a vertical slider's bottom,
  thumb down) shows the newest. A new line keeps it at the bottom when it was there and keeps the view still when the
  player scrolled up. The draw only reads the value: the first line shown is `MaxValue - InitialValue`.
- **Input:** the wheel over the text or its scrollbar steps a line per tick; the scrollbar's buttons and thumb work as
  every glue scrollbar's. Both take the pointer only while there is something to scroll.
- **Placement:** a scrollbar the FDF gives no points (`ChatScrollBar` has none) hangs down the area's right edge
  inside the inset, as the game HUD's `UI_PrepareScrollBar` does for in-game text areas.
- **Colour:** a `TEXTAREA`'s base font colour is white (`UI_InitFrame`), what a line's `|R` returns to.
- **Clearing:** `UI_TextAreaClear(frame)` clears stored lines and resets the scrollbar range and position to zero.
- **Lobby chat (measured in 1.29.2, issues #2781 and #2822):**
  - *Focus lifecycle:* `GameChatroom.fdf` sets `TabFocusDefault` on `ChatEditBox`. Measured live in 1.29.2 (`(2)BootyBay.w3m`, 800x600 via `oww retail`): entering a LAN lobby focuses `ChatEditBox` automatically; pressing Enter sends the line, clears `ChatEditBox` (keeping the live caret synced), and retains focus so consecutive messages can be typed without re-clicking; pressing Enter on an empty box also retains focus; pressing Escape exits the lobby (cancelling `GameChatroom`). Single-player skirmish hides `ChatEditBox` and never focuses it.
  - *Line formatting and colours:* verified in live 1.29.2 pixels and `Warcraft III.exe` (`CGameChatroom` `0x57be0c` own send, `0x5656fc` received chat, `0x579545`/`0x5795d5` join/leave) plus `UI\FrameDef\NetworkStrings.fdf`:
    - Player chat (both own and remote): `|CFFFED312<speaker>:|R <message>` (`CHATCOLOR_TALK_USER` gold `RGB(254, 211, 18)` for speaker+colon, `|R` white `RGB(255, 255, 255)` for message body). Local host `lobby_say` resolves client 0's player name (`SV_LobbySayHost`).
    - Join/leave notices: `NETMESSAGE_PLAYERJOINED` / `NETMESSAGE_PLAYERLEFT` (`|CFFAAAAAA%s has joined/left the game.`, tracked by client index so seat moves between forces do not emit spurious lines).
    - Countdown lines: `TIMER_COUNTDOWN` (`|Cffff0000Game starting in |R%d|Cffff0000 ...`), preserved verbatim.
    - Unprefixed system/status notices (e.g. map transfer): `CHATCOLOR_INFO_MESSAGE` (`|CFF80D8FF`). Every line appends `|r` to prevent colour bleed across lines.
  - *Session reset:* `GameSetup_Init` and `GameSetup_Shutdown` clear `ChatTextArea`, `ChatEditBox`, and occupancy tracking so stale lobby history and drafts never carry into a fresh lobby. In-game transitions also clear `client->message_log`, `client->message`, `client->chat`, live `chat_lines`, `g_chat_text`/`g_chat_match` (`G_SpawnEntities`/`G_InitMapPlayer`), and the client's `key_message` input buffer (`CL_ChatReset` in `CL_ClearState`).
- **Test:** `tools/oww.py test menu 'menu_lobby_chat.*'` (`games/warcraft-3/tests/test_menu_lobby_chat.c`), `tools/oww.py test server-net 'server_net.lobby_chat*'`, `tools/oww.py test wc3-engine 'wc3_chat_map_reset.*'`, and `client_input.clear_state_resets_open_chat_buffer`.

### Glue list activation

Glue `MapListBox` controls (`UI_MapListSelectRow` and `UI_MapListIsDoubleClick` in `games/warcraft-3/menu/menu_render.c`) follow Warcraft III 1.29.2's `CListBox` event contract (`0x400f00ce` select, `0x400f00d0` double-click via `0x537ef0` in `Warcraft III.exe`, issue #2765):

- **Single click vs. double click:** Clicking a populated row queues `SelectCommand` (or `"menu_lan_select %u"` by default). A second click on the same list, generation, row index, and entry identity within 500 ms queues `ActivateCommand` when set, falling back to `"menu_lan_activate"` / `"menu_lan_open"` for map/folder lists (`menu_lan_select`). `UI_MapListIsDoubleClick` is called at most once per click; clicking empty space below rows, padding above rows, column headers, or the scrollbar clears the pending double-click pair and never activates.
- **Refresh stability:** Live-refreshing browsers (`LAN_LoadGames` in `lan_join.c`, `OnlineBrowser_FillList` in `online_browser.c`, `MapBrowser_FillList` in `map_browser.c`) increment `state->generation` only when visible rows change, so unchanged periodic refreshes do not break double-clicks while replaced rows remain guarded. Reloaded static lists (`SinglePlayer_RefreshSaves`, `SinglePlayer_LoadProfiles`, `CustomCampaign_List`) preserve and increment `generation` across reloads.
- **Screen coverage (matching 1.29.2):** LAN game browser (`0x559815`, `menu_lan_join`), LAN create and Skirmish map lists (`0x5594df`, `0x55bfee`), Internet game browser (`0x55462d`, `menu_online_join`), LAN Load Game (`0x559b43`, `menu_lan_load_ok`), View Replay (`0x55c30b`, `menu_replay_open`), Single Player Load Saved Game (`0x558b4b`, `menu_single_player_save_load`), Single Player Profile list (`0x55bdad`, `menu_single_player_profile_choose`), Custom Campaign (`0x5582c4`, `menu_custom_campaign_play`, guarded by `CustomCampaign_Playable`), and Map Browser (`menu_mapsite_get`). Each list also supports keyboard Up/Down selection and Enter activation.
- **Test:** `tools/oww.py test menu 'menu_list_activation.*'` (`games/warcraft-3/tests/test_menu_list_activation.c`).

### Glue message box

`UI_DialogWar3Show` (`games/warcraft-3/menu/menu_dialog.c`) shows the menu's one message box, `DialogWar3` of
`UI\FrameDef\Glue\DialogWar3.fdf`: an icon, a text and OK, or Yes and No. The box is as tall as its text (issue #3428):

- **Rule:** 1.29.2 sets the height for each message, to the text's height plus 0.133375 and at least 0.1613 of the
  screen's 0.6 (`0x53bf30` in `Warcraft III.exe`, constants at `0xe8414c` and `0xe84150`). The FDF's 0.2 is never seen.
  A line is 0.013 high, so one and two lines have the smallest box. The box stays in the middle.
- **Checked** on four boxes of 1.29.2's LAN screens (German, 1024x768): from two lines to three each edge moves 7.05 px
  (7.07 by the rule), from two to five 23.75 px (23.73).
- **Before**, ours kept the FDF's height, so a long reason ran under the OK button.
- **Measure:** `UI_TextFrameSize` (`menu_text_size.c`), the same as the layout's.
- **Test:** `tools/oww.py test menu 'menu_dialog_height*'` (`games/warcraft-3/tests/test_menu_dialog_height.c`).

## In-Game HUD: Server-Authored Layout

When `cls.state == ca_active`, the in-game HUD follows the Quake 2 `STAT_LAYOUTS` pattern. The **server** sends layout frames via `svc_layout` messages once per client connect. The client's `SCR_DrawLayout()` renders them every frame with no game-specific knowledge.

### Layer System

Frames are grouped into `UILAYOUTLAYER` layers:

| Layer | Content |
|-------|---------|
| `LAYER_BACKGROUND` | Console chrome, minimap panel |
| `LAYER_COMMANDBAR` | Command card buttons |
| `LAYER_INFOPANEL` | Selected unit info/portrait |
| `LAYER_INVENTORY` | Inventory slots |
| `LAYER_CONSOLE` | Menu bar, resource display |
| `LAYER_PORTRAIT` | 3D unit portrait |
| `LAYER_CINEMATIC` | Cinematic overlays |
| `LAYER_MESSAGE` | Chat/transmission and ordinary gameplay message area |
| `LAYER_GAME_2` | Game-reserved layer; Warcraft III aliases this as `WC3_LAYER_COMMAND_ERROR` for replacing command-failure text |
| `LAYER_GAME_3` | Game-reserved layer; Warcraft III aliases this as `WC3_LAYER_MULTIBOARD` for the custom multiboard / Team Resources panel |
| `LAYER_QUESTDIALOG` | Quest/objective display |
| `LAYER_UNIT_SHORTCUTS` | Warcraft III persistent Hero and idle-worker controls |
| `LAYER_TIMERDIALOG` | Warcraft III stock timer-dialog mission countdown |
| `LAYER_LEADERBOARD` | Warcraft III stock leaderboard/counting HUD |

**Draw order** (`SCR_LayerPass` in `client/cl_scrn.c`): the layers below `LAYER_MESSAGE` first (the HUD's frames:
console, command card, info panel, inventory), then `LAYER_GAME_0`..`LAYER_GAME_3` (script panels: timer dialogs,
leaderboard, command errors, multiboard), then `LAYER_MESSAGE` and every layer above it. 1.29.2 draws its Frames,
such as a multiboard, over its SimpleFrames, such as the console: a board's title drew over the top bar's day clock
(#1409). A HUD layer's tooltip frame is copied when its layer draws and drawn after every layer, so a panel never
covers the command card's or the resource bar's tooltip. Test: `client_layout.script_panels*`,
`client_layout.a_hud_tooltip*` (`games/warcraft-3/tests/test_client_layer_order.c`).

After a server message replaces or clears a persistent layout, the client resolves hover at the current pointer
position with the same hit test used for mouse events. Frame numbers can move between cells when selection changes.
The hit test selects the new tooltip source or clears hover for an empty cell. It leaves button presses and order
dispatch to input events. `client_layout.stationary_hover*` covers the replacement and clear messages.

The server controls visibility via `playerState_t.uiflags` — a bitmask where each bit corresponds to a `UILAYOUTLAYER` value. The client's `SCR_DrawLayout()` skips layers whose bit is set:

```c
if ((1 << layer) & cl.playerstate.uiflags) continue; // server hides this layer
```

### Client UI State

`playerState_t.client_ui_state` controls broad client modes:

```c
typedef enum {
    CLIENT_UI_GAME,       // gameplay HUD active
    CLIENT_UI_LOADING,    // loading screen active
    CLIENT_UI_CINEMATIC,  // cinematic mode
} CLIENTUISTATE;
```

Ownership is phase-dependent: normal gameplay/cinematic values arrive from authoritative player state, while `CL_BeginLoadingMap()` locally forces `CLIENT_UI_LOADING` during a session transition and the first usable frame restores `CLIENT_UI_GAME`. The client reads the value to decide what to draw — game HUD, loading presentation, or cinematic overlay.

### Frame Rendering

The `drawers[]` table maps `FRAMETYPE` to draw functions:

```c
FT_TEXTURE  → SCR_LayoutDrawTexture
FT_BACKDROP → SCR_LayoutDrawBackdrop
FT_COMMANDBUTTON → SCR_LayoutDrawCommandButton
FT_MINIMAP  → SCR_LayoutDrawMinimap
FT_PORTRAIT → SCR_LayoutDrawPortrait
FT_STRING   → SCR_LayoutDrawString
```

This is the generic layout renderer. Game-specific layout is built by the game module on the server side and transmitted as `uiFrame_t` arrays.

#### Status-bar paint order

`SCR_LayoutDrawOverlay()` currently paints the main passes in this order:

1. Non-overlay sprites.
2. `FT_TEXTURE` frames.
3. `FT_SIMPLESTATUSBAR` frames.
4. Other non-sprite frame types, including text.
5. Glue-button highlights, then overlay sprites.

The intended visual stack for a bar with sibling text is background texture, bar
fill/border, then text. `SCR_LayoutDrawStatusbar()` draws a simple status bar's
fill first and its optional `tex.index2` border second. For world-hover health
and mana bars, the black backing is a sibling `FT_TEXTURE`; it must be painted
before the bar fill. FDF frame numbers can reflect parse/allocation order rather
than the desired paint order, so the client groups these frame types to keep
the Hero level label above its XP bar and the hover fills above their black
backings.

This type-based grouping affects every in-game layout: all textures now paint
below all simple status bars, regardless of their original relative order. A
texture intentionally authored as a foreground overlay can therefore end up
behind a later status bar. That limitation is known; the current order encodes
the common background/bar/text stack rather than preserving arbitrary sibling
paint order.

Potential improvement: add a generic paint-order contract that preserves
authored sibling/z order while allowing a frame group to declare a local stack
(background, bar, foreground text/overlay). The order should travel through the
existing UI-frame protocol or be derived from the generic frame tree; it should
not depend on Warcraft-specific frame names or a per-game client exception.
Until then, layouts that combine textures and status bars should avoid relying
on a texture drawing above a status bar.

An empty frame text reaches the client as no text (`frame->text == NULL`), so every drawer checks it before calling
`re.DrawText`, which dereferences it. A map's skin can blank a HUD label: Battleships Crossfire 4.70's
`war3mapSkin.txt` sets `KEY_MENU= `, and `SCR_LayoutSimpleButton` crashed the game on its first frame until it
skipped the label (`client_layout.simple_button_without_a_label_draws_no_text`).

## Mouse Input Architecture

Mouse state is owned by the client (`mouseEvent_t` in `client/cl_input.c`). The UI library receives mouse events via push-based dispatch:

```c
// During SDL_PollEvent in CL_Input:
menu.MouseEvent(x, y, button, down);
```

`UI_MouseEventLocal()`:
1. In an initialized runtime, returns immediately when there is no current standalone screen
2. Converts pixel coords to FDF space
3. Hit tests all interactive frames back-to-front
4. Updates frame flags (`UIFLAG_HOVERED`, `UIFLAG_PRESSED`)
5. Dispatches to per-frame `event_handler` (e.g., `UI_ButtonEventHandler`)
6. Handles globals: editbox focus loss, slider drag, popup close on outside click

The no-screen guard matters because `UI_SetScreen(NULL)` stops drawing the menu but does not clear `menu_render.c`'s last layout cache. Without the ownership check, an invisible stale glue button can consume a gameplay click before `CL_WindowMouseEvent()` and `SCR_LayoutMouseEvent()` see it.

Button clicks call `UI_QueueCommand(frame->OnClick)` to append console text and a newline. The client command buffer later invokes the registered callback; WC3 has no separate menu command dispatcher. See [WC3 console command ownership](../games/warcraft-3/architecture/ui-flow.md#console-command-ownership).

Game-mode mouse behavior lives in the shared `client/cl_input.c`. Never create a separate mouse state struct or poll mouse state during draw.

## Loading Screen

`ge->PrepareMap` authors this presentation before `ge->LoadMap`. The server retains its compressed frame tree
and complete text in `sv.loading`. It sends loading model/image/font configstrings first, then explicit
`svc_loading_screen` chunks with total length, offset, and chunk length. Complete assembly decodes the existing
layout schema, registers its media, and repaints. World registration waits for `cl.precache_ready`, which the last of the
configstrings and baselines sets ([start data](start-data.md)).
See [WC3 loading lifecycle](../games/warcraft-3/loading-and-assets.md) for size limits and late connections.

The client draws this server-authored layout while `playerState_t.client_ui_state == CLIENT_UI_LOADING`. It:

1. Serializes the authoritative `Loading.fdf` frame tree before `begin`
2. Includes map-authored title, subtitle, description, and background model
3. Keeps WC3 MDX art as `FT_SPRITE` with `UI_STAT_LOADING_PROGRESS`; texture bars use `FT_LOADING_BAR`.
   Both consume client-local registration progress without guessing resource type from a numeric index.

`CL_PrepRefresh()` advances that value at real registration phase boundaries. The Quake-style plaque remains frozen for ordinary
frame submission, but `SCR_UpdateLoadingPlaque()` explicitly repaints after a progress change. The value is local client state, not
a player-state/network field. The loading layout stays visible until the first usable server frame sets
`client_ui_state = CLIENT_UI_GAME`, promotes the client to `ca_active`, and ends the plaque.

## Warcraft III UI

| Aspect | Warcraft III |
|--------|-------------|
| Menu UI library | `games/warcraft-3/menu/` |
| Layout format | FDF files (MPQ) |
| In-game HUD | Server-authored `svc_layout` |
| Screen controllers | `uiScreen_t` in `screens/` |
| Startup screen | `menu_main` |

## Authored Pixel Aspect

`UI_BASE_WIDTH` and `UI_BASE_HEIGHT` define the renderer's coordinate scene,
not necessarily the source layout's pixel aspect. `UI_PIXEL_ASPECT` converts an
authored horizontal pixel span to the equivalent vertical UI span:

```c
UI_PIXEL_ASPECT = UI_MIN_ASPECT * UI_BASE_HEIGHT / UI_BASE_WIDTH
```

It is `1` for WC3's 0.8x0.6 scene, but `4/3` for a normalized 1x1 scene such as
the one the removed WoW target used. Font glyph Y offsets, heights, line advance, inline
icons, and inferred square control heights must apply this factor. X advances
and widths must not. Applying one normalization divisor to both axes made WoW
glyphs and inferred square scrollbar sprites exactly 25% too short vertically.

Frames with authoritative width and height already converted independently
must not apply the factor a second time.

The client UI canvas (`client/cl_canvas.c`, [ui-canvas.md](ui-canvas.md)) owns
how the authored scene maps onto the window. WC3 widens the authored 0.8 × 0.6
scene to the window's aspect and centres the authored 4:3 HUD root in it, with
every data version, and the world view fills the window beside it
(`RDF_FILL_SCISSOR`); the retail `ConsoleTexture05`/`06` side tiles are never
sent. The
renderer projects the scene the client pushes, pointer mapping and the layout
root read the same canvas, and WC3 glue frames and sprite layers anchor to the
renderer scene; none of them derive geometry from the window on their own.
World projection still uses the physical viewport's aspect ratio; projected
labels map into the same UI canvas as pointer input. Pre-rendered movies use
the physical window aspect for letterboxing, then map that rectangle into UI
units; using the virtual canvas aspect would stretch the video.

`UIFLAG_EXTEND_WIDESCREEN_X` frames (cinematic borders, shortcut and timer
anchors) reach the full scene regardless of the root; under the stretched
policy that is the authored 0.8 width.

## Key Files

| File | Role |
|------|------|
| `client/menu.h` | UI module boundary: `menuImport_t` / `menuExport_t` |
| `client/cl_scrn.c` | `SCR_DrawScreenField` — dispatch between menus and in-game HUD |
| `client/cl_scrn.c` | `SCR_DrawLayout` — server-authored layout rendering |
| `client/cl_canvas.c` | UI canvas: scene/root resolution against the live window |
| `client/cl_input.c` | Mouse state, input sampling |
| `common/shared.h` | `CLIENTUISTATE` enum, `UILAYOUTLAYER` enum, `playerState_t` |
| `games/warcraft-3/common/ui_constants.h` | Game scene dimensions and `UI_PIXEL_ASPECT` |
| `games/warcraft-3/menu/menu_main.c` | UI library entry point, menu command dispatch |
| `games/warcraft-3/menu/menu_screen.h` | `uiScreen_t` struct and screen declarations |
| `games/warcraft-3/common/stb_fdf.h` | FDF parser, `FRAMEDEF` struct, `frames[]` registry |
| `games/warcraft-3/menu/menu_render.c` | Layout solver, frame drawing dispatch |
| `games/warcraft-3/menu/menu_text_size.c` | A text frame's font size, line height and laid-out size |
| `games/warcraft-3/menu/screens/` | Per-screen controllers (`main_menu.c`, `single_player.c`, etc.) |

## See Also

- [Server-Authored UI Payloads](ui-payloads.md) — compact type-specific wire schemas, byte limits, and diagnostics
- [Client Architecture](client.md) — client main loop and scene rendering
- [Runtime Modules and Cvars](runtime.md) — cvar system and config loading
- [Warcraft III UI System](../games/warcraft-3/architecture/ui.md) — WC3-specific UI detail
- `docs/ui-authoring.md` — FDF conventions and game-authored HUD (source tree only)

The SDL regression queues mouse, keyboard, and text events through `CL_Input`. Native SDL2 supports the complete
sequence. The local sdl2-compat installation lost synthetic text during SDL3 conversion, crashing inside
Event3to2/SDL_PushEvent; it was replaced with native SDL2 rather than retaining a test workaround.

The in-engine test command now copies its glob before `Test_Run`: tests execute console commands, which overwrite
`Cmd_Argv` storage. Passing that storage directly previously changed the filter mid-run and silently skipped later
client lifecycle/command tests. JUnit reports must include the `client_session` cases as well as game/input tests.

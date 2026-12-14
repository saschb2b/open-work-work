# Cursor confinement

While the game world owns input, the pointer stays inside the game window, as in Warcraft III 1.29.2. On a desk with
two monitors the pointer cannot slip onto the other screen, so pushing it against an edge always scrolls the camera.
Menus, the console and focus loss let it go.

## Retail 1.29.2's rules

| When | Retail 1.29.2 | Open Work Work |
|---|---|---|
| Front-end (glue) menus, lobbies, the score screen | free | free |
| Loading screen | not settled (see below) | free |
| The game world | confined | confined |
| Chat entry | confined | confined |
| Script dialogs (`DialogDisplay`), Quests (F9), Allies (F11), Log (F12) | confined | confined |
| Cinematics | confined | confined |
| Game menu (F10) and its pages: options, save, load, end game | free; confined again when it closes | free; confined again when it closes |
| The local player's game ends (victory or defeat dialog) | free | free while the result dialog is open |
| The console | (retail has none) | free |
| Focus loss, Alt+Tab, minimizing | free; confined again on focus | free; confined again on focus |
| Dragging or resizing the window by its frame (`-window`) | free while dragging | the frame is out of reach while confined, as in retail |
| An error message box, the relaunch after a patch | free | (no such boxes) |

- **Display modes.** Retail clips the same way in fullscreen and with `-window`; nothing in its window code looks at
  the mode. 1.29.2 has no borderless mode: its `Video` registry key holds `reswidth`, `resheight` and the rest, with
  no `windowmode`. Open Work Work confines in every display mode (Borderless, the default; Fullscreen; Windowed).
- **No option.** Retail has no setting for it: the Gameplay panel (`GameplayPanel`) offers mouse and keyboard scroll
  speed and Disable Mouse Scroll, and the `HKCU\Software\Blizzard Entertainment\Warcraft III` keys (`Gameplay`,
  `Video`, `Sound`, `Misc`) hold nothing about the cursor. Open Work Work has no Options entry either. The cvar
  `cl_confine_cursor 0` (default 1, not saved unless set with `seta`) frees the pointer always; it is for scripted
  runs whose visible windows must not hold the desktop's pointer (`tools/lan_pair.py` sets it).
- **The rectangle.** Retail clips to the window's client area inset by 2 pixels on each side, then moves the cursor
  to its own position so it lands inside. SDL clips to the whole client area. The edge scroll's margin
  (`cl_camera_edge_margin`, 6 pixels) reaches the edge either way.

### Where the rules come from

Read from `Warcraft III.exe` 1.29.2 (PE32, ImageBase `0x400000`), with the
[retail exe method](../games/warcraft-3/quest-and-message-log-ui.md): MinGW's `objdump -d -M intel` and class names
from RTTI (the complete object locator at `vtable[-1]`, its type descriptor at offset 12, the name at +8 of that).

- The exe imports `ClipCursor` (IAT `0xe6679c`) and `GetClipCursor` (`0xe667a0`). Two calls to `ClipCursor`, both
  in `0x7d89d0`, slot 21 of the OS window class (vtable `0xebc498`; the Direct3D and OpenGL windows, vtables
  `0xebcac8` and `0xebc534`, keep that slot). `SetClip(bool on, RECT *inner)`: off is `ClipCursor(NULL)`; on is
  `GetClientRect`, `ClientToScreen` on both corners, an optional sub-rectangle, 2 pixels in from each side,
  `ClipCursor`, then `GetCursorPos`/`SetCursorPos`. Slot 22 (`0x7d8ec0`) compares `GetClipCursor` with the stored
  rectangle.
- The window keeps a clip mode at `+0x8` (0: follow the game's flag; 1: always; 2: never) and the game's flag at
  `+0xc`. The constructor (`0x7d7aa0`) sets mode 0 and the flag off. Its message handlers: `WM_SETFOCUS` applies the
  mode again, `WM_KILLFOCUS` clears the clip, `WM_ENTERSIZEMOVE` (`0x231`) clears it and `WM_EXITSIZEMOVE`
  (`0x232`) applies it again.
- `0x7d09b0` sets the mode: 2 before an error message box (`0x42f320`) and before relaunching after a patch
  download (`0x578c33`); `0x8727ad` and `0x872b91` apply the current mode again. Nothing sets it from the display
  mode.
- `0x7d0a90` sets the game's flag, which applies at once in mode 0. Its callers:
  - `0x47fbe0`, on, from the two game-creation paths (`0x4790d0`, near `Couldn't create local game!`, and
    `0x47ab7a`): the game starts.
  - `CEscMenu` (vtable `0xe961cc`): slot 9 (`0x628050`) off when the game menu is shown, slot 10 (`0x62c930`) on
    when it is hidden.
  - `CGameUI` (vtable `0xe928a4`) slot 3 (`0x5ee6a0`) through `0x5f02b0`, off, on a player event that concerns the
    local player: the end of its game.
- Not settled: whether `0x47fbe0` runs before or after the loading screen. Open Work Work frees the pointer on the
  loading screen.
- One difference: after a victory, retail's flag stays off until the game menu is opened and closed (only
  `CEscMenu` turns it on again), so "Continue Game" plays on with a free cursor. Open Work Work confines again when
  the result dialog closes.

```sh
W3="D:/Warcraft III (Legacy)/Warcraft III.exe"
objdump -p "$W3" | grep -E "ClipCursor|GetClipCursor"            # the IAT slots
objdump -d -M intel --no-show-raw-insn "$W3" > war3.asm            # about 4 million lines
grep -n "DWORD PTR ds:0xe6679c" war3.asm                           # the two ClipCursor calls
grep -nE "call +0x7d0a90|call +0x7d09b0" war3.asm                  # who sets the flag and the mode
```

## How Open Work Work does it

```mermaid
flowchart LR
    Game[Game: UI_WINDOW_FREE_CURSOR on its menu, result and score windows] -->|svc_window flags| Client
    Client[client/cl_cursor.c: focus, cls.state, client_ui_state, key_dest, open windows] -->|re.SetMouseGrab| Renderer
    Renderer[renderer/r_main.c: SDL_SetWindowGrab] --> SDL[SDL clips while the window has focus]
```

- **The client decides** (`client/cl_cursor.c`, `CL_CursorConfined`): confined when the window has focus
  (`CL_InputFocused`, from SDL's focus events), `cls.state == ca_active`, `client_ui_state` is not
  `CLIENT_UI_LOADING`, `key_dest` is `key_game` or `key_message` (chat), no open window carries
  `UI_WINDOW_FREE_CURSOR` (`CL_WindowFreesCursor`), and `cl_confine_cursor` is not 0. `key_console` and the
  front-end's `key_menu` free it. It does not use `CL_GameplayInputReady`: script dialogs and chat take input but keep
  the pointer.
- **The game says which windows free it.** `UI_WINDOW_FREE_CURSOR` (`common/shared.h`) is set on the game menu
  (`MenuWindowFlags`, `hud_menu.c`, every page), the victory/defeat dialog (`hud_game_result.c`) and the score screen
  (`hud_score_screen.c`). The client knows no window by name ([client windows](client-windows.md)).
- **When.** `CL_FramePrepare` calls `CL_UpdateCursorGrab` every frame after `CL_Input` and `CL_ReadPackets`, so a
  focus change, the console or a window from this frame's packets applies the same frame.
- **The renderer applies it.** `re.SetMouseGrab` is `SDL_SetWindowGrab` on the game window. SDL clips only while the
  window has input focus, follows moves and resizes, and returns at once when nothing changes. A hidden window
  (`vid_hidden 1`) never has focus, so scripted shots never hold the pointer. Relative mouse look (`+look`) grabs on
  its own and gives the window grab back when it ends.
- **Wire.** `UI_WINDOW_FREE_CURSOR` is a new bit in `svc_window`'s existing flags word; the layout is unchanged and
  the protocol version stays. An older client ignores the bit; a newer client on an older host, whose game does not
  set it, keeps the pointer confined in the game menu.

## Tests and checks

- `client_cursor.*` (`client/cl_cursor.c`) push SDL focus and key events through `CL_Input` and `svc_window` messages
  through `CL_ParseServerMessage`, then assert what `re.SetMouseGrab` is asked: in the game confined; the game menu
  window, the console and focus loss free; closing them or focus regained confines again; chat, a script dialog's
  flags and a cinematic keep it; loading, the front-end and `cl_confine_cursor 0` free it.
- `wc3_cursor_release.*` (`games/warcraft-3/game/tests/t_cursor_release.c`) run the player's `menu` command,
  `UI_ShowGameResult` and `UI_JassDialogShow` and read the flags of the windows they write.

```sh
python tools/oww.py test wc3-engine 'client_cursor.*'
python tools/oww.py test wc3-engine 'wc3_cursor_release.*'
```

What the platform does with the grab (SDL on Windows calls `ClipCursor`) is not in a test. To check it by hand on a
desk with two monitors, start a visible game (`+map`, the Borderless default) and read the system's clip from another
process with Python's `ctypes`: `user32.GetClipCursor` is the game window's client area in the game world and the
whole virtual screen (`GetSystemMetrics` 76 to 79) with the game menu open or the window minimized, and
`SetCursorPos` onto the other monitor stays inside the game while it is confined. F10 and Escape can be posted to the
game's own window (`PostMessageW`, `WM_KEYDOWN` with the scan code in bits 16 to 23) without touching other windows.
A window started by a background process takes focus only once nobody has used the machine for
`ForegroundLockTimeout` (`HKCU\Control Panel\Desktop`, 200 s by default); without focus SDL does not clip.
Activating it from the script (`AttachThreadInput` to the foreground window's thread, then `SetForegroundWindow`)
works without that wait and injects no input.

Checked so on 2026-12-08 (Windows 11, a 2560x1440 monitor beside a second one, Borderless, Lost Temple): in the game
world the clip was the game's client area and a pointer sent to the other monitor stopped at x 2559; with the game
menu open the clip was the whole desktop and the pointer crossed; after Escape the clip was the game's client area
again. Minimizing the window from the script (`ShowWindow(SW_MINIMIZE)`) left the clip on for the 5 s measured; SDL
frees it when another window takes the foreground, and whether that minimize moved the foreground was not recorded.
Alt+Tab was not checked by hand.

### Linux under a Wayland desktop

SDL 2.32 picks its `x11` video driver under GNOME's Wayland session (the log says `SDL video driver is "x11"`), so
the game is an XWayland window: `SDL_SetWindowGrab` is `XGrabPointer` with the window as `confine_to`, which XWayland
turns into a Wayland pointer confinement while the window has focus. When the grab is refused, SDL logs `The X
server refused to let us grab the mouse` and stops trying. XWayland reports the window in physical pixels, so the
window size SDL reports equals the drawable (`window=2746x1782 drawable=... -> 2746x1782`) and the edge scroll's test
reaches the last pixel.

When the screen edge does not scroll in a window, first read `cl_camera_edge_scroll` in the user's `config.cfg`
(`~/.local/share/warcraft-3/config.cfg`): `0` turns the edge scroll off in every mode. On 2026-12-14 the owner's
windowed game did not scroll at the edge because a scripted run (`+set cl_camera_edge_scroll 0 +set vid_fullscreen 0
+set vid_native 0 +set vid_mode 4`, ended by `kill`) had written those values into that file; command-line values are
no longer saved ([runtime](runtime.md#writeconfig-output)). Confinement on a real Wayland desktop is not in a test: a
script cannot move the desktop's pointer there, so check it by hand by pushing the pointer past the window's edge in
the game world.

See also: [shared input](shared-input.md) (edge scrolling), [client windows](client-windows.md) (window flags),
[video modes](../build-and-renderer-platforms.md).

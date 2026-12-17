# Warcraft III gamepad controls (Open Work Work)

This document describes the SDL2 controller layer for Open Work Work's Warcraft III
module. It is an **Open Work Work design**, not a claim about retail Warcraft III's
controller support. Keyboard/mouse and controller input remain available together.

## Free cursor and command shortcuts

**Click the left stick (L3) in a match** to switch between the default centred
cursor and a free cursor. The choice is saved. Pan with the left stick and aim
with the right. Small tilts give fine control. Aim at a unit and tap A (Cross)
to select it, then aim at the destination and tap X (Square) to issue an order.
The cursor stays on your target when you press a button. A cursor driven by
the stick or a native touchpad can reach the edge without panning the camera.
Moving the mouse restores ordinary mouse behaviour.

**Hold LT (L2) in free cursor mode** to see a button on each available command.
Press it once to use the command, then release the trigger. For a command that
needs a target, aim and tap A (Cross) to confirm or B (Circle) to cancel. You
can also release the trigger without choosing anything. The usual LT shortcuts
in the gameplay table apply in centred mode.

| Command card, left to right | Xbox | PlayStation |
|---|---|---|
| Top, 1–4 | D-pad left, up, right, down | D-pad left, up, right, down |
| Middle, 5–8 | LB, RB, right-stick click, RT | L1, R1, R3, R2 |
| Bottom, 9–12 | A, X, Y, B | Cross, Square, Triangle, Circle |

The design borrows [right-stick aiming](https://poexile.com/controller/targeting/)
and [holding a trigger for a second set of actions](https://poexile.com/controller/second-set/)
from Path of Exile 2. Warcraft III needs an exact point for buildings, spells and
group orders, so you move the cursor and choose the target yourself. The prompts
stay on the existing command card as the selection or build menu changes.
The radial menu is still on Y (Triangle).

**Steam Controller and Steam Deck.** Use the [Steam Controller layouts](#steam-controller-layouts)
below, or keep your gamepad layout and set the right trackpad to **As Mouse**.
Click the left stick for free aim so the next order goes where you pointed.

**DualSense.** When SDL 2.0.14 or newer reports
[touchpad events](https://wiki.libsdl.org/SDL2/SDL_ControllerTouchpadEvent),
slide a finger to move the cursor in either mode. Lift and replant to keep moving.
Touch alone never clicks. If another tool already turns swipes into mouse motion,
set `cl_gamepad_touchpad 0` to avoid double movement. If Steam presents the pad
as an Xbox controller, use `cl_gamepad_labels 2` for PlayStation prompts.

To rebind a shortcut, use the Ctrl column of the controller bindings. For example,
`bind CTRL+JOYA "padslot 10"` and `bind CTRL+JOYX "padslot 9"` exchange the first
two bottom buttons. LT activates that column through `+selectremove`. The shortcut
uses the current button's click command. Empty, disabled and hidden buttons do
nothing. An unbound combination keeps its ordinary action.

## Steam Controller layouts

Two optional [Steam Input](https://partner.steamgames.com/doc/features/steam_controller/legacy_mode)
templates ship in `share/warcraft-3/`. Choose the one for your controller. Steam
handles the physical pads and grips, and the game receives ordinary mouse, key
and controller events. Installing the game leaves your Steam layouts alone.

1. Exit Steam. Copy **one** of `oww_steam_2015.vdf` or `oww_steam_2026.vdf` into
   `controller_base/templates/` under your Steam installation. Keep your own layout
   saved separately. Steam updates can replace this [templates directory](https://retrodeck.readthedocs.io/en/latest/wiki_development/general/steam-input/).
2. Restart Steam. Open the game's **Controller Layout**, enable Steam Input and
   choose the matching **Open Work Work** entry under **Templates**. Apply it.
   If your Steam client does not list local templates, use the bindings below
   with its Gamepad layout. Save a personal copy in Steam.
3. Start a match through Steam and click the left stick once to enable **Free
   cursor**. Aim over a worker with the right pad and squeeze the right grip.
   Aim at a tree and squeeze the left grip to send the worker there.

| Control | Original Steam Controller (2015) | Steam Controller (2026) |
|---|---|---|
| Right pad | Mouse aim, click for right-stick click (including LT + slot 7) | Mouse aim, press and drag for left-mouse box selection |
| Left pad | Press a direction for the D-pad, hold RT for groups or LT for the top command row | Press left, up or right for heroes 1–3 (F1–F3), down for an idle worker (F8) |
| Right grip, upper on 2026 | Select or paint (A) | Select or paint (A) |
| Left grip, upper on 2026 | Give an order (X) | Give an order (X) |
| Lower grips | Two grips total | Left opens the radial menu (Y), right cancels (B) |
| Right stick | Right pad click supplies R3 | Aim, click for R3 |

Both templates request light feedback on right pad clicks. The grips follow
face-button rebindings. With the defaults, hold LT and press the upper right
or left grip for slot 9 or 10. On the 2026 pad, LT with lower left or right
reaches slot 11 or 12. Release LT before confirming a target.

**Optional fine aim.** Gyro starts off so setting the controller down cannot
move the pointer. In Steam Input, choose **Gyro to Mouse**. Use right-pad touch
as the activation condition on the [2015 controller](https://partner.steamgames.com/doc/features/steam_controller/device/steam_controller)
or [Grip Sense](https://steamcommunity.com/groups/steam_hardware/announcements/detail/702141807556822238)
on the 2026 model. Release the touch or grip to reposition your hands.

### Native rear buttons

When SDL 2.0.14 or newer exposes [separate paddle events](https://wiki.libsdl.org/SDL2/SDL_GameControllerButton),
run `exec steam_controller.cfg` in the game console. This enables free aim and
binds `JOYPADDLE1` through `JOYPADDLE4` and their LT combinations. It uses
[SDL2's Steam Deck order](https://github.com/libsdl-org/SDL/blob/SDL2/src/joystick/hidapi/SDL_hidapi_steamdeck.c)
of R4, L4, R5, L5. Check the order on other devices. The profile persists
with your bindings and applies to any pad that reports those four inputs.

For example, `bind JOYPADDLE4 "cmd idleworker"` assigns the fourth grip to
the next idle worker. If only a paddle reaches a command slot, the card shows
P1–P4. A duplicate keeps the ordinary face prompt. Steam Input can expose a
virtual Xbox pad with the grips already mapped to face buttons. In that case
the Steam layout is sufficient and the game cannot distinguish those grips.

## Enablement and button style

The installed Warcraft III `share/config.cfg` enables controller support. SDL2
`GameController` abstraction supports compatible Xbox, Nintendo, PlayStation and
mapped USB/Bluetooth pads. Only the first compatible connected controller is
used. Disconnecting it clears held controller inputs; another controller can be
picked up when the input loop next runs.

Controller buttons are keys bound in `config.cfg`, exactly like `MOUSE1`:
`bind JOYA "+select"`. Pads SDL recognizes use `JOYA JOYB JOYX JOYY JOYLB JOYRB
JOYLT JOYRT JOYSTART JOYBACK JOYLSTICK JOYRSTICK JOYDPUP JOYDPDOWN JOYDPLEFT
JOYDPRIGHT`. A pad SDL has no mapping for is opened raw, like a Quake 2 joystick
(`in_joystick 0` disables raw pads): buttons 0-3 are `JOY1`-`JOY4`, the rest
`AUX5`-`AUX32`, and the POV hat is `AUX29`-`AUX32` (up, right, down, left). On
attach the game runs `exec pad_<vendor><product>.cfg` (hex VID/PID);
`share/warcraft-3/pad_294b1001.cfg` is the unu controller, so copy it for
another pad. No mapping database is needed.

Raw sticks follow Quake 2's `joystick.txt`. `joy_advaxis0`..`joy_advaxis5`
give each raw axis a control: `0` unused, `1` forward (left stick Y), `2` pitch
(right stick Y, zoom), `3` side (left stick X), `4` yaw (right stick X), `5` up
(accepted, but the RTS has no use for it); add `16` for a relative axis such as
a trackball (its speed comes from the change per event). They only apply with
`joy_advanced 1` (otherwise axis 0 is side and axis 1 forward), after
`joy_advancedupdate`. Per control, `joy_<forward|pitch|side|yaw|up>threshold`
(dead zone, default `0.15`) and `joy_<...>sensitivity` (default `1`, negative
inverts) apply; `joy_name` labels the pad. Recognized pads keep using
`cl_gamepad_deadzone`.

Defaults: `JOYA` `+select` (same command as `MOUSE1`), `JOYX` `+smart` (as
`MOUSE2`), `JOYB` `+cancel`, `JOYY` `+radial`, `JOYLB` `+statuspanel`, `JOYRB`
`+selectvisible`, `JOYLT` `+selectremove`, `JOYRT` `+selectadd`, `JOYSTART`
`+system`, `JOYBACK` `+escape`, `JOYLSTICK` `padcursor`, `JOYRSTICK` `zoomdefault`, D-pad
`+dpadup/right/down/left`. A standalone Start tap opens the game menu when
Start is released. Holding Start with another button uses the configured
modifier action instead; for example, Start+RB opens the menu. Bound to a
controller key, `+select` and `+smart`
use the controller route (virtual cursor, paint ring); rebind any button to any
command (`bind JOYY "cmd quickcamera"`). Bindings are saved with the config.

| Archived console cvar | Default | Meaning |
|---|---:|---|
| `cl_gamepad` | `1` (WC3) | Enable controller input; `0` disables it |
| `cl_gamepad_nintendo` | `0` | `0`: Xbox action labels; `1`: swap A/B and X/Y *functions* for Nintendo-style labels |
| `cl_gamepad_deadzone` | `0.2` | Deadzone of thumbsticks / triggers |
| `cl_gamepad_cursor` | `0` | 0 for centred cursor and zoom, 1 for free cursor and LT shortcuts |
| `cl_gamepad_cursor_speed` | `900` | Maximum free cursor speed in window pixels per second |
| `cl_gamepad_touchpad` | `1` | Native swipe multiplier, 0 to disable. At 1, one pad width moves one window width |
| `cl_gamepad_labels` | `0` | 0 detects SDL PlayStation pads where available, 1 forces Xbox, 2 forces PlayStation |
| `cl_gamepad_hold_ms` | `180` | A-hold threshold for the paint-selection brush |
| `cl_gamepad_double_ms` | `350` | Same-type double-tap window |
| `cl_gamepad_group_hold_ms` | `550` | RT+D-pad hold threshold for assigning groups |
| `cl_gamepad_paint_radius` | `72` | Brush radius, in on-screen pixels (clamped to 24–200) |
| `cl_gamepad_zoom_rate` | `3.0` | Right-stick zoom rate (mouse-wheel steps per second) |
| `cl_gamepad_menu_cursor_speed` | `600` | Left-stick cursor speed in modal windows, pixels/second |
| `cl_gamepad_fast_pan_multiplier` | `5.0` | Left-stick camera pan multiplier while LB is held |

Game-specific command actions are supplied by the Warcraft III config through
`cl_gamepad_*_action` cvars. The shared client dispatches the configured action
and does not name Warcraft III commands. `cl_gamepad_dpad_up_cursor_point` tells
the generic D-pad action to append the cursor's world point, which the WC3
config uses for the global rally command.

For example `seta cl_gamepad_nintendo "1"` in the user console or config
makes the physical Nintendo A/B and X/Y functions follow their Nintendo labels.
The option does **not** modify the OS/SDL button mapping database.

## Gameplay controls (Xbox labels)

| Input | Behaviour |
|---|---|
| Left stick | Pan camera like the arrow keys (camera-relative) |
| LB, hold | Pan the camera 5× faster with the left stick |
| LB, tap | Toggle status-panel cursor mode; D-pad moves between selected unit icons |
| LB, tap again or B | Exit status-panel cursor mode |
| A in status-panel cursor mode | Select only that unit or complete an active unit-target spell; exit mode and recenter |
| LB, tap while a selected building has a training queue | Enter build-queue cursor mode; D-pad or left stick moves between cancellable queue entries by direction, including down from the raised first entry |
| A in build-queue cursor mode | Cancel the focused training queue entry and exit the mode |
| B or LB in build-queue cursor mode | Exit the mode and recenter the cursor |
| LB + Y | Reopen the last successfully cast ability from the focused selected subgroup |
| Left-stick click | Toggle free cursor and centred cursor |
| Right stick | Aim in free cursor mode, zoom up/down in centred mode |
| Right-stick click | Reset camera to the game-selected default zoom |
| A, tap | Normal left-click selection / HUD click; accept the focused radial command when it is open |
| A, hold | Draw a circular paint ring; first hit replaces selection, RT adds, or LT removes; later hits apply live |
| A, double-tap | Select all visible selectable units of the same type as the unit under the cursor |
| B | Cancel the radial menu when open; otherwise cancel the current command, selection mode, or menu (Esc) |
| X | Contextual right click (move, interact, attack, rally, etc.); toggle autocast for a focused autocast command while the radial is open |
| Y, tap and release | Open the bottom-right ten-sector radial menu from real clickable command-card icons |
| Y, hold | Choose a radial-menu sector; release Y to activate the focused command |
| Left stick while radial is open | Choose a radial-menu sector |
| RT while radial is open | Advance to the next populated radial page |
| Select / Back | Escape (cancel the current command or close the active menu) |
| RB, tap | Select visible on-screen units except units currently gathering resources |
| RB, double-tap | Select all visible units on-screen, including gatherers |
| RT (tap and release) | Cycle the focused unit subgroup, like Tab (not when used with another control) |
| LT (tap and release) | Cycle the focused unit subgroup backward in centred mode |
| D-pad up | Set global rally for controllable unit-producing buildings at cursor world position |
| D-pad left | Jump camera through owned/controlled town halls; highest upgrade tier first, then oldest instance |
| D-pad down | Jump through nearby clusters of *currently attacking* controllable units |
| D-pad right | Jump to recent alert location, like Space (`quickcamera`) |
| RT + A, tap | Add cursor unit to selection |
| RT + A, hold | Paint-select additively, preserving the existing selection |
| LT + A, hold | In centred mode, remove touched units from selection |
| RT + B, tap | Remove cursor unit from selection |
| RT + A, double-tap | Add same-type units visible on camera to selection |
| RT + B, double-tap | Remove same-type units visible on camera from selection |
| Hold RT + D-pad direction | Assign the current selection to control group 1–4 once the hold threshold is reached |

In centred mode, stick activity returns the cursor to the **centre of the rendered camera
viewport**, not the whole window (the bottom HUD occupies non-gameplay space).
The normalized viewport rectangle is converted to top-left-origin SDL pixels.
Moving the physical mouse keeps the normal mouse cursor behaviour. The left
stick pans the terrain
*under* this centred cursor; holding A paints as new units move through its
visible circular ring. Unit ownership, fog of war, selected-unit capacity,
order validation and other selection restrictions remain enforced by existing
gameplay paths on the server.

### Control groups

| RT + D-pad | Group number | Tap | Hold (550 ms default) | Double-tap |
|---|---:|---|---|---|
| Up | 1 | Recall | Assign current selection | Recall and centre camera |
| Right | 2 | Recall | Assign current selection | Recall and centre camera |
| Down | 3 | Recall | Assign current selection | Recall and centre camera |
| Left | 4 | Recall | Assign current selection | Recall and centre camera |

Double-tap camera centring follows the **existing** client control-group
implementation, which compares recall timestamps. Assignment and recall use
the very same local numbered groups as Ctrl+1–4 and 1–4 on the keyboard.

### Menu shortcuts and modal navigation

| Combination | Action |
|---|---|
| Start + D-pad up | Quick save (`save quick`) |
| Start + D-pad down | Quick load (`load quick`) |
| Start + LB | Open Quests (F9) |
| Start + RB | Open main game Menu (F10) |
| Start + LT | Open Allies (F11) |
| Start + RT | Send `chat` shortcut — **not yet implemented by baseline WC3 game module** |

In a modal menu, left stick moves the mouse cursor instead of the camera. D-pad
moves to the nearest clickable server-authored button in that direction; native
client menus fall back to their keyboard arrow navigation. A clicks, B cancels.
The radial menu remains open after Y is released. A activates the focused
command and closes it; B closes it without issuing the command. Pressing Y
while the radial is open closes it without issuing the focused command.
Hold-to-confirm
is enabled by default through the archived `cl_gamepad_radial_hold_confirm`
cvar. Holding Y opens the menu after 250 ms, and releasing Y activates the
focused command. Set the cvar to `0` to use only tap-to-open and A-to-confirm.
Mouse movement is ignored while the radial menu is open. After confirming or
cancelling, return the left stick to its deadzone before it resumes camera
movement; this prevents the selection direction from panning the camera as soon
as the menu closes.

Tap LB (press and release within 250 ms) to enter status-panel cursor mode.
The cursor starts on the currently focused selected-unit icon. D-pad left/right
moves between icons in the current row; up/down moves one row while preserving
the column where possible. The left stick also moves one icon per tilt, then
repeats every 180 ms while held. A selects only the focused icon's unit or
completes an active unit-target spell through the normal server command path.
Either action exits the mode and recentres the cursor on the camera viewport.
Tap LB again or press B to leave the mode; both also recenter the cursor.
Holding LB instead keeps its fast camera-pan modifier active.
Vertical navigation crosses between the status-panel grid and Hero shortcuts:
up from the grid's top row moves to the last Hero icon, and up from the top Hero
icon moves to the grid's bottom row. Down performs the reverse transitions.
Press LB+Y to reopen the player's last successfully cast ability from the
currently focused selected unit, when it has that ability. This keeps the
complete selection intact for the normal targeting path. If nothing is selected,
the original caster is selected as a fallback.

**Current limitation:** The supplied Open Work Work baseline defines a `ChatDialog`
FDF binding but does not expose a working gameplay `chat` game command or chat
window. Start+RT is reserved and sends that command; it cannot open a working
chat UI until the game module implements one. The screenshot's Chat(F12) button
should not be interpreted as evidence that the feature is wired up.

## Ten-sector radial layout

The ten sectors are numbered **0–9 clockwise**, with sector 0 at 12 o'clock,
sector 5 at 6 o'clock, and the left-stick vector selecting the nearest sector.
Only *enabled, actually clickable* game command buttons are placed in the menu.
Passive command indicators and disabled buttons are excluded. While the radial
is open, the ordinary square command-button grid is hidden. The radial uses
translucent black sector backgrounds, with the focused sector filled in the
player's team colour. The ring radius and each sector's square icon are scaled
from the actual HUD button size (and fitted to small windows); icons sit at the outer edge of their sectors,
with their outer edges aligned to the radial ring. All ten sectors have enough
separation for a complete icon. Each sector draws its **own command button's** original texture
coordinates, tint, active glow, and cooldown shade, not a placeholder icon.

Moving the left stick into an occupied sector highlights that command. The
focused command shows **the same localized/dynamic tooltip** that hovering the
corresponding ordinary command button with a mouse would show, using the
existing Warcraft tooltip font, border, backdrop and text wrapping. The tooltip
is positioned to the left of the radial menu to keep command icons visible.
Releasing the stick to neutral clears focus and its tooltip; releasing Y over a
focused command activates it through the existing validated command path.
Stick up selects the 12 o'clock sector, down selects 6 o'clock, and left/right
select the nearest corresponding sectors. The selected sector is filled with
the local player's configured Warcraft III team color.

### Ordinary unit/building command cards

The real Warcraft 4×3 command positions are identified as top `C1..C4`,
middle `B1..B4`, bottom `A1..A4`.

| Sector (clockwise) | Page 1 | Page 2 |
|---:|---|---|
| 0 (12 o'clock) | B4 | B1 |
| 1 | C3 | Inventory 3 |
| 2 | C4 | Inventory 4 |
| 3 | A4 | — |
| 4 | A3 | Inventory 6 |
| 5 (6 o'clock) | B3 | B2 |
| 6 | A2 | — |
| 7 | A1 | Inventory 5 |
| 8 | C1 | Inventory 1 |
| 9 | C2 | Inventory 2 |

This ordering preserves the centre placements at 12/6 o'clock even though a
command card has 12 positions and the radial has only ten; B1 and B2 are
therefore on page 2. The six inventory slots share that second page.

### Construction menus

Construction commands are flagged by the WC3 HUD authoring code, without
requiring the client to guess from an ability rawcode. They appear sequentially
starting at noon, then clockwise. Items 1–10 occupy page 1, 11–12 page 2.
Tap and release Y to open the radial, then RT to change page and A to confirm
the highlighted sector. With `cl_gamepad_radial_hold_confirm` enabled, holding Y
also opens it and confirms the highlighted command when released. Selecting a
command still uses the original server-authored command
string and ordinary validation/targeting logic.

## Implementation ownership

* `client/cl_gamepad_cursor.c` handles stick travel and one relative touch contact.
  `client/cl_gamepad_badge.inc` reads the live bindings when drawing the prompts.
* `games/warcraft-3/common/ui_command_grid.h` maps slots to the HUD's authored
  positions and back. The right edge of a widescreen button and the left edge
  of a classic button identify the same slot before scaling to window pixels.
* `client/cl_input.c`: SDL controller lifecycle, bindings, tap/hold timing,
  client-side candidate selection, camera input, menu pointer events.
* `client/cl_scrn.c`: paints circular brush, collects server-authored
  clickable UI frames for the ten-slot radial / directional menu navigation,
  and exposes multiselect status-panel icon geometry for controller navigation,
  and reuses the authored command icon and tooltip presentation when radial-focused.
* `renderer/r_draw.c`: pixel-space selection circle and radial-sector outlines.
* `games/warcraft-3/game/hud/hud_commands.c` and `skills/s_build.c`: explicit
  construction-command metadata, sent in a shared UI flag.
* `games/warcraft-3/game/player/g_commands.c`: permission-checked global rally,
  ranked town hall camera cycle and active attacker-cluster camera cycle.
* `games/warcraft-3/share/config.cfg`: per-game defaults.

The client sends normal commands to the existing WC3 server. The implementation
does not add gameplay-specific save fields or change map/JASS logic.

## Verification

`python3 tools/oww.py test wc3-engine 'client_input.gamepad*'` exercises the
input loop with an SDL virtual controller on SDL 2.0.14 and newer. It checks
order coordinates, touch contact ownership, focus changes, quick HUD clicks
and the live command card. Add `--roc` for Reign of Chaos.

On hardware, try a short swipe, lift and swipe again, then issue an order with
the pad. Check prompts against the physical buttons, especially with Steam Input.

Verify on an Xbox-labelled pad and a Nintendo-layout pad: mouse/gamepad cursor
handoff and viewport-centred positioning (especially with bottom HUD); both
camera sticks and reset; single click, hold-paint and double tap;
all four RT add/remove variants; 12-slot unit/build menus and inventory page;
black corner coverage, correct per-sector icons and stick-hover tooltip parity;
no display of command indicators/disabled commands; radial targeting and
spell orders; all four D-pad quick actions; control-group assign/recall/centre;
Start combinations; both native and server-authored modals; save/load;
controller unplug/replug; 4:3, 16:9, and 640×480 canvases.

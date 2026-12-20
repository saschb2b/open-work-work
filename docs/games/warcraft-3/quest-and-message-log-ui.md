# Warcraft III Quest And Message Log UI

## Contract

Warcraft III's Quests journal and single-player Message Log are separate
server-authored HUD dialogs.

- The quest model (`level.quests`) owns quest state. The dialog only renders
  enabled, discovered quests and their objectives.
- `DisplayText*` stacks up to `WC3_MESSAGE_LINES` transient game messages per
  player on `LAYER_MESSAGE` ([Game messages](#game-messages)). A separate
  bounded `client_s.message_log` retains both that text and
  triggered transmission dialogue after the transient presentation expires or
  `ClearTextMessages` clears it.
- Command errors use `UI_WriteCommandError` on their own replacing layer and do not enter the Message Log.
- `UpperButtonBarQuestsButton` sends the existing `quests` client command.
- `UpperButtonBarChatButton` currently sends `log`, implementing the
  single-player Log role of Warcraft's fourth system button. Multiplayer Chat
  mode selection is separate work.
- Quest and Log are modal on the client: opening either
  [greys the HUD](pause-and-modal-ui.md#what-an-open-window-changes), suppresses world hover/tooltips, and prevents
  lower gameplay UI from receiving modal clicks. F9 closes Quests again and F12 the Log. The earlier server-clock pause experiment was
  removed because it starved normal frame/network cadence and could time out or
  crash on modal close. A safe Warcraft-style pause remains separate work.
- Default system-button key bindings use the same configurable input path as
  Hero/idle-worker shortcuts: F9 sends `cmd quests`, F10 `cmd menu`, F11
  `cmd allies`, and F12 `cmd log`. Mouse clicks on the four authored upper
  buttons send the same server actions. `UpperButtonBar.fdf` stores these labels
  as `KEY_QUESTS`, `KEY_MENU`, `KEY_ALLIES`, and `KEY_CHAT`; load
  `GlobalStrings.fdf` before the button bar so they resolve to strings such as
  `Menu (F10)` instead of appearing as raw keys.

The dialogs are rendered through stock Warcraft FDF roots:

```text
UI\FrameDef\UI\QuestDialog.fdf
UI\FrameDef\UI\LogDialog.fdf
UI\FrameDef\UI\UpperButtonBar.fdf
```

Generated bindings under `games/warcraft-3/game/generated/` are outputs of
`fdfbindgen`; do not hand-edit them.

## Quest Data Flow

```text
CreateQuest / QuestSet* / QuestCreateItem
        -> level.quests / QUESTITEM state
        -> quests command
        -> hud/hud_quests.c
        -> svc_window Quest instance
```

`CreateQuest` initializes `enabled = true`; Blizzard's standard `CreateQuestBJ`
sets required/discovered/completed state but does not separately enable the
quest. A quest is visible only when both are true:

```c
quest->enabled && quest->discovered
```

Required and optional quests are rendered into separate authored containers.
`UI_ShowQuests` chooses the first listed (enabled) required quest, then the first
listed optional quest, discovered or not: 1.29.2 opened on a required quest not
yet discovered (probe qm4, 2026-12-13). `UI_ShowQuest` populates the authored tree and sends one complete
window snapshot; the server does not retain client-window open or selection state.

Each quest section shows at most three complete quest rows. Its scrollbar sits
just outside the right edge of the buttons, independently from the other
section, and uses the standard chat scrollbar art. The client treats these as
row-backed list boxes, advances by whole row heights, and moves each row's
button/icon/highlight subtree together; off-page rows are removed from drawing
and hit testing. Completed quests are listed after incomplete quests, keeping
the authored order within each group. The `FRAME_ROWS`
listbox fetch-command marker identifies this generic client-side row-list
contract, while quest membership and row contents remain server-authored.

Quest rows and objective rows are cloned lazily and then reused. This is
important because FDF frames live in a fixed `MAX_UI_CLASSES` pool; cloning a
new row tree on every quest click/refresh permanently consumes frame slots.
Unused cached rows are hidden before serialization.

The dialog's head and the selected quest render as 1.29.2 fills them (probes
qm1, qm3, qm4 and qm6, 800x600, 2026-12-13; test `wc3_quest_dialog_text.*`, #877):

| Frame | 1.29.2 shows |
|---|---|
| `QuestTitleValue` (small, gold) | the map's loading-screen title, only when its loading-screen subtitle is set too; else nothing |
| `QuestSubtitleValue` (larger, white) | that subtitle when both are set; else `QUESTS` ("Quests"), whichever one alone is set |
| `QuestDetailsTitle` (gold, over the box) | the selected quest's title; `UNDISCOVERED_QUEST` for one not yet discovered. The FDF's "A Quest" says "filled in by game code" |
| `QuestDisplay` | its description; `QUESTNOTDISCOVERED` ("Quest Not Yet Discovered") for one not yet discovered |
| `QuestItemListContainer` | its objectives; none for one not yet discovered (probe qm7: a hidden quest's "Secret objective" is not listed) |
| `QuestListItemIconContainer` | the `QuestSetIconPath` art; a plain green square (0,255,0) for a discovered quest with no icon path or one naming no file; `UndiscoveredQuestIcon`'s "?" only for an undiscovered quest |

The map's name is never shown. Ours draws the green square as `Textures\white.blp`
tinted through the frame's colour, after `Game_FileExists` finds no file (logged
once per path). Before #877 ours put the quest's title at the top, the
loading-screen title under it, "Quest Description" over the box and the "?" for
any quest without an icon.

The selected quest also renders:

- its objectives in `QuestItemListContainer`;
- authored selected/completed/failed row highlights when those named children
  exist in the retail FDF.

Standalone FDF `HIGHLIGHT` frames are serialized with their alpha texture and
blend mode. `QuestListItemSelectedHighlight` is also rebound to the cloned
`QuestListItemButton` bounds before each write, matching the retail
`SetAllPoints` relationship. This keeps selected art the same width as the
mouse-over art instead of clipping around only part of a quest title.

If an authored selected-highlight child is absent (notably small test fixtures),
the existing `> ` / yellow-title fallback remains in use.

## Quest Update Semantics

`ForceQuestDialogUpdate` is retained as a compatibility no-op because gameplay
windows are send-once snapshots:

```text
any state -> no UI write
```

`FlashQuestDialogButton` remains intentionally unimplemented. The current
server-authored `uiFrame_t` wire does not carry the stock button pulse/highlight
state, so using `ps.uiflags` or quest state as a substitute would encode the
wrong contract.

FDF simple-button normal/pushed/disabled states are serialized explicitly.
When Quest or Log owns the modal UI, the server temporarily clears the saved
click actions for Quest, Menu, Allies, and Log and re-sends `LAYER_CONSOLE`;
the client therefore draws their authored disabled state and cannot dispatch
those commands until the modal dialog closes. Their original commands are
restored afterward.

## Developer quest/script cheats

`docs/cheat-commands.md` documents the `sv_cheats`-gated quest and JASS trigger
debugging commands. Keep the semantic split explicit:

```text
quest complete <index|all>
    -> mutates QUEST/QUESTITEM completed flags only

trigger fire <index> [selected]
    -> executes the map trigger's registered actions directly
```

Changing `QUEST.completed` is not a campaign-progression event. Maps normally
call `QuestSetCompleted` as one action inside a larger trigger that can also
play dialogue, enable later triggers, spawn/remove units, and update other
mission state. Use direct trigger firing when testing/skipping that authored
progression; use quest completion when testing journal presentation.

## Game messages

Retail 1.29.2 shows `DisplayText*` lines bottom-left aligned: the newest line at the bottom, older lines pushed
upward, each fading when its own time runs out; a new message's x,y move the whole box, older lines included
([DisplayTextToPlayer](https://lep.duckdns.org/jassbot/doc/DisplayTextToPlayer); Russian and Hive forum answers say
the same of x,y). `DisplayTextToPlayer` is `DisplayTimedTextToPlayer` for `StringLength(message) * 0.1 + 3.0`
seconds.

Here `client_s.message` (`playerMessage_t`, `g_local.h`) holds `WC3_MESSAGE_LINES` (16) `messageLine_t`s, newest
in `lines[0]`, each with its own `end_time`, `alpha` and `inuse`, plus the box position:

```text
UI_ShowText            -> shift lines down, newest into lines[0], position = this call's x,y
G_RunClients           -> UI_FadeTextMessages sets each line's alpha; a change marks presentation dirty
WriteStoredMessageLayer-> the box (FT_FRAME, UIFLAG_CLIP_CHILDREN), then one FT_TEXT per line newest first, each
                          BOTTOM on the box's bottom or on the TOP of the next newer one, UIFLAG_SIZE_TO_CONTENT
```

The client grows each message frame to its wrapped lines, so a two-line message pushes the older ones up by two
lines, and draws a message only while it fits in the box whole (`layout_text`, `client/cl_scrn.c`). Newest first
matters: an anchor resolves only to a frame already written in the layer.

The line advance controls stacking. The last line still needs the font's full height to draw. With an explicit
`lineAdvance`, `R_GetTextSize` counts even the last line at that advance (stock 0.015). Clipping there cut the
tails off “paused the game” (#1045). After the whole-message fit check, `layout_text` measures an empty line
without the override (0.018 for size 15 FRIZQT) and extends only the bottom of the clip by the excess height,
including any downward shadow. The box and anchors stay put. Run
`python3 tools/oww.py test core 'client_layout.*'` to check both the clip and the line limit.

Retail drops an older message whole as soon as newer ones push any of its lines above the 16: measured with
`DisplayTimedTextToPlayer` probes in 1.29.2, 12 + 4 lines show both messages, 13 + 4 and 15 + 3 only the newer one.
Burbenog TD's welcome wraps to 14 lines, so its 4-line vote result removes it at once; cutting only the lines above
the top left most of it on screen for its whole 68 s. A single message taller than the box is the exception: retail
puts its first line at the box's top and lets the rest run on under the console (a 20-line message shows lines 1
and 2); here it stays on the box's bottom, cut to the box.

| Duration | Retail (`0x88b570`, `0x88bc30`) | Here |
|---|---|---|
| > 0 | opaque for the duration, then `alpha = remaining / 3.0 * 255` for 3 s, then removed | the same; the faded line stays as an alpha-0 spacer until 16 newer lines push it out or `ClearTextMessages` |
| 0 | never removed | `end_time = WC3_MESSAGE_PERMANENT` (0 used to clear every message) |
| < 0 | starts fading at once | `end_time = now` |
| `DisplayTextToPlayer` | `StringLength * 0.1 + 3.0` s (measured: 10, 100, 250, 400 and 656 characters) | `UI_MessageDuration` |

An expired retail line leaves its slot empty and nothing moves down until the next message; the spacer keeps that.
Retail's 16 is lines, not messages (`trunc(0.25 / line height)`, `0x88b9be`): a wrapped message takes several, and
the clip drops what no longer fits.

### Where retail puts the box

Retail builds its three message frames in code, not FDF (`ORIGIN_FRAME_UNIT_MSG` and friends in later patches), so
the geometry is in `Warcraft III.exe` 1.29.2 and the font heights in `UI\MiscUI.txt`. Find each frame from its name
string's cross-reference (`WorldFrameUnitMessage` at VA `0xe92a94`, pushed at `0x5e85ad`) and read the float
immediates passed to the size and `SetPoint` calls after it (`objdump -d -M intel --start-address=0x5e8380
--stop-address=0x5e86c8`). Points are WC3's `FRAMEPOINT_*` order (0 TOPLEFT ... 7 BOTTOM).

| Frame | Size | Point | MiscUI.txt height |
|---|---|---|---|
| `WorldFrameMessage` (error line) | 0.38 x 0.05 | BOTTOM on the UI root's BOTTOM, +(0, 0.18) | `WorldFrameMessage=0.015` |
| `WorldFrameUnitMessage` (DisplayText*) | 0.5 x 0.25 | BOTTOM on the error line's TOP, +(-0.098, 0.0005) | `WorldFrameUnitMessage=0.015` |
| `WorldFrameTopMessage` (upkeep) | | | `WorldFrameTopMessage=0.024` |
| `WorldFrameChatMessage` (chat) | | | `WorldFrameChatMessage=0.013` |

The error frame's nominal height and the size that reproduces its ink differ. In the Lost Temple
`input-cooldown.j` probe, send `s1`, then `s2`, then press T. The yellow refusal spans about 151 px at
1024×768 and 138 px at 1280×720 in 1.29.2. Registering size 15 gave about 165 and 152 px. Size 13
with the label top at 0.3985 fits both within a few pixels. This is local to the command error label.

The game messages box runs from x 0.052 to 0.552 and from 0.2305 to 0.4805 above the screen bottom, above the
console and the portrait; `UI_LoadHudMessage` builds exactly that (BOTTOM on the root's BOTTOM at
(-0.098, 0.2305)) and reads the font height from `MiscUI.txt`, as size * 1000 like an FDF font. JASS x,y shift the
box from that point toward (0.8, 0.452) by `max(x, 0)` and `max(y, 0)` (`0x5f4860`, no upper clamp). Its height is
the whole lines retail fits in 0.25, so the clip never cuts a line in half.

Lines advance one font height (`uiLabel_t.lineheight`, from `Font.LineHeight`); the renderer's own advance is 1.33
times FRIZQT's 1.215 em, which spread the lines 60% further apart than retail. Retail's black shadow at (0.001, -0.001)
(`0x5e8650`) travels as `uiLabel_t.shadowx/shadowy/shadow`, from the frame's `FontShadowOffset`/`FontShadowColor`, so
every FDF text frame with a shadow now draws one; the renderer paints it under each glyph, faded with it. A `|c`
colour code's alpha is scaled by the text's alpha, so coloured words fade with their line.
Before this, the box was a 0.30 x 0.145 text area 0.30 below the screen top in a 0.010 font.

Before 2026-12-06 one slot held the newest message only: UltiFootsSE's "*name* has been defeated!" was replaced by
"Game Victory in 60 seconds!" in the same instant and only the Message Log showed it.

## Message Log Data Flow

`DisplayTextToPlayer`, `DisplayTimedTextToPlayer`, and
`DisplayTimedTextFromPlayer` use `UI_ShowText`:

```text
resolve TRIGSTR / level string
        -> format display text
        -> store transient client_s.message
        -> append same formatted text to client_s.message_log
        -> presentation_dirty flushes LAYER_MESSAGE
```

Gameplay-mode `SetCinematicScene` prompts use the same retained history without
creating a second transient `client_s.message`. Cutscene-mode dialogue remains
cinematic presentation only and is not added to the Message Log:

```text
resolve speaker/dialogue
        -> store active transmission state
        -> format the gameplay line as yellow speaker + dialogue
        -> append the formatted line to client_s.message_log
        -> presentation_dirty flushes the active dialogue presentation
```

This records gameplay narrator/tutorial transmissions alongside nearby
`DisplayText*` hints. Empty `SetCinematicScene` clear state and cutscene
dialogue are ignored rather than adding history rows.

`client_s.message_log` is a 128-entry ring. When full, the oldest entry is
replaced. This implements bounded Warcraft-style history without coupling the
history lifetime to transient HUD messages or the active transmission.

`ClearTextMessages` only clears `client_s.message`:

```text
transient messages -> all cleared
message_log       -> preserved
```

Command failures use the dedicated `WC3_LAYER_COMMAND_ERROR` presentation. Established
Warcraft failures are resolved from `Units\CommandStrings.txt` keys; engine-only
failures can still supply plain text. Neither path mutates `client_s.message` or
pollutes F12-style history.

## Log Dialog

The `log` command sends the current history as a stock `LogDialog` client-managed
window. Its authored `LogOkButton` uses the generic client-only close action.

Quest/Log dialog buttons inherit `EscMenuButtonTemplate`. Their backdrop art is
race-specific data in `war3skins.txt`. FDF templates are cached globally, so a
shared Esc-menu template can be parsed before a player skin context exists. In
addition to resolving `DecorateFileNames` during FDF loading, the layout
serializer re-resolves cached symbolic image keys for the client being sent.
This keeps the Done/OK normal, pushed, and disabled backdrops intact even when
the template was first loaded by an earlier cinematic/menu path.

The ring is assembled in chronological order into `LogArea`, separated by
blank lines. New entries are included the next time the client requests the log;
the server does not track whether the client window remains open.

Quest and Log use `svc_window` with opaque WC3-local class IDs. Both are movable,
unique, modal windows. They do not consume `UILAYOUTLAYER` entries. Frame text,
tooltips, and commands reference the packet's trailing text arena, so long quest
descriptions and message history are not constrained by the one-byte typed payload.

## Modal Behavior

No FDF anchors these dialogs; 1.29.2 places each in code, and each differently.
Ours centres each on the UI root and lifts it by the measured amount: `LogDialog`
0.0485 (`UI_LoadHudLog`, #815), `QuestDialog` 0.063 (`UI_LoadHudQuests`, #876) and
the Game Menu's `EscMenuMainPanel` with its `EscMenuBackdrop` 0.06 (`MenuPlace` in
`hud_menu.c`, #876), whichever panel shows. Tests: `t_log_dialog_position.c`,
`t_quests_menu_position.c`. Measured 2026-12-13 at 800x600 (probes ml3 and qm1,
each dialog's visible edges against a shot without it):

| Dialog (FDF size) | 1.29.2's box, y top to bottom | Its centre above the screen's |
|---|---|---|
| Message Log, F12 (0.384 x 0.432) | 38 to 464 | 49 px |
| Quests, F9 (0.48 x 0.41875) | 31 to 444; 30 to 443 | 62.5 px; 63.5 px |
| Game Menu, F10 (0.288 x 0.384) | 52 to 430; 50 to 429 | 59 px; 60.5 px |
| its Options panel (same size) | 50 to 429 | 60.5 px |
| its Save Game panel | 98 to 381 | 60.5 px |

No one anchor (a top offset or a centre lift) fits all three dialogs, but the
Game Menu's panels share one centre whatever their height.

The dialogs do not currently pause the simulation. An earlier attempt
paused by changing the server frame clock; that broke normal network/frame
cadence, could trigger disconnect timeouts during a long-open dialog, and could
crash/freeze when Done/OK resumed the server. Do not reintroduce UI pause by
mutating `SV_Frame` scheduling.

While Quests or the Log is open, 1.29.2 darkens the world to 0.39 (#922); ours does it through the modal bit the
client sends ([JASS dialogs](jass-dialogs.md)).

On the client, an active Quest/Log window consumes gameplay hit testing across
the world. Mouse and layout-key dispatch are restricted to the topmost modal window, lower
HUD tooltips are suppressed, and `LAYER_WORLD_HOVER` is not rendered until the
dialog closes. Normal gameplay key bindings are also suppressed on key-down
while a modal root is active; this includes Hero/control-group/system-button
bindings, while key-up still releases any previously held `+command`. Manual
camera input is modal too: arrow-key scrolling, screen-edge scrolling,
middle-button drag panning, and minimap drag/recenter are ignored while the
dialog is open. This prevents transparent portions of a centered dialog from
selecting units, activating command UI, or moving the gameplay camera underneath it.

Done/OK uses a client-only close action. The linked-list manager releases its
retained frame/text packet and transfers focus to the new top window; no server
command or close packet is required.

The client modal window consumes input before the underlying HUD, so the four
upper system buttons cannot be activated while a Quest/Log window is open. The
server does not clear and resend their commands based on stale window state.

## Quest Text Diagnostics

Quest text diagnostics are compiled in and off by default. Run with:

```text
+set wc3_quest_debug 1
```

Opening or selecting a quest emits stable `WC3_QUEST_TEXT` lines containing the
quest index, field name, raw map/JASS value, and resolved display value. Fields
include `title`, `description`, `subtitle`, required/optional/details headings,
Done-button text, list titles, and each objective. A `WC3_QUEST_STATE` line also
prints required/discovered/enabled/completed/failed flags plus raw/resolved icon
path, whether the authored icon frame was found, and its resulting image index.
Newlines/tabs/quotes are escaped so a bad string can be copied from the log
without ambiguity. Leave the cvar at `0` for normal play.

## Function-Key And Upper-Button Routing

`games/warcraft-3/share/config.cfg` owns the default F-key bindings so users can
override them through the existing key system rather than a WC3-specific hard
coded dispatcher:

```text
F9  -> cmd quests
F10 -> cmd menu
F11 -> cmd allies
F12 -> cmd log
```

`hud_console.c` assigns the same four command names to the authored upper
system buttons. F10 therefore no longer defaults to the engine screenshot
command: the retail `(F10)` Menu label and the default key action now agree.
The screenshot is on Print Screen (`bind PRINTSCREEN "screenshot"`, the client's `K_PRINTSCREEN`), as in 1.29.2.
The shipped `games/warcraft-3/share/config.cfg` bound F12 to `screenshot` until
[#1872](https://github.com/saschb2b/open-work-work/issues/1872), so F12 took a picture under a "Log (F12)" button
(`client_input.f12_opens_the_log_and_print_screen_takes_the_screenshot`). A player's own `config.cfg` from
that time had the old bind in it and loses it at the next start ([player bindings](../../architecture/runtime.md#player-bindings)).
The `menu` and `allies` command routes are present for mouse/key parity. The
Menu route opens the separate modal Esc-menu window documented in
[in-game-menu.md](in-game-menu.md); Allies rendering is implemented separately.

The buttons' states follow retail 1.29.2. Quests is disabled (an empty `OnClick`, drawn with the FDF's
`DisabledText` colour) while the quest log holds no quest, and lights up when the first one is created:
`G_UpdateClientResourceBars` notices `UI_QuestsAvailable()` change and rewrites every console. Allies is disabled in
a single-player game (`G_IsSinglePlayer`), and F12 reads Log (`KEY_LOG`) there instead of Chat (`KEY_CHAT`).
F11 follows the button: `UI_ShowAllies` opens nothing in a single-player game or for an observer, as 1.29.2's F11
does nothing there; the command opened the Alliances dialog under the greyed button
([#1873](https://github.com/saschb2b/open-work-work/issues/1873), `wc3_allies_single_player.*`).

Hovering a button shows GlobalStrings' `UPPER_BUTTON_<QUEST|MENU|ALLY>_TIP` over its `_UBER` line; the fourth button
uses `UPPER_BUTTON_LOG_*` alone and `UPPER_BUTTON_CHAT_*` otherwise, matching its label. They are set as the
button's `Tip`/`Ubertip` in `UI_WriteConsoleBackdrop`, so a map's war3mapSkin.txt `[FrameDef]` renames them too
(Pudge Wars: `UPPER_BUTTON_QUEST_TIP=Map Info (F9)`).

These labels are three-component `FontColor`s in the FDF. `FDF_ParseFloatList` used to store `strtof`'s 0 for the
missing alpha, so every such colour was transparent and the disabled grey and hover yellow fell back to white; it
now keeps the default alpha of 1 for a component the text leaves out.

## Known Gaps

- The fourth upper button is wired to the single-player `log` command. Runtime
  selection between single-player Log and multiplayer Chat is not yet modeled.
- Server-authored `FT_TEXTAREA` windows now keep a client-local scroll fraction
  across layout reparses. Mouse wheel input over the text area or its scrollbar,
  arrow clicks, track clicks, and thumb dragging all update the same viewport
  state. `LogAreaScrollBar` is attached to the text area's authored right edge
  and is hidden automatically when the wrapped history fits without scrolling.
- Message history is bounded by 128 logical entries. Retail's FDF expresses a
  128-line text-area limit; wrapped-line-equivalent eviction is not yet modeled.
- `FlashQuestDialogButton` is still unimplemented; modal disabled-button art is
  supported, but the stock quest-attention pulse/highlight is separate state.
- `PauseGame` JASS remains a separate unimplemented native. Quest/Log currently
  do not pause the simulation; pause must be implemented without disturbing the
  server/network frame cadence.
- Save-game serialization is not yet available for quest/dialog/log state.

## Verification

Relevant tests live under `games/warcraft-3/game/tests/`:

- `wc3_game.hud_quest_visibility_requires_enabled_and_discovered`
- `wc3_game.hud_quest_rows_bind_authored_children`
- `wc3_api.display_text_tracks_lifetime_and_clear`
- `wc3_game_messages.*` (`t_game_messages.c`): the stack, per-line expiry, the line limit, the box position
- `wc3_api.transient_command_style_text_does_not_enter_message_log`
- `wc3_api.message_log_is_bounded_and_evicts_oldest_entry`
- `net.layout_textarea_clips_to_inset_viewport`
- `net.layout_textarea_value_scrolls_wrapped_content_inside_clip`

When validating this work, run the normal WC3 test target and then verify a
campaign map manually:

```sh
make test-wc3-engine
```

Manual checks:

1. Click **Quests** with discovered/enabled required and optional quests; hidden
   or disabled quests must not appear.
2. Close Quest with **Done**, reopen it with Quests/F9, and confirm it is rebuilt
   from the current authoritative quest data.
3. Click another quest repeatedly and confirm rows do not duplicate.
4. Confirm the description and objective list follow the selected quest.
5. Display timed game text, clear/expire the transient message, click the fourth
   upper button, and confirm the historical text remains in Message Log.
6. Trigger a command error and confirm it is not added to Message Log.
7. Open Quest and Log and confirm simulation/timers continue, manual camera
   movement is blocked, upper system buttons are consumed by the modal client
   window, lower HUD/world hover does not react, and Done/OK closes locally.
8. Confirm F9 and F12 open the same Quest/Log routes as the corresponding mouse
   buttons; F10/F11 should reach the current Menu/Allies command stubs without
   falling back to screenshot or an unknown command.
9. Confirm visible quest rows use `QuestSetIconPath` art (a green square where it names no file). If any quest wording is
   wrong, rerun with `+set wc3_quest_debug 1` and capture the corresponding
   `WC3_QUEST_TEXT` / `WC3_QUEST_STATE` lines.

## See Also

- [Triggered Dialogue](triggered-dialogue.md)
- [Warcraft III UI System](architecture/ui.md)
- [Server-Authored UI Payloads](../../architecture/ui-payloads.md)
- [FDF Reference](file-docs/fdf.md)


## FDF button wire payloads

Quest rows, the upper system buttons, and dialog OK buttons are authored FDF
controls. When the game module serializes those controls through `svc_layout`,
`SIMPLEBUTTON` frames carry `uiSimpleButton_t` state and the normal FDF button
families (`BUTTON`, `TEXTBUTTON`, `GLUEBUTTON`, and related popup controls)
carry `uiGlueTextButton_t` state. The client renderer rejects a short or missing
button payload rather than dereferencing it. This preserves Blizzard's
normal/pushed/disabled artwork and prevents malformed control frames from
crashing the client.


## Quest-button notification

`FlashQuestDialogButton` now requests the skin's `QuestChangedParticles` MDX overlay for the recipient, for the
`UI\MiscData.txt` timeout (stock: 10 seconds). Repeating it renews the deadline; opening Quests acknowledges it.
Quest mutations do not implicitly flash: the stock `QuestMessageBJ` call path owns that request.
See [retail UI button particles](ui-button-particles.md) for the native/DLL evidence, sprite lifecycle, protocol change,
regressions, and bounded visual verification.

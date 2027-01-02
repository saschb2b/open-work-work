---
type: Pattern
title: Options pages
description: Six pages from one table, the same in the main menu and in a game. What goes where, in which order and how much fits.
tags: [settings, navigation, game, menu]
applies_to: [game, menu]
symbols:
  games/warcraft-3/common/options_pages.h: [options_pages, optionsPage_t, OPT_LINE, OPTF_MENU, OptionsPage_Build]
  games/warcraft-3/common/options_controls.h: [options_controls, optionsControl_t]
examples: [options-pages.example.html]
generated: { by: claude-code/claude-opus-5-6, at: "2026-12-22" }
---

# Options pages

The main menu's Options screen and the Esc dialog in a running game are made from one table. A setting has the same
page, the same words, the same control and the same place in both, so a player learns it once.

## Which page

Take the page whose question the setting answers. The buttons stand in this order.

| Page | The player asks |
|---|---|
| Gameplay | How do I play? Scrolling, tooltips, how orders work, hotkeys. Retail's own page |
| Interface | What do I see over the battlefield, and how does the HUD look? |
| Multiplayer | What becomes of a game with others, and what do we see and read of each other? |
| Video | How does the picture get to my screen? Window, brightness, frame rate, HDR |
| Image Quality | How good does the picture look, and what does it cost? |
| Sound | What do I hear? |

A setting stands on one page only. If two pages fit, take the one a player opens who does not know our names. What
concerns other players goes to Multiplayer, even if it only draws something on the battlefield.

A checkbox whose effect words do not show may have a pair of pictures beside it, without the tick and with it, in the
column of the controls. Reforged Graphics has six.

Gameplay is full and stays as retail made it. A new setting about how to play goes to Interface, under a heading that
says what it is about. "Selecting and casting:" is there for that reason.

## The order on a page

1. sliders
2. pop-ups
3. checkboxes
4. groups under a [heading](../components/heading-and-note.md), each in the same order again

Within a kind, what people change most comes first. A setting that needs another one stands right below it, as FSR 1
Upscaling below Render Scale. A page starts with a slider, a checkbox, a heading or a note, never with a pop-up.

## Both screens

| | Main menu | In a game |
|---|---|---|
| Where the pages are | their buttons stay beside the page | a list, which the page replaces |
| OK and Cancel | for all pages, back to the main menu | for this page, back to the list |
| Only here | Game Port, Display, Output Device, Muted Players | Game Speed, Difficulty, HDR Calibration |

A setting stands in one screen only if the other one can't do it. Game Port and Display would restart what the game is
using. The server writes the in-game dialog and can't know the player's sound devices. The names a player muted are
nobody else's business, so it isn't told those either, and in a game `/unmute` does what the list does. Both have
`OPTF_MENU`. Speed and difficulty belong to the game that is running.

A page behind a [button](../components/button.md) at the end of a row leads back to the page with the row: HDR
Calibration to Video, Reforged Graphics to Image Quality, Hotkeys to Gameplay ([what a visit is](../behaviors/changes-and-undo.md#what-a-visit-is)).

## Limits

There is room for six buttons, in the list as in the main menu's box. All six are taken, so there is no seventh page.

What a page still had room for on 2026-12-25, counted in checkboxes. A row with a pop-up or slider takes a third more.

| Page | Main menu | In a game |
|---|---|---|
| Interface | none | 1 |
| Multiplayer | none | none |
| Video | 5 | 7 |
| Image Quality | none | 1 |
| Sound | none | 1 |

When a page is full, try this in order:

1. Take away a setting nobody needs any more.
2. Give a setting on the page one more choice instead of adding a second one beside it.
3. Put a setting that fills a list of the main menu under that list. The box Save automatically stands in Load Saved
   Game, and how replays are named in View Replay.
4. Put what few people change behind a [button](../components/button.md) at the end of a row, as Calibrate, Choose and Hotkeys.
5. Move a whole group to a page with room, if the group answers that page's question as well.

Smaller text and closer rows are no way out. The tests fail when a page runs over the frame, over OK or over another
line.

## Every setting

`oww design --write` makes this table from `options_controls[]`. Four lines are not in it, because they have code of
their own and no cvar row: Game Port and Display in the main menu, Game Speed and Difficulty in a game.

<!-- settings:begin -->
| Page | Setting | Control | From the start | Cvar |
|---|---|---|---|---|
| Gameplay | Mouse Scroll | slider | 50% | `cl_camera_mouse_scroll_speed` |
| Gameplay | Disable Mouse Scroll | checkbox | off | `cl_camera_edge_scroll` |
| Gameplay | Keyboard Scroll | slider | 50% | `cl_camera_scroll_speed` |
| Gameplay | Enhanced Tooltips | checkbox | on | `cl_enhanced_tooltips` |
| Gameplay | Subgroup order modifier key | checkbox | off | `cl_subgroup_order` |
| Gameplay | Enable Formation Movement toggle | checkbox | on | `cl_formation_toggle` |
| Gameplay | Custom Keyboard Shortcuts | checkbox | off | `cl_custom_keys` |
| Gameplay | Always show Health Bars | checkbox | off | `cl_entity_overlay_default` |
| Gameplay | Automatically Save Replays | checkbox | off | `sv_replay_autosave` |
| Interface | Show during a game: Elapsed game time | checkbox | on | `cl_game_timer` |
| Interface | Show during a game: Worker count over gold mines | checkbox | on | `cl_mine_workers` |
| Interface | Show during a game: "Denied" over denied units | checkbox | on | `cl_deny_indicator` |
| Interface | Appearance: Modern HUD | checkbox | off | `ui_hud_mode` |
| Interface | Appearance: Reforged Player Colors | checkbox | off | `r_player_colors` |
| Interface | Appearance: Health Bars | pop-up: By life left, By side, Blue and orange | By life left | `r_health_bar_colors` |
| Interface | Selecting and casting: Select up to 24 units | checkbox | on | `cl_selection_limit` |
| Interface | Selecting and casting: A drag box leaves workers out | checkbox | off | `cl_box_army` |
| Interface | Selecting and casting: Spell hotkeys cast at the cursor | checkbox | off | `cl_quick_cast` |
| Interface | Selecting and casting: Auto-cast starts on | checkbox | off | `cl_autocast_on` |
| Multiplayer | Show me what my allies are planning: Their cursors | checkbox | on | `cl_ally_cursors` |
| Multiplayer | Show me what my allies are planning: Their next orders and buildings | checkbox | on | `cl_ally_orders` |
| Multiplayer | Show me what my allies are planning: Their selections | checkbox | on | `cl_ally_selections` |
| Multiplayer | Show only my allies what I am planning: My cursor, orders and selections | checkbox | on | `cl_share_plans` |
| Multiplayer | Chat during a game: Chat From | pop-up: All, Allied Only, None | All | `cl_chat_from` |
| Multiplayer | Chat during a game: Muted Players | pop-up: the players muted by name | nobody | `cl_muted_players` |
| Multiplayer | Keep a LAN game going when its host leaves | checkbox | on | `sv_host_transfer` |
| Video | Gamma | slider | 1.0 | `r_gamma` |
| Video | FPS Limit | pop-up: 30, 60, 64, 120, 144, 165, 240, Unlimited | 64 | `com_maxfps` |
| Video | FPS Display | pop-up: Off, Simple, Medium, Full | Off | `scr_showfps` |
| Video | Vertical Sync | checkbox | off | `r_vsync` |
| Video | HDR (after a restart) | checkbox | off | `r_hdr` |
| Image Quality | Particles | pop-up: Low, Medium, High | High | `r_particles` |
| Image Quality | Unit Shadows | pop-up: Off, Classic, Real-time | Classic | `r_unit_shadows` |
| Image Quality | Texture Filter | pop-up: Off, 2x, 4x, 8x, 16x | Off | `r_anisotropy` |
| Image Quality | Sharpening | pop-up: Off, Low, Medium, High | Off | `r_sharpen` |
| Image Quality | Render Scale | pop-up: 100%, 90%, 80%, 75%, 67%, 50% | 100% | `r_render_scale` |
| Image Quality | FSR 1 Upscaling (below 100%) | checkbox | off | `r_upscale` |
| Image Quality | Enhanced Lighting | checkbox | off | `r_lighting` |
| Image Quality | Enhanced Water | checkbox | off | `r_water` |
| Image Quality | Reforged Graphics (next map) | checkbox | off | `fs_reforged` |
| Image Quality | Anti-aliasing (FXAA) | checkbox | off | `r_fxaa` |
| Reforged Graphics | Use Reforged for: Environment | checkbox | on | `r_reforged_environment` |
| Reforged Graphics | Use Reforged for: Units | checkbox | on | `r_reforged_units` |
| Reforged Graphics | Use Reforged for: Heroes | checkbox | on | `r_reforged_heroes` |
| Reforged Graphics | Use Reforged for: Buildings | checkbox | on | `r_reforged_buildings` |
| Reforged Graphics | Use Reforged for: Icons | checkbox | on | `r_reforged_icons` |
| Reforged Graphics | Use Reforged for: Effects | checkbox | on | `r_reforged_effects` |
| Sound | Master | slider | 100% | `s_mastervolume` |
| Sound | Music | slider | 18% | `s_musicvolume` |
| Sound | Sound Effects | slider | 100% | `s_volume` |
| Sound | Voice | slider | 100% | `s_voicevolume` |
| Sound | Ambience | slider | 100% | `s_ambientvolume` |
| Sound | Interface | slider | 100% | `s_uivolume` |
| Sound | Output Device | pop-up: the computer's devices | the system's | `s_device` |
| Sound | Audio Mode | pop-up: Wide, Normal, Night | Wide | `s_dynamics` |
| Sound | Mono Audio | checkbox | off | `s_mono` |
| Sound | Sound in Background | checkbox | on | `s_background` |
| Sound | Subtitles | checkbox | on | `cl_subtitles` |
| Sound | Unit Responses | checkbox | on | `s_responses` |
<!-- settings:end -->

## Do

- Change the table, not a screen. A line in `options_pages.h` is on both.
- Look at a new line in both screens, in English and in German ([adding a setting](adding-a-setting.md)).

## Don't

- Don't add a page of one screen's own.
- Don't sort settings by where their code is. Upscaling was on Video because the display code has it, away from the
  render scale it works on.

## Why it is this way

Until 2026-12-22 every page had been added when its settings came. Two of them, Video and Graphics, asked nearly the
same question. Twelve settings with two states were pop-ups. Each page had its own column, and in the game long labels
pushed the boxes over the dialog's frame. HDR Calibration was a seventh button beside the page it belongs to. The owner
asked for one set of rules, and this page is it.

Retail's three pages keep their names and places. What a player from 2003 looks for is still there.

## Related

- [How the pages are built](../../options-pages.md): the code, the two layout files and the tests
- [Choosing a control](../guidelines/choosing-a-control.md) and [words](../foundations/words.md)
- What each setting does: [video and image quality](../../video-and-graphics-options.md),
  [gameplay, interface and sound](../../gameplay-and-sound-options.md)

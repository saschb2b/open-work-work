# Quick Cast

Quick Cast is an Interface option beyond 1.29.2 (Reforged added it): a targeted spell's hotkey casts at the mouse
cursor without the confirming click. It is off by default (`cl_quick_cast 0`): the checkbox "Spell hotkeys cast at the
cursor" on both Options screens' Interface page
([Interface options](../../gameplay-and-sound-options.md)). The main menu's Hotkeys page gives a spell
a choice of its own, On or Off, which comes before the option
([Quick Cast of one ability](hotkey-editor.md#quick-cast-of-one-ability), issue
[#2136](https://github.com/saschb2b/open-work-work/issues/2136)). Issue
[#569](https://github.com/saschb2b/open-work-work/issues/569).

## What the player sees

| Hotkey of | Quick Cast off | Quick Cast on |
|---|---|---|
| a unit-target spell (Storm Bolt) | targeting cursor, cast on the click | cast at once on the unit under the cursor |
| a point-target spell whose Area is empty | targeting cursor | cast at once at the cursor's ground point, even over a unit |
| a point spell with an area preview (Blizzard, Flame Strike) | preview follows the cursor, cast on the click | preview while the key is held, cast where the cursor is when it is let go |
| a no-target spell, a toggle, a train or build button, Attack, Move, Patrol, Rally, Repair, Gather, building placement | unchanged | unchanged |

- An invalid target fails exactly as the click on it does, through the same command, and the targeting cursor stays
  up so the player can still click. A click on a refused unit shows no error message yet; that is parity issue
  [#1211](https://github.com/saschb2b/open-work-work/issues/1211), and Quick Cast gets the messages when the click does.
  A refusal the click already reports (Not enough mana, Cooldown) shows its message and plays its sound.
- With the cursor over the HUD the hotkey opens normal targeting.
- Escape or a right-click while an area key is held cancels the spell; letting go then casts nothing.
- Only spells and items finish themselves. The commands keep their click so a stray key never sends an army
  somewhere. Design calls through the `game-design` skill (`references/interface/guidance-and-feedback.md`, error
  prevention and recovery): a failed quick cast falls back to the click instead of eating the key, and orders that
  move units stay behind the click.

## How it works

The client reports the cursor; the game decides. No `entityState_t`/`playerState_t` field and no save change: the
unit receives the same order a click gives. Protocol 73 (`BZ_PROTOCOL_VERSION`): from it on the client wraps every
command hotkey, and a v72 game would have quick cast every spell of a player whose option is off.

1. `client/cl_quick_cast.c`: `SCR_LayoutKeyEvent` (`client/cl_scrn.c`) puts `CL_QuickCastPrefix` before every
   command button's hotkey command, whatever the option says (only the game knows which spell the button opens and
   whether this player quick casts it), so it goes as
   `quickcast <entity> <x> <y> <command>`: the entity and ground point under the cursor, traced like a world click
   (`re.TraceEntity`, `re.TraceLocation`), `-` for what the cursor does not hit (all three over the HUD or a window).
   Escape's Cancel goes unwrapped. Letting go of that key (`Key_Event` in `client/keys.c`, unbound keys) sends
   `-quickcast <entity> <x> <y>` with the cursor again and the order words held at the press.
2. `games/warcraft-3/game/player/g_quick_cast.c`: `CMD_QuickCast` runs the wrapped command through `G_ClientCommand`. If a
   spell's target mode was not open before and is now (`S_SpellTargetModeOpen`: `spell_cmd`'s callbacks), and the
   player quick casts that spell (`G_QuickCastWanted`: the spell's own `QuickCast` in the player's CustomKeys.txt,
   `G_CustomKeyValue` with the target mode's rawcode `menu.ability_code`, else the player's option), it
   clicks the cursor's target through the very `select` or `point` command the client's click sends. A mode that only
   takes points (`on_location_selected` without `on_entity_selected`, the client's `CURSOR_INPUT_LOCATION_POINT`)
   gets the ground point, any other the unit, else the ground.
3. When the opened mode sent a cursor area (`S_SpellCursorSplat` calls `G_QuickCastArea` with every radius it
   sends), the press only marks the player as held. `CMD_QuickCastRelease` then clicks at the release's cursor if the
   spell's target mode is still open. Cancel and right-click clear the area (radius 0), which drops the held mark.

The player's option reaches the game as `userinfo cl_quick_cast "<0|1>"` (`CVAR_USERINFO`, `client/cl_userinfo.c`)
before `begin` and at each change; `G_UserinfoCommand` (`hud/hud_game_timer.c`) hands it to `G_SetQuickCast`
(`player/quick_cast.h`). A spell's own choice comes with the player's CustomKeys.txt (`clc_user_text` before `begin`,
[custom keys](custom-keys.md#where-it-is-read)), so it needs Custom Keyboard Shortcuts on, which the Hotkeys page turns
on with every change; under the Classic layout every spell follows the option.

The state is three arrays by [machine](coop-campaign.md#options-of-each-machine) in `g_quick_cast.c`, transient like the
cursor area itself: not saved, not in `edict_t`; the option is sent again before each `begin`. A release without a held press does nothing, so a key let
go after the option was turned off, or after a cancel, is harmless.

## Tests

- `games/warcraft-3/game/tests/t_quick_cast.c` (`tools/oww.py test wc3-engine 'wc3_quick_cast.*'`): unit target,
  point target over a unit, area on release, cancel by Escape and right-click while held, an invalid target (own unit,
  no mana), and the option off (plain `button`, a wrapped Storm Bolt that waits for the click, a stray release, a
  wrapped Move). The shared world is `t_quick_cast.h`.
- `games/warcraft-3/game/tests/t_quick_cast_per_ability.c` (`tools/oww.py test wc3-engine
  'wc3_quick_cast_per_ability.*'`): a spell marked on casts with the option off, one marked off waits with it on,
  another spell's mark or no file follows the option, an area spell marked on casts on release, and the file keeps
  only 0 or 1.
- `tests/test_net_quick_cast.c` (`tools/oww.py test core 'client_screen.quick_cast*'`): the wrapped hotkey with the
  option off and on, the release with Shift's `queue`, `-` for a missed entity and over the HUD;
  `client_userinfo.*` (wc3-engine) checks the option is `CVAR_USERINFO`.

### In a running game

[Scripted play](../../diagnostic-tools.md#scripted-play) with `OWW_UI_TEST=1` and `+set cl_quick_cast 1` on
LostTemple (TFT): `give unit Hblm AHfs` (a Blood Mage with Flame Strike, selected), `camera selected`,
`mouse_at 640 330`, `key_press f 1`, `screenshot 2` (the command card shows only Cancel and the preview follows the
cursor), `mouse_at 700 360`, `key_press f 0`, `screenshot 2` (the flame lands at the second point and the mana
drops by Flame Strike's cost).

See also [area targeting preview](area-targeting-preview.md) and [command feedback](command-feedback.md).

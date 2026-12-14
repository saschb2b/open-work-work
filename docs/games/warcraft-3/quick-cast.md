# Quick Cast

Quick Cast is an Interface option beyond 1.29.2 (Reforged added it): a targeted spell's hotkey casts at the mouse
cursor without the confirming click. It is off by default (`cl_quick_cast 0`), on both Options screens' Interface
page ([Gameplay and Sound options](../../gameplay-and-sound-options.md)). Per-ability toggles belong to the hotkey
editor (issue [#570](https://github.com/saschb2b/open-work-work/issues/570)). Issue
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

The client reports the cursor; the game decides. No `entityState_t`/`playerState_t` field and no protocol or save
change: the unit receives the same order a click gives.

1. `client/cl_quick_cast.c`: with `cl_quick_cast 1`, `SCR_LayoutKeyEvent` (`client/cl_scrn.c`) puts
   `CL_QuickCastPrefix` before a command button's hotkey command, so it goes as
   `quickcast <entity> <x> <y> <command>`: the entity and ground point under the cursor, traced like a world click
   (`re.TraceEntity`, `re.TraceLocation`), `-` for what the cursor does not hit (all three over the HUD or a window).
   Escape's Cancel goes unwrapped. Letting go of that key (`Key_Event` in `client/keys.c`, unbound keys) sends
   `-quickcast <entity> <x> <y>` with the cursor again and the order words held at the press.
2. `games/warcraft-3/game/player/g_quick_cast.c`: `CMD_QuickCast` runs the wrapped command through `G_ClientCommand`. If a
   spell's target mode was not open before and is now (`S_SpellTargetModeOpen`: `spell_cmd`'s callbacks), it
   clicks the cursor's target through the very `select` or `point` command the client's click sends. A mode that only
   takes points (`on_location_selected` without `on_entity_selected`, the client's `CURSOR_INPUT_LOCATION_POINT`)
   gets the ground point, any other the unit, else the ground.
3. When the opened mode sent a cursor area (`S_SpellCursorSplat` calls `G_QuickCastArea` with every radius it
   sends), the press only marks the player as held. `CMD_QuickCastRelease` then clicks at the release's cursor if the
   spell's target mode is still open. Cancel and right-click clear the area (radius 0), which drops the held mark.

The state is two per-player arrays in `g_quick_cast.c`, transient like the cursor area itself: not saved, not in
`edict_t`. A release without a held press does nothing, so a key let go after the option was turned off, or after a
cancel, is harmless.

## Tests

- `games/warcraft-3/game/tests/t_quick_cast.c` (`tools/oww.py test wc3-engine 'wc3_quick_cast.*'`): unit target,
  point target over a unit, area on release, cancel by Escape and right-click while held, an invalid target (own unit,
  no mana), and the option off (plain `button`, a stray release, a wrapped Move).
- `tests/test_net_quick_cast.c` (`tools/oww.py test core 'client_screen.quick_cast*'`): the wrapped hotkey, the
  release with Shift's `queue`, `-` for a missed entity and over the HUD, nothing extra with the option off.

### In a running game

[Scripted play](../../diagnostic-tools.md#scripted-play) with `OWW_UI_TEST=1` and `+set cl_quick_cast 1` on
LostTemple (TFT): `give unit Hblm AHfs` (a Blood Mage with Flame Strike, selected), `camera selected`,
`mouse_at 640 330`, `key_press f 1`, `screenshot 2` (the command card shows only Cancel and the preview follows the
cursor), `mouse_at 700 360`, `key_press f 0`, `screenshot 2` (the flame lands at the second point and the mana
drops by Flame Strike's cost).

See also [area targeting preview](area-targeting-preview.md) and [command feedback](command-feedback.md).

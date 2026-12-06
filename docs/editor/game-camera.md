# Snap to Game Camera

Part of the [map editor](../editor.md): the [shell](shell.md)'s View menu.

**View > Snap to Game Camera** (`WESTRING_MENU_GAMECAMERASNAP`, "Zu Spiel-Kamera springen" in the German 1.29.2;
Ctrl+Shift+C) gives the view the camera a game starts with and keeps the spot it looks at. A view that a camera turned
or tilted ([View Selected Camera, Camera Properties' preview](regions-and-cameras.md)) or that the wheel zoomed is
the game's again without scrolling back to where the work was.

- **What it sets.** The angle of attack, rotation, roll, distance and field of view; the target stays. The far plane
  is the viewport's own, whatever the game's.
- **Where the values come from.** `Scripts\Blizzard.j` of the edition's archives declares them:
  `bj_CAMERA_DEFAULT_DISTANCE` (1650 in 1.29.2), `_AOA` (304), `_FOV` (70, horizontal as in `war3map.w3c`), `_ROLL`
  (0) and `_ROTATION` (90). `Ed_GameCamParse` reads each where the script declares it (`ed_gamecam_schema`), once
  when World Editor's data loads. A script that lacks one is logged and the item stays greyed: no guess. In 1.29.2
  that is the camera a map opens with here (`ed_view.c`'s `ED_CAM_PITCH` 326, `ED_CAM_DIST` 1650, `ED_CAM_FOV` 50
  vertical).
- **The menu item** is greyed without a map. Its key shows as World Editor writes keys, `WESTRING_HOTKEY_MOD_CONTROL`
  and `WESTRING_HOTKEY_MOD_SHIFT` before the letter ("STRG+Umschalttaste+C"); the row gives the key half its width,
  where a menu's other rows give it 28 in 100.
- **The key.** Plain C is the Layer menu's Cameras and Ctrl+C copies in a field; neither runs the command. **TODO:**
  World Editor 1.29.2's keys are in `World Editor.exe`, not in its data files, and its menus cannot be read here (the
  install's World Editor stops at its licence dialog); Ctrl+Shift+C is this editor's choice for World Editor's
  command, not compared.
- **Not built:** View > Lock to Game Camera (`WESTRING_MENU_GAMECAMERATOG`), which holds the view at the game's
  camera while it is on, and the camera rotation by mouse it would guard against (`WESTRING_WECOMMAND_CAMERA_ROTATE`).

| Code | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_gamecam.c`, `ed_gamecam.h` | The constants' table, `Ed_LoadGameCam`, `Ed_GameCamParse`, the command, its menu row and key |
| `ed_ui.c` | The row after the View menu's layers; `Ed_Shortcut` hands the key to it first |
| `ed_we.c` | Loads it with World Editor's strings |

- **Checks.** `editor.snap_to_game_camera_keeps_the_spot` (`test_editor_gamecam.c`, `make test-commands`), on the
  pathing map of each edition: the View menu shows each edition's text and key; a click on the item gives a view
  turned to 30 degrees, tilted, rolled and 3000 units away the fixture's camera (1500, 310, 60, 5 and 80: none of
  them retail's) on the same target; plain C shows the Camera palette and Ctrl+C does nothing, the view still
  turned; Ctrl+Shift+C snaps. `editor.game_camera_comes_from_blizzard_j` reads a whole script, one lacking four of
  the constants, and none.

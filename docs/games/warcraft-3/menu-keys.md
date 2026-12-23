# Keys In The Main Menu

Which keys press what in the main menu and its screens, and how a text longer than its edit box is shown
([#3372](https://github.com/saschb2b/open-work-work/issues/3372),
[#2938](https://github.com/saschb2b/open-work-work/issues/2938)). The windows of a running game have
[a reader of their own](in-game-menu.md). Measured in 1.29.2 on a German installation, in films of the menu:

```sh
python3 tools/oww.py retail --menu --do "wait 25; key tab; wait 1; shot tab1; key o; wait 2; shot options"
python3 tools/oww.py shot menu --do "wait 3; key tab; wait 1; shot tab1; key o; wait 2; shot options"
```

A typed letter is a hotkey in 1.29.2 too as soon as no edit box has the focus. Battle.net's button connects, so keep a
script away from its letter.

## Letters

- The white letter of a button presses it, small or capital, on every screen. In Options `a` presses Cancel. OK is grey
  until something changes and takes no key until then.
- The layouts name the letter with `ControlShortcutKey`, already in the player's language. Some name a string there
  (`KEY_SAVE_E`), which `GlobalStrings.fdf` resolves.
- An edit box with the focus gets the letters, and an open dialog takes the keys from the screen under it.
- A letter outside ASCII reaches neither menu: `CL_SDLKeyToKeyCode` has no code for it.

## Tab

Tab lights the words of one button after the other in white, and Shift+Tab goes the other way. Both go round.

| Screen | Order |
|---|---|
| Main menu | Single Player, Battle.net, Local Area Network, Options, Credits, Quit; not the two buttons with a picture |
| Single Player | Campaign, Load Saved Game, View Replay, Custom Campaign, Custom Game, Cancel, the profile's picture |
| Local Area Network | the first Tab shows nothing, as the game list holds the default |

- The first Tab goes to the frame with `TabFocusDefault`, each next one to what `TabFocusNext` names.
- The main menu's Single Player names `MultiPlayerButton`, which no layout has. 1.29.2 goes on to Battle.net, the next
  frame of the file with a place on the way.
- Return presses the lit button with a click. Space presses Video in Options. After a press, and on another screen, none
  is lit and Tab starts at the default again.
- The mouse does not move it: a button under the cursor lights beside it, and a click on empty ground leaves it.
- One Tab after the profile's picture 1.29.2 lights nothing, because the frames of the closed profile panel are on the
  way. Ours leaves out what a click could not reach. That is the one known difference.

## Long texts in an edit box

Measured in the Save Game box with about 100 letters. The boxes of the main menu and of a running game behave alike.

- The text is cut at the box, and so is the selection.
- While the caret stays inside the box the text stands still, for typing, deleting and the arrows.
- When the caret leaves the box, the text moves so that the caret stands in its middle.
- Home shows the text's start. End puts its end in the middle.

Ours drew the whole text, in the Custom Game search box over the first rows of the map list.

## How ours works

- `M_KeyEvent` (`games/warcraft-3/menu/menu_main.c`) asks in this order: an open list, the edit box with the focus, the
  screen's own `take_key` (a key being bound in Options), then `UI_ButtonKey`.
- `UI_ButtonKey` (`games/warcraft-3/menu/menu_shortcut.c`) presses only what a click on its middle would reach
  (`UI_KeyReaches`). So a hidden or greyed button, one behind a dialog and one under an open list are left alone.
- While a page fades in or out no key counts, as no click does.
- `edit_scroll` (`client/menu_text_input.h`) is how far a text has moved to the left. Both the menu's edit box and the
  game's windows (`SCR_EditTextFrame`, `client/cl_scrn.c`) keep it and cut the text at the box.

Tests: `menu_shortcuts.*`, `menu_edit_scroll.*`,
`net.window_edit_box_shows_the_part_of_a_long_name_around_the_caret`.

# Hotkey editor (Options, Hotkeys page)

The main menu's Options Gameplay page has a **Hotkeys** button on the Custom Keyboard Shortcuts row, right of the
label (issue [#570](https://github.com/saschb2b/open-work-work/issues/570)). It opens the Hotkeys page, whose OK and
Cancel both lead back to Gameplay: every change is already written. The page edits the player's
[CustomKeys.txt](custom-keys.md), the file the game reads at each map, so players need no hand-edited file.
1.29.2 has no such page; Reforged added one with a Grid layout.

Code: `games/warcraft-3/common/hotkeys.c` (game knowledge: which files hold the buttons, the Grid, a unit's cards,
edits of the file's text; pure, shared by the menu and the tests), `games/warcraft-3/menu/screens/options_hotkeys.c`
(the page). Tests: `games/warcraft-3/tests/test_hotkeys.c` (`tools/oww.py test core 'hotkeys.*'`),
`test_menu_hotkeys.c` (`tools/oww.py test menu 'menu_hotkeys.*'`), `test_menu_hotkeys_quick_cast.c`
(`tools/oww.py test menu 'menu_hotkeys_quick_cast.*'`: [Quick Cast of one ability](#quick-cast-of-one-ability)),
`test_menu_hotkeys_items.c` (`tools/oww.py test menu 'menu_hotkeys_items.*'`: [items and army](#items-and-army)),
`games/warcraft-3/game/tests/t_hotkeys_grid.c` (`tools/oww.py test wc3-engine 'wc3_hotkeys_grid.*'`: the game's
own card under a Grid file).

## The page

| Row | Items | Does |
|---|---|---|
| Layout | Classic, Grid, Custom | Classic: Custom Keyboard Shortcuts (`cl_custom_keys`) off, the data's keys. Grid: writes the Grid file, option on. Custom: the player's own file, option on (a Grid file becomes Custom; no file: an empty one) |
| Race (`COLON_RACE`) | Human, Orc, Undead, Night Elf, Items and army | the race whose `Units\<Race>UnitFunc.txt` lists the units; the last shows the [item slots and the army key](#items-and-army) instead of a card |
| Units | Heroes (`SCORESCREEN_TAB2`), Units (`SCORESCREEN_TAB1`), Buildings | a hero's rawcode starts with a capital; a building has `isbldg` in `UnitBalance.slk` (TFT) or `UnitUI.slk` (RoC). The split keeps each popup under its 32 items (`UI_MAX_MENU_ITEMS`; a race file has 40 to 45 units) |
| Unit | the race's units of that kind, by `Name` | |
| Card | the unit (its command card), the Build button's name (build menu), Hero Abilities (learn menu) | only the cards the unit has |
| Quick Cast | Default (On) or Default (Off), On, Off | only while an ability's button of the card is chosen: [Quick Cast of one ability](#quick-cast-of-one-ability) |

Below the rows the card is drawn as the 4 by 3 command card: each button's icon (`Art`, `Researchart` on the learn
menu; the commands' `Art` is a `war3skins.txt` key such as `CommandMove`; an upgrade's lists one icon for each level,
and the button shows the first, as its name in the notes is the first level's) and its key in the corner, on a black
square at 88% opacity (`HotkeysPlate<N>`, `Textures\Black32.blp`). The plate keeps the yellow letter above 10:1 and
a conflict's red above 4.5:1 even over white art; drawn straight on the icon, the letter vanished on Flame Strike's
orange or Repair's yellow corners (#1348, `test_menu_hotkeys_plate.c`). The menu's text draw ignores FDF
`FontShadowOffset`, so a shadow was not an option. A click on a
button shows `?` and waits for a key: a letter or a digit binds it, Esc keeps the old one (`menu_hotkeys cell N`,
then `OptionsMenu_HotkeysKey`). A key that another button of the same card also has is shown red on both and the note
below the card names the other button: CustomKeyInfo.txt says only one of them works. The binding is kept anyway
(act, then warn): the player may be about to move the other one.

Every change is written at once to `<home>/CustomKeyBindings/CustomKeys.txt` (`mi.FS_WriteFile`, which makes the
folder), the first file the client reads ([where it is read](custom-keys.md#where-it-is-read)); it applies from
the next map, as an edit of the file always did. The game data folder is never written.

Design (the `game-design` skill): a page of its own one step below Gameplay, since key bindings are set once
(`menus-and-screens.md`, "chunk by frequency and depth": bury what players set once deeper); no button in the column
of pages, which its six pages fill ([the taller right box](../../options-pages.md#the-taller-right-box); owner decision
on [PR #1279](https://github.com/saschb2b/open-work-work/pull/1279)), and the Custom Keyboard Shortcuts row is where
1.29.2 keeps hotkeys. A button beside the checkbox, not the row itself, so a click on the checkbox still only turns
the option on or off (`menus-and-screens.md`, "design for the input": one target, one action). The button is a copy of
OK's, shorter to fit the row (`HK_BuildButton`, `options_hotkeys.c`); a glue page of its own (`OPTIONS_HOTKEYS`, after
the six) gives the page its transition. A
card-shaped view, since the Grid's point is that a key is where the
button sits; act-then-warn on conflicts and a backup instead of a confirm dialog (`guidance-and-feedback.md`, undo
beats confirm); a conflict is marked by colour and named in text, not by colour alone (`accessibility.md`).

## Quick Cast of one ability

The button last clicked stays chosen after its key is set or kept (Esc), until another card is shown. When it is an
ability's own button with a key (`Hotkeys_HasQuickCast`: a rawcode starting with `A`, the card's `Buttonpos` keys),
the sixth row, Quick Cast, shows its choice (issue [#2136](https://github.com/saschb2b/open-work-work/issues/2136)):

| Item | In the file | The spell's hotkey |
|---|---|---|
| Default (On) / Default (Off) | no `QuickCast` line | follows the Interface page's [Quick Cast](quick-cast.md) (`cl_quick_cast`), named in the item |
| On | `QuickCast=1` in the ability's section | casts at the cursor even with the option off |
| Off | `QuickCast=0` | waits for the click even with the option on |

The pick is written at once (`menu_hotkeys quickcast <0|1|2>`, `Hotkeys_Set`; a NULL value takes the line away) on
the same base as a rebind ([A rebind](#a-rebind)), so it turns Custom Keyboard Shortcuts on and a Classic page becomes
Custom: the game only reads the file with that option on. A file written before the toggle has no `QuickCast` line
and loads as Default. The note right of the card says what the choice does for the named button.

Space cycles Default, On, Off for the chosen ability, while it waits for its key or after; the waiting note says so.

Design calls (the `game-design` skill; retail has no such toggle, Reforged has one per ability):

- **A popup row above the card, shown only for an ability** (`menus-and-screens.md`, "chunk by frequency and depth",
  and `guidance-and-feedback.md`, signifiers only where an action exists): the row is the page's existing control,
  in the slot below Card, so it reads as one more step of choosing; commands, training and research never quick cast,
  so their buttons get no row. Whether an ability asks for a target is the game's code (`spell_cmd`'s target modes),
  not the data's, so a no-target spell has the row as well and On reads "casts at the cursor when it needs a target".
- **Three states, Default naming its value** (`interface.md`, visibility of system state): Default (Off) tells what
  the key does now without a trip to the Interface page, and a player's change of that option moves every button
  left at Default.
- **The state in words, not on the card** (`accessibility.md`, never on colour alone): the row and the note name the
  button and its choice; the card stays a map of keys, the Grid's point. The note moved right of the card, beside the
  button it talks about, since the sixth row took the room below the card.
- **Space for the keyboard** (`accessibility.md`, every action from one input): the page has no keyboard focus to
  move to a popup, Space is no button's key, and the waiting note names it.
- **Kept in CustomKeys.txt** (`QuickCast` in the ability's section): the choice travels with the player's hotkeys, to
  another machine and to a guest's game, as the keys do ([custom keys](custom-keys.md#where-it-is-read)), and a
  third file was not needed. In [1.29.2](custom-keys.md#measured-in-1292), K still called the Peasant to arms
  with `QuickCast=1` either before or after `Hotkey=K` in `[Amil]`.

## Items and army

The last item of the Race row shows seven commands that no unit's card has: the inventory's six slots, standing as they
do in the game, and the [army key](army-key.md) below them, each with its key in words ("Num 7", "Alt+Q"). Laptops
have no number pad, and 1.29.2 cannot move the item keys
([#2963](https://github.com/saschb2b/open-work-work/issues/2963)).

- **Item keys** (the row that names the kind of units for a race) sets all six at once: *Number pad*, 1.29.2's
  [keys](item-keys.md) and the default, or *Alt+1 to Alt+6*. *My own* is listed only while the slots are on neither.
- A click on a slot or on the army waits for a key: any key of the keyboard, also with Ctrl, Alt or Shift. Esc keeps the
  old one, Backspace takes it away.
- **A key that does something else is named first** ("Alt+3 is used for control group 3") and nothing is saved until the
  same key is pressed again, or the preset picked again. A plain letter counts as used by the command buttons: a
  bound key never reaches the command card. This is stricter than a card's conflict, which only warns, since the page
  does not show the command that would lose its key.
- A command has one key. Its former key does nothing afterwards.

The keys are bindings of the client (`bind ALT+1 "cmd inventory 0"`), kept in the player's `config.cfg`
([player bindings](../../architecture/runtime.md#player-bindings)), not in CustomKeys.txt, which has no entry for them
in 1.29.2 either. So they hold from the next key press, in every layout: Grid leaves them alone, and Alt with a digit
is free beside its letters and the control groups. An item's tip names a key of the player's own, "Boots of Speed
(Alt+Q)", and no default, as in 1.29.2 (`Key_OwnLabel`, `SCR_GetTooltipText`).

Slots 7 to 12 of a [larger inventory](inventory-size.md) are not on the page: few maps have them, and twelve keys
would need a second grid. `bind ALT+7 "cmd inventory 6"` at the console works.

Code: `games/warcraft-3/menu/screens/options_command_keys.c` over `Key_OfCommand` and `Key_Label` (`client/keys.c`).

## The Grid

QWER, ASDF, ZXCV on the card's three rows (`Hotkeys_GridKey`). `Hotkeys_Grid` gives every button of the files in
`hotkeys_files` (Command, Common, the four races' and Neutral's Unit, Ability and Upgrade Func and Strings files:
CustomKeysSample.txt's scope plus the Taverns and shops) the letter of the cell its data names:

- `Buttonpos` gives `Hotkey`, `Unbuttonpos` gives `Unhotkey`, `Researchbuttonpos` gives `Researchhotkey`; a comma
  list of levels keeps its length (`Hotkey=W,W,W`).
- Only buttons whose data has a key: Esc (`512`, every Cancel) and passive buttons are left alone.
- The tooltip's old letter loses its highlight (`Train |cffffcc00F|rootman` becomes `Train Footman`) and each
  tooltip, each level's of a comma list, ends in the new key: `Train Footman (|cffffcc00Q|r)`. 99 of 1.29.2's level
  lists have no quotes (hero abilities such as Blink, upgrades such as Iron Forged Swords); until
  [#3243](https://github.com/saschb2b/open-work-work/issues/3243) only their last level got the key, so levels 1 and 2
  showed none. A Grid file written before keeps those tooltips until Grid is chosen again.
- Campaign buttons keep the data's keys, and the inventory's slots [their own](#items-and-army).

With 1.29.2's TFT data the file is 59 KB (`BZ_USER_TEXT_MAX` is 128 KB) and the game's reader keeps all of its 1728
lines (`CustomKeys.txt: player 0, 1728 keys`, no `ignored` line). The file starts with
`// Open Work Work hotkeys: Grid`, which is how the page knows it wrote it (`Hotkeys_LayoutOf`); a rebind changes the
line to `Custom`.

## A rebind

`Hotkeys_Bind` sets one button's key (every level) and its tooltip, made from the data's tooltip (the file's may
already end in a key), through `Hotkeys_Set`, which replaces the key wherever the section assigns it, else adds it
below the section's header, else appends the section, and keeps every other line and comment of the player's file.
The base of the change:

- Grid or Custom: the current file (Grid's first line becomes `Custom`).
- Classic: the data's keys, so the player's own file, which is off, does not come back with the change.

## The player's own file

Before the page replaces a file it did not write as Grid (Grid chosen, or a rebind under Classic), it copies it to
`CustomKeyBindings/CustomKeys.bak.txt` and the note says so. Choosing Custom with an own file only turns the option
on.

## A unit's cards

`Hotkeys_Card` builds a card from the data as `G_GetCommandButtons` does, in that order: Move, Stop, Hold Position,
Attack and Patrol for a unit that is not a building; the race's Build button for a builder; Hero Abilities for a hero;
`Researches`, `Trains` and `Upgrade` of the profile; the `abilList` and `heroAbilList` of `UnitAbilities.slk`. This is
the order of a type that is the first of its game ([card order](command-card-layout.md#card-order)). An Ancient's Eat
Tree goes last: only the uprooted form has it, and it names the cell of the rooted form's first research. The
build menu holds `Builds`, the learn menu the hero abilities by their research keys; both keep 3,2 for Cancel. Buttons
that share a cell are laid out by `CommandCard_Place` (`games/warcraft-3/common/command_card.h`), the rule the game's
cards use ([command card layout](command-card-layout.md)). The player's file (not under Classic) is asked before the
data for each key and position (`Hotkeys_Value`).

Not covered: a building's own attack commands (a tower's Attack and Stop), which the page does not list; buttons a
map adds.

## Not yet

- The in-game Esc dialog has no Hotkeys page: the file and the bindings are the client's, and the server authors that
  dialog.

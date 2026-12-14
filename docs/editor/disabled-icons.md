# Disabled icons for imported command buttons

Part of the [map editor](../editor.md).

The game draws an unavailable command button (not yet researched, no gold, a cooldown) with its disabled art. It
looks that art up from the icon's path: war3skins.txt's `CommandButtonDisabledArtPath` (retail:
`ReplaceableTextures\CommandButtonsDisabled\`), then `DIS`, then the icon's file name
(`games/warcraft-3/game/hud/hud_commands.c`). An imported `war3mapImported\BTNPaladin.blp` therefore needs
`ReplaceableTextures\CommandButtonsDisabled\DISBTNPaladin.blp`. Without it, the game tints the bright icon and logs
it. World Editor 1.29.2 does not make one, so modders make DISBTN art by hand in an image tool.

## What it does

- **After an import** (Import File, Import Files, a drop) of a `BTN*.blp` whose disabled icon the map lacks, a toast
  offers **Make Disabled Icons** and counts the icons (`OWWSTRING_DISBTN_*`). A folder of several icons gets one toast.
  An offer that goes unanswered is dropped when the toast goes.
- **The button** makes each icon's disabled art and imports it at the path the game reads, as one edit. Undo takes the
  made icons back and keeps the imported ones. The status bar says how many were made and where.
- **No offer** for an icon whose disabled art the map already holds, a name that does not start with `BTN`, a `.tga`, or
  when war3skins.txt has no `CommandButtonDisabledArtPath` (logged once at load).

The offer follows the game-design skill's `interface/guidance-and-feedback.md`: a toast offers the follow-up step
without stopping the work, and Undo takes it back.

## Retail's look, measured

Every BTN and DISBTN pair compared (Footman, Grunt, Peasant, HeroPaladin, Rifleman, Acolyte, ArcaniteArmor,
StormBolt; decoded with `W3_ReadBLP`, fitted by least squares) fits one formula with an RMS error of 4.6 of 255,
about the JPEG noise:

    DIS = ramp(edge) * 0.49 * (0.6 * colour + 0.4 * luma)       luma = 0.299 R + 0.587 G + 0.114 B
    ramp = clamp((pixels from the nearest edge - 2.75) / 7.5, 0, 1)   for a 64-pixel icon

- **The bevel is black.** The outer 3 pixels of retail's DISBTN are 0, and the brightness then ramps up linearly to
  about 10 pixels in.
- **Not fully grey.** 60 percent of the colour stays, so a red banner is still a dark red.
- **Linear.** No gamma: the fit's best exponent is 1.00.
- **JPEG quality 80.** The quantization tables of every BTN and DISBTN measured are IJG quality 80, exactly. The made
  icon is written with `W3_WriteBLPJpeg` at that quality.

An icon of another size scales the edge distances by its side over 64. To measure again, extract pairs with
`mpqtool -data <install> cat ReplaceableTextures\CommandButtons\BTN<name>.blp` (and the `CommandButtonsDisabled`
`DISBTN` file), decode both with `W3_ReadBLP`, and fit per pixel.

## Code

| File | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_import_dis.c`, `ed_import_dis.h` | The offer, the path (`Ed_ImportDisPath`), the look (`Ed_ImportDisImage`), making the icons as one batch |
| `games/warcraft-3/editor/ed_import.c` | `Ed_ImportAdd`: bytes into the map, which tells `Ed_ImportDisNote` of each file that joined |
| `games/warcraft-3/common/w3_blp.c` | `W3_ReadBLP`, `W3_WriteBLPJpeg` |

## Checks

- `editor_disbtn.the_disabled_look_is_retails_measured_one` (`games/warcraft-3/tests/test_editor_disbtn.c`): the
  formula on a known colour at the middle, on the bevel, on the ramp, and at 32 pixels.
- `editor_disbtn.an_imported_btn_icon_is_offered_its_disabled_icon`, both editions with fixture war3skins.txt paths
  no retail file has: a dropped folder with a BTN icon and another picture raises one offer; the button makes the
  DISBTN at the fixture's path, about half as bright; Undo takes it back and keeps the icon; an icon whose DISBTN is
  there raises none.

# Campaign screen ambient sound

Each campaign of `UI\CampaignStrings.txt` (and `UI\CampaignStrings_exp.txt`) names the ambient loop its screen plays:
`AmbientSound="OrcGlueScreenLoop"`, a row of `UI\SoundInfo\AmbienceSounds.slk`. The file's own comment is the spec:
"you can set which ambient sound to play on this screen using the AmbientSound key" (#857).

## The rows 1.29.2 ships

All in `Sound\Ambient\`, flagged `LOOPING`; `Volume` is on the SLK's 0..127 scale.

| AmbienceSounds.slk row | File | Volume |
|---|---|---|
| `TutorialGlueScreenLoop` | `BattleNetWindStereoLoop1.wav` | 120 |
| `HumanGlueScreenLoop` | `HumanGlueScreenLoop1.wav` | 120 |
| `OrcGlueScreenLoop` | `OrcGlueScreenLoop1.wav` | 120 |
| `UndeadGlueScreenLoop` | `UndeadGlueScreenLoop1.wav` | 120 |
| `NightElfGlueScreenLoop` | `NightElfGlueScreenLoop1.wav` | 85 |
| `ExpansionNightElfGlueScreenLoop` | `SentinelsGlueScreen.wav` | 65 |
| `ExpansionUndeadGlueScreenLoop` | `ScourgeGlueScreen.wav` | 90 |
| `ExpansionHumanGlueScreenLoop` | `AllianceGlueScreen.wav` | 90 |
| `ExpansionOrcGlueScreenLoop` | `OrcMAinGlueScreenLoop.wav` | 75 |

## How it plays

| Step | Where | What |
|---|---|---|
| Which campaign | `SinglePlayer_SetView` (`menu/screens/single_player.c`) | The campaign whose scene the screen shows (`campaign_backdrop`): the newest open campaign on the selector, the picked one on its mission list. Any other view plays none |
| Name to file | `UI_PlayAmbient` (`menu/menu_ambient.c`) | The row's `DirectoryBase` and first file, at `Volume` / 127. A name the table lacks stops the loop and warns, so a screen never keeps the one before it |
| The loop | `CL_MenuAmbient`, `CL_MenuAmbientFrame` (`client/cl_sound.c`) | `menu.h` `PlayAmbient`: the client feeds the mixer's loop table (`S_UpdateLoopingSound`, key `CL_MENU_AMBIENT_ENTITY`) every frame, unpositioned on the ambient bus (`s_ambientvolume`) |
| Stops | the same | Leaving the campaign views or the screen (`SinglePlayerMenu_Shutdown`), a load or a world (`CL_MenuActive`), the menu suspended for a game (`CL_SuspendMenu`), and a movie (`CL_MovieActive`), as the music is suspended |

## Custom campaigns in 1.29.2

The [w3f](file-docs/w3n.md) selects the sound independently of the scene. To measure it (#857), open generated
campaigns with the same Human backdrop and different ambient fields. Record the mission screens with
`tools/oww.py retail --audio` and cross-correlate the recording with the local sound files.

| Ambient | Match in the capture |
|---|---|
| 0 | Tutorial wind, `BattleNetWindStereoLoop1.wav` |
| 1 | `HumanGlueScreenLoop1.wav` |
| 2 | `OrcGlueScreenLoop1.wav` |
| 7 | Expansion Undead, `ScourgeGlueScreen.wav` |
| -1 | An imported half-second 1234 Hz tone followed by half a second of silence, repeating every second |

`CustomCampaign_Ambient` uses that zero-based number as the two-digit key under `[AmbientSounds]` in
`UI\WorldEditData.txt`. The last column names the SLK row. At -1 the sound path is relative to the campaign
archive, so the client gets a path like `Campaigns\Example.w3n\Music\Wind.wav`. An empty path stops the loop.
The tone probe established repetition only. Imported files use unit gain on the ambient bus.

Whether retail keeps the loop under a campaign cinematic remains unmeasured. Open Work Work silences it with the music.

## Tests

- `games/warcraft-3/tests/test_menu_custom_campaign_ambient.c` exercises the preset number, the path inside a
  campaign and the missing-row stop through the mission screen.
- `games/warcraft-3/tests/test_menu_campaign_ambient.c` (`tools/oww.py test menu 'menu_campaign_ambient*'`): each
  campaign's row on the selector and its mission list, a missing row and none stop it, leaving the screen stops it.
  Fixture `UI\SoundInfo\AmbienceSounds.slk` and the `AmbientSound` keys of `TestUI\CampaignStrings.txt`.
- `tests/test_sound_menu_ambient.c` (`tools/oww.py test sound`): the client's loop on the ambient bus, kept frame
  after frame, gone under a movie and a load.

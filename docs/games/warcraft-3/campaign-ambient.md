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

## Not measured

- `tools/oww.py retail` records no sound, so retail's loop itself is not compared; the data above is the spec.
- Whether retail keeps the loop under a campaign cinematic; Open Work Work silences it with the music.
- A custom campaign's loop (`war3campaign.w3f`'s `ambient`): World Editor's `[AmbientSounds]` rows of
  `UI\WorldEditData.txt` name the presets (`00` Tutorial to `07` Expansion Undead), but whether the w3f's `1` is row
  `00` or `01` is open, as is `-1`'s imported sound and the w3f's fog ([w3n](file-docs/w3n.md)). A custom campaign
  plays none yet.

## Tests

- `games/warcraft-3/tests/test_menu_campaign_ambient.c` (`tools/oww.py test menu 'menu_campaign_ambient*'`): each
  campaign's row on the selector and its mission list, a missing row and none stop it, leaving the screen stops it.
  Fixture `UI\SoundInfo\AmbienceSounds.slk` and the `AmbientSound` keys of `TestUI\CampaignStrings.txt`.
- `tests/test_sound_menu_ambient.c` (`tools/oww.py test sound`): the client's loop on the ambient bus, kept frame
  after frame, gone under a movie and a load.

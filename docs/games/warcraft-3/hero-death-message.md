# Hero death message

When a Hero dies, Warcraft III 1.29.2 tells its owner and the owner's allies with one line in the game messages:
"Moriune the Mighty the Paladin (level 3) has fallen." The words come from `Units\CommandStrings.txt`. Open Work
Work prints the line from `units/hero_death.c`, called by `unit_begin_decay` (`units/corpse_decay.c`) when the Hero's
Death clip ends and its dissipation starts.

## What 1.29.2 does

Measured with `tools/parity/probes/hero-death-message.j` on Lost Temple. Player 0 is the user, player 1 its ally,
player 2 their enemy. Each phase kills one or more Heroes.

| Case | Line for player 0 |
|---|---|
| Own Hero, by `KillUnit` or by an enemy | yes |
| Ally's Hero, by `KillUnit`, by an enemy or by its own unit | yes |
| Ally's Hero, the alliance set one way only (either way) | no |
| Enemy's Hero, killed by player 0 | no |
| Neutral Hostile Hero, killed by player 0 | no |
| Neutral Hostile, Victim, Extra or Passive Hero, as the map leaves their alliances | no |
| The same four, allied with player 0 both ways by the script | yes |
| Any player's Hero, `ALLIANCE_HELP_RESPONSE` set both ways and nothing else | yes |
| Any player's Hero, one other alliance setting both ways (passive, help request, shared XP, spells, vision, control) | no |

- **Who:** the readers are the owner and every player with `ALLIANCE_HELP_RESPONSE` set both ways between the two,
  the same rule the advisor voice follows. Passive does not count. Neutral Passive is passive with everyone both ways
  and Neutral Victim is passive toward the player, so asking for passive printed Neutral Passive's Heroes
  ([#2916](https://github.com/saschb2b/open-work-work/issues/2916)). A neutral owner has no rule of its own. The last
  four rows come from `tools/parity/probes/hero-death-message-neutral.j`, where a Hero's level names its case.
- **When:** the line comes when the Hero's death time ends, not at the blow. A Paladin's (UnitData `death` 1.5 s)
  came about 1.5 s after it; a Blood Mage's (3.0 s) about 3 s after it. That is the end of the Death clip, where
  Open Work Work starts the Hero's dissipation.
- **Words:** `Herodeath` holds four comma-separated variants, and each reader gets its own race's. Human and Night
  Elf read "%s the %s (level %d) has fallen.", Orc "has been slain." and Undead "has been killed.". The race was
  fixed through a copy of the map with the w3i's fixed player settings on.
- **Values:** the Hero's proper name, in its owner's player colour; the unit's name; the Hero's level.
- **Name spacing:** in a Lost Temple control, print the same Hero's `GetHeroProperName` and the remainder
  of the line with `DisplayTimedTextToPlayer` before `KillUnit`. At 1024×768 the plain name, a name ending
  in `|r` and a colour change before the space all put “the” at the same x. The death notice matched
  the copy with **two** spaces after the name. Keep the extra gap in the notice, away from generic text layout.
- **Where:** in the game messages and in the Message Log (F12).
- `Herodies` ("%s has fallen in battle.") was not shown in any phase.

For [#2173](https://github.com/saschb2b/open-work-work/issues/2173), run
`python3 tools/oww.py parity tools/parity/probes/hero-name-pool.j --record` and compare groups of 15 names.
In two 1.29.2 runs, 45 Paladins alternating between players 0 and 1 shared three consecutive groups.
The first had no suffix, the next used II and the last III. Each contained Granis Darkhammer twice and
13 other names once each. Removing the first Paladin before the seventh creation and killing the second
before the eighth did not restart that cycle. Checking only living Heroes for duplicate strings would
miss both the repeated name and the suffix progression.

`SP_CallSpawn` asks `units/hero_names.c` for a name only when the Hero has none. The old independent
random picks could repeat any entry. Now each unit type draws without replacement across all owners.
`UnitData.nameCount` (`upru`) gives the number of slots. Index into the nonempty `Propernames` (`upro`)
entries modulo their length. Hpal has 14 strings and 15 slots, so the first string appears twice.
With no positive count the engine uses the list length. A single slot keeps its plain name.

On Lost Temple with a custom `war3map.w3u`, two strings and four slots gave two copies of each per
cycle even when the script renamed and removed every Hero. Three strings and two slots gave only
the first two through cycle V. One string and one slot stayed plain for ten creations.
Compare sorted groups, since retail and the engine use different random orders.
The map reset clears the draws. [Saves](save-load.md) keep them separately from each Hero's display name.

`Herodeath` sits under `[Errors]` in the stock file, because its `[AdvisorStrings]` header is commented out. The
line is read through `G_ResolveCommandErrorText`. That function picks the race's variant and lets a map's
`war3mapSkin.txt` `[Errors]` replace the words. The line is filled by hand, never used as a C format string: a
map's line with any conversion other than two `%s`, one `%d` and `%%` prints nothing and is logged.

UnitUI's `hideHeroDeathMsg` (TFT, "Hide Hero Death Message") keeps a Hero type silent. An illusion's end prints
nothing, because `unit_begin_decay` does not treat an illusion as a Hero.

The advisor voice starts at the same death-time boundary as the line. An off-screen Paladin still played the local
warning about 1.5 s after a marked death, even though its positional unit sound was inaudible. The listener's race
skin selects `HeroDiesSound` for their own Hero and `AllyHeroDiesSound` for an eligible ally's Hero. A custom Paladin
whose only change was `uhhd` (`hideHeroDeathMsg`) suppressed both the line and the voice. An ally hears the voice
when `ALLIANCE_HELP_RESPONSE` is set in both directions, as the line does. [Measured controls](https://github.com/saschb2b/open-work-work/issues/2028#issuecomment-7720824121)

Not measured:

- How long the line stays on screen. Open Work Work uses `DisplayTextToPlayer`'s duration
  (`UI_MessageDuration`).
- Whether the advisor voice plays for a neutral owner's Hero that a map allied with the player. Ours stays silent.
- What an exploded Hero (`SetUnitExploded`) prints. 1.29.2 lets it die as any Hero
  ([explosions](corpse-mechanics.md#explosions-and-shadows)), so Open Work Work prints the usual line.

## Commands

```sh
build/bin/maptool -script "$D/Maps/(4)LostTemple.w3m" -data "$D/War3.mpq" -data "$D/War3x.mpq" \
  -j tools/parity/probes/hero-death-message.j -save build/hdm/hdm.w3x
python3 tools/oww.py retail build/hdm/hdm.w3x --do "wait 14; shot r00; wait 0.5; shot r01" --timeout 120
python3 tools/oww.py test wc3-engine 'wc3_hero_death_message.*'
# hero-death-message-neutral.j packs the same way; its first deaths come 6 s after the start
python3 tools/oww.py retail build/hdm/hdn.w3x --do "wait 11; shot a; wait 6; shot b; wait 6; shot c" --timeout 120
```

`$D` is the game folder (`oww.data_dir()`). The Lost Temple copy plays Human. To read another race's words,
change `RACE_PREF_HUMAN` in the probe's `config`, and turn on the w3i's fixed player settings (flag `0x20`) with
player 0's race in its player record.

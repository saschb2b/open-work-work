# What Plays and What Differs

Open Work Work plays Reign of Chaos and The Frozen Throne from the 1.29.2 Legacy data or the original CDs. It is a
rewrite, not a decompilation of Blizzard's executable, so anything nobody has measured against the original can
behave differently. This page lists the differences that are known. Each one was checked against the code on
7 December 2026.

When you find another difference, open an [issue](https://github.com/saschb2b/open-work-work/issues). Name the
campaign and mission or the map, your Warcraft III data version and your Open Work Work version.

## What plays

- Both campaigns, The Founding of Durotar, and the Exodus of the Horde prologue (Tutorial, in the Reign of Chaos
  edition). Not every mission has been played to the end; see [campaign status](#campaign-status).
- Skirmish against computer players, with all four races.
- Custom maps, including maps saved by the Reforged World Editor, played on 1.29.2 data
  ([Reforged maps](reforged-maps.md)).
- LAN games between Linux, Windows and the Steam Deck, with map download in the lobby and
  [rejoin after a crash](../../architecture/network.md#lan-rejoin-protocol-29).
- Single-player save and load, cinematics, music, unit voices and the score screen.

## Differences from 1.29.2

### Computer players

- The AI runs Blizzard's own `.ai` scripts unchanged, so build orders, army size and attack timing are Blizzard's.
  Computers of every race gather, expand to a second gold mine, upgrade their halls and towers, rebuild a lost hall
  and revive their heroes. The engine decides the rest with values nobody has measured against the original: when a
  unit or the whole army retreats, which items heroes pick up or buy and when they use them, when the AI helps an
  ally, where an expansion goes and when a spell is worth casting ([player AI](player-ai.md)).
- How well the AI plays has not been compared with a game of the original. In test games the Night Elf computer
  stops building at 30 food with gold to spare and never plants a second Tree of Life
  ([expansion](player-ai-expansion.md#tests-and-checks)).
- A computer's free first hero comes about two minutes late: Blizzard's script waits until the computer could pay
  the hero's full price, and what the original tells it while the hero is free is not known
  ([what a computer pays for its hero](player-ai-hero-cost.md#open)). A dead hero of low level is revived later than
  it could be for the same reason. Computers never use the Tavern's Awaken.
- A computer hero drinks a healing potion below half its life and a mana potion below a quarter of its mana, uses
  Healing Salve, Clarity Potion and the other regeneration items between fights, reads a Scroll of Healing or of Mana
  when several units around it are hurt, and reads a Scroll of Town Portal when it flees far from home. It uses
  nothing else it carries: no Scroll of Restoration, Protection or Speed, no invulnerability, invisibility or
  anti-magic potion, no Staff of Teleportation, wand, summoning or offensive item. Units other than heroes use no
  items ([heroes use their items](player-ai.md#heroes-use-their-items)).
- Blizzard's scripts never order a spell; the original engine casts for computer players and creeps, and its rules
  are not known. Here their units cast spells on one enemy, area spells when two enemies or one hero are in reach,
  heals on a friend that has lost a quarter of its life, buffs, summons and dispels, and Divine Shield or Wind Walk at
  a quarter of their life; all those thresholds are guesses. They channel Blizzard, Starfall, Tranquility and the
  like to the end, place wards, open a fight with a spell from cast range, and heal the wounded between fights. They
  do not yet cast Big Bad Voodoo, Bladestorm, Stampede, Tornado, Healing Spray, Cannibalize, transforms, toggles such
  as Immolation and Mana Shield, Resurrection, Animate Dead, Ancestral Spirit, Invisibility, Spirit Link, Lightning
  Shield, Unholy Frenzy, Doom or Spell Steal ([spells cast by computer players and creeps](ai-spell-casting.md)).
- When they choose where to cast Blizzard, Rain of Fire, Death and Decay or Flame Strike, computers and creeps count
  only the enemies, so their own units in the area burn too. A channel goes on after its area has emptied, and a
  healer does not walk to a wounded friend out of its cast range ([left out](ai-spell-casting.md#left-out)).

### Movement and combat

- Pathfinding is Open Work Work's own, because Blizzard's router was never recovered from `Game.dll`. Routes, how a
  group spreads out and how units get around tight corners can differ ([pathfinding](pathfinding.md)).
- Units turn to face their target before they attack, at the original's speed, but in steps of a tenth of a second
  where the original uses 0.03 s, so a turn can end up to a tenth of a second later
  ([attack and chase gaps](group-attack-chase-gaps.md#turn-speed)).
- Spells take effect as soon as the caster is in range. The cast point and backswing in the unit data are read but
  not used, and the caster does not turn to its target first, so a spell has no wind-up and the caster can act again
  at once. Attacks do use their timing.
- After Storm Bolt, Thunder Bolt or Firebolt the hero stays in its cast pose until it gets its next order
  ([after the cast](ai-spell-casting.md#after-the-cast)).
- Bladestorm ends when the Blademaster moves; in the original he runs while he spins
  ([left out](ai-spell-casting.md#left-out)).
- Shockwave hurts everything in its path the moment it is cast and stops at the point you clicked instead of running
  its full length. Thunder Clap also hits flying units
  ([area spells](ai-spell-casting.md#an-area-of-enemies-ai_cast_enemy_area)).
- Attack Ground never misses, not even up a cliff ([missed area attacks](attack-damage.md#missed-area-attacks)).
- The only floating combat text is "miss", and it stays where the attacker stood. Critical Strike, Bash, Shadow
  Strike and Mana Burn show no number ([miss text](attack-damage.md#miss-text)).
- When one of your units is hit, your idle units nearby come to help, idle workers included, but your allies' units
  do not; the original's rule for both is not established
  ([call for help](guard-position.md#call-for-help-between-a-players-units)).
- A unit that is chasing its target does not use its autocast spell until its first swing
  ([autocast in an attack](autocast.md#in-an-attack-and-on-attack-move)).

### Abilities and items

- Mirror Image: the real hero always stays in the middle instead of taking a random place among its images
  ([illusions](illusions.md#not-modelled)).
- Strength, Agility and Intelligence set by a map script (`SetHeroStr` and its siblings) or added by the Tinker's
  Robo-Goblin form are lost at the hero's next level-up. Tomes keep theirs.
- Shop Sharing does nothing: allies cannot buy from your Arcane Vault, Voodoo Lounge, Tomb of Relics or Ancient of
  Wonders.
- Ghost (Visible) does nothing. Ghost works.
- Haunted and Entangled Gold Mine income uses Warsmash's formula, which nobody has measured against the original;
  rates may differ slightly.
- On custom maps, Channel ignores its base order ID, "disable other abilities" and art duration options.
- Monster Lure draws the creeps around it once, when it wakes, and leaves sleeping creeps where they are
  ([Monster Lure](neutral-creep-guard.md#monster-lure)).
- The Tornado's Slow Aura and the creeps' Slam slow nobody
  ([movement speed](unit-stat-modifiers.md#which-field-holds-a-movement-speed-bonus)).
- Abolish Magic leaves buffs whose side the data does not give, such as Berserk and Banish
  ([buff sides](dispel-magic.md#buff-sides)).
- Heal and Inner Fire on autocast never pick the caster itself ([autocast](autocast.md#self-in-a-target-list)).
  Necromancers on autocast raise corpses within 600 of themselves, not the 900 their data gives
  ([autocast defaults](autocast.md#on-without-an-auto-cell)).
- Reviving a hero does not check for free food; whether the original does has not been measured
  ([known gaps](food-and-upkeep.md#known-gaps)).
- Cancelling a damaged building under construction returns the same 75% as an undamaged one; the game data turns on
  a penalty for damage, but not its size ([cancel refund rates](building-construction.md#cancel-refund-rates)).

The [ability coverage](architecture/ability-coverage.md) tables give the status of the abilities audited one by one.

### Effects and sound

- Many spells and buffs make no sound. Ability sounds play only where an ability's code asks for them.
- Buffs without their own effect code show no model; Earthquake's slow marker, for example, never appears.
- Effects at a unit's `overhead` point sit at a fixed height instead of the model's own overhead point.
- Spell effects placed on the ground are not team-coloured.
- Immolation shows no burn on the units it damages.

### Lobby and multiplayer

- Only the host sets race, team and colour; guests cannot pick their own.
- There is no observer or referee slot. Advanced Options are shown but cannot be changed: teams stay unlocked and
  the map's visibility is the default.
- Handicap lowers the hit points of the player's units, but item, upgrade and ability bonuses stay whole; whether the
  original scales them too has not been measured.
- The game speed setting has no effect: every game runs at the same speed.
- LAN games cannot be paused or saved. A map's own script can still pause everyone.
- In-game chat goes to every player; there is no chat to allies only.
- Minimap pings are white and last one second; their colour and length have not been compared with the original.

### Not included

- Internet play in 0.3.0 and earlier, which are LAN-only. The release workflow builds the next releases with
  [Epic Online Services](../../architecture/epic-online-services.md) ([internet play](../../releasing.md#internet-play));
  CI does not test it.
- Replays: games cannot be recorded or watched.
- Custom campaigns (`.w3n`).
- `CustomKeys.txt`. Ability hotkeys come from the game data; the shortcut keys (F1 to F12, idle worker) can be
  rebound with `bind` in `config.cfg` ([unit shortcuts](unit-shortcuts.md)).
- Some options: Enhanced Tooltips, custom keyboard shortcuts, and ambient and movement sounds are missing
  ([Gameplay and Sound options](../../gameplay-and-sound-options.md#removed-retail-rows)). In a game, the Video and
  Graphics pages and the sound volumes work; the Gameplay page and the Sound page's checkboxes cannot be changed
  ([in-game Options](../../video-and-graphics-options.md#in-game-options)).
- Retail save games (`.w3z`). Open Work Work has its own save format ([save and load](save-load.md)).
- All of World Editor. Open Work Work's own map editor ships as a preview ([the editor](../../editor.md)). Its
  Trigger Editor shows a map's GUI triggers but cannot change their events, conditions and actions, or the variables
  ([triggers](../../editor/triggers.md#not-yet)); scripts are edited as JASS text. It has no AI or campaign editor.
  Maps made with Blizzard's World Editor play.
- The browser and Android builds inherited from OpenRealm are still in the source but are not part of the releases.

## Campaign status

Nobody has confirmed that every mission can be finished. The automated map audit only checks that a map runs for 60
simulated seconds without an error ([map audit](map-audit.md)). Missions with known open questions:

- Human07: the ending and the computer's assault were fixed but have not been replayed to the end
  ([troubleshooting](human07-troubleshooting.md)).
- NightElfX01: the rescue order was fixed; the villages, the Watcher prisons, the harbour and the victory have not
  been checked end to end ([mission flow](nightelfx01-flow.md)).
- The Founding of Durotar: carrying Rexxar's stash into the next chapter has not been shown to work end to end
  ([Rexxar's stash](rexxar-stash.md)).

# What Plays and What Differs

Open Work Work plays Reign of Chaos and The Frozen Throne from the 1.29.2 Legacy data or the original CDs. It is a
rewrite, not a decompilation of Blizzard's executable, so anything nobody has measured against the original can
behave differently. This page lists the differences that are known. Each one was checked against the code on
2 December 2026.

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
  The engine decides the rest with invented values: when units retreat (below 30% life with an enemy within 800),
  which items heroes pick up or buy, when a hero uses one, and when the AI helps an ally. They are marked
  `BZ_COMPAT_GUESS` in `games/warcraft-3/game/g_bot.c`.
- A computer hero drinks its healing potion below half its life and its mana potion below a quarter of its mana, and
  reads its Scroll of Town Portal when it flees far from home. It uses nothing else it carries: no Healing Salve or
  Clarity Potion, no area scroll, no wand or other offensive item.
- Blizzard's scripts never order a spell; the original engine casts for computer players and creeps, and its rules
  are not known. Here their units cast spells that target one enemy unit (Storm Bolt, Hurl Boulder, Hex, Ensnare,
  Mana Burn and the like) on the unit they are attacking, as soon as mana and cooldown allow, and area spells (War
  Stomp, Thunder Clap, Shockwave, Carrion Swarm, Flame Strike and the like) when two enemies or one hero are in
  reach. While they fight they also heal a friend that has lost a quarter of its life (Holy Light, Death Coil,
  Healing Wave, Rejuvenation), put Anti-magic Shell, Berserk, Roar and Avatar on themselves or a fighting friend,
  summon (Water Elemental, Feral Spirit, Mirror Image, Phoenix and the like) when none of those summons is out,
  dispel where an enemy carries a positive buff or a friend a negative one, and raise Divine Shield or Wind Walk at
  a quarter of their life; all those thresholds are guesses. They channel Blizzard, Rain of Fire, Death and Decay,
  Starfall, Earthquake and the like and hold the channel to its end, channel Tranquility when friends around are
  hurt, place one Healing Ward among the wounded and one Serpent Ward or Stasis Trap at their target, Purge an
  enemy's positive buff, use Finger of Death, Banish and Drain Life on enemies, and open a fight with a spell from
  cast range instead of walking up first. They do not yet cast Big Bad Voodoo, Bladestorm, transforms, toggles such
  as Immolation and Mana Shield, Resurrection, Animate Dead, Cannibalize, Invisibility, Lightning Shield or Unholy
  Frenzy, and heal nobody while they are not fighting
  ([spells cast by computer players and creeps](ai-spell-casting.md)).
- How well the melee AI plays has not been compared with the original. See [player AI](player-ai.md).

### Movement and combat

- Pathfinding is Open Work Work's own, because Blizzard's router was never recovered from `Game.dll`. Routes, how a
  group spreads out and how units get around tight corners can differ ([pathfinding](pathfinding.md)).
- Units turn at the original's speed, but in steps of a tenth of a second where the original uses 0.03 s, so the
  turn a unit makes before it attacks a target behind it can end up to a tenth of a second later than there
  ([attack and chase gaps](group-attack-chase-gaps.md#turn-speed)).
- Spells take effect as soon as the caster is in range. The cast point and backswing in the unit data are read but
  not used, so a spell has no wind-up and the caster can act again at once. Attacks do use their timing.

### Abilities and items

- Mirror Image: the images deal full damage and take normal damage, where the original's data gives them none and
  double, and the real hero always stays in the middle instead of taking a random place among them.
- Strength, Agility and Intelligence set by a map script (`SetHeroStr` and its siblings) or added by the Tinker's
  Robo-Goblin form are lost at the hero's next level-up. Tomes keep theirs.
- Shop Sharing does nothing: allies cannot buy from your Arcane Vault, Voodoo Lounge, Tomb of Relics or Ancient of
  Wonders.
- Ghost (Visible) does nothing. Ghost works.
- Haunted and Entangled Gold Mine income uses Warsmash's formula, which nobody has measured against the original;
  rates may differ slightly.
- On custom maps, Channel ignores its base order ID, "disable other abilities" and art duration options, and Couple
  Instant accepts only the stock Hippogryph rows (`Aco2`, `Aco3`).

The [ability coverage](architecture/ability-coverage.md) table lists every ability with its status.

### Effects and sound

- Many spells and buffs make no sound. Ability sounds play only where an ability's code asks for them.
- Buffs without their own effect code show no model; Earthquake's slow marker, for example, never appears.
- Effects at a unit's `overhead` point sit at a fixed height instead of the model's own overhead point.
- Spell effects placed on the ground are not team-coloured.
- Immolation shows no burn on the units it damages.

### Lobby and multiplayer

- Only the host sets race, team and colour; guests cannot pick their own. Maps with fixed player settings still let
  the host change the race.
- There is no observer or referee slot, and no Advanced Options (Hide Terrain, Map Explored, Always Visible).
- Handicap lowers the hit points of the player's units, but item, upgrade and ability bonuses stay whole; whether the
  original scales them too has not been measured.
- The game speed setting has no effect: every game runs at the same speed.
- LAN games cannot be paused or saved. A map's own script can still pause everyone.
- In-game chat goes to every player; there is no chat to allies only.
- Minimap pings are white and last one second; their colour and length have not been compared with the original.

### Not included

- Internet play. The releases are LAN-only. An [Epic Online Services](../../architecture/epic-online-services.md)
  build exists in the source (`EOS=1`), but it is not released and CI does not test it.
- Replays: games cannot be recorded or watched.
- Custom campaigns (`.w3n`).
- `CustomKeys.txt`. Ability hotkeys come from the game data; the shortcut keys (F1 to F12, idle worker) can be
  rebound with `bind` in `config.cfg` ([unit shortcuts](unit-shortcuts.md)).
- Some options: scroll speed and tooltips are missing, and in a game only the Sound page of Options works.
- Retail save games (`.w3z`). Open Work Work has its own save format ([save and load](save-load.md)).
- All of World Editor. Open Work Work's own map editor ships as a preview ([the editor](../../editor.md)); it edits
  a map's triggers only as JASS text and has no AI or campaign editor. Maps made with Blizzard's World Editor play.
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

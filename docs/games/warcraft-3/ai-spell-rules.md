# When a computer's units and creeps cast in a fight

What makes a computer's unit or a creep throw a spell at an enemy, and at which one (#3255, #2345, #1247, #584). The rules were
read in the program of 1.29.2 and checked in the game with three probes. Code: `skills/s_ai_notice.c` (when a spell is
asked), `skills/s_ai_spell_rules.c` (what it asks), `units/creep_camp.c` (whom a creep tells). Tests: `wc3_ai_notice.*`,
`wc3_creep_opener.*`, `wc3_creep_camp.*`.

Heals, blessings, wards, dispels, corpses, forms and what else a unit casts in its turns are in
[spells cast by computer players and creeps](ai-spell-casting.md). Items follow the same moments with
[rules of their own](ai-item-rules.md). What was measured of creeps alone is in
[the spells creeps open a fight with](creep-opening-spells.md).

## When a spell is asked

1.29.2 gives these spells no turns. Each waits for its own moments:

| Moment | What it is |
|---|---|
| notice | An enemy strikes the caster, or a friend whose call for help reaches the caster, or its captain or its camp goes at him. The rule gets the enemy and the friend in need |
| hit | The caster is about to lose life to an enemy, by the last blow too |
| arrival | Every 0.5 s since the caster was made: an enemy who was out of reach at the last look and is in reach now. The first look finds all who are there |
| scan | Every 2 s since the caster was made |

- A call reaches 900 far for a computer's unit and 600 for a creep, each at most every 0.5 s. When a creep is struck, every
  mate of its camp calls too. A caller hears itself, so it is then the friend in need as well as the caster.
- A spell goes only while its caster is free: under no order, an attack or its captain's walk, not paused and no illusion.
  A spell that a unit casts round itself ends with the cast. The fight goes on and the next spell is asked at the next blow.
- Spells that wait for the hit come first. Among the others the newest ability is asked first, and the first order ends
  the asking. The unit's items are asked before its spells.
- The caster needs no enemy in range. It walks up to him.
- A computer gives one order at a target a second, an Easy one every three. An Insane one gives as many as it likes, but
  never two at one enemy in the same instant. All creeps of a map
  [share one second](creep-opening-spells.md#one-spell-a-second). Spells without a target and War Club are not held up.
- No AI script has to run. Every unit of a slot that a computer plays is asked, on a map whose triggers lead it too.

## What each spell asks

A star marks spells that never go at a neutral player's unit. *Pressed* means that the caster itself is struck and has under
400 life. An illusion is no Hero here. A spell is known by its class (the `code` column of `AbilityData.slk`), so a map's
own Storm Bolt follows the same rule with its own numbers.

### At one enemy

| Spell | Moment | Goes at |
|---|---|---|
| Storm Bolt, Hurl Boulder, Firebolt, Frost Bolt | notice | a Hero. Others only when the caster itself is struck: with 50 to 150 life more than the bolt takes, or pressed with at least 60% of it |
| Hex* | notice, arrival at range + 50 | no Hero, over 450 life |
| Banish* | notice | no Hero, over 450 life |
| Polymorph* | notice, arrival at range + 50 | 100 mana, or over 450 life while the caster's mana is full |
| Cyclone* | notice, arrival at range + 100 | no Hero, over 400 life |
| Cripple* | notice | 14 damage a second with the first weapon. A Hero up to 100 life, others over 50 |
| Ensnare | notice | a flyer, over 700 life with a weapon up to 200, or up to 200 life and striking nobody. A Hero only under 300 life |
| Ensnare of a creep that fights | arrival at range + 200 | anyone |
| Entangling Roots | notice | a Hero, who has half to all of the life they take, or whoever strikes a caster at 200 life or a third |
| Sleep | notice | a Hero from 100 life, others from 200, for a friend's sake from 450. Two more who fight than who sleep within 1000 |
| Purge* | notice | a summoned unit with at least 60% of what it takes. Others without a curse whose weapon stays under 200 |
| Drunken Haze*, Silence* | notice, arrival at range + 50 | no Hero, 75 mana, 100 life |
| Mana Burn* | notice, scan, both in range | a Hero with 50 mana, others with all it burns. The scan takes a Hero first, then who has most |
| Siphon Mana | notice | as much mana as it takes, while the caster misses it |
| Life Drain | notice | half to all of the life it takes, or more while the caster misses all of that |
| Doom* | notice | 400 life when whole and at most five seconds of Doom left, with three ground enemies within 800. Pressed: anyone |
| Acid Bomb, Soul Burn | notice | a Hero within range + 100 who has the life they take and at most 2000 more |
| Shadow Strike | notice | the same Hero. Others within range + 200 with 200 to 400 life more than it takes |
| Charm, Transmute | notice | 400 and 600 life, no Militia. Pressed: anyone |
| Control Magic, Devour* | notice | whom the target list takes |
| War Club | notice | neither light nor Hero armor. The unit goes to the nearest tree within 800 |

### At a crowd

Enemies that nothing can hurt and Ancients do not count. Fighters are enemies with a weapon who are no workers, an armed
building among them.

| Spell | Moment | Wants |
|---|---|---|
| Chain Lightning | notice | three enemies within its jump, four from level 2 on, never more than it strikes. He has the life of one bolt. A Hero, or pressed: one |
| Forked Lightning | notice | as many as it strikes, along its way. A Hero, or pressed: one |
| Frost Nova | notice | a Hero, or three fighters more than buildings round one with its damage in life. Pressed: one |
| Shockwave, Impale, Cluster Rockets | notice | three ground enemies round him. Pressed: two |
| Carrion Swarm, Breath of Fire | notice | three enemies along their way. Pressed: two |
| Flame Strike | notice | two enemies more who stand than who move, and at most half as many friends |
| Blizzard, Rain of Fire | arrival at range | the same |
| both Infernos* | notice, arrival at range | two ground enemies more than there are who move |
| Monsoon* | notice | five enemies more than there are who move |
| Death and Decay* | arrival at range | a building with a weapon |
| Cloud* | notice, arrival at range + 50 | a building that shoots, and two of the caster's side within 500 |
| War Stomp, Thunder Clap | notice | three ground enemies more than buildings, and fewer friends and buildings than fighters |
| Howl of Terror* | notice | three ground enemies more than buildings. Pressed: always |
| Fan of Knives | notice | three enemies, or a Hero it kills. Pressed: one |
| Locust Swarm* | notice | eight fighters, two at up to 400 life |
| Starfall*, Stampede* | notice | five enemies |
| Taunt | notice of a friend | 300 life of its own and an enemy near. The attacker is no building |
| Roar | notice | three of the side with the caster itself, against one with 200 life, one time in ten |

### For the caster

| Spell | Moment | Wants |
|---|---|---|
| Divine Shield | hit | a weapon's blow |
| Avatar | hit | at most half its life, in a fight of its own |
| Metamorphosis | hit | less than half its life |
| Wind Walk | hit | less than a third of its life or under 200, and an enemy who does not see through it |
| Mirror Image | hit | full mana or at most half its life. Else three fighters within 500 of the enemy and no image left |
| Bladestorm | hit | a ground enemy within the reach of its weapon, at 400 life or less four of them |
| Feral Spirit, Spirit Beast, Misha | hit | an enemy who does not fly |
| the same | notice | two ground enemies within 500 of the one in need, and no more friends than enemies |
| Water Elemental, Lava Spawn, Bear, Quilbeast, Hawk | notice | three enemies within 500 of the one in need, or at most half its life |
| Phoenix | notice | none out |

Bladestorm reads the wrong way round, but that is what 1.29.2 does: a Blademaster with 1000 life storms at one Footman and
with 390 life not even at three.

## Where the program says more than the game does

Counting a crowd starts a timer of half a second on the spell, and a spell whose timer runs is refused. War Stomp, Thunder Clap
and the summons each have a second rule for the hit, but the notice counts first at the same blow. So the second rule is never
reached: beside two Footmen a caster with 300 life neither stomped nor clapped, and a healthy Archmage struck by one Footman
called no Elemental. Ours leaves the second rules out.

The timer also keeps such a spell from being asked twice in half a second. Ours asks it again at the next blow, which can only
matter when an enemy has come or gone in between.

## How the engine does it

- `attack_hit_early` asks `S_AIHit` before the damage: the hit, then the notice.
- `G_BotTold` asks the items, then `S_AITold`. `G_UnitCallForHelp` uses it for each computer's unit that hears a call and
  `G_BotCaptainStrike` for each member of a captain that goes at an enemy.
- `creep_call` (`units/creep_camp.c`) asks `S_AITold` for each creep that hears one.
- `S_AIWatchTick`, once a frame, runs the arrivals and scans. The places of half a second ago are those the items keep.
- `notice_type_asks` remembers per unit type whether any of its abilities waits for a moment, since a blow asks everybody
  near it.
- `S_AISpellWaits` tells the turns of `s_ai_cast.c` to leave these spells alone.

Nothing of this is saved but `bot_t.aim_next` and `edict_t.call_time`, which were there before.

Before, all these spells had turns between two of the caster's own blows, went only in range and at whomever the caster was
fighting. So a Shaman hexed every Footman, a Raider let a fleeing Hero go, and a creep that the program does not let cast
at all in such a fight crippled a Footman with 420 life.

## Measured

Each probe gives each rule a room of its own on a flat map, a few rooms in each round because of the one order a second.

```
tools/oww.py parity ai-spell-rules --ensure --timeout 600 --stock MAP
tools/oww.py parity ai-spell-crowds --ensure --timeout 600 --stock MAP
tools/oww.py parity ai-spell-crowds-creeps --ensure --timeout 600 --stock MAP
```

`MAP` is the map of [the item rules](ai-item-rules.md#measured), here without any AI script. `ai-spell-rules.j` plays every
room twice, for a computer and for Neutral Hostile. The crowd rooms need two probes, since 1.29.2 ends itself with both
sides in one game. Computer and creeps answered alike in every crowd room.

141 of the 144 rooms of `ai-spell-rules` have the same answer in both engines, and all 100 crowd rooms cast or do not cast
alike. The casts come 0.1 s apart in the middle, and up to 1.6 s where two rooms of a round share the second and the other
one goes first. Before, 39 and 41 of the 101 rows of the two crowd probes agreed. What differs:

| Room | 1.29.2 | Ours |
|---|---|---|
| a computer's Cyclone at a Footman of 420 life | none: a blow has brought him under 400 before the look at 1.0 s | cast at 1.0 s, before that blow |
| a computer's Forked Lightning at three | none in that round, cast in a round of its own | cast |
| a creep's Ensnare with a Footman beside it and a Knight 600 away from the start | at the Knight | at the Footman |
| Impale and Breath of Fire at three | ordered at the unit | ordered at its place |

Research counts for the caster: without it 1.29.2 cast no Cripple, Polymorph, Ensnare or Cyclone in the first runs.

## Not built

Read in the program of 1.29.2, with the address of each rule. None is measured.

- **At an enemy:** Aerial Shackles (0xcae390), Finger of Death (0xbb8e90), Possession (0xcb0f10), Web and Kaboom in their own
  rules, Unstable Concoction, Devour Magic, Earthquake (0xcb1c60) and Volcano (0xbb9350). Those that ours casts at all have
  [turns](ai-spell-casting.md).
- **Bounds of a rule above:** Breath of Fire waits until Drunken Haze is on him (0xc77fa0) and keeps the mana for another spell.
  Avatar pays with a mana item (0xba9d40).
- **For a friend:** Frost Armor (0xcb0aa0), Spirit Link, Anti-magic Shell, Unholy Frenzy, Invisibility, Absorb Mana, Holy Light
  (0xcae120), Death Coil (0xcb0890), Healing Ward, Stasis Trap, Serpent Ward, Healing Spray and Rejuvenation (0xcb3680) have
  notices too. Ours casts them in turns.
- **For the caster:** Big Bad Voodoo, Mana Flare, Force of Nature, Corporeal Form, Berserk, Chemical Rage, Blink, Mana Shield,
  Immolation, Detonate, Death Pact and Spirit of Vengeance (0xcb5c70).
- **A channel that ends early:** a Blizzard or Rain of Fire ends after three waves with no fewer friends than enemies
  (0xcaeaf0), Death and Decay after three beats without a worthy target (0xcb1500).
- **A Hero who learns a spell that looks out** in the middle of a fight counts all who are near as new in 1.29.2, since its look
  starts with the ability. Ours counts from the Hero's creation.

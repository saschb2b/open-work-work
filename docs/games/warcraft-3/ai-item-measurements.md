# Measured item uses of a computer

Runs of 1.29.2 made for #580 and #1651 to #1654, before [the rules](ai-item-rules.md) were read in the program. The rules
explain them, and these runs hold the numbers. Healing potions and salves have [their own page](ai-hero-potion-hit.md).

`Scripts\common.ai` declares no native that uses an item, and no race or campaign script calls one. The scripts only make
Heroes own items: `StandardAI` calls `SetHeroesBuyItems(not isNewbie)` and `SetHeroesTakeItems(true)`, and `common.ai` keeps
`gold_buffer = 0 // usually for potion money`.

## A Hero with six items

`tools/parity/probes/ai-hero-items.j` gives a Human computer's first Hero (a Paladin on `(2)PlunderIsle.w3m`) six items,
then a quiet spell at half its life, a fight with four Ogre Warriors and a flight at 15%. Runs E and F put four Ogres beside
it at 20% of its life three times. Six runs:

| Item | When 1.29.2 used it |
|---|---|
| Scroll of the Beast, Scroll of Protection, Scroll of Speed | 0.4 s, 2.4 s and 0.9 s after a fight began, at full life; Speed also at 20% when ambushed |
| Wand of the Wind | 0.2 s into the fight, then 1 s and 7 s later: all three charges |
| Wand of Lightning Shield | 9 s into the fight; its second charge never |
| Healing Wards | quiet at 55% of its life, in the fight at 81% and 52% |
| Potion of Invisibility | at 20% with an enemy at it; with Healing and Speed in the same frame |
| Potion of Invulnerability | at 14% and 15% with an enemy at it, never while invisible |
| Staff of Teleportation | at 18%, attacked, far from home; not while it had the two potions |
| Potion of Healing, of Greater Healing | at 20% and 35% in a fight; kept at 50% quiet and through 25 s at 15% with nothing near |
| Scroll of Healing, Scroll of Regeneration | at 57% and 53%, walking with its army to creep camps |
| Scroll of Restoration | in the fight at 77% life and 14% mana |
| Scroll of Town Portal | never: kept through six flights, one invulnerable 1640 from its hall with a ready Staff |
| Anti-magic Potion, Potion of Speed, Wand of Negation, Wand of Illusion, Staff of Sanctuary | never |

The use events log the Hero's life after an instant item: the Potion of Healing's 128 became 378. The enemies these runs
counted were Player 1's only, so "quiet" may have been beside creeps.

## Restore items

`tools/parity/probes/ai-hero-restore-items.j` (two runs) makes Mountain Kings (700 life, 225 mana), Archmages (450, 285) and
Paladins (650, 255) for the Human computer, each with one item. It sets their life or mana lower every 4 s until the item is
used. "Fight" is a Peasant with 20000 life at the Hero, "quiet" no enemy within 800. Each used item went 1.5 to 1.7 s into its
step.

| Item, its amount | Used | Kept |
|---|---|---|
| Potion of Healing, 250 | fight: Mountain King 60%, Archmage 40% (missing 280, 270) | fight: 65%, 45% (245, 248); quiet: 15% for 70 s |
| Potion of Greater Healing, 500 | fight: Mountain King 25% (missing 525) | fight: 30% (490) |
| Potion of Restoration, 500 and 200 mana | fight: Mountain King 87.5 life, Archmage 90 | fight: 105 and 101 life |
| Scroll of Healing, 150 in 600 | fight, alone: 75% (missing 175) | fight: 80% (140); quiet, alone or with three Footmen as hurt: 10% |
| Healing Salve, 400 over 45 s | quiet: 95%, again when it ran out | an Archmage attacking, 99% to 85% |
| Clarity Potion, 200 mana over 45 s | quiet: Mountain King 10% mana (missing 203); an Archmage attacking, 25% (214) | 15% (191), 30% (200 less 0.5) |
| Scroll of Regeneration, 225 in 600 | quiet, with three Footmen as hurt: 45% (each Footman of 420 missing 231) | 50% (Footmen missing 210); alone: 10% |
| Potion of Mana 150, Potion of Greater Mana 300, Scroll of Mana 100 in 600 | never | 5% mana, fight and quiet; a Paladin with Holy Light and a wounded Footman too |
| Scroll of Restoration, 300 and 150 mana | never | alone: 10% life, 5% mana, fight and quiet |
| Healing Wards | a fight with three Footmen as hurt: 15% | alone: 10%; quiet with the Footmen: 10% |

Not settled: why the measured Paladins of run D drank a Potion of Greater Mana (at 28% life) and read Scroll of Restoration
beside an army. A [heal to pay](#mana-items-pay-a-heal) would explain it.

## Escape potions

In #1651's TFT probe, Paladins at 120 life kept Invisibility beside a paused Footman until its first hit. A hostile
`UnitDamageTarget` from across the map also spent it. Varying maximum life from 600 to 1200, 1.29.2 spent at a third minus 0.1
and kept at a third plus 0.1. At exactly 200/600, 250/750 and 350/1050 it kept the potion, but at 300/900 and 400/1200 it
spent it. A Peasant with `AInv` used it at 265/800 and kept it at 268.

On a scripted hit at 99, 100 and 101 life out of 800, 1.29.2 blocked the first two hits only with a Potion of
Invulnerability. At 600 and 1200 maximum life it also blocked 100 and took 101. A paused Footman 200 away prompted no use for
3.3 seconds. A distant hostile `UnitDamageTarget` with attack false spent the potion at 100, left the slot empty and
delivered zero damage to the target callback. The first Footman weapon hit at 95 plus passive recovery also dealt zero.
Restoration went at 99 and stayed at 100.

## Scroll of Speed and the scrolls of a fight

For #1652 each carrier got one scroll and its speed was set by `SetUnitMoveSpeed`. Against a Footman at 270, a Paladin at 269
spent it and one at 270 kept it. Carrier and attacker pairs 250/200 and 265/265 kept it, 290/350 spent it. Archmages at 260/270
and Peasants at 190/270 spent it too. Both a scripted hit and an attack order gave those results.

Protection, Beast and Lightning Shield stayed through the first hit against a lone Footman. With three hostile Footmen
ordered to attack at 0.800 s and three friendly Footmen beside each carrier, Beast went before the first damage callbacks at
1.400 s (Paladin) and 1.460 s (Peasant). Carriers without friends kept Beast through 14.400 s. With three paused
enemies and scripted damage, Beast and Protection stayed for zero through four full-life friends.

## Town Portal and Staff

`SetHeroesFlee` has a Hero with little life [run from a hit](ai-unit-flee.md) (`G_BotFleeHit`) with its Scroll of Town Portal
in its pack, as 1.29.2's kept it in all six runs above. The walk order breaks no teleport already begun
(`G_BotReadingPortal`: a channel of Mass Teleport's procedure, the Staff's included).

**In quiet** (#1653). Place a Hall at the computer start and give separated Paladins at 90 to 240 of 800 life one Staff or Town
Portal each. With and without `SetHeroesFlee(true)`, they kept both items for four seconds beside a paused Footman 130 away
and eight more after it attacked. In a second run with a hostile Shade 220 away, Paladins and Peasants with `AInv`
kept Town Portal in quiet and under attack, and Sentry Wards kept both charges. The [Gem is passive](inventory-and-items.md).
Dust and the Wand of Illusion stayed through 12.3 s beside Footmen.

**The Staff on a hit** (#1651, #1653, `ai/g_bot_teleport.c`). On TFT Echo Isles, seat a computer and put its Hall at its
start. Its script calls `InitAI`, `SetMeleeAI`, enables Hero flight, buying and pickup, then `CreateCaptains`. Give separated
full-life Paladins one `stel` each. At 3.4 s set life to 305 through 296 in descending order and immediately call
`UnitDamageTarget` from distant paused hostile Footmen (0.1 damage, attack false). At 600, 900 and 1200 maximum life the 300
carrier started the first Hall channel at 3.51 s and finished at 6.51 s. At 405 through 396 of 1200 none did. A 25-damage run
that crossed the boundary from 301 started channels at 300 and 299, with only the latter completing.

With one Paladin at 300/600, set its position 300, 1024, 3000 or 5000 east of the Hall before the 25-damage hit. In each run
`EVENT_PLAYER_UNIT_SPELL_CHANNEL` named the Hall at 3.48 s and `EVENT_PLAYER_UNIT_USE_ITEM` fired at 6.48 s. The hit orders the
Staff through `G_BotTeleportHit` and leaves the three-second channel alone. Ours reports the item use at channel start.
Test `bot_staff_hit.inc`.

**Town defense** (#1653). The script called `StopGathering()` then `CreateCaptains()` and slept. Give a Paladin 1200/1200 life
and one `stwp`, 3000 east of the Hall. A distant hostile Footman's scripted hit on the Hall at 3.4 s started a channel at 3.48 s
and consumed the scroll at 8.48 s. Hitting the Paladin 300 from the Hall also worked at full life. Hitting it 3000 away at 300
or 301 life left the scroll in its pack. The five-second cast protects against subsequent hits.

Move a friendly Footman toward the Hall one unit per hit, with 0.6 s between hits. East of the Hall, 1077 kept the scroll and
1076 started the channel. South of it, both items gave the same edge. In the south runs ours started both channels on the
5.2 s hit, 1.29.2 at 5.34 s. The engine checks distance from the hit unit to the town's Hall for a computer whose
script has called `CreateCaptains`. Tests use `bot_portal_hit.inc` and `bot_staff_defend.inc`. Other Hall sizes, multiple
ready carriers and the choice between two teleport items have not been isolated.

At 300/1200 life and 3000 from the Hall, `StopGathering` and `CreateCaptains` alone kept the Staff. Adding only
`SetHeroesFlee(true)` started the channel at 3.48 s. The flight setting alone left the Hero idle. The engine asks for both
paths whether `CreateCaptains` ran (`botThreat_t.captains`). An explicit walk order alone did not reproduce the escape.
Neither did `SetHeroesFlee(true)` with a bare `SetCaptainHome(3, -5184., 2944.)` and no captain creation.

## Mana items pay a heal

Four runs of `tools/parity/probes/ai-hero-restoration.j` (#580; Plunder Isle, Player 2 a Human computer). Paladins with 1000
life and 155 mana each carried one item, beside a Knight held at 700 of 1000. The computer learns Holy Light even for a Paladin
a script makes.

| Situation | Item |
|---|---|
| 5 mana, an enemy Footman hitting the Knight (the Paladin hit too, or not) | Scroll of Restoration, Potion of Mana, Potion of Greater Mana, Scroll of Mana, Mana Stone, Potion of Restoration: each used with the Paladin's order already `holybolt`; Holy Light on the Knight 0.54 to 0.6 s later |
| the same, Clarity Potion | kept; nobody lit |
| 70 mana (Holy Light costs 65), the Knight hit | lit at once; Scroll of Restoration kept |
| 5 mana, nobody near hit but the Paladin at full life; or the Paladin alone | kept; nobody lit |

A heal of `ai_cast_heal_if` (Holy Light, Healing Wave, Death Coil, Rejuvenation; only Holy Light measured) is tried in a fight
when only its mana is short (`ai_cast_short`, `skills/s_ai_cast.c`). It is cast only on the friend an enemy hit last, after the
first carried item of `ai_mana_items` whose one use covers what is missing (`ai_cast_pay`). Those are the classes `AIma`
(DataA), `AImr` (DataA), `AIra` and `AIre` (DataB), the six items measured above. The item goes through `G_OrderUseItem`. Test
`t_ai_cast_mana_item.c`.

Every "kept" of the other sections (lone Heroes, a mana potion with an idle wounded Footman) had no heal to pay. Run 2 also
showed the computer's Paladin, with 70 mana, leaving a Knight nobody was hitting unlit for 45 s: a computer's caster heals a
friend nobody hit only at full mana ([who gets the heal](ai-spell-casting.md#who-gets-the-heal), #1548).

## Healing Wards

**A lone Hero** (#580; three runs on a two-player map, not committed). Player 2 is a Human computer under `StartMeleeAI
human.ai` with a Town Hall and three Peasants. One Paladin at a time has 1000 life, 155 mana and one item. Its life is held each
second at a level or falls under enemy Footmen of 20000 life. 41 scenes of 14 to 70 s:

| Situation | Healing Wards | Scroll of Restoration (5 mana) |
|---|---|---|
| held, a Footman at it | 780, 600, 500 and 300: placed 3, 9, 3 and 12 s in; 800 and 700 (twice): kept 14 s | 400, 700: kept |
| falling under one Footman | at 775, 776 and 588 (it crossed 776 without one in the last run) | kept to 748 |
| falling under three or six Footmen | not at 672 in 12 s | kept to 295, 159 and 95 |
| held, a Peasant at it | 800, 700: kept | 700: kept |
| quiet | 800, 700, 500: kept, also with three of its Footmen at 200 of 420 beside it | 850, 700, 400; full mana: kept |
| full life in a fight, three of its Footmen at 200 beside it | kept | full life and mana, five Footmen at 120: kept |
| fifteen more of its Heroes far away, 700 of 1000 and 5 mana | 800: kept | 700, 400, quiet and in a fight: kept |

**Timing** (#580; `hwd1.j` to `hwd4.j` on a two-player map, not committed, three identical runs). Eight Paladins of 1000 life
with the item and no skill points were each made a Footman of 20000 life at its fight's start, 5 + 1.3 *i* s in. Life was held
each second at 300, 500, 700 and 780, twice each. All 24 uses fell on whole multiples of 3 s, as all items had come into
their packs at the start. No use while the Hero's order was a move. None while a live ward of the player stood within its 500
reach (Paladin 5 held at 12 s beside Paladin 1's ward of that same point, 457 away), nor while the Hero had the ward's Boar,
which lingered 2.8 to 4.1 s after leaving reach and about 2 s after the ward died. A Hero that stood still placed the next 33 s
after the last: the 30 s ward, its last Boar instance (4 s, renewed every 2 s on the ward's
[check grid](regeneration-auras.md#check-grid)), the next point.

Ours matches 22 of the 24 uses and every point held back. The two it misses: Paladin 1 of hwd1 placed wards at 18 s and 33 s
while its Boar still ran out of reach (`/* TODO: */` in `g_bot_item_rules.c`). In a control for #1651, Paladins at 200, 340, 620
and 760 of 1000 life against one Footman each were moved 900 units at 17.500 s. All four placed at 3.300 s, had Boar at 18.300 s
and placed again at 24.300 s without Boar. Leaving reach alone did not reproduce the two exceptions. Test
`t_bot_ward_timing.c`.

## Summoning and offensive items

**A fight with nine items** (#580; Plunder Isle, a computer Paladin of 1200 life beside its start). Quiet, 20 s at 40% life:
nothing used. A fight at full life with three Footmen of 3000 life: the Inferno Stone 0.1 s in, on the fight, then the Wand of
the Wind's three charges at 1.1, 2.8 and 5.7 s; his life never fell under 99% and the Red Drake Egg, Wand of Negation, Healing
Wards and Scroll of Restoration stayed for 50 s. A fight from 70% with four Footmen: the Demonic Figurine at 34% (18.4 s in),
Healing Wards at 28% and again at 24% (22.0 s, 37.0 s), the Spiked Collar at 25% (39.3 s), the Red Drake Egg at 38% (59.5 s);
the Scroll of Restoration, the Book of the Dead and the third ward never in 60 s.

**Figurines and Book of the Dead** (#580). Each Paladin had one item and one to four hostile Footmen, Peasants or Knights beside
it, at 100%, 60% and 20% life. Against three or four the Book went at full life within 0.6 s. Against one or two it stayed
throughout. The three other items also went at full life against four and stayed against one even down to 10%. With Priests within
250 of the Paladin: against three Footmen the Figurine went with two Priests and stayed with three, against four it went with
three and stayed with four, against five it went with four and stayed with five.

With two Footmen beside the Paladin and a third enemy paused farther out, the last distances that counted were 516, 531 and 532
for Peasants, Footmen and Knights (#1651): 500 and the unit's own collision. A Peasant carrying the Book also spent at 516 and
kept at 517. With three nearby Footmen, reversing the pickup of a Book and an Egg reversed the first use: the newer item
always went. The spacing between uses follows `ItemData.cooldownID` (all four share `AIfs`, 20 seconds). The summons live longer
and still count as friends. Test `wc3_bot_items_summon.*`.

# Stock Items With A Spell Of Their Own

What four stock items do in 1.29.2 that had no ability here or another one, and three uses it takes or refuses
([#3063](https://github.com/saschb2b/open-work-work/issues/3063),
[#3064](https://github.com/saschb2b/open-work-work/issues/3064)). The four are in `skills/s_stock_items.c`. Which items ask for
a target at the click is in [what a carried item aims at](item-aims.md), what a script hears of a use in
[using an item from a script](script-item-use.md#an-item-used-on-a-unit-or-at-a-point).

## Wand of Mana Stealing

`woms`, ability `Aste`. It moves 50 mana (`DataA`) from its target to its user at once. Its range of 650 counts from both
collision circles, and a Hero further away walks there.

| Target | What happens |
| --- | --- |
| an own, an enemy's, a creep or a Neutral Passive Priest, a Hero, an own Moon Well | 50 mana move |
| a Priest with 30 mana | 30 move |
| a Priest with none left | the charge is spent for nothing |
| any, and the user has room for 20 or none | the target loses 50, what does not fit is lost |
| a unit without a mana pool, a Spell Breaker, an invulnerable enemy, the user | refused |

## Amulet of Recall

`amrc`, ability `AIrt`. It brings the user's own units around a point to the user.

- **Who comes:** own ground and air units and Heroes whose circle reaches within 700 (`Area`) of the point, also
  invulnerable and paused ones. A footman 740 away stayed, one 720 away came.
- **Who stays:** buildings, wards, enemies and allies. The list also says `nonancient`. That an Ancient on its feet stays
  is read from it, not measured.
- **How many:** 12 (`DataA`). Of fourteen the two farthest from the point stayed.
- **Where to:** each to the next free spot beside the Hero (`DataB`, clustering). Without clustering they keep their places
  around the point here, which is the field's name and not measured.
- **In which order:** up to twelve units in the order [an area is gone through](group-member-order.md#which-unit-a-query-meets-first),
  more than that by their distance from the point (`recall_collect`). It decides who gets which spot.
- **Their fights end.** A unit that fought at the point stands beside the Hero.
- With nobody there the order is refused, and the Amulet stays. The Hero turns to the point first.

## Ancestral Staff

`axas`, ability `AIsh`. Two Troll Berserkers (`UnitID`, `DataB`) stand 200 (`Area`) ahead of the Hero for 60 s and face as it does, as
[Feral Spirit's wolves](ability-and-item-effects.md) do. Each is a summoned unit with the buff `BIsh`, costs its food of 2
and raises its summon events before the next is made. The staff has no charges and shares Feral Spirit's cooldown
(`AOsf`).

## Wand of Neutralization

`wneu`, ability `AIdc`. **It takes the harmful spells from a friend and the good ones from an enemy.** The target must have one, or the use is
refused with the text `Neednegativebuff` or `Needpositivebuff`. Which [side a buff has](dispel-magic.md#buff-sides) is the
rule Abolish Magic goes by.

- One missile flies at 900 a second to the target and on to the next unit, eight in all (`DataC`). Eight Footmen 150
  apart lost their spell within 1.1 s.
- The next one is the nearest unit of the same side that has something to lose, at most 400 (`Area`) away, centre to
  centre: 350 was reached and 420 was not. Units of the other side and those with nothing to lose are passed over.
- On the Hero itself it works at once.

`neutralize_hit` flies on with what is left of a frame's way, so the pace does not depend on the frames. `DataA` (mana
lost) and `DataB` (damage to an enemy's summons) are 0 in the stock row, serve maps and are not measured.

Here it dispelled every spell of a friend, the good ones too, and took eight units at the moment of the cast.

## Uses taken and refused

| Item | 1.29.2 | Here before |
| --- | --- | --- |
| Stuffed Penguin (`stpg`, `AIpz`) | an area heal of 0 life. The use squeaks and raises FINISH and the use events | cut: ENDCAST alone, silent |
| Wand of Lightning Shield (`wlsd`) on its user | refused, the list has no `self`. A computer's Hero [does put it on itself](player-ai.md) | taken |
| Staff of Teleportation (`stel`) on its user | refused. The Archmage's Mass Teleport on himself goes to the nearest own unit | sent the Hero to a unit nearby |
| Monster Lure, Gloves of Spell Mastery, Tome of Sacrifices ordered without a target | false when the Hero cannot pay: they cost 75, 25 and 50 mana | true |

## Reproduce

```sh
python3 tools/oww.py parity stock-items --ensure --timeout 900 --stock MAP
```

`stock-items-2` and `stock-items-3` run the same way. MAP is the absolute path of a flat map
(`build/bin/maptool -newmap`). The first has a scene per target of each item, the second the wand's chains and orders
without a target, the third its choice of the next unit and orders given in the middle of a use. Ours differ from it by
the time a Hero needs to turn, one frame of 0.1 s at most, and by the place a Hero is put when a Tiny building is set up on it.

Tests: `wc3_stock_items.*` (`t_stock_items.c`), `wc3_aimed_item_events.*` (`t_aimed_item_events.c`).

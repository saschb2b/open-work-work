# Area spell reach

Which units an area spell's radius takes in. `S_SpellInArea` in `games/warcraft-3/game/skills/s_spell.c` is the
test; the tests are `games/warcraft-3/game/tests/t_area_spell_collision.c`
(`python3 tools/oww.py test wc3-engine 'wc3_area_collision.*'`).

## The unit's collision reaches into the area

1.29.2 hits a unit when its collision circle reaches into the area, not only when its centre is inside it:
`distance(unit, centre) <= Area + unit collision`. Measured with `tools/parity/probes/hero-effects-geo.j` (written by
`hero-effects-geo.py`, run by `hero-effects-run.py`; issue #1751): a ring of enemy Footmen (collision 31) at -35 .. +35 from the edge, first wave only.

| Spell | Footmen hit at +5, +15, +25 | Spared at +35 |
|---|---|---|
| Thunder Clap, War Stomp (both rows), Frost Nova's splash | yes | yes |
| Blizzard, Rain of Fire, Flame Strike, Death and Decay, Healing Spray | yes | yes |
| Volcano: not an area blast but rocks, each reaching 70 / 140 plus collision ([volcano.md](volcano.md), #1833) | | |
| Earthquake (a Scout Tower about 310 from a 250 area's centre; `hero-effects-orc.j`, #1790) | yes | not measured |
| Cluster Rockets | yes (already measured from the collision before #1751) | yes |
| Stampede's blast (`DataD`) | 11 to 13 Footmen 50 apart per blast, against 9 to 11 for the centre (stampede.md, #1826) | |
| Fan of Knives | no: it measures to the unit's centre | yes |
| Taunt: Area plus the caster's collision too (Footmen turned at 520 with Area 450, `taunt-reach-2.j`, [taunt.md](taunt.md), #2213) | yes | no |
| Scroll of Mana (`AImr`), Scroll of Healing (`AIha`): Area 600 reached a Priest at 609, missed one at 635 (`item-aura.j`, #1694; `t_area_item_reach.c`) | yes | yes |
| Scroll of Regeneration (`AIsl`), Restoration (`AIra`), Speed (`AIsa`), Rune of Shielding (`ANse`), Scroll of Resurrection's corpses (`AIrs`): the area reaches Footmen at Area + 10 through + 30. Area + 40 is beyond reach (`area-items.j`, #2302; `t_area_items_collision.c`). | yes | yes |
| Dust of Appearance (`AItb`) reveals Footmen at 1030 and Shades at 1010. Footmen at 1040 and Shades at 1020 stay invisible. Scroll of Protection (`AIda`) adds two armor to allied Footmen at 630. At 640 their armor stays at two. [#2324](https://github.com/saschb2b/open-work-work/issues/2324) | yes | yes |

The reach is each unit's own collision (the test also rings units of collision 16), so a big unit near the edge is
hit where a small one beside it is not. Per-wave caps such as Blizzard's `DataF` divide over every unit the wider
test admits: seven Footmen in a level-1 Blizzard share its 150 cap (21.4 each).

New area spells call `S_SpellInArea`; a spell 1.29.2 measures to the centre, like Fan of Knives, keeps
`Vector2_distance` and says so in a comment.

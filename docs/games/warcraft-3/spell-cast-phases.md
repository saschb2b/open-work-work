# Spell cast phases

A spell cast in Warcraft III is not one moment. The caster turns to its target, waits out its cast point, the
spell takes effect, and the caster holds its backswing. This page holds what 1.29.2 does in each phase, as
measured, and how `skills/s_spell.c` reproduces it. The trigger events of the phases (`SPELL_CHANNEL`, `CAST`,
`FINISH`, `ENDCAST`) are [issue #595](https://github.com/saschb2b/open-work-work/issues/595).

## Measured in 1.29.2

Measured with JASS probe maps in the retail 1.29.2 game. Each map logs every spell event, the caster's facing, mana
and current order every 0.02 s (`PreloadGenEnd`), the method of
[pathing footprints](pathing-footprint.md#measured-in-1292).

| Phase | What 1.29.2 does |
|---|---|
| Turn | A caster facing away from its target turns at its `turnRate`, which is radians per 0.03 s movement update. The cast starts on the update that brings its facing within **11.7 degrees** of the target: 11.6 degrees cast at once and 11.8 turned first. The tolerance was the same at turn rates 0.3, 0.5 and 0.6. It is not the attack's half angle. A caster already within it starts inside the order call. |
| Cast point | The effect comes the caster's `castpt` after the cast starts: Paladin 0.5 s, Archmage 0.3 s, Mountain King and Lich 0.4 s. A caster still outside the tolerance keeps turning meanwhile. |
| Effect | Mana is spent and the cooldown starts at the effect, not at the order. |
| Backswing | The order stays the spell's for the caster's `castbsw` after the effect: Paladin 1.67 s, Mountain King 0.5 s, Lich 1.1 s. Then the caster stands and its order is 0. |
| A stop or a new order in the cast point | No effect, no mana spent. |
| A new order in the backswing | Cuts it: the unit moves at once. |
| A channel | No backswing after the channel. |
| A target out of range | The caster walks into range, then turns, waits its cast point and holds its backswing. |

The timings are the unit's `UnitWeapons.slk` columns (`castpt`, `castbsw`) in The Frozen Throne and its
`UnitData.slk` columns in Reign of Chaos. Units without them in TFT's table (Sorceress, Dryad, Necromancer) fall
back to `UnitData.slk`.

### Instant spells

Some spells take effect inside the order call, with no turn and no cast point, whatever the caster's `castpt`:

| Spell | Cast point | Backswing |
|---|---|---|
| Divine Shield, Wind Walk, Berserk, Avatar, Metamorphosis, Bladestorm | none | none |
| Fan of Knives | none | the Warden's `castbsw`, 0.83 s |
| Every item use (potions, scrolls, wands, targeted or not) | none | none |
| Immolation, Mana Shield, Defend (toggles) | none | none |

Nothing in the data marks a spell instant: it belongs to the ability class. Of the instant spells, only Fan of
Knives names a cast animation in its profile (`Animnames=spell,slam`), and it is the one with a backswing; this
engine takes that as the rule for the backswing of an instant spell. Thunder Clap, War Stomp, Mirror Image, Feral
Spirit, Water Elemental, Blink, Impale, Breath of Fire, Roar, Silence, Sleep and Holy Light all had their cast point.
Taunt has one of 0 s from the Mountain Giant's `castpt` and a 3 s backswing.

An instant spell still replaces the caster's order: a walking Paladin stopped when he cast Divine Shield, as did
every instant caster measured.

### Channel options

Channel (`ANcl`), the base custom maps build dummy and trigger spells on, has options that change its cast. Measured
with custom Channels (`maptool -objects`) on Paladins, a no-target Channel with a 3 s follow-through ordered by its
Base Order ID, and unit-target ones cast at a spell-immune Footman (`ACmi`) and a banished (ethereal) one:

| Option | 1.29.2 |
|---|---|
| Disable Other Abilities (DataE, `Ncl5`; 1 in the stock row, so every custom Channel has it unless the map clears it) | From the cast point to the channel's end the caster takes no order: Divine Shield, Holy Light, an item's use, move, attack, hold position, a right-click and a recast of the Channel were all refused (the order natives returned false). A stop returned true and the channel went on to its end. After it, Divine Shield cast again. |
| The same Channel with DataE 0 | Divine Shield and a move were taken and cut the channel (`SPELL_ENDCAST`). |
| Universal Spell (DataC bit 8) | Targets the spell-immune Footman, which a plain Channel and a Physical one could not. |
| Physical Spell (DataC bit 4) | Cannot target the banished Footman, which a plain Channel and a Universal one could. |

Unique Cast (bit 16), Targeting Image (bit 2) and Art Duration (DataD) act on the command card, the cursor and the
effect art, which a probe map cannot read
([#647](https://github.com/saschb2b/open-work-work/issues/647)).

The engine: `S_SpellOrdersLocked` (`s_spell.c`) holds while the caster's channel, or its cast in its cast point, is
a Channel with DataE set. The order entries of `m_unit.c` (`unit_issueimmediateorder`, which takes the stop and does
nothing, `G_IssueUnitTargetOrder`, `unit_issue_point_order`), the player's move (`move_collect_selected`) and every
new cast (`spell_cast_begin`, `spell_begin_target_approach`, which items, autocasts and computer casts go through)
refuse it. `S_SpellAllowsAreaTarget` reads the two target bits (`channelOption_t`, `s_skills.h`). Tests:
`games/warcraft-3/game/tests/t_channel_options.c`.

### Not yet modelled

- Blink took effect 0.33 s after the order, its `Dur1`, not the Warden's 0.5 s `castpt`.
- During the turn the caster plays its stand animation, and its cast pose is always `spell`, not the ability's
  `Animnames`.

## How the engine casts

Every accepted cast goes through `spell_cast_begin`, or through `spell_begin_target_approach` when the target is
out of range. A cast with nothing to wait for (an instant spell, an item, or a caster facing its target with no
cast point and no backswing) takes effect at once in `spell_cast_now`. Any other cast gets a thinker,
`S_SpellTargetApproachThink`, whose `channel_t.phase` (`castPhase_t`) walks through the phases:

1. `CAST_APPROACH`: the Move order brings the caster into range.
2. `CAST_TURN`: the caster is in `spell_turn_move` and the thinker turns it one step a frame (`unit_facegoal`)
   until `spell_cast_faces` holds.
3. `CAST_POINT`: the caster is in `spell_cast_move` until `phase_end`. Then `spell_cast_resolve` validates the
   target, mana and cooldown again and runs the effect.
4. `CAST_BACKSWING`: the caster holds `spell_cast_move` until `phase_end`, then stands.

Any order that replaces the caster's move or goal ends the cast at the next frame, with nothing spent before the
effect. An ability whose effect takes the caster over (a channel, a morph, Devour's walk) owns it after the effect,
and no backswing follows.

A computer's cast or an autocast in the middle of an attack interrupts it: `S_TryUnitAICast` and
`G_TryUnitCombatAutocast` wrap the cast in `S_SpellInterrupt`, and the thinker keeps the caster's move and goal in
`channel_t.resume`. After the backswing the caster takes up the attack again, while its target lives.

All of it is in the save: the thinker, the caster's cast move and the phase fields (save version 188).

Tests: `games/warcraft-3/game/tests/t_spell_cast_point.c`.

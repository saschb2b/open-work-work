#ifdef BZ_TESTS
/*
 * t_attack_cooldown_order.c - an Attack order given during the weapon cooldown swings when the cooldown ends (#1558).
 *
 * 1.29.2 (tools/parity/probes/attack-cooldown-order.j, ReactionDelay 0): Footmen stopped at each swing and ordered to
 * attack again 0.5 to 1.15 s after it swung exactly 1.35 s, their cooldown, after the previous swing, on all 68
 * orders. The engine swung 0.45 to 0.55 s after the order: the stop left the swing's damage-point wait on the unit,
 * the order kept it while the cooldown ran and the walk waited for the longer of the two. Covered: three re-order
 * moments inside the cooldown, through the real attack thinkers and the stop order, reading each swing's start from
 * its backdated cooldown.
 */
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);

#define ACO_COOL 1350  // ms; the Footman's weapon cooldown, from the swing's start
#define ACO_FRAMES 30  // ticks; past any swing here

static edict_t *aco_unit, *aco_foe;

/* Run ticks until the attacker's cooldown deadline changes (a new swing): says its start (ms), 0 for none. */
static uint32_t aco_next_swing(void) {
    uint32_t const old = aco_unit->unit_state->attack_cooldown_end_time;
    FOR_LOOP(f, ACO_FRAMES) {
        level.time += FRAMETIME, level.framenum++, G_RunEntities();
        if (aco_unit->unit_state->attack_cooldown_end_time != old) return aco_unit->unit_state->attack_cooldown_end_time - ACO_COOL;
    }
    return 0;
}

/* A melee attacker facing a target 80 away, with no ReactionDelay draw; it is ordered to attack, stopped on the tick
 * of its swing and ordered again on the first tick at or after `delay` ms past that swing. Says the second swing's
 * start minus the first's (ms). */
static uint32_t aco_reorder(uint32_t delay) {
    float const react = game.constants.reactionDelay;
    uint32_t first, second;
    reset_entities(); setup_test_world(); level.time = 1000;
    game.constants.reactionDelay = 0.0f;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) {
        edict_t *it = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 80.0f * i, 0);
        it->svflags |= SVF_MONSTER, it->targtype = TARG_GROUND, it->s.player = i;
        it->health.value = it->health.max_value = 5000;
        it->stand = unit_stand; it->die = unit_die; it->think = monster_think; it->movetype = MOVETYPE_STEP;
        it->unitinfo.MoveSpeed = 270.0f; it->unitinfo.TurnSpeed = 0.6f;
        it->collision = 16.0f;
        it->unit_state->armor_value = 0;
        it->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = ACO_COOL / 1000.0f, .damagePoint = 0.5f, .backswingPoint = 0.5f, .range = 90.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
        gi.LinkEntity(it);
        it->stand(it);
        *(i ? &aco_foe : &aco_unit) = it;
    }
    aco_unit->s.angle = aco_unit->facing = 0.0f;
    aco_foe->unit_state->attack1.type = ATK_NONE;
    T_ASSERT(unit_issuetargetorder(aco_unit, "attack", aco_foe));
    first = aco_unit->unit_state->attack_cooldown_end_time ? aco_unit->unit_state->attack_cooldown_end_time - ACO_COOL : aco_next_swing();
    T_ASSERT(first != 0);
    T_ASSERT(unit_issueimmediateorder(aco_unit, "stop"));
    while (level.time < first + delay) level.time += FRAMETIME, level.framenum++, G_RunEntities();
    T_ASSERT(unit_issuetargetorder(aco_unit, "attack", aco_foe));
    second = aco_unit->unit_state->attack_cooldown_end_time != first + ACO_COOL ? aco_unit->unit_state->attack_cooldown_end_time - ACO_COOL : aco_next_swing();
    game.constants.reactionDelay = react;
    reset_entities();
    return second ? second - first : 0;
}

/* Re-ordered at or past the stopped swing's damage point and inside the cooldown, it swings when the cooldown ends:
 * on the first tick at or after it, as every swing after a cooldown (attack-swing-rate.md), here 1400 ms after the
 * first swing, which fell on a tick. */
TEST(wc3_attack_cooldown_order, an_order_during_the_cooldown_swings_at_its_end) {
    static uint32_t const delays[] = { 600, 1000, 1200 };
    FOR_LOOP(i, sizeof(delays) / sizeof(*delays))
        T_EQ(aco_reorder(delays[i]), (uint32_t)(ACO_COOL + FRAMETIME - 1) / FRAMETIME * FRAMETIME);
}
#endif

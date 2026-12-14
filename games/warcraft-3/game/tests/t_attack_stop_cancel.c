#ifdef BZ_TESTS
/*
 * t_attack_stop_cancel.c - a swing stopped before its damage point leaves no cooldown to an attack order given before
 * that point (#1589).
 *
 * 1.29.2 (tools/parity/probes/attack-cooldown-order.j, attack-stop-cancel.j, ReactionDelay 0): Footmen (damage point
 * 0.5, cooldown 1.35) stopped at each swing and ordered to attack again 0.15 to 0.475 s after it swung on the next
 * update; from 0.5 s on they waited the cooldown, counted from the stopped swing. With a 0.3 damage point the edge was
 * 0.3 s, and a Rifleman's (0.17) fell between 0.15 and 0.2 s. A stopped swing dealt no damage. The engine set the
 * cooldown at the swing's start and kept it. Covered: a melee and a ranged attacker re-ordered before and after the
 * damage point, through the real attack thinkers and the stop order, and the stopped swing's missing damage.
 */
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);

#define STC_FRAMES 30 // ticks; past any swing here

typedef struct { bool ranged, nostop, save; uint32_t delay, gap; } stcCase_t;

static edict_t *stc_unit, *stc_foe;
static float stc_dealt; /* the target's life lost by the second swing's start */

/* Run ticks until the attacker's cooldown deadline changes (a new swing): says its start (ms), 0 for none. */
static uint32_t stc_next_swing(uint32_t cool) {
    uint32_t const old = stc_unit->unit_state->attack_cooldown_end_time;
    FOR_LOOP(f, STC_FRAMES) {
        level.time += FRAMETIME, level.framenum++, G_RunEntities();
        if (stc_unit->unit_state->attack_cooldown_end_time != old) return stc_unit->unit_state->attack_cooldown_end_time - cool;
    }
    return 0;
}

/* A Footman-like melee attacker (damage point 0.5, cooldown 1.35) or a Rifleman-like ranged one (0.17, 1.5) facing a
 * target, with no ReactionDelay draw: ordered to attack, stopped on the tick of its swing (unless `nostop`: a player
 * clicking the same target again), ordered again on the first tick at or after `delay` ms past it, saved and loaded
 * before that order if `save`. Says the second swing's start minus the first's (ms), and the target's life lost
 * before the second order. */
static uint32_t stc_reorder(stcCase_t const *c, float *lost) {
    bool const ranged = c->ranged;
    uint32_t const delay = c->delay;
    float const react = game.constants.reactionDelay;
    uint32_t const cool = ranged ? 1500 : 1350;
    uint32_t first, second, cd;
    reset_entities(); setup_test_world(); level.time = 1000;
    game.constants.reactionDelay = 0.0f;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) {
        edict_t *it = alloc_test_unit(MAKEFOURCC('h','f','o','o'), (ranged ? 300.0f : 80.0f) * i, 0);
        it->svflags |= SVF_MONSTER, it->targtype = TARG_GROUND, it->s.player = i;
        it->health.value = it->health.max_value = 5000;
        it->stand = unit_stand; it->die = unit_die; it->think = monster_think; it->movetype = MOVETYPE_STEP;
        it->unitinfo.MoveSpeed = 270.0f; it->unitinfo.TurnSpeed = 0.6f;
        it->collision = 16.0f;
        it->unit_state->armor_value = 0;
        it->unit_state->weaps_on = WC3_WEAPS_ON_SET | 1u; /* its weapon slot, saved with it, not the fixture row's */
        it->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = ranged ? WPN_MISSILE : WPN_NORMAL, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = cool / 1000.0f, .damagePoint = ranged ? 0.17f : 0.5f, .backswingPoint = 0.5f, .range = ranged ? 600.0f : 90.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND, .projectile.speed = 1500.0f);
        gi.LinkEntity(it);
        it->stand(it);
        *(i ? &stc_foe : &stc_unit) = it;
    }
    stc_unit->s.angle = stc_unit->facing = 0.0f;
    stc_foe->unit_state->attack1.type = ATK_NONE;
    T_ASSERT(unit_issuetargetorder(stc_unit, "attack", stc_foe));
    first = stc_unit->unit_state->attack_cooldown_end_time ? stc_unit->unit_state->attack_cooldown_end_time - cool : stc_next_swing(cool);
    T_ASSERT(first != 0);
    if (!c->nostop)
        T_ASSERT(unit_issueimmediateorder(stc_unit, "stop"));
    while (level.time < first + delay) level.time += FRAMETIME, level.framenum++, G_RunEntities();
    *lost = stc_foe->health.max_value - stc_foe->health.value;
    if (c->save) {
        cstring_t const filename = Test_TempPath("wc3-attack-stop-cancel.bin");
        uint32_t const index = (uint32_t)(stc_unit - g_edicts), foe = (uint32_t)(stc_foe - g_edicts);
        T_ASSERT(WriteGame(filename));
        stc_unit->unit_state->attack_hit_time = 0;
        T_ASSERT(ReadGame(filename));
        stc_unit = g_edicts + index, stc_foe = g_edicts + foe;
        remove(filename);
    }
    cd = stc_unit->unit_state->attack_cooldown_end_time;
    T_ASSERT(unit_issuetargetorder(stc_unit, "attack", stc_foe));
    second = stc_unit->unit_state->attack_cooldown_end_time != cd ? stc_unit->unit_state->attack_cooldown_end_time - cool : stc_next_swing(cool);
    stc_dealt = stc_foe->health.max_value - stc_foe->health.value;
    game.constants.reactionDelay = react;
    reset_entities();
    return second ? second - first : 0;
}

/* Re-ordered before the stopped swing's damage point, it swings in the order call; at or after it, when the cooldown
 * ends: 1350 ms after the stopped swing as in 1.29.2, its frame's lateness carried (#1702; it read the first tick
 * after, 1400). The stopped swing never hit. */
TEST(wc3_attack_stop_cancel, an_order_before_the_damage_point_swings_without_the_cooldown) {
    static stcCase_t const cases[] = {
        { .delay = 200, .gap = 200 },
        { .delay = 400, .gap = 400 },
        { .delay = 500, .gap = 1350 },
        { .delay = 600, .gap = 1350 },
        { .ranged = true, .delay = 100, .gap = 100 },
        { .ranged = true, .delay = 200, .gap = 1500 },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        float lost = -1.0f;
        T_EQ(stc_reorder(&cases[i], &lost), cases[i].gap);
        T_FEQ(lost, 0.0f, 0.001f);
    }
}

/* A save between the stop and the order keeps the stopped swing's damage point (save 239). */
TEST(wc3_attack_stop_cancel, a_save_keeps_the_damage_point) {
    static stcCase_t const c = { .save = true, .delay = 200, .gap = 200 };
    float lost = -1.0f;
    T_EQ(stc_reorder(&c, &lost), c.gap);
}

/* A player clicking the target it is swinging at again changes nothing, as in 1.29.2 (attack-reorder-windup.j: a
 * Footman ordered to attack its Peasant again 0.25 s into each swing hit it every 1.35 s like one left alone): the
 * swing goes on and hits at its damage point, and the next starts at the cooldown's end, 1350 ms on (#1702; 1400). */
TEST(wc3_attack_stop_cancel, clicking_the_same_target_again_keeps_the_swing) {
    static stcCase_t const cases[] = {
        { .nostop = true, .delay = 200, .gap = 1350 },
        { .nostop = true, .delay = 400, .gap = 1350 },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        float lost = -1.0f;
        uint32_t const gap = stc_reorder(&cases[i], &lost);
        T_EQ(gap, cases[i].gap);
        T_ASSERT(stc_dealt > 0.0f); /* the first swing hit */
    }
}
#endif

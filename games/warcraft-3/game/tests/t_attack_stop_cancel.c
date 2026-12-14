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

#define ASC_FRAMES 30 // ticks; past any swing here

static edict_t *asc_unit, *asc_foe;

/* Run ticks until the attacker's cooldown deadline changes (a new swing): says its start (ms), 0 for none. */
static uint32_t asc_next_swing(uint32_t cool) {
    uint32_t const old = asc_unit->unit_state->attack_cooldown_end_time;
    FOR_LOOP(f, ASC_FRAMES) {
        level.time += FRAMETIME, level.framenum++, G_RunEntities();
        if (asc_unit->unit_state->attack_cooldown_end_time != old) return asc_unit->unit_state->attack_cooldown_end_time - cool;
    }
    return 0;
}

/* A Footman-like melee attacker (damage point 0.5, cooldown 1.35) or a Rifleman-like ranged one (0.17, 1.5) facing a
 * target, with no ReactionDelay draw: ordered to attack, stopped on the tick of its swing, ordered again on the first
 * tick at or after `delay` ms past it. Says the second swing's start minus the first's (ms), and the target's life
 * lost before the second order. */
static uint32_t asc_reorder(bool ranged, uint32_t delay, float *lost, bool save) {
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
        *(i ? &asc_foe : &asc_unit) = it;
    }
    asc_unit->s.angle = asc_unit->facing = 0.0f;
    asc_foe->unit_state->attack1.type = ATK_NONE;
    T_ASSERT(unit_issuetargetorder(asc_unit, "attack", asc_foe));
    first = asc_unit->unit_state->attack_cooldown_end_time ? asc_unit->unit_state->attack_cooldown_end_time - cool : asc_next_swing(cool);
    T_ASSERT(first != 0);
    T_ASSERT(unit_issueimmediateorder(asc_unit, "stop"));
    while (level.time < first + delay) level.time += FRAMETIME, level.framenum++, G_RunEntities();
    *lost = asc_foe->health.max_value - asc_foe->health.value;
    if (save) {
        cstring_t const filename = Test_TempPath("wc3-attack-stop-cancel.bin");
        uint32_t const index = (uint32_t)(asc_unit - g_edicts), foe = (uint32_t)(asc_foe - g_edicts);
        T_ASSERT(WriteGame(filename));
        asc_unit->unit_state->attack_hit_time = 0;
        T_ASSERT(ReadGame(filename));
        asc_unit = g_edicts + index, asc_foe = g_edicts + foe;
        remove(filename);
    }
    cd = asc_unit->unit_state->attack_cooldown_end_time;
    T_ASSERT(unit_issuetargetorder(asc_unit, "attack", asc_foe));
    second = asc_unit->unit_state->attack_cooldown_end_time != cd ? asc_unit->unit_state->attack_cooldown_end_time - cool : asc_next_swing(cool);
    game.constants.reactionDelay = react;
    reset_entities();
    return second ? second - first : 0;
}

/* Re-ordered before the stopped swing's damage point, it swings in the order call; at or after it, on the first tick
 * at or after the cooldown's end. The stopped swing never hit. */
TEST(wc3_attack_stop_cancel, an_order_before_the_damage_point_swings_without_the_cooldown) {
    static struct { bool ranged; uint32_t delay, gap; } const cases[] = {
        { false, 200, 200 },
        { false, 400, 400 },
        { false, 500, 1400 },
        { false, 600, 1400 },
        { true, 100, 100 },
        { true, 200, 1500 },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        float lost = -1.0f;
        T_EQ(asc_reorder(cases[i].ranged, cases[i].delay, &lost, false), cases[i].gap);
        T_FEQ(lost, 0.0f, 0.001f);
    }
}

/* A save between the stop and the order keeps the stopped swing's damage point (save 237). */
TEST(wc3_attack_stop_cancel, a_save_keeps_the_damage_point) {
    float lost = -1.0f;
    T_EQ(asc_reorder(false, 200, &lost, true), 200u);
}
#endif

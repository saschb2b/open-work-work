#ifdef BZ_TESTS
/*
 * t_attack_ground_cooldown.c - a shot at the ground uses the weapon's cooldown, as one at a unit does (#3107).
 *
 * 1.29.2 (tools/parity/probes/attack-once-times.j): a Mortar Team told to "attackground" hits every 3.50 s, its cooldown,
 * and given the order after a hit on a unit it lands the next shot 3.50 s after that hit. The engine kept a wait of its
 * own for the ground, which every new order cleared: a player who clicked Attack Ground again and again fired again and
 * again. An order before the damage point undoes the shot with its cooldown, as #1589 has it for attacks: 0.3 s after
 * the first order the Mortar Team began anew and hit 1.76 s later. Covered: the order repeated after a shot, after a shot
 * at a unit, before an attack on one and during the windup, through the real thinkers, reading each launch from its
 * missile.
 */
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);

#define AGC_COOL 1000 // ms; the test weapon's cooldown, from the shot's start
#define AGC_TICKS 40 // ticks; four cooldowns, past any launch here
#define AGC_DIST 200.0f // world units to the aim: a missile of speed 900 is gone well before the next shot

static edict_t *agc_gun, *agc_foe;

static bool agc_in_flight(void) {
    FILTER_EDICTS(ent, ent->owner == agc_gun && ent->movetype == MOVETYPE_FLYMISSILE) return true;
    return false;
}

/* Run ticks until the gun launches its next missile: says when (ms), 0 for never. */
static uint32_t agc_next_launch(void) {
    bool before = agc_in_flight();
    FOR_LOOP(f, AGC_TICKS) {
        level.time += FRAMETIME, level.framenum++, G_RunEntities();
        bool const now = agc_in_flight();
        if (now && !before) return level.time;
        before = now;
    }
    return 0;
}

static void agc_order(bool ground) {
    vec2_t const point = { AGC_DIST, 0.0f };
    if (ground) T_ASSERT(S_OrderAttackGround(agc_gun, &point));
    else T_ASSERT(unit_issuetargetorder(agc_gun, "attack", agc_foe));
}

static void agc_wait(uint32_t ticks) { FOR_LOOP(f, ticks) level.time += FRAMETIME, level.framenum++, G_RunEntities(); }

/* A Mortar Team at the origin that faces its enemy, AGC_DIST east of it; no ReactionDelay draw. */
static void agc_begin(void) {
    reset_entities(); setup_test_world(); level.time = 1000;
    game.constants.reactionDelay = 0.0f;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) {
        edict_t *it = alloc_test_unit(i ? BZ_WC3_UNIT_FOOTMAN : MAKEFOURCC('h','m','t','m'), AGC_DIST * i, 0);
        it->svflags |= SVF_MONSTER, it->targtype = TARG_GROUND, it->s.player = i;
        it->health.value = it->health.max_value = 5000;
        it->stand = unit_stand; it->die = unit_die; it->think = monster_think; it->movetype = MOVETYPE_STEP;
        it->unitinfo.MoveSpeed = 270.0f; it->unitinfo.TurnSpeed = 0.6f;
        it->collision = 16.0f;
        it->unit_state->armor_value = 0;
        it->unit_state->attack1 = MAKE(unitAttack_t, .type = i ? ATK_NONE : ATK_SIEGE, .weapon = WPN_ARTILLERY, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = AGC_COOL / 1000.0f, .damagePoint = 0.3f, .backswingPoint = 0.3f, .range = 500.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND, .projectile = { .speed = 900 });
        gi.LinkEntity(it);
        it->stand(it);
        *(i ? &agc_foe : &agc_gun) = it;
    }
    agc_gun->s.angle = agc_gun->facing = 0.0f;
}

/* The gun gets one order and, 200 ms after its first launch, another. Says how long after the first launch the second
 * follows (ms). */
static uint32_t agc_gap(bool first_ground, bool then_ground) {
    float const react = game.constants.reactionDelay;
    agc_begin();
    agc_order(first_ground);
    uint32_t const first = agc_next_launch();
    T_ASSERT(first != 0);
    agc_wait(2);
    agc_order(then_ground);
    uint32_t const second = agc_next_launch();
    game.constants.reactionDelay = react;
    reset_entities();
    return second ? second - first : 0;
}

TEST(wc3_attack_ground_cooldown, a_repeated_order_waits_for_the_weapon) { T_EQ(agc_gap(true, true), (uint32_t)AGC_COOL); }

TEST(wc3_attack_ground_cooldown, it_waits_after_a_shot_at_a_unit) { T_EQ(agc_gap(false, true), (uint32_t)AGC_COOL); }

TEST(wc3_attack_ground_cooldown, an_attack_waits_after_a_shot_at_the_ground) { T_EQ(agc_gap(true, false), (uint32_t)AGC_COOL); }

TEST(wc3_attack_ground_cooldown, an_order_in_the_windup_starts_anew) {
    FOR_LOOP(ground, 2) {
        float const react = game.constants.reactionDelay;
        agc_begin();
        agc_order(ground);
        agc_wait(2); /* into the windup of 300 ms */
        T_ASSERT(!agc_in_flight());
        uint32_t const again = level.time;
        agc_order(true);
        uint32_t const launch = agc_next_launch();
        T_ASSERT(launch >= again + 300 && launch <= again + 500);
        game.constants.reactionDelay = react;
        reset_entities();
    }
}
#endif

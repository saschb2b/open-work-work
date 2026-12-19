#ifdef BZ_TESTS
/*
 * t_attack_facing.c — a unit faces its target before it starts a swing.
 *
 * A unit ordered onto, or acquiring, a target behind it swung or fired on its first think while its model was still
 * turning. 1.29.2 swings once the attacker faces its target within 0.2 rad (t_attack_turn_gate.c, #1560; not MiscData
 * AttackHalfAngle, which its gate does not read). Covered, through the real attack thinkers: a unit facing away turns
 * at UnitData turnRate and starts its swing on the tick its facing comes within 0.2 rad (a fast and a slow turner, a
 * melee and a missile weapon); one already
 * inside the angle swings on the first think as before; a weapon cooldown runs out during the turn; a swing that has
 * started lands on a target that stepped behind; the next swing waits for the turn again; a tower and a row without
 * turnRate (a ward) attack in any direction at once; and Attack Ground turns the same way.
 */
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void attack_melee_cooldown(edict_t *self);

#define AF(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define AF_LIFE 500.0f // hit points; every unit's, above the one 40 damage swing a test lands
#define AF_HIT 40.0f // damage; the attacker's weapon base, with no dice
#define AF_X 512.0f // world x; the attacker's place, well inside the test world
#define AF_Y 512.0f // world y; every unit's row
#define AF_NEAR 64.0f // world units; attacker to an adjacent target, inside the 90 melee range
#define AF_FAR 300.0f // world units; attacker to a ranged target, inside the 500 missile range
#define AF_LIMIT 64 // thinks; the bound of every wait loop, above the 9 the slowest turn takes
#define AF_FACE 0.2f // radians; 1.29.2's facing gate for a swing (s_attack.c ATTACK_FACE_ANGLE, #1560)
#define AF_STEP 30.0f // ms; retail's movement update period, the time one turnRate of turning takes (t_turn_rate.c)

/* Player 1 attacks player 0 and they are at war. A unit's turn rate lives in its UnitData row, so each attacker gets
 * a row of its own here. */
typedef struct { UnitData_t rows[2]; uint32_t used; } afFix_t;

/* The turn begins at game time 0 and the first think runs at the end of the first tick, 100 ms, so each think turns
 * the 30 ms movement updates of the tick it ends (t_turn_rate.c). */
static void af_begin(afFix_t *fix) {
    reset_entities(); setup_test_world(); level.time = FRAMETIME;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    *fix = MAKE(afFix_t, .used = 0);
}

static void af_end(afFix_t const *fix) {
    (void)fix;
    reset_entities(); setup_test_world();
}

static edict_t *af_unit(uint32_t class_id, uint32_t player, float x) {
    edict_t *ent = alloc_test_unit(class_id, x, AF_Y);
    ent->s.player = player; ent->svflags |= SVF_MONSTER; ent->targtype = TARG_GROUND;
    ent->stand = unit_stand; ent->collision = 16.0f;
    ent->health.value = ent->health.max_value = AF_LIFE;
    ent->unit_state->armor_value = 0;
    ent->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NONE);
    ent->unit_state->attack2 = MAKE(unitAttack_t, .type = ATK_NONE);
    unit_stand(ent);
    return ent;
}

/* An attacker at AF_X looking along `angle`, with UnitData turnRate `rate` (0: a row without turnRate), with a
 * Footman's swing or, for `ranged`, an Archer's missile. */
static edict_t *af_attacker(afFix_t *fix, uint32_t class_id, float rate, float angle, bool ranged) {
    edict_t *ent = af_unit(class_id, 1, AF_X);
    UnitData_t *row = &fix->rows[fix->used++];
    *row = *ent->data.UnitData;
    row->turnRate = rate;
    ent->data.UnitData = row;
    ent->unitinfo.TurnSpeed = rate; /* what spawn takes from the row */
    ent->facing = angle;
    ent->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = ranged ? WPN_MISSILE : WPN_NORMAL, .range = ranged ? 500.0f : 90.0f, .damageBase = AF_HIT, .damagePoint = 0.3f, .cooldown = 1.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    return ent;
}

static bool af_swinging(edict_t const *ent) {
    return ent->currentmove && !strncmp(ent->currentmove->animation, "attack", 6);
}

static void af_think(edict_t *ent) {
    ent->currentmove->think(ent);
    level.time += FRAMETIME;
}

/* The think (1 is the first after the order) on which the swing starts; 0 when it never does. */
static uint32_t af_swing_tick(edict_t *ent) {
    FOR_LOOP(i, AF_LIMIT) {
        af_think(ent);
        if (af_swinging(ent)) return i + 1;
    }
    return 0;
}

/* The same for a unit told to attack `target`. */
static uint32_t af_attack_tick(edict_t *ent, edict_t *target) {
    order_attack(ent, target);
    return af_swing_tick(ent);
}

/* Ticks a unit of turnRate `rate` needs from facing straight away until it is within AF_FACE of its target: `rate`
 * in each of retail's 30 ms updates, the turn ending on the tick its last update falls in. */
static uint32_t af_turn_ticks(float rate) {
    return (uint32_t)ceilf(ceilf(((float)M_PI - AF_FACE) / rate) * AF_STEP / FRAMETIME);
}

static float af_off(edict_t const *ent, edict_t const *target) {
    vec2_t const d = Vector2_sub(&target->s.origin2, &ent->s.origin2);
    return acosf(cosf(atan2f(d.y, d.x) - ent->facing));
}

/* A Footman (0.6) with its back to an adjacent enemy turns 1.8 radians in the first tick's three updates: one tick
 * of turning, the swing on the second, at its fifth update. */
TEST(wc3_attack_facing, a_unit_facing_away_turns_before_its_swing) {
    afFix_t fix;
    edict_t *foot, *enemy;

    af_begin(&fix);
    foot = af_attacker(&fix, AF('h','f','o','o'), 0.6f, (float)M_PI, false);
    enemy = af_unit(AF('h','f','o','o'), 0, AF_X + AF_NEAR);
    order_attack(foot, enemy);
    af_think(foot);
    T_ASSERT(!af_swinging(foot));
    T_FEQ(af_off(foot, enemy), (float)M_PI - 3 * 0.6f, 0.001f);
    T_FEQ(foot->s.origin2.x, AF_X, 0.001f); /* it turns on the spot */
    af_think(foot);
    T_ASSERT(af_swinging(foot));
    T_STREQ(foot->currentmove->animation, "attack");
    T_ASSERT(af_off(foot, enemy) <= AF_FACE);
    T_FEQ(enemy->health.value, AF_LIFE, 0.001f);
    af_end(&fix);
}

/* The wait is the turn: 5 updates, 2 ticks, at 0.6; 30 updates, 9 ticks, at a slow unit's 0.1; 10, 3 ticks, at 0.3
 * (1.29.2's Naga at turnRate 0.3 fired 180 degrees off on its 11th update, #1560); 15, 5 ticks, at 0.2. The case of a
 * map widening AttackHalfAngle to 1 (22 updates, 7 ticks) is gone: 1.29.2's gate does not read the key. */
TEST(wc3_attack_facing, the_turn_takes_what_the_turn_rate_says) {
    static struct { float rate; uint32_t ticks; } const cases[] = {
        { 0.6f, 2 },
        { 0.1f, 9 },
        { 0.3f, 3 },
        { 0.2f, 5 },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        afFix_t fix;
        edict_t *foot;

        af_begin(&fix);
        T_EQ(af_turn_ticks(cases[i].rate), cases[i].ticks);
        foot = af_attacker(&fix, AF('h','f','o','o'), cases[i].rate, (float)M_PI, false);
        T_EQ(af_attack_tick(foot, af_unit(AF('h','f','o','o'), 0, AF_X + AF_NEAR)), cases[i].ticks);
        af_end(&fix);
    }
}

/* Looking at the target, or 0.45 rad off at turnRate 0.1 (the first tick's three updates bring it within 0.2 rad),
 * the swing starts on the first think. */
TEST(wc3_attack_facing, a_unit_facing_its_target_swings_on_the_same_tick) {
    static float const angles[] = { 0.0f, 0.45f, -0.45f };
    FOR_LOOP(i, sizeof(angles) / sizeof(*angles)) {
        afFix_t fix;
        edict_t *foot;

        af_begin(&fix);
        foot = af_attacker(&fix, AF('h','f','o','o'), 0.1f, angles[i], false);
        T_EQ(af_attack_tick(foot, af_unit(AF('h','f','o','o'), 0, AF_X + AF_NEAR)), 1);
        af_end(&fix);
    }
}

/* An Archer does not loose an arrow over its shoulder either, and a target to the west is no different. */
TEST(wc3_attack_facing, a_ranged_unit_turns_before_it_fires) {
    afFix_t fix;
    edict_t *archer;

    af_begin(&fix);
    archer = af_attacker(&fix, AF('e','a','r','c'), 0.6f, 0.0f, true);
    T_EQ(af_attack_tick(archer, af_unit(AF('h','f','o','o'), 0, AF_X - AF_FAR)), 2);
    T_STREQ(archer->currentmove->animation, "attack range");
    af_end(&fix);
    af_begin(&fix);
    archer = af_attacker(&fix, AF('e','a','r','c'), 0.6f, (float)M_PI, true);
    T_EQ(af_attack_tick(archer, af_unit(AF('h','f','o','o'), 0, AF_X - AF_FAR)), 1);
    af_end(&fix);
}

/* A weapon still cooling down for one tick is ready when the two-tick turn ends; one cooling for ten holds the
 * swing until it is. */
TEST(wc3_attack_facing, the_cooldown_runs_while_the_unit_turns) {
    static struct { uint32_t cooldown, ticks; } const cases[] = {
        { 1 * FRAMETIME, 2 },
        { 10 * FRAMETIME, 11 },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        afFix_t fix;
        edict_t *foot;

        af_begin(&fix);
        foot = af_attacker(&fix, AF('h','f','o','o'), 0.6f, (float)M_PI, false);
        foot->unit_state->attack_cooldown_end_time = G_Time() + cases[i].cooldown;
        T_EQ(af_attack_tick(foot, af_unit(AF('h','f','o','o'), 0, AF_X + AF_NEAR)), cases[i].ticks);
        af_end(&fix);
    }
}

/* Once the swing has started, a target that steps behind the attacker is still hit at the damage point. */
TEST(wc3_attack_facing, a_started_swing_lands_on_a_target_that_moved_behind) {
    afFix_t fix;
    edict_t *foot, *enemy;

    af_begin(&fix);
    foot = af_attacker(&fix, AF('h','f','o','o'), 0.1f, 0.0f, false);
    enemy = af_unit(AF('h','f','o','o'), 0, AF_X + AF_NEAR);
    T_EQ(af_attack_tick(foot, enemy), 1);
    enemy->s.origin2.x = enemy->s.origin.x = AF_X - AF_NEAR;
    FOR_LOOP(i, 5) { /* the 0.3 s damage point: three ticks, or four where the float countdown leaves a remainder */
        if (enemy->health.value < AF_LIFE) break;
        T_STREQ(foot->currentmove->animation, "attack");
        af_think(foot);
    }
    T_FEQ(enemy->health.value, AF_LIFE - AF_HIT, 0.001f);
    T_ASSERT(af_off(foot, enemy) > 0.5f); /* at a third of a radian a tick it has not come round */
    af_end(&fix);
}

/* The next swing is gated like the first: with the weapon ready again and the target now behind, the unit turns. */
TEST(wc3_attack_facing, the_next_swing_waits_for_the_turn_too) {
    afFix_t fix;
    edict_t *foot, *enemy;

    af_begin(&fix);
    foot = af_attacker(&fix, AF('h','f','o','o'), 0.6f, 0.0f, false);
    foot->unit_state->attack1.cooldown = 0.0f; /* ready the moment the swing ends */
    foot->unit_state->attack1.damagePoint = 0.0f;
    enemy = af_unit(AF('h','f','o','o'), 0, AF_X + AF_NEAR);
    T_EQ(af_attack_tick(foot, enemy), 1);
    enemy->s.origin2.x = enemy->s.origin.x = AF_X - AF_NEAR;
    attack_melee_cooldown(foot); /* the swing's animation ends */
    T_STREQ(foot->currentmove->animation, "stand ready");
    T_EQ(af_swing_tick(foot), 2);
    T_ASSERT(af_off(foot, enemy) <= AF_FACE);
    af_end(&fix);
}

/* A structure never turns (the fixture's Town Hall with a tower's weapon), and neither does a type without speed such
 * as a Serpent Ward, whose spawn sets AI_IMMOBILE (tools/parity/probes/no-move-units.j): both attack at once. */
TEST(wc3_attack_facing, a_tower_and_a_ward_attack_behind_them_at_once) {
    afFix_t fix;
    edict_t *tower, *ward;

    af_begin(&fix);
    tower = af_attacker(&fix, AF('h','t','o','w'), 0.0f, 0.0f, true);
    T_ASSERT(tower->aiflags & AI_IMMOBILE);
    T_EQ(af_attack_tick(tower, af_unit(AF('h','f','o','o'), 0, AF_X - AF_FAR)), 1);
    T_FEQ(tower->facing, 0.0f, 0.001f);
    af_end(&fix);
    af_begin(&fix);
    tower = af_attacker(&fix, AF('h','t','o','w'), 0.6f, 0.0f, true); /* a structure does not turn whatever its row says */
    T_EQ(af_attack_tick(tower, af_unit(AF('h','f','o','o'), 0, AF_X - AF_FAR)), 1);
    T_FEQ(tower->facing, 0.0f, 0.001f);
    ward = af_attacker(&fix, AF('o','s','p','1'), 0.0f, 0.0f, true);
    ward->aiflags |= AI_IMMOBILE;
    T_EQ(af_attack_tick(ward, af_unit(AF('h','f','o','o'), 0, AF_X - AF_FAR)), 1);
    T_FEQ(ward->facing, 0.0f, 0.001f);
    af_end(&fix);
}

/* Attack Ground on a point behind a Mortar Team: it turns, then fires; on a point ahead it fires at once. */
TEST(wc3_attack_facing, attack_ground_turns_to_the_point_first) {
    static struct { float x; uint32_t ticks; } const cases[] = {
        { AF_X - AF_FAR, 2 },
        { AF_X + AF_FAR, 1 },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        afFix_t fix;
        edict_t *mortar;
        vec2_t const point = { cases[i].x, AF_Y };

        af_begin(&fix);
        mortar = af_attacker(&fix, AF('h','m','t','m'), 0.6f, 0.0f, true);
        mortar->unit_state->attack1.weapon = WPN_ARTILLERY;
        T_ASSERT(S_OrderAttackGround(mortar, &point));
        T_EQ(af_swing_tick(mortar), cases[i].ticks);
        T_ASSERT(mortar->currentmove->proc == CAbilityAttackGround);
        T_FEQ(mortar->s.origin2.x, AF_X, 0.001f);
        af_end(&fix);
    }
}
#endif

#ifdef BZ_TESTS
/*
 * t_turn_substep.c — a turn ends on retail's 30 ms movement update, not on the 100 ms tick.
 *
 * Retail 1.29.2 turns every mover by at most its UnitData turnRate once per update of one global 0.03 s timer
 * (group-attack-chase-gaps.md, turn speed). A Footman (turnRate 0.6) with its back to an enemy in range is inside the
 * 0.2 rad facing gate after five updates, 150 ms after its turn began, and swings on the next, 180 ms: 1.29.2 checks
 * the facing before it turns (t_attack_turn_gate.c, #1560). The engine turned 100/30 updates' worth once per 100 ms
 * tick, so the same turn ended at the second tick, 200 ms, and the swing's damage point and cooldown counted from
 * 200 ms. Until #1560 the swing started on the fifth update, 150 ms, inside AttackHalfAngle (0.5 rad).
 *
 * Covered, through the real attack thinkers with game time advancing as G_RunFrame advances it: the swing that
 * waited for the turn starts at the six-update mark, so its cooldown ends 1180 ms after the turn began and its
 * 0.33 s damage point (510 ms) lands on the tick ending at 600 ms; a swing that also waited for its cooldown starts
 * when the cooldown ran out, not earlier; a tick holds the three or four updates that fall in it.
 */
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

#define TS(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define TS_LIFE 500.0f // hit points; every unit's, above the one 40 damage swing a test lands
#define TS_HIT 40.0f // damage; the attacker's weapon base, with no dice
#define TS_X 512.0f // world x; the attacker's place, well inside the test world
#define TS_Y 512.0f // world y; every unit's row
#define TS_NEAR 64.0f // world units; attacker to an adjacent target, inside the 90 melee range
#define TS_POINT 0.33f // seconds; the damage point: 510 ms from a swing at 180 ms, in the tick ending at 600 ms
#define TS_COOL 1.0f // seconds; the weapon cooldown

/* Player 1 attacks player 0 and they are at war; game time 0 is where the turn begins. */
typedef struct { UnitData_t row; } tsFix_t;

static void ts_begin(tsFix_t *fix) {
    reset_entities(); setup_test_world(); level.time = 0;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    (void)fix;
}

static void ts_end(tsFix_t const *fix) {
    (void)fix;
    reset_entities(); setup_test_world();
}

static edict_t *ts_unit(uint32_t player, float x) {
    edict_t *ent = alloc_test_unit(TS('h','f','o','o'), x, TS_Y);
    ent->s.player = player; ent->svflags |= SVF_MONSTER; ent->targtype = TARG_GROUND;
    ent->stand = unit_stand; ent->collision = 16.0f;
    ent->health.value = ent->health.max_value = TS_LIFE;
    ent->unit_state->armor_value = 0;
    ent->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NONE);
    ent->unit_state->attack2 = MAKE(unitAttack_t, .type = ATK_NONE);
    unit_stand(ent);
    return ent;
}

/* A Footman (turnRate 0.6, its own UnitData row copy since the fixture's has no turnRate) at TS_X looking west. */
static edict_t *ts_footman(tsFix_t *fix) {
    edict_t *ent = ts_unit(1, TS_X);
    fix->row = *ent->data.UnitData;
    fix->row.turnRate = 0.6f;
    ent->data.UnitData = &fix->row;
    ent->unitinfo.TurnSpeed = 0.6f;
    ent->facing = (float)M_PI;
    ent->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .range = 90.0f, .damageBase = TS_HIT, .damagePoint = TS_POINT, .cooldown = TS_COOL, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    return ent;
}

static bool ts_swinging(edict_t const *ent) { return ent->currentmove && !strcmp(ent->currentmove->animation, "attack"); }

/* One simulation tick as G_RunFrame runs it: game time first, then the unit's think. */
static void ts_tick(edict_t *ent) {
    level.time += FRAMETIME;
    ent->currentmove->think(ent);
}

/* The swing that waited for the turn starts at the sixth update, 180 ms: on the tick ending at 200 ms, with its
 * cooldown and damage point counted from 180 ms. */
TEST(wc3_turn_substep, a_swing_starts_at_the_update_that_brought_the_unit_round) {
    tsFix_t fix;
    edict_t *foot, *enemy;

    ts_begin(&fix);
    foot = ts_footman(&fix);
    enemy = ts_unit(0, TS_X + TS_NEAR);
    order_attack(foot, enemy);
    ts_tick(foot); /* (0, 100]: updates at 30, 60 and 90 ms */
    T_ASSERT(!ts_swinging(foot));
    T_FEQ(acosf(cosf(foot->facing)), (float)M_PI - 3 * 0.6f, 0.001f);
    ts_tick(foot); /* (100, 200]: the fifth update, at 150 ms, brings it within 0.2 rad; it swings on the sixth */
    T_ASSERT(ts_swinging(foot));
    T_EQ(foot->unit_state->attack_cooldown_end_time, 180u + (uint32_t)(TS_COOL * 1000.0f));
    FOR_LOOP(i, 3) ts_tick(foot); /* 300, 400 and 500 ms: inside the damage point */
    T_FEQ(enemy->health.value, TS_LIFE, 0.001f);
    ts_tick(foot); /* the damage point, 510 ms, falls in the tick ending at 600 ms */
    T_FEQ(enemy->health.value, TS_LIFE - TS_HIT, 0.001f);
    ts_end(&fix);
}

/* A weapon still cooling down until 190 ms holds the swing past its 180 ms update: it starts at 190 ms. */
TEST(wc3_turn_substep, a_swing_never_starts_before_the_cooldown_ran_out) {
    tsFix_t fix;
    edict_t *foot;

    ts_begin(&fix);
    foot = ts_footman(&fix);
    foot->unit_state->attack_cooldown_end_time = 190;
    order_attack(foot, ts_unit(0, TS_X + TS_NEAR));
    ts_tick(foot);
    T_ASSERT(!ts_swinging(foot));
    ts_tick(foot);
    T_ASSERT(ts_swinging(foot));
    T_EQ(foot->unit_state->attack_cooldown_end_time, 190u + (uint32_t)(TS_COOL * 1000.0f));
    ts_end(&fix);
}

/* The updates fall at whole multiples of 30 ms of game time: the ticks ending at 100 and 200 ms hold three each,
 * the one ending at 300 ms four (210, 240, 270 and 300). */
TEST(wc3_turn_substep, a_tick_holds_the_updates_that_fall_in_it) {
    static struct { uint32_t time, updates; } const cases[] = {
        { 100, 3 },
        { 200, 3 },
        { 300, 4 },
        { 3000, 4 },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        tsFix_t fix;
        edict_t *foot;

        ts_begin(&fix);
        foot = ts_footman(&fix);
        foot->goalentity = ts_unit(0, TS_X + TS_NEAR);
        level.time = cases[i].time;
        unit_facegoal(foot);
        T_FEQ(acosf(cosf(foot->facing)), (float)M_PI - cases[i].updates * 0.6f, 0.001f);
        ts_end(&fix);
    }
}
#endif

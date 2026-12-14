#ifdef BZ_TESTS

/* A script's autocast on or off order ("slowoff", "healoff") ends at once (#1856). 1.29.2, measured with
 * tools/parity/probes/toggle-current-order.j: GetUnitCurrentOrder read the order inside its own issued-order event
 * and 0 as soon as IssueImmediateOrder returned, for an idle Priest, one fighting a unit it took on itself, one walking
 * under Move and one under an Attack order. The walking one stopped where it was and the ordered attacker stopped
 * attacking, its enemy beside it, as after Defend (#1521); the one fighting on its own went on. The engine kept the
 * order as the current one until the unit next stood, and walked and attacked on. */

#include "test.h"
#include "../skills/s_skills.h"

#define ATO_SLOW MAKEFOURCC('A', 's', 'l', 'o')
#define ATO_LIFE 5000.0f // hit points; nothing dies while a test runs
#define ATO_FRAMES 10 // frames; 1 s, several swings' worth of walking or fighting

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Slow as 1.29.2's AbilityData has it, with the profile's on and off orders. */
static char const ato_abilities[] =
    "ID;PWXL;N;E\nB;X4;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\n"
    "C;X1;Y2;K\"Aslo\"\nC;X2;K\"Aslo\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,organic\"\n"
    "E\n";
static char const ato_profile[] = "[Aslo]\nOrder=slow\nOrderon=slowon\nOrderoff=slowoff\n";
static UnitAbilities_t const ato_sorc = { .abilList = "Aslo" };

typedef struct { slkTestData_t *rows, *old; } atoFix_t;

/* A live unit of `player` on the ordinary thinker with a melee attack. */
static edict_t *ato_unit(float x, float y, uint32_t player) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), x, y);
    unit->spawn_time = G_Time(); unit->s.player = player; unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP; unit->collision = 16.0f; unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = ATO_LIFE;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 1, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.0f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    unit->unit_state->weaps_on = WC3_WEAPS_ON_SET | 1u;
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

/* Player 0's Sorceress-like unit with Slow's autocast on from birth, and a paused enemy 100 east of it. */
static edict_t *ato_begin(atoFix_t *fix, edict_t **foe) {
    edict_t *unit;
    reset_entities(); setup_test_world(); level.time = 1000;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    fix->rows = parse_slk_string(ato_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    T_ASSERT(G_TestPushAbilityConfig(ato_profile));
    unit = ato_unit(0, 0, 0);
    unit->data.UnitAbilities = &ato_sorc;
    T_ASSERT(G_SetUnitAutocast(unit, ATO_SLOW, true));
    *foe = ato_unit(100, 0, 1);
    G_PauseUnit(*foe, true);
    return unit;
}

static void ato_end(atoFix_t *fix) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

static void ato_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME; level.framenum++;
        G_RunEntities(); CM_ProcessPathJobs(65536);
    }
}

/* slowoff as a script gives it: the order and its events, then what GetUnitCurrentOrder reads after. */
static uint32_t ato_slowoff(edict_t *unit) {
    uint32_t const id = G_StringOrderId("slowoff");
    T_ASSERT(G_IssueImmediateOrderById(unit, id));
    T_EQ(G_GetCurrentOrderId(unit), id); /* what its own event reads */
    G_RunEvents(); /* the frame's pass; a script's own IssueImmediateOrder runs them before it returns */
    return G_GetCurrentOrderId(unit);
}

/* p1: idle. */
TEST(wc3_autocast_toggle_order, an_idle_unit_reads_no_order_after_it) {
    atoFix_t fix;
    edict_t *foe, *unit = ato_begin(&fix, &foe);
    T_ASSERT(foe != NULL && !G_GetCurrentOrderId(unit));
    T_EQ(ato_slowoff(unit), 0);
    T_ASSERT(!G_UnitAutocastIsOn(unit, ATO_SLOW));
    ato_end(&fix);
}

/* p3: a unit walking under Move stops where it is. */
TEST(wc3_autocast_toggle_order, a_walking_unit_stops) {
    atoFix_t fix;
    edict_t *foe, *unit = ato_begin(&fix, &foe);
    vec2_t const far = { 0, 1200 };
    T_ASSERT(G_IssueUnitPointOrder(unit, "move", &far, false, 0, 0.0f));
    ato_run(3);
    T_EQ(ato_slowoff(unit), 0);
    vec2_t const at = unit->s.origin2;
    ato_run(ATO_FRAMES);
    T_FEQ(Vector2_distance(&unit->s.origin2, &at), 0.0f, 1.0f);
    ato_end(&fix);
}

/* p4: a unit attacking under an Attack order stops attacking and takes on nobody, its enemy beside it. */
TEST(wc3_autocast_toggle_order, an_ordered_attacker_stops_and_holds) {
    atoFix_t fix;
    edict_t *foe, *unit = ato_begin(&fix, &foe);
    T_ASSERT(G_IssueUnitTargetOrder(unit, "attack", foe, false, 0));
    ato_run(3);
    T_ASSERT(S_UnitAttackTarget(unit) == foe);
    T_EQ(ato_slowoff(unit), 0);
    float const life = foe->health.value;
    ato_run(ATO_FRAMES);
    T_ASSERT(S_UnitAttackTarget(unit) == NULL);
    T_ASSERT(foe->health.value >= life); /* no hit since; it regenerates */
    ato_end(&fix);
}

/* p2: a unit fighting an enemy it took on itself goes on fighting. */
TEST(wc3_autocast_toggle_order, a_unit_in_its_own_fight_fights_on) {
    atoFix_t fix;
    edict_t *foe, *unit = ato_begin(&fix, &foe);
    unit->runtime.acquisition_range = 600.0f;
    G_UnitAcquire(unit);
    T_ASSERT(S_UnitAttackTarget(unit) == foe);
    T_EQ(ato_slowoff(unit), 0);
    ato_run(ATO_FRAMES);
    T_ASSERT(S_UnitAttackTarget(unit) == foe);
    ato_end(&fix);
}

#endif

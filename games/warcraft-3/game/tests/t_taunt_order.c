#ifdef BZ_TESTS

/* Taunt gives the enemies it picks a real Attack order on the caster (#1754). 1.29.2, measured with
 * tools/parity/probes/taunt-reach.j on (4)LostTemple: each taunted Footman, Archer or Kodo Beast fired the issued
 * target order event (851983, the Giant) inside the cast and read GetUnitCurrentOrder 851983 0.1 s later. The engine
 * only gave them the Giant as an acquired target: no order, no event, current order 0. */

#include "test.h"
#include "../skills/s_skills.h"

#define TTO_TAUNT MAKEFOURCC('A', 't', 'a', 'u')
#define TTO_LIFE 5000.0f // hit points; nothing dies while a test runs
#define TTO_FRAMES 3 // frames; 0.3 s, past the cast of a spell with Cast 0

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Taunt as 1.29.2's AbilityData has it (ability_audit -raw Atau), DataA 3 instead of 10: the cap stays ten. */
static char const tto_abilities[] =
    "ID;PWXL;N;E\nB;X7;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Area1\"\nC;X6;K\"DataA1\"\nC;X7;K\"Cool1\"\n"
    "C;X1;Y2;K\"Atau\"\nC;X2;K\"Atau\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,vuln,invu\"\nC;X5;K450\nC;X6;K3\nC;X7;K15\n"
    "E\n";
static char const tto_profile[] = "[Atau]\nOrder=taunt\n";
static UnitAbilities_t const tto_giant = { .abilList = "Atau" };

typedef struct { slkTestData_t *rows, *old; } ttoFix_t;

/* A live unit of `player` on the ordinary thinker with a melee attack. */
static edict_t *tto_unit(float x, float y, uint32_t player) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), x, y);
    unit->spawn_time = G_Time(); unit->s.player = player; unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP; unit->collision = 16.0f; unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = TTO_LIFE;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 1, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.0f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    unit->unit_state->weaps_on = WC3_WEAPS_ON_SET | 1u;
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

/* Player 0's Giant with Taunt at the origin. */
static edict_t *tto_begin(ttoFix_t *fix) {
    edict_t *giant;
    reset_entities(); setup_test_world(); level.time = 1000;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    fix->rows = parse_slk_string(tto_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    T_ASSERT(G_TestPushAbilityConfig(tto_profile));
    giant = tto_unit(0, 0, 0);
    giant->data.UnitAbilities = &tto_giant;
    return giant;
}

static void tto_end(ttoFix_t *fix) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

static void tto_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME; level.framenum++;
        G_RunEntities(); CM_ProcessPathJobs(65536);
    }
}

/* The order "taunt" gives each idle enemy in Area an Attack order on the Giant; one beyond Area stays idle. */
TEST(wc3_taunt_order, the_order_turns_idle_enemies_onto_the_giant) {
    ttoFix_t fix;
    edict_t *giant = tto_begin(&fix), *near = tto_unit(250, 0, 1), *mid = tto_unit(0, 400, 1);
    edict_t *far = tto_unit(-560, 0, 1);
    T_ASSERT(G_IssueImmediateOrderById(giant, G_StringOrderId("taunt")));
    tto_run(TTO_FRAMES);
    T_EQ(G_GetCurrentOrderId(near), G_StringOrderId("attack"));
    T_EQ(G_GetCurrentOrderId(mid), G_StringOrderId("attack"));
    T_ASSERT(S_UnitAttackTarget(near) == giant || near->goalentity == giant);
    T_EQ(G_GetCurrentOrderId(far), 0u);
    tto_end(&fix);
}

/* Ten at most: the closest ten of eleven enemies in Area get the order (DataA 3 does not lower it). */
TEST(wc3_taunt_order, the_closest_ten_get_the_order) {
    ttoFix_t fix;
    edict_t *giant = tto_begin(&fix), *foe[11];
    FOR_LOOP(i, 11) foe[i] = tto_unit(0, 50.0f + 35.0f * (float)i, 1);
    T_ASSERT(G_IssueImmediateOrderById(giant, G_StringOrderId("taunt")));
    tto_run(TTO_FRAMES);
    FOR_LOOP(i, 10) T_EQ(G_GetCurrentOrderId(foe[i]), G_StringOrderId("attack"));
    T_EQ(G_GetCurrentOrderId(foe[10]), 0u);
    tto_end(&fix);
}

#endif

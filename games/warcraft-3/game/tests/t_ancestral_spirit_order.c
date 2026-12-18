#ifdef BZ_TESTS

/* A script orders Ancestral Spirit on a Tauren corpse (#1765). 1.29.2's data names no Order for Aast: its orders are
 * the class's, "ancestralspirit" (852490) and "ancestralspirittarget" (852491). 1.29.2 took both from a script and
 * revived the Tauren (tools/parity/probes/ancestral-spirit-orders.j). The engine bound neither to Aast, and the
 * 21-byte "ancestralspirittarget" did not fit an order name (UNIT_ORDER_NAME_SIZE 20), so both were refused. */

#include "test.h"
#include "../skills/s_skills.h"

#define ASO_MANA 400.0f // mana; the probe's Walker, enough for one 250 cast
#define ASO_TECH MAKEFOURCC('R', 'o', 'w', 't')
#define ASO_SPEED 270.0f // units per second; the Spirit Walker's stock speed
#define ASO_FRAMES 30 // frames; 3 s, past the Walker's cast point

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Aast as 1.29.2's AbilityData has it (ability_audit -raw Aast), DataA 0.6 instead of 1 so the life is the data's. */
static char const aso_abilities[] =
    "ID;PWXL;N;E\nB;X8;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\n"
    "C;X1;Y2;K\"Aast\"\nC;X2;K\"Aast\"\nC;X3;K\"ground,player,dead\"\nC;X4;K250\nC;X5;K30\nC;X6;K350\nC;X7;K0.6\n"
    "C;X8;K0.25\nE\n";
/* The stock profile: no Order line, as OrcAbilityFunc.txt has it. */
static char const aso_profile[] = "[Aast]\nButtonpos=2,2\n";
static UnitAbilities_t const aso_walker = { .abilList = "Aast" };
static UnitData_t const aso_dead = { .deathType = 3 };
static UnitBalance_t const aso_food = { .foodUsed = 5, .type = "Tauren" };

typedef struct { slkTestData_t *rows, *old; edict_t *walker, *tauren; int32_t tech, used; } asoFix_t;

/* A live player-0 unit on the ordinary thinker. */
static edict_t *aso_unit(cstring_t type, float x) {
    edict_t *u = alloc_test_unit(FS_SLKKey(type), x, 0);
    u->s.player = 0; u->spawn_time = level.time; u->svflags |= SVF_MONSTER;
    u->stand = unit_stand; u->die = unit_die; u->think = monster_think;
    u->movetype = MOVETYPE_STEP; u->targtype = TARG_GROUND; u->collision = 32;
    u->health.value = u->health.max_value = 1000;
    gi.LinkEntity(u);
    u->stand(u);
    return u;
}

/* Player 0's Walker at the origin and its Tauren, dead, `gap` east. */
static void aso_begin(asoFix_t *fix, float gap) {
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    fix->rows = parse_slk_string(aso_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    T_ASSERT(G_TestPushAbilityConfig(aso_profile));
    fix->tech = G_GetPlayerTechResearchedLevel(G_GetPlayerClientByNumber(0), ASO_TECH);
    G_SetPlayerTechResearched(G_GetPlayerClientByNumber(0), ASO_TECH, 2); /* Spirit Walker Master Training */
    fix->walker = aso_unit("ospw", 0);
    fix->walker->data.UnitAbilities = &aso_walker;
    fix->walker->mana.value = fix->walker->mana.max_value = ASO_MANA;
    fix->walker->unitinfo.MoveSpeed = ASO_SPEED;
    fix->tauren = aso_unit("otau", gap);
    fix->tauren->data.UnitData = &aso_dead;
    fix->tauren->data.UnitBalance = &aso_food;
    unit_die(fix->tauren, fix->walker);
    T_ASSERT(M_IsDead(fix->tauren));
    fix->used = G_GetPlayerClientByNumber(0)->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED];
    G_GetPlayerClientByNumber(0)->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = fix->used + 5; /* room for its 5; reset clears it */
}

static void aso_end(asoFix_t *fix) {
    G_SetPlayerTechResearched(G_GetPlayerClientByNumber(0), ASO_TECH, fix->tech);
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

static void aso_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME; level.framenum++;
        G_RunEntities(); CM_ProcessPathJobs(65536);
    }
}

#include "ancestral_order_edges.inc"
#include "ancestral_order_steps.inc"
#include "ancestral_order_fog.inc"

/* The target order on the corpse is taken and brings the Tauren back with DataA of its life, for Cost. */
TEST(wc3_ancestral_spirit_order, the_target_order_revives_the_corpse) {
    asoFix_t fix;
    aso_begin(&fix, 200);
    T_ASSERT(G_IssueUnitTargetOrder(fix.walker, "ancestralspirittarget", fix.tauren, false, 0));
    aso_run(ASO_FRAMES);
    T_ASSERT(!M_IsDead(fix.tauren));
    T_FEQ(fix.tauren->health.value, 600.0f, 1.0f);
    T_FEQ(fix.walker->mana.value, ASO_MANA - 250.0f, 1.0f);
    aso_end(&fix);
}

/* The immediate order finds the corpse in range itself. */
TEST(wc3_ancestral_spirit_order, the_immediate_order_revives_the_corpse) {
    asoFix_t fix;
    aso_begin(&fix, 200);
    T_ASSERT(G_IssueImmediateOrderById(fix.walker, G_StringOrderId("ancestralspirit")));
    aso_run(ASO_FRAMES);
    T_ASSERT(!M_IsDead(fix.tauren));
    aso_end(&fix);
}

/* "ancestralspirit" names no target: at a corpse it is refused, as 1.29.2 refused it. */
TEST(wc3_ancestral_spirit_order, the_plain_order_at_a_corpse_is_refused) {
    asoFix_t fix;
    aso_begin(&fix, 200);
    T_ASSERT(!G_IssueUnitTargetOrder(fix.walker, "ancestralspirit", fix.tauren, false, 0));
    aso_end(&fix);
}

/* A corpse beyond Rng is walked to, then raised: 1.29.2's Walker walked 275 toward one 700 away. */
TEST(wc3_ancestral_spirit_order, a_far_corpse_is_walked_to) {
    asoFix_t fix;
    aso_begin(&fix, 700);
    T_ASSERT(G_IssueUnitTargetOrder(fix.walker, "ancestralspirittarget", fix.tauren, false, 0));
    aso_run(ASO_FRAMES * 2);
    T_ASSERT(!M_IsDead(fix.tauren));
    T_ASSERT(fix.walker->s.origin2.x > 200.0f);
    aso_end(&fix);
}

/* Without food for the Tauren both orders are refused, as 1.29.2 refused them at food 15 of 0. */
TEST(wc3_ancestral_spirit_order, no_order_without_the_tauren_s_food) {
    asoFix_t fix;
    aso_begin(&fix, 200);
    G_GetPlayerClientByNumber(0)->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = fix.used + 4;
    T_ASSERT(!G_IssueUnitTargetOrder(fix.walker, "ancestralspirittarget", fix.tauren, false, 0));
    T_ASSERT(!G_IssueImmediateOrderById(fix.walker, G_StringOrderId("ancestralspirit")));
    aso_run(ASO_FRAMES);
    T_ASSERT(M_IsDead(fix.tauren));
    aso_end(&fix);
}

/* A queued order keeps its whole 21-byte name through a save (version 257, UNIT_ORDER_NAME_SIZE 24). */
TEST(wc3_ancestral_spirit_order, a_save_keeps_the_whole_order_name) {
    asoFix_t fix;
    cstring_t file = Test_TempPath("wc3-spirit-order-save.bin");
    aso_begin(&fix, 200);
    uint32_t const slot = fix.walker->s.number;
    T_ASSERT(G_QueueUnitOrder(fix.walker, "ancestralspirittarget", UNIT_ORDER_TARGET_ENTITY, NULL, fix.tauren, 0, 0.0f, 0));
    T_ASSERT(WriteGame(file));
    T_ASSERT(ReadGame(file));
    unitOrderQueue_t const *queue = &g_edicts[slot].orders->queue;
    T_EQ(queue->count, 1u);
    T_STREQ(queue->entries[queue->head].order, "ancestralspirittarget");
    remove(file);
    aso_end(&fix);
}

#endif

#ifdef BZ_TESTS

/* A unit-target spell ordered with no target (issue #711). Measured in 1.29.2 with probe maps aq.j, ims5.j and ims6.j
 * (docs/games/warcraft-3/raise-dead.md#script-orders): IssueImmediateOrder(u, "slow"), and so "heal", "innerfire",
 * "dispel", "polymorph", "curse", "faeriefire", "bloodlust", "purge", "cripple" and "unholyfrenzy", returned true
 * when the spell could be cast now, cast nothing and spent no mana, and the unit stopped: a moving Sorceress stood
 * and GetUnitCurrentOrder read 0. It returned false at 0 mana, on cooldown and before the spell's research; a Priest
 * already on "heal" kept it. The engine refused every one of them. Each test orders through the natives' entry point
 * (G_IssueImmediateOrderById with G_StringOrderId's id). */

#include "test.h"
#include "../skills/s_skills.h"

#define TSO(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define TSO_SLOW TSO('A', 's', 'l', 'o')
#define TSO_LUST TSO('A', 'b', 'l', 'o')
#define TSO_ROST TSO('R', 'o', 's', 't')
#define TSO_MANA 200.0f // mana; above Slow's and Bloodlust's costs
#define TSO_FRAMES 10 // frames; 1 s of walking

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);
void G_RunEntities(void);

/* Slow and Bloodlust as 1.29.2's AbilityData has them where the order reads them; Bloodlust waits for Shaman Master
 * Training (checkDep, Rost level 2 in the Shaman's upgrades). */
static char const tso_abilities[] =
    "ID;PWXL;N;E\nB;X8;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"checkDep\"\nC;X5;K\"targs1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"Cost1\"\nC;X8;K\"Cool1\"\n"
    "C;X1;Y2;K\"Aslo\"\nC;X2;K\"Aslo\"\nC;X3;K1\nC;X4;K0\nC;X5;K\"air,ground,enemy,organic\"\nC;X6;K700\n"
    "C;X7;K50\nC;X8;K1\n"
    "C;X1;Y3;K\"Ablo\"\nC;X2;K\"Ablo\"\nC;X3;K1\nC;X4;K1\nC;X5;K\"air,ground,friend,self,vuln,invu,organic\"\n"
    "C;X6;K600\nC;X7;K40\nC;X8;K1\n"
    "E\n";
static char const tso_upgrades[] =
    "ID;PWXL;N;E\nB;X2;Y2;D0\n"
    "C;X1;Y1;K\"upgradeid\"\nC;X2;K\"maxlevel\"\n"
    "C;X1;Y2;K\"Rost\"\nC;X2;K2\n"
    "E\n";
static char const tso_profile[] = "[Aslo]\nOrder=slow\n[Ablo]\nOrder=bloodlust\n";

static UnitAbilities_t const tso_sorc = { .abilList = "Aslo" };
static UnitAbilities_t const tso_shaman = { .abilList = "Ablo" };
static UnitBalance_t const tso_shaman_upgrades = { .upgrades = "Rost" };

typedef struct { slkTestData_t *abils, *upgs, *old_abils, *old_upgs; } tsoFix_t;

static void tso_install(tsoFix_t *fix) {
    reset_entities(); setup_test_world(); level.time = 1000;
    fix->abils = parse_slk_string(tso_abilities);
    fix->upgs = parse_slk_string(tso_upgrades);
    fix->old_abils = G_SetSLKRows("AbilityData", fix->abils);
    fix->old_upgs = G_SetSLKRows("UpgradeData", fix->upgs);
    T_ASSERT(G_TestPushAbilityConfig(tso_profile));
    game.clients[0].ps.number = 0;
    memset(game.clients[0].tech, 0, sizeof(game.clients[0].tech));
}

static void tso_restore(tsoFix_t *fix) {
    memset(game.clients[0].tech, 0, sizeof(game.clients[0].tech));
    G_TestPopAbilityConfig();
    G_SetSLKRows("UpgradeData", fix->old_upgs);
    G_SetSLKRows("AbilityData", fix->old_abils);
    free_slk_rows(fix->upgs);
    free_slk_rows(fix->abils);
    reset_entities(); setup_test_world();
}

/* A live, standing ground unit of player 0 at (x, 0) on the ordinary thinker, with `spells` and mana; nobody
 * acquires anyone. */
static edict_t *tso_caster(uint32_t class_id, UnitAbilities_t const *spells, float x) {
    edict_t *unit = alloc_test_unit(class_id, x, 0.0f);
    unit->spawn_time = G_Time(); unit->s.player = 0; unit->svflags |= SVF_MONSTER; unit->targtype = TARG_GROUND;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f; unit->collision = 16.0f; unit->runtime.acquisition_range = 0.0f;
    unit->health.value = unit->health.max_value = 400.0f;
    unit->mana.value = unit->mana.max_value = TSO_MANA;
    unit->data.UnitAbilities = spells;
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

static void tso_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

static bool tso_order(edict_t *unit, cstring_t order) { return G_IssueImmediateOrderById(unit, G_StringOrderId(order)); }

/* "slow" with no target is taken from a walking Sorceress: no mana spent, no cooldown, and she stands. */
TEST(wc3_targetless_spell_order, slow_is_taken_and_the_unit_stops) {
    tsoFix_t fix;
    edict_t *sorc;
    vec2_t const far = { 1500.0f, 0.0f };
    vec2_t stood;
    tso_install(&fix);
    sorc = tso_caster(TSO('h', 's', 'o', 'r'), &tso_sorc, 0.0f);
    T_ASSERT(unit_issueorder(sorc, "move", &far));
    tso_run(2);
    T_EQ(G_GetCurrentOrderId(sorc), G_StringOrderId("move"));
    T_ASSERT(sorc->s.origin2.x > 0.0f);
    T_ASSERT(tso_order(sorc, "slow"));
    T_EQ(sorc->mana.value, TSO_MANA);
    T_ASSERT(S_SpellCooldownReady(sorc, TSO_SLOW));
    T_EQ(G_GetCurrentOrderId(sorc), 0);
    stood = sorc->s.origin2;
    tso_run(TSO_FRAMES);
    T_EQ(sorc->s.origin2.x, stood.x);
    tso_restore(&fix);
}

/* At 0 mana, and with Slow on cooldown, the order is refused and the walk goes on. */
TEST(wc3_targetless_spell_order, refused_without_mana_or_on_cooldown) {
    tsoFix_t fix;
    edict_t *sorc;
    vec2_t const far = { 1500.0f, 0.0f };
    tso_install(&fix);
    sorc = tso_caster(TSO('h', 's', 'o', 'r'), &tso_sorc, 0.0f);
    T_ASSERT(unit_issueorder(sorc, "move", &far));
    sorc->mana.value = 0.0f;
    T_ASSERT(!tso_order(sorc, "slow"));
    sorc->mana.value = TSO_MANA;
    S_SpellStartCooldown(sorc, TSO_SLOW, 1);
    T_ASSERT(!tso_order(sorc, "slow"));
    T_EQ(G_GetCurrentOrderId(sorc), G_StringOrderId("move"));
    tso_restore(&fix);
}

/* Bloodlust before Shaman Master Training is refused, after it taken. */
TEST(wc3_targetless_spell_order, refused_before_its_research) {
    tsoFix_t fix;
    edict_t *shaman;
    tso_install(&fix);
    shaman = tso_caster(TSO('o', 's', 'h', 'm'), &tso_shaman, 0.0f);
    shaman->data.UnitBalance = &tso_shaman_upgrades;
    T_ASSERT(!tso_order(shaman, "bloodlust"));
    G_SetPlayerTechResearched(&game.clients[0], TSO_ROST, 2);
    T_ASSERT(tso_order(shaman, "bloodlust"));
    tso_restore(&fix);
}

/* A Sorceress already walking to slow an enemy is given "slow" again with no target: taken, and she keeps her
 * order, as a Priest on "heal" kept it. */
TEST(wc3_targetless_spell_order, a_unit_on_that_order_keeps_it) {
    tsoFix_t fix;
    edict_t *sorc, *foe;
    tso_install(&fix);
    sorc = tso_caster(TSO('h', 's', 'o', 'r'), &tso_sorc, 0.0f);
    foe = tso_caster(TSO('h', 'f', 'o', 'o'), NULL, 1200.0f);
    foe->s.player = PLAYER_NEUTRAL_AGGRESSIVE; /* the test map has no player 1 */
    T_ASSERT(G_IssueTargetOrderById(sorc, G_StringOrderId("slow"), foe));
    tso_run(2);
    T_EQ(G_GetCurrentOrderId(sorc), G_StringOrderId("slow"));
    T_ASSERT(tso_order(sorc, "slow"));
    T_EQ(G_GetCurrentOrderId(sorc), G_StringOrderId("slow"));
    tso_restore(&fix);
}

#endif

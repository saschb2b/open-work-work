#ifdef BZ_TESTS
/* The research effects raud ("Aura Data Bonus", unreal Base and Mod and an ability code), rauv ("Add Ultravision", no
 * number) and rlum ("Lumber Harvest Bonus", int Base and Mod). 1.29.2, the same rows in both games:
 * Upgraded War Drums (Rwdm) is raud 0.1 (Mod 0.1) on Aakb, whose one level has DataA 0.1, on the Kodo Beast;
 * Glyph of Ultravision (Rguv) is rauv alone, listed by the Archer (sight 1400, nsight 800) and most other units;
 * Improved and Advanced Lumber Harvesting (Rhlh, two levels) is rlum 10 and +10, on the Peasant, whose Ahar carries
 * DataB 10. Rnx2 and Rcac are non-stock: other slots, two levels, another ability's code, so no test passes on a
 * stock number, a stock slot or an upgrade id. */
#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"

void setup_test_world(void);
void reset_entities(void);
edict_t *alloc_test_unit(uint32_t code, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void harvest_start(edict_t *self, edict_t *target);
void harvest_cooldown(edict_t *ent);
void SP_monster_tree(edict_t *self);

#define ID_RWDM MAKEFOURCC('R','w','d','m')
#define ID_RGUV MAKEFOURCC('R','g','u','v')
#define ID_RHLH MAKEFOURCC('R','h','l','h')
#define ID_RNX2 MAKEFOURCC('R','n','x','2')
#define ID_RCAC MAKEFOURCC('R','c','a','c')
#define UAS_FAR 3000.0f // world units; between the two players' Kodos, past Aakb's 900 area
#define UAS_PROBE 1100.0f // world units; from an Archer to the cell it sees by day (1400) and not by night (800)

/* Rnx2 carries all three effects in slots 2-4 at two levels; Rcac's raud names Command Aura, not War Drums. */
static char const uas_upgrades[] =
    "ID;PWXL;N;EBB;Y6;X15\n"
    "C;Y1;X1;K\"upgradeid\"\nC;Y1;X2;K\"maxlevel\"\nC;Y1;X3;K\"used\"\n"
    "C;Y1;X4;K\"effect1\"\nC;Y1;X5;K\"base1\"\nC;Y1;X6;K\"mod1\"\nC;Y1;X7;K\"code1\"\n"
    "C;Y1;X8;K\"effect2\"\nC;Y1;X9;K\"base2\"\nC;Y1;X10;K\"mod2\"\n"
    "C;Y1;X11;K\"effect3\"\nC;Y1;X12;K\"base3\"\nC;Y1;X13;K\"mod3\"\nC;Y1;X14;K\"code3\"\nC;Y1;X15;K\"effect4\"\n"
    "C;Y2;X1;K\"Rwdm\"\nC;Y2;X2;K1\nC;Y2;X3;K1\nC;Y2;X4;K\"raud\"\nC;Y2;X5;K0.1\nC;Y2;X6;K0.1\nC;Y2;X7;K\"Aakb\"\n"
    "C;Y3;X1;K\"Rguv\"\nC;Y3;X2;K1\nC;Y3;X3;K1\nC;Y3;X4;K\"rauv\"\nC;Y3;X5;K\"-\"\nC;Y3;X6;K\"-\"\nC;Y3;X7;K\"_\"\n"
    "C;Y4;X1;K\"Rhlh\"\nC;Y4;X2;K2\nC;Y4;X3;K1\nC;Y4;X4;K\"rlum\"\nC;Y4;X5;K10\nC;Y4;X6;K10\nC;Y4;X7;K\"_\"\n"
    "C;Y5;X1;K\"Rnx2\"\nC;Y5;X2;K2\nC;Y5;X3;K1\nC;Y5;X4;K\"_\"\n"
    "C;Y5;X8;K\"rlum\"\nC;Y5;X9;K5\nC;Y5;X10;K7\n"
    "C;Y5;X11;K\"raud\"\nC;Y5;X12;K0.05\nC;Y5;X13;K0.1\nC;Y5;X14;K\"Aakb\"\nC;Y5;X15;K\"rauv\"\n"
    "C;Y6;X1;K\"Rcac\"\nC;Y6;X2;K1\nC;Y6;X3;K1\nC;Y6;X4;K\"raud\"\nC;Y6;X5;K0.3\nC;Y6;X6;K\"-\"\nC;Y6;X7;K\"ACac\"\nE\n";

/* Aakb and Ahar as 1.29.2 has them (the Kodo's aura, the Peasant's Harvest); ACac only for Rcac to name. */
static char const uas_abilities[] =
    "ID;PWXL;N;EBB;Y4;X11\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"Area1\"\n"
    "C;Y1;X6;K\"DataA1\"\nC;Y1;X7;K\"DataB1\"\nC;Y1;X8;K\"DataC1\"\nC;Y1;X9;K\"Rng1\"\nC;Y1;X10;K\"Dur1\"\n"
    "C;Y1;X11;K\"BuffID1\"\n"
    "C;Y2;X1;K\"Aakb\"\nC;Y2;X2;K\"Aakb\"\nC;Y2;X3;K1\nC;Y2;X4;K\"air,ground,friend,self,vuln,invu\"\n"
    "C;Y2;X5;K900\nC;Y2;X6;K0.1\nC;Y2;X7;K1\nC;Y2;X8;K1\nC;Y2;X9;K0\nC;Y2;X10;K0\nC;Y2;X11;K\"Bakb\"\n"
    "C;Y3;X1;K\"ACac\"\nC;Y3;X2;K\"ACac\"\nC;Y3;X3;K1\nC;Y3;X4;K\"air,ground,friend,self\"\n"
    "C;Y3;X5;K900\nC;Y3;X6;K0.1\nC;Y3;X7;K0\nC;Y3;X8;K0\nC;Y3;X9;K0\nC;Y3;X10;K0\nC;Y3;X11;K\"Bakb\"\n"
    "C;Y4;X1;K\"Ahar\"\nC;Y4;X2;K\"Ahar\"\nC;Y4;X3;K1\nC;Y4;X4;K\"tree,alive,dead\"\n"
    "C;Y4;X5;K900\nC;Y4;X6;K1\nC;Y4;X7;K10\nC;Y4;X8;K10\nC;Y4;X9;K116\nC;Y4;X10;K1.1\nC;Y4;X11;K\"_\"\nE\n";

static UnitAbilities_t const uas_kodo_abilities = { .abilList = "Aakb" };
static UnitAbilities_t const uas_harvest_abilities = { .abilList = "Ahar" };
static UnitBalance_t const uas_kodo = { .upgrades = "Rwdm" };
static UnitBalance_t const uas_kodo_custom = { .upgrades = "Rnx2,Rcac" };
static UnitBalance_t const uas_archer = { .upgrades = "Rema,Reib,Rguv" };
static UnitBalance_t const uas_archer_custom = { .upgrades = "Rnx2" };
static UnitBalance_t const uas_no_glyph = { .upgrades = "Rema" };
static UnitBalance_t const uas_peasant = { .upgrades = "Rhlh,Rguv" };
static UnitBalance_t const uas_peasant_custom = { .upgrades = "Rnx2" };

/* The two tables a test replaces and what was there before. */
typedef struct {
    slkTestData_t *rows[2], *old[2];
} uasFixture_t;

static cstring_t const uas_tables[2] = { "UpgradeData", "AbilityData" };
static char const *const uas_texts[2] = { uas_upgrades, uas_abilities };

static void uas_begin(uasFixture_t *fix) {
    reset_entities(); setup_test_world(); level.time = 1000;
    FOR_LOOP(i, 2) {
        fix->rows[i] = parse_slk_string(uas_texts[i]);
        fix->old[i] = G_SetSLKRows(uas_tables[i], fix->rows[i]);
        game.clients[i].ps.number = i;
        memset(game.clients[i].tech, 0, sizeof(game.clients[i].tech));
    }
    memset(level.alliances, 0, sizeof(level.alliances));
}

static void uas_end(uasFixture_t *fix) {
    reset_entities();
    FOR_LOOP(i, 2) {
        memset(game.clients[i].tech, 0, sizeof(game.clients[i].tech));
        G_SetSLKRows(uas_tables[i], fix->old[i]);
        free_slk_rows(fix->rows[i]);
    }
    setup_test_world();
}

static edict_t *uas_unit(uint32_t player, uint32_t id, float x, float y, UnitBalance_t const *balance) {
    edict_t *unit = alloc_test_unit(id, x, y);
    unit->s.player = player;
    unit->targtype = TARG_GROUND;
    unit->data.UnitBalance = balance;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .range = 90.0f);
    return unit;
}

/* What War Drums gives a unit after the aura's next refresh, which also takes in units that appeared since. */
static float uas_war_drums(edict_t *unit) {
    level.time += AURA_UPDATE_MS; level.framenum++;
    return S_WarDrumsAttackBonus(unit);
}

/* Upgraded War Drums: a Kodo's aura gives 0.1 and 0.2 once researched, for the Kodo that stands and one trained
 * later, only for the researching player's Kodos, and 0.1 again when the level is taken away. */
TEST(wc3_upgrade_aura_sight_lumber, upgraded_war_drums_raises_the_kodos_aura_bonus) {
    uasFixture_t fix;
    edict_t *kodo, *grunt, *theirs, *their_grunt, *later;

    uas_begin(&fix);
    kodo = uas_unit(0, MAKEFOURCC('o','k','o','d'), 0, 0, &uas_kodo);
    grunt = uas_unit(0, MAKEFOURCC('o','g','r','u'), 100, 0, &uas_no_glyph);
    theirs = uas_unit(1, MAKEFOURCC('o','k','o','d'), 0, UAS_FAR, &uas_kodo);
    their_grunt = uas_unit(1, MAKEFOURCC('o','g','r','u'), 100, UAS_FAR, &uas_no_glyph);
    kodo->data.UnitAbilities = theirs->data.UnitAbilities = &uas_kodo_abilities;
    T_FEQ(uas_war_drums(grunt), 0.1f, 0.001f);
    T_FEQ(uas_war_drums(their_grunt), 0.1f, 0.001f);

    G_SetPlayerTechResearched(&game.clients[0], ID_RWDM, 1);
    T_FEQ(uas_war_drums(grunt), 0.2f, 0.001f);
    T_FEQ(uas_war_drums(their_grunt), 0.1f, 0.001f);

    G_FreeEdict(kodo);
    later = uas_unit(0, MAKEFOURCC('o','k','o','d'), 0, 0, &uas_kodo);
    later->data.UnitAbilities = &uas_kodo_abilities;
    T_FEQ(uas_war_drums(grunt), 0.2f, 0.001f);

    G_SetPlayerTechResearched(&game.clients[0], ID_RWDM, 0);
    T_FEQ(uas_war_drums(grunt), 0.1f, 0.001f);
    uas_end(&fix);
}

/* Base + Mod per further level from the third slot (0.05, then 0.15); a raud that names another ability leaves
 * War Drums alone. */
TEST(wc3_upgrade_aura_sight_lumber, aura_data_research_follows_its_level_and_its_ability_code) {
    uasFixture_t fix;
    edict_t *kodo, *grunt;

    uas_begin(&fix);
    kodo = uas_unit(0, MAKEFOURCC('o','k','o','d'), 0, 0, &uas_kodo_custom);
    grunt = uas_unit(0, MAKEFOURCC('o','g','r','u'), 100, 0, &uas_no_glyph);
    kodo->data.UnitAbilities = &uas_kodo_abilities;
    G_SetPlayerTechResearched(&game.clients[0], ID_RCAC, 1);
    T_FEQ(uas_war_drums(grunt), 0.1f, 0.001f);
    G_SetPlayerTechResearched(&game.clients[0], ID_RNX2, 1);
    T_FEQ(uas_war_drums(grunt), 0.15f, 0.001f);
    G_SetPlayerTechResearched(&game.clients[0], ID_RNX2, 2);
    T_FEQ(uas_war_drums(grunt), 0.25f, 0.001f);
    uas_end(&fix);
}

/* Night falls when the clock is before dawn (6) or past dusk (18). */
static void uas_clock(bool night) {
    game.constants.gameDayHours = 24.0f;
    game.constants.gameDayLength = 480.0f;
    game.constants.dawnTimeGameHours = 6.0f;
    game.constants.duskTimeGameHours = 18.0f;
    level.timeofday = (timeOfDay_t){ 0 };
    level.timeofday.elapsed = night ? 0.0f : 240.0f;
}

/* Whether player 0 sees the cell UAS_PROBE east of a unit after the fog's next update. */
static bool uas_sees_probe(edict_t const *unit) {
    float const x = unit->s.origin2.x + UAS_PROBE, y = unit->s.origin2.y;
    G_FowUpdate();
    return level.fow.players[0].visible[G_FowWorldToCellY(y) * level.fow.width + G_FowWorldToCellX(x)] != 0;
}

/* An Archer-shaped unit (sight 1400, nsight 800) and the radius its fog reveal reaches. */
static edict_t *uas_sighted(uint32_t player, float x, float y, UnitBalance_t const *balance) {
    edict_t *unit = uas_unit(player, MAKEFOURCC('e','a','r','c'), x, y, balance);
    unit->runtime.sight_radius.day = 1400.0f;
    unit->runtime.sight_radius.night = 800.0f;
    return unit;
}

/* Glyph of Ultravision: at night an Archer sees 800, and 1400 once researched, the one that stands and one trained
 * later; a unit that does not list Rguv keeps 800; by day nothing changes; taking the level away takes it back. */
TEST(wc3_upgrade_aura_sight_lumber, glyph_of_ultravision_gives_night_the_day_sight) {
    uasFixture_t fix;
    edict_t *archer, *other, *later;

    uas_begin(&fix);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {0.0f, 0.0f}, .max = {4096.0f, 4096.0f}));
    G_FowInit(); G_FowConnectPlayer(0);
    archer = uas_sighted(0, 1024.0f, 1024.0f, &uas_archer);
    other = uas_sighted(0, 1024.0f, 3072.0f, &uas_no_glyph);
    uas_clock(false);
    T_ASSERT(uas_sees_probe(archer));
    uas_clock(true);
    T_ASSERT(!uas_sees_probe(archer));
    T_ASSERT(!uas_sees_probe(other));

    G_SetPlayerTechResearched(&game.clients[0], ID_RGUV, 1);
    T_ASSERT(uas_sees_probe(archer));
    T_ASSERT(!uas_sees_probe(other));

    G_FreeEdict(archer);
    later = uas_sighted(0, 1024.0f, 1024.0f, &uas_archer);
    T_ASSERT(uas_sees_probe(later));

    G_SetPlayerTechResearched(&game.clients[0], ID_RGUV, 0);
    T_ASSERT(!uas_sees_probe(later));
    G_FowShutdown();
    uas_end(&fix);
}

/* rauv in the fourth slot of another upgrade does the same; another player's research does nothing. */
TEST(wc3_upgrade_aura_sight_lumber, ultravision_effect_works_from_any_upgrade_and_slot) {
    uasFixture_t fix;
    edict_t *archer;

    uas_begin(&fix);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {0.0f, 0.0f}, .max = {4096.0f, 4096.0f}));
    G_FowInit(); G_FowConnectPlayer(0);
    archer = uas_sighted(0, 1024.0f, 1024.0f, &uas_archer_custom);
    uas_clock(true);
    G_SetPlayerTechResearched(&game.clients[1], ID_RNX2, 1);
    T_ASSERT(!uas_sees_probe(archer));
    G_SetPlayerTechResearched(&game.clients[0], ID_RNX2, 1);
    T_ASSERT(uas_sees_probe(archer));
    G_FowShutdown();
    uas_end(&fix);
}

/* A tree as SP_SpawnDestructable leaves one: a destructable with life to spare for a whole trip. */
static edict_t *uas_tree(float x, float y) {
    edict_t *tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), x, y);
    SP_monster_tree(tree);
    G_AddDestructable(tree);
    G_GetDestructable(tree)->item_table = (uint32_t)-1;
    tree->targtype = TARG_TREE;
    tree->health.value = tree->health.max_value = 500.0f;
    return tree;
}

/* A Peasant-shaped worker with Ahar beside a tree. */
static edict_t *uas_peasant_at(float x, UnitBalance_t const *balance) {
    edict_t *worker = uas_unit(0, MAKEFOURCC('h','p','e','a'), x, 0.0f, balance);
    worker->data.UnitAbilities = &uas_harvest_abilities;
    worker->movetype = MOVETYPE_STEP;
    worker->stand = unit_stand;
    worker->collision = 0.0f;
    worker->health.value = worker->health.max_value = 250.0f;
    unit_stand(worker);
    return worker;
}

/* The lumber one trip carries: chops (DataA 1 each) through Harvest's own swing and cooldown moves until the
 * cooldown sends the worker back instead of swinging again. */
static int32_t uas_lumber_per_trip(edict_t *worker) {
    edict_t *tree = uas_tree(worker->s.origin2.x + 20.0f, 0.0f);
    harvest_start(worker, tree);
    worker->currentmove->think(worker); /* ai_walktree: in range, harvest_swing */
    FOR_LOOP(i, 100) {
        worker->wait = 0.01f;
        worker->currentmove->think(worker); /* ai_chop */
        harvest_cooldown(worker); /* the swing's end: full goes back, else the cooldown */
        if (!worker->currentmove || strcmp(worker->currentmove->animation, "stand ready")) break;
        worker->wait = 0.01f;
        worker->currentmove->think(worker); /* ai_cooldown: harvest_swing */
    }
    return worker->harvest ? (int32_t)worker->harvest->lumber : 0;
}

/* Improved Lumber Harvesting: a Peasant carries 10, 20 after level 1 and 30 after Advanced Lumber Harvesting (level
 * 2), the worker that exists and one trained later. */
TEST(wc3_upgrade_aura_sight_lumber, lumber_harvesting_raises_what_a_peasant_carries) {
    uasFixture_t fix;

    uas_begin(&fix);
    T_EQ(uas_lumber_per_trip(uas_peasant_at(0.0f, &uas_peasant)), 10);
    G_SetPlayerTechResearched(&game.clients[0], ID_RHLH, 1);
    T_EQ(uas_lumber_per_trip(uas_peasant_at(400.0f, &uas_peasant)), 20);
    G_SetPlayerTechResearched(&game.clients[0], ID_RHLH, 2);
    T_EQ(uas_lumber_per_trip(uas_peasant_at(800.0f, &uas_peasant)), 30);
    T_EQ(uas_lumber_per_trip(uas_peasant_at(1200.0f, &uas_no_glyph)), 10); /* does not list Rhlh */
    uas_end(&fix);
}

/* An existing worker's trip grows at once, from the second slot of another upgrade: 5, then 5 + 7. */
TEST(wc3_upgrade_aura_sight_lumber, lumber_research_reaches_existing_workers_by_level) {
    uasFixture_t fix;
    edict_t *worker;

    uas_begin(&fix);
    worker = uas_peasant_at(0.0f, &uas_peasant_custom);
    G_SetPlayerTechResearched(&game.clients[0], ID_RNX2, 1);
    T_EQ(uas_lumber_per_trip(worker), 15);
    S_SetCarriedResource(worker, RETURN_RESOURCE_LUMBER, 0);
    G_SetPlayerTechResearched(&game.clients[0], ID_RNX2, 2);
    T_EQ(uas_lumber_per_trip(worker), 22);
    uas_end(&fix);
}
#endif

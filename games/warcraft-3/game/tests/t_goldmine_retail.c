#ifdef BZ_TESTS
#include "test.h"
#include "../skills/s_skills.h"
#include "core/map_control.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);
void blight_mine_think(edict_t *mine);
void harvestgold_walkback(edict_t *ent);

static char const goldmine_retail_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\nC;X5;K\"DataC1\"\nC;X6;K\"DataD1\"\n"
    "C;X1;Y2;K\"Agld\"\nC;X2;K\"Agld\"\nC;X3;K12500\nC;X4;K1\nC;X5;K1\nC;X6;K0\n"
    "C;X1;Y3;K\"Abgm\"\nC;X2;K\"Abgm\"\nC;X3;K10\nC;X4;K1\nC;X5;K5\nC;X6;K200\n"
    "C;X1;Y4;K\"Aaha\"\nC;X2;K\"Aaha\"\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K0\n"
    "C;X1;Y5;K\"Aegm\"\nC;X2;K\"Aegm\"\nC;X3;K10\nC;X4;K1\nC;X5;K0\nC;X6;K0\n"
    "C;X1;Y6;K\"Aenc\"\nC;X2;K\"Aenc\"\nC;X3;K5\nC;X4;K0\nC;X5;K0\nC;X6;K0\n"
    "C;X1;Y7;K\"A0hr\"\nC;X2;K\"Ahar\"\nC;X3;K1\nC;X4;K10\nC;X5;K25\nC;X6;K0\n"
    "E\n";

/* A Haunted Gold Mine of player 0 on a Gold Mine with `gold` left, with `acolytes` at work since time 0. */
static edict_t *gmr_haunted(int32_t gold, uint32_t acolytes) {
    static UnitAbilities_t const ab_gld = { .abilList = "Agld" };
    static UnitAbilities_t const ab_bgm = { .abilList = "Abgm" };
    static UnitAbilities_t const ab_aha = { .abilList = "Aaha" };
    gameClient_t *client = &game.clients[0];
    edict_t *parent, *haunted, *aco;

    reset_entities(); setup_test_world(); level.time = 0;
    parent = alloc_test_unit(MAKEFOURCC('n','g','o','l'), 0, 0);
    haunted = alloc_test_unit(MAKEFOURCC('u','g','o','l'), 0, 0);
    parent->data.UnitAbilities = &ab_gld; parent->resources = gold; parent->health.value = parent->health.max_value = 9600.0f;
    haunted->data.UnitAbilities = &ab_bgm; haunted->s.player = client->ps.number;
    haunted->health.value = haunted->health.max_value = 1000.0f;
    T_ASSERT(S_MineOverlayBind(haunted, parent));

    FOR_LOOP(i, acolytes) {
        aco = alloc_test_unit(MAKEFOURCC('u','a','c','o'), 0, 0);
        aco->data.UnitAbilities = &ab_aha;
        aco->s.player = client->ps.number;
        aco->stand = unit_stand; aco->collision = 16.0f; aco->unitinfo.MoveSpeed = 100.0f;
        unit_stand(aco);
        T_ASSERT(S_AcolyteHarvestOrder(aco, haunted));
        aco->currentmove->think(aco);
        T_ASSERT(S_AcolyteHarvestIsActive(aco));
    }
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    return haunted;
}

TEST(wc3_goldmine_retail, haunted_mine_scales_linearly_with_acolyte_count_and_collapses_on_depletion) {
    slkTestData_t *rows = parse_slk_string(goldmine_retail_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    gameClient_t *client = &game.clients[0];
    edict_t *haunted = gmr_haunted(20, 3), *parent = G_GetMineOverlay(haunted)->parent;

    /* 3 Acolytes out of 5: retail interval = 1000ms * 5 / 3 = 1667ms (6 g/s), NOT 1000ms (10 g/s). */
    level.time = 1666;
    blight_mine_think(haunted);
    T_EQ(haunted->resources, 20);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 0);

    level.time = 1667;
    blight_mine_think(haunted);
    T_EQ(haunted->resources, 10);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 10);

    /* The last 10 gold: 1.29.2 sends the Acolytes away, takes 50 life at once and 50 more each second, and the mine
     * and the one under it die with the last of it (mine-last-life.j, mine-last-gold.j). */
    level.time = 3334;
    blight_mine_think(haunted);
    T_EQ(haunted->resources, 0);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 20);
    T_FEQ(haunted->health.value, 950, 0.01f);
    FILTER_EDICTS(worker, worker->inuse && worker->class_id == MAKEFOURCC('u','a','c','o'))
        T_ASSERT(!S_AcolyteHarvestIsActive(worker));
    level.time += 999;
    blight_mine_think(haunted);
    T_FEQ(haunted->health.value, 950, 0.01f);
    level.time++;
    blight_mine_think(haunted);
    T_FEQ(haunted->health.value, 900, 0.01f);
    FOR_LOOP(i, 17) level.time += 1000, blight_mine_think(haunted);
    T_ASSERT(!M_IsDead(haunted) && !M_IsDead(parent));
    level.time += 1000;
    blight_mine_think(haunted);
    T_ASSERT(M_IsDead(haunted) && M_IsDead(parent));
    T_ASSERT(parent->s.renderfx & RF_HIDDEN); /* never seen again, and it keeps its number */
    T_EQ(parent->resources, 20);

    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* #2139: an Insane computer gets 20 gold for each 10 that its mine loses, and 10 for the last 5 (insane-income.j). */
TEST(wc3_goldmine_retail, an_insane_computers_mine_loses_the_ordinary_gold) {
    slkTestData_t *rows = parse_slk_string(goldmine_retail_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    gameClient_t *client = &game.clients[0];
    edict_t *haunted = gmr_haunted(15, 5);
    client->jass.controller = MAP_CONTROL_COMPUTER;
    client->jass.ai_difficulty = WC3_AI_DIFFICULTY_INSANE;

    level.time = 1000;
    blight_mine_think(haunted);
    T_EQ(haunted->resources, 5);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 20);
    level.time = 2000;
    blight_mine_think(haunted);
    T_EQ(haunted->resources, 0);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 30);

    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* Gold that a script takes away while Acolytes work is missed only when their next load is due (mine-last-gold.j). */
TEST(wc3_goldmine_retail, acolytes_stay_at_an_emptied_mine_until_their_next_load) {
    slkTestData_t *rows = parse_slk_string(goldmine_retail_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *haunted = gmr_haunted(5000, 2), *worker = NULL;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('u','a','c','o')) worker = ent;

    haunted->resources = 0;
    level.time = 2499;
    if (worker) worker->currentmove->think(worker);
    blight_mine_think(haunted);
    T_ASSERT(worker && S_AcolyteHarvestIsActive(worker));
    T_FEQ(haunted->health.value, 1000, 0.01f);
    level.time = 2500;
    blight_mine_think(haunted);
    T_ASSERT(worker && !S_AcolyteHarvestIsActive(worker));
    T_FEQ(haunted->health.value, 950, 0.01f);
    /* A mine that has gold again is worked again and stops falling apart. */
    haunted->resources = 100;
    level.time = 10000;
    blight_mine_think(haunted);
    T_FEQ(haunted->health.value, 950, 0.01f);
    T_ASSERT(worker && S_AcolyteHarvestOrder(worker, haunted));

    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* 1.29.2 lets a Haunted and an Entangled Mine without gold stand as long as nobody works them (mine-runs-out.j). Both
 * died in their next update here. */
TEST(wc3_goldmine_retail, an_empty_mine_that_nobody_works_stands) {
    slkTestData_t *rows = parse_slk_string(goldmine_retail_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    static UnitAbilities_t const ab_egm = { .abilList = "Aegm,Aenc" };
    FOR_LOOP(kind, 2) {
        edict_t *mine = gmr_haunted(0, 0), *parent = G_GetMineOverlay(mine)->parent;
        if (kind) mine->data.UnitAbilities = &ab_egm, mine->think = monster_think;
        for (level.time = 0; level.time < 10000; level.time += FRAMETIME) kind ? G_RunEntity(mine) : blight_mine_think(mine);
        T_ASSERT(!M_IsDead(mine) && !M_IsDead(parent));
        T_FEQ(mine->health.value, 1000, 0.01f);
    }
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

TEST(wc3_goldmine_retail, worker_uses_authored_ahar_dataC_gold_capacity) {
    slkTestData_t *rows = parse_slk_string(goldmine_retail_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    static UnitAbilities_t const ab_gld = { .abilList = "Agld" };
    static UnitAbilities_t const ab_worker = { .abilList = "A0hr" };
    edict_t *mine, *worker;
    goldMine_t *gmine, *wmine;

    reset_entities(); setup_test_world(); level.time = 0;
    mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), 0, 0);
    worker = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 0, 0);
    mine->data.UnitAbilities = &ab_gld; mine->resources = 100; mine->health.value = mine->health.max_value = 9600.0f;
    worker->data.UnitAbilities = &ab_worker; worker->stand = unit_stand; worker->s.player = 0;
    gmine = G_AddGoldMine(mine); gmine->occupants = 1;
    wmine = G_AddGoldMine(worker); wmine->mine = mine; wmine->mine_spawn_time = mine->spawn_time;

    harvestgold_walkback(worker);
    /* Custom A0hr has DataC1=25: worker extracts 25 gold instead of global 10. */
    T_EQ(mine->resources, 75);
    T_NOT_NULL(worker->harvest);
    T_EQ(worker->harvest->gold, 25);

    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}
#endif

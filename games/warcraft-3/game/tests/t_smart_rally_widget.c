#ifdef BZ_TESTS
#include "t_utils.h"
#include "../player/click_target.h"

static UnitProfile_t const smart_rally_barracks = { .trains = "hfoo" };
static UnitProfile_t const smart_rally_hall = { .trains = "hpea" };
static UnitAbilities_t const smart_rally_mine = { .abilList = "Agld" };
static UnitAbilities_t const smart_rally_worker = { .abilList = "Ahar" };
static char const smart_rally_abilities[] =
    "ID;PWXL;N;EBB;Y3;X5\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataB1\"\nC;Y1;X5;K\"DataC1\"\n"
    "C;Y2;X1;K\"Agld\"\nC;Y2;X2;K\"Agld\"\nC;Y2;X3;K12500\nC;Y2;X4;K1\nC;Y2;X5;K5\n"
    "C;Y3;X1;K\"Ahar\"\nC;Y3;X2;K\"Ahar\"\nC;Y3;X5;K10\nE\n";

static edict_t *smart_rally_unit(uint32_t type, uint32_t player, float x, float y) {
    edict_t *unit = alloc_test_unit(type, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->health.value = unit->health.max_value = 420.0f;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->stand = unit_stand;
    unit_stand(unit);
    gi.LinkEntity(unit);
    return unit;
}

static edict_t *smart_rally_setup(void) {
    setup_test_world();
    mapInfo_t *map = (mapInfo_t *)level.mapinfo;
    map->players[0].playerType = kPlayerTypeHuman;
    map->players[2].playerType = kPlayerTypeComputer;
    edict_t *clent = &g_edicts[0];
    clent->client = &game.clients[0];
    clent->inuse = clent->client->connected = true;
    clent->client->ps.number = 0;
    T_ASSERT(run_test_jass(
        "function CheckRally takes unit building, unit target, real x, real y returns nothing\n"
        "    local location p = GetUnitRallyPoint(building)\n"
        "    call BJassAssert(GetUnitRallyUnit(building) == target, \"rally unit identity\")\n"
        "    call BJassAssert(GetLocationX(p) == x and GetLocationY(p) == y, \"rally point coordinates\")\n"
        "    call RemoveLocation(p)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "endfunction\n"));
    return clent;
}

static void smart_rally_click(edict_t *clent, edict_t *producer, edict_t *target) {
    char number[16];
    snprintf(number, sizeof(number), "%u", (unsigned)target->s.number);
    G_SelectEntity(clent->client, producer);
    T_ASSERT(G_ClickTarget(clent->client, target->s.number) == target);
    G_ClientCommand(clent, 4, (cstring_t[]){ "smart", number, "516", "128" });
}

static void smart_rally_readback(edict_t *producer, edict_t *target, float x, float y) {
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "CheckRally"));
    jass_pushlighthandle(level.vm, producer, "unit");
    jass_pushlighthandle(level.vm, target, "unit");
    jass_pushnumber(level.vm, x);
    jass_pushnumber(level.vm, y);
    jass_call(level.vm, 4);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

static void smart_rally_check_handoff(edict_t *producer, edict_t *trainee) {
    vec2_t point = { 0 };
    T_ASSERT(G_ApplyRallyOrder(producer, trainee));
    T_ASSERT(G_GetIssuedOrderPoint(trainee, &point));
    T_NULL(G_GetIssuedOrderTarget(trainee));
    T_FEQ(point.x, 512.0f, 0.01f);
    T_FEQ(point.y, 128.0f, 0.01f);
}

TEST(wc3_smart_rally_widget, enemy_click_sets_a_point_for_the_barracks_and_its_footman) {
    edict_t *clent = smart_rally_setup();
    edict_t *bar = smart_rally_unit(MAKEFOURCC('h','b','a','r'), 0, -320.0f, 128.0f);
    edict_t *enemy = smart_rally_unit(MAKEFOURCC('h','f','o','o'), 2, 512.0f, 128.0f);
    edict_t *trained = smart_rally_unit(MAKEFOURCC('h','f','o','o'), 0, -224.0f, 128.0f);
    bar->data.UnitProfile = &smart_rally_barracks;
    smart_rally_click(clent, bar, enemy);
    smart_rally_readback(bar, NULL, 512.0f, 128.0f);
    smart_rally_check_handoff(bar, trained);
}

TEST(wc3_smart_rally_widget, ordinary_neutral_mine_click_sets_a_point_and_scripted_mining_still_works) {
    edict_t *clent = smart_rally_setup();
    slkTestData_t *rows = parse_slk_string(smart_rally_abilities);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *bar = smart_rally_unit(MAKEFOURCC('h','b','a','r'), 0, -320.0f, 128.0f);
    edict_t *mine = smart_rally_unit(MAKEFOURCC('n','g','o','l'), PLAYER_NEUTRAL_PASSIVE, 512.0f, 128.0f);
    edict_t *trained = smart_rally_unit(MAKEFOURCC('h','f','o','o'), 0, -224.0f, 128.0f);
    edict_t *hall = smart_rally_unit(MAKEFOURCC('h','t','o','w'), 0, -320.0f, -128.0f);
    edict_t *worker = smart_rally_unit(MAKEFOURCC('h','p','e','a'), 0, -224.0f, -128.0f);
    bar->data.UnitProfile = &smart_rally_barracks;
    mine->data.UnitAbilities = &smart_rally_mine;
    mine->resources = 12500;
    hall->data.UnitProfile = &smart_rally_hall;
    worker->data.UnitAbilities = &smart_rally_worker;
    T_ASSERT(S_GoldMineCanHarvest(mine));
    smart_rally_click(clent, bar, mine);
    smart_rally_readback(bar, NULL, 512.0f, 128.0f);
    smart_rally_check_handoff(bar, trained);

    smart_rally_click(clent, hall, mine);
    T_EQ(G_ResolveRallyTarget(hall, NULL, NULL), RALLY_TARGET_POINT);
    smart_rally_check_handoff(hall, worker);
    T_ASSERT(unit_issuetargetorder(hall, "setrally", mine));
    T_ASSERT(G_ApplyRallyOrder(hall, worker));
    T_ASSERT(worker->orders->resource_goal == mine);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif

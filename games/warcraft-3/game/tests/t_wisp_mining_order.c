#ifdef BZ_TESTS
#include "t_utils.h"

static char const wmo_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\n"
    "C;X5;K\"Rng1\"\nC;X6;K\"targs1\"\nC;X7;K\"Dur1\"\n"
    "C;X1;Y2;K\"Agld\"\nC;X2;K\"Agld\"\nC;X3;K12500\nC;X4;K1\n"
    "C;X1;Y3;K\"Aegm\"\nC;X2;K\"Aegm\"\nC;X3;K10\nC;X4;K1\n"
    "C;X1;Y4;K\"Aenc\"\nC;X2;K\"Aenc\"\nC;X3;K5\nC;X5;K120\nC;X6;K\"ground,player,invu,vuln\"\n"
    "C;X1;Y5;K\"Aloa\"\nC;X2;K\"Aloa\"\nC;X5;K120\n"
    "C;X1;Y6;K\"Acar\"\nC;X2;K\"Acar\"\nC;X3;K5\nC;X5;K120\nC;X6;K\"ground,player,invu,vuln\"\n"
    "C;X1;Y7;K\"Awha\"\nC;X2;K\"Awha\"\nC;X3;K5\nC;X5;K900\nC;X7;K8\n"
    "E\n";

static UnitBalance_t const wmo_balance = { .collision = 50 };
static UnitAbilities_t const wmo_parent_abilities = { .abilList = "Agld" };
static UnitAbilities_t const wmo_mine_abilities = { .abilList = "Aenc,Aegm,Aloa" };
static UnitAbilities_t const wmo_zeppelin_abilities = { .abilList = "Acar,Aloa" };
static UnitAbilities_t const wmo_wisp_abilities = { .abilList = "Awha" };

static edict_t *wmo_actor(uint32_t type, float x, float y, UnitAbilities_t const *abilities) {
    edict_t *ent = alloc_test_unit(type, x, y);
    ent->data.UnitAbilities = abilities;
    ent->data.UnitBalance = &wmo_balance;
    ent->health.max_value = ent->health.value = 120;
    ent->s.player = game.clients[0].ps.number;
    ent->svflags |= SVF_MONSTER;
    ent->stand = unit_stand;
    ent->die = unit_die;
    ent->think = monster_think;
    ent->targtype = TARG_GROUND;
    unit_stand(ent);
    gi.LinkEntity(ent);
    return ent;
}

static edict_t *wmo_wisp(float x, float y) {
    edict_t *ent = wmo_actor(MAKEFOURCC('e', 'w', 's', 'p'), x, y, &wmo_wisp_abilities);
    ent->movetype = MOVETYPE_STEP;
    ent->collision = 16;
    ent->unitinfo.MoveSpeed = 270;
    return ent;
}

static void wmo_begin(slkTestData_t **rows, slkTestData_t **old) {
    reset_entities();
    setup_test_world();
    level.time = 0;
    *rows = parse_slk_string(wmo_slk);
    *old = G_SetSLKRows("AbilityData", *rows);
    T_ASSERT(run_test_jass(
        "globals\n"
        "    integer wmo_events = 0\n"
        "    unit wmo_mine = null\n"
        "endglobals\n"
        "function WmoEvent takes nothing returns nothing\n"
        "    set wmo_events = wmo_events + 1\n"
        "    call BJassAssert(GetIssuedOrderId() == 852018 and GetOrderTargetUnit() == wmo_mine, \"issued Harvest\")\n"
        "endfunction\n"
        "function WmoWatch takes unit wisp, unit mine returns nothing\n"
        "    local trigger t = CreateTrigger()\n"
        "    set wmo_mine = mine\n"
        "    call TriggerRegisterUnitEvent(t, wisp, ConvertUnitEvent(77))\n"
        "    call TriggerAddAction(t, function WmoEvent)\n"
        "endfunction\n"
        "function WmoCheck takes unit which, integer order, integer events returns nothing\n"
        "    call BJassAssert(GetUnitCurrentOrder(which) == order, \"script current order\")\n"
        "    call BJassAssert(wmo_events == events, \"issued event count\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "endfunction\n"));
}

static void wmo_check(edict_t *actor, uint32_t order, uint32_t events) {
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "WmoCheck"));
    jass_pushlighthandle(level.vm, actor, "unit");
    jass_pushinteger(level.vm, order);
    jass_pushinteger(level.vm, events);
    jass_call(level.vm, 3);
    bool const failed = jass_rterror_pending(level.vm);
    if (failed) {
        fprintf(stderr, "%s\n", jass_rterror_message(level.vm));
        jass_rterror_clear(level.vm);
    }
    T_ASSERT(!failed);
}

static edict_t *wmo_mine(edict_t **parent) {
    *parent = wmo_actor(MAKEFOURCC('n', 'g', 'o', 'l'), 512, 512, &wmo_parent_abilities);
    (*parent)->resources = 12500;
    edict_t *mine = wmo_actor(MAKEFOURCC('e', 'g', 'o', 'l'), 512, 512, &wmo_mine_abilities);
    mine->aiflags |= AI_IMMOBILE;
    T_ASSERT(S_MineOverlayBind(mine, *parent));
    return mine;
}

static void wmo_end(slkTestData_t *rows, slkTestData_t *old) {
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

#include "wisp_script_move.inc"
#include "wisp_target_cargo.inc"
#include "t_wisp_board_income.inc"
#include "t_wisp_first_gold.inc"
#include "t_wisp_departure.inc"

TEST(wc3_wisp_mining_order, harvest_readback_survives_boarding_and_load_until_depletion) {
    slkTestData_t *rows, *old;
    edict_t *parent;
    cstring_t path = Test_TempPath("wisp-mining-order.bin");
    wmo_begin(&rows, &old);
    edict_t *mine = wmo_mine(&parent);
    edict_t *wisp = wmo_wisp(762, 512);
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "WmoWatch"));
    jass_pushlighthandle(level.vm, wisp, "unit");
    jass_pushlighthandle(level.vm, mine, "unit");
    jass_call(level.vm, 2);

    T_ASSERT(G_IssueUnitTargetOrder(wisp, "harvest", mine, false, wisp->s.player));
    G_RunEventsNow();
    T_ASSERT(!S_CargoTransportForUnit(wisp));
    wmo_check(wisp, G_OrderId("harvest"), 1);
    FOR_LOOP(i, 20) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    T_EQ(S_CargoTransportForUnit(wisp), mine);
    T_EQ(G_GetCurrentOrderId(wisp), 0u);
    wmo_check(wisp, G_OrderId("harvest"), 1);

    T_ASSERT(WriteGame(path));
    T_ASSERT(ReadGame(path));
    /* Reload resolves data tables by rawcode. Reattach the synthetic ability rows. */
    mine->data.UnitAbilities = &wmo_mine_abilities;
    parent->data.UnitAbilities = &wmo_parent_abilities;
    wisp->data.UnitAbilities = &wmo_wisp_abilities;
    T_EQ(S_CargoTransportForUnit(wisp), mine);
    wmo_check(wisp, G_OrderId("harvest"), 1);
    uint32_t const mine_spawn_time = mine->spawn_time;
    mine->spawn_time++;
    wmo_check(wisp, 0, 1);
    mine->spawn_time = mine_spawn_time;
    parent->resources = 10;
    FOR_LOOP(i, 60) {
        level.time += FRAMETIME;
        G_RunEntities();
        G_RunEventsNow(); /* the `stop` of a Wisp put out is over after its event (#3286) */
    }
    T_EQ(parent->resources, 0u);
    T_ASSERT(!S_CargoTransportForUnit(wisp));
    T_ASSERT(!(wisp->s.renderfx & RF_HIDDEN));
    wmo_check(wisp, 0, 1);
    remove(path);
    wmo_end(rows, old);
}

TEST(wc3_wisp_mining_order, explicit_load_and_script_hide_do_not_claim_harvest) {
    slkTestData_t *rows, *old;
    edict_t *parent;
    wmo_begin(&rows, &old);
    edict_t *mine = wmo_mine(&parent);
    edict_t *mine_passenger = wmo_wisp(640, 512);
    edict_t *zeppelin = wmo_actor(MAKEFOURCC('n', 'z', 'e', 'p'), 512, 880, &wmo_zeppelin_abilities);
    edict_t *passenger = wmo_wisp(512, 880);
    edict_t *script_hidden = wmo_wisp(768, 512);

    T_ASSERT(G_IssueUnitTargetOrder(mine, "load", mine_passenger, false, mine->s.player));
    T_EQ(S_CargoTransportForUnit(mine_passenger), mine);
    wmo_check(mine_passenger, 0, 0);
    vec2_t const target = {900, 512};
    T_ASSERT(G_IssueUnitPointOrder(mine_passenger, "move", &target, false, mine_passenger->s.player, 0));
    wmo_check(mine_passenger, G_OrderId("move"), 0);
    T_ASSERT(G_IssueUnitTargetOrder(zeppelin, "load", passenger, false, zeppelin->s.player));
    level.time += FRAMETIME;
    G_RunEntities();
    T_EQ(S_CargoTransportForUnit(passenger), zeppelin);
    wmo_check(passenger, 0, 0);
    T_ASSERT(G_IssueUnitTargetOrder(script_hidden, "harvest", mine, false, script_hidden->s.player));
    G_EndCurrentOrder(script_hidden);
    script_hidden->s.renderfx |= RF_HIDDEN;
    T_ASSERT(!S_CargoTransportForUnit(script_hidden));
    wmo_check(script_hidden, 0, 0);

    wmo_end(rows, old);
}

TEST(wc3_wisp_mining_order, reloading_a_former_harvester_does_not_restore_harvest) {
    slkTestData_t *rows, *old;
    edict_t *parent;
    wmo_begin(&rows, &old);
    edict_t *mine = wmo_mine(&parent);
    edict_t *wisp = wmo_wisp(762, 512);

    T_ASSERT(G_IssueUnitTargetOrder(wisp, "harvest", mine, false, wisp->s.player));
    FOR_LOOP(i, 20) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    T_EQ(S_CargoTransportForUnit(wisp), mine);
    wmo_check(wisp, G_OrderId("harvest"), 0);
    S_CargoReleaseUnit(wisp);
    T_ASSERT(!S_CargoTransportForUnit(wisp));
    wmo_check(wisp, 0, 0);
    T_ASSERT(G_IssueUnitTargetOrder(mine, "load", wisp, false, mine->s.player));
    T_EQ(S_CargoTransportForUnit(wisp), mine);
    wmo_check(wisp, 0, 0);

    S_CargoReleaseUnit(wisp);
    T_ASSERT(G_IssueUnitTargetOrder(wisp, "harvest", mine, false, wisp->s.player));
    T_EQ(S_CargoTransportForUnit(wisp), mine); /* This time it is already in boarding range. */
    G_EndCurrentOrder(wisp);
    wmo_check(wisp, G_OrderId("harvest"), 0);

    wmo_end(rows, old);
}
#endif

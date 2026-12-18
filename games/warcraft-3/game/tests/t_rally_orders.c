#ifdef BZ_TESTS
/*
 * t_rally_orders.c — retail 1.29.2 parity tests for issue #2875:
 *   - idle, upgrading and constructing rally-capable buildings expose CmdRally and accept right-click, Rally-button
 *     and scripted setrally/smart orders; non-rally buildings reject all of them;
 *   - target-rally publishes EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER (smart 851971 / setrally 851980) for right-click,
 *     Rally button and script, including Gold Mine / enemy point conversion and self-rally reset;
 *   - Rally button sets CURSOR_INPUT_MINIMAP_POINT so minimap left-clicks issue setrally (851980);
 *   - rally targets persist across building upgrade and construction completion (including Footmen Frenzy urev=1).
 */

#include "t_utils.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
#include "../player/click_target.h"
#include "../units/construction_finish.h"
#include "../units/upgrade_progress.h"

static UnitProfile_t const rlo_barracks_profile = { .trains = "hfoo" };
static UnitProfile_t const rlo_hall_profile = { .trains = "hpea", .upgrade = "hkee" };
static UnitProfile_t const rlo_keep_profile = { .trains = "hpea" };
static UnitProfile_t const rlo_ff_tier1_profile = { .revive = "1", .upgrade = "hkee" };
static UnitProfile_t const rlo_ff_tier2_profile = { .revive = "1" };
static UnitProfile_t const rlo_blacksmith_profile = { .researches = "Rhme", .upgrade = "hkee" };
static UnitAbilities_t const rlo_mine_abilities = { .abilList = "Agld" };
static char const rlo_cmd_txt[] =
    "[CmdRally]\nArt=BTNRallyPoint.blp\nButtonpos=3,1\nTip=Set Rally Point\nHotkey=Y\n"
    "[CmdCancelBuild]\nArt=BTNCancel.blp\nButtonpos=3,2\nTip=Cancel\n";
static char const rlo_slk_abilities[] =
    "ID;PWXL;N;EBB;Y2;X5\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataB1\"\nC;Y1;X5;K\"DataC1\"\n"
    "C;Y2;X1;K\"Agld\"\nC;Y2;X2;K\"Agld\"\nC;Y2;X3;K12500\nC;Y2;X4;K1\nC;Y2;X5;K5\nE\n";

static char const rlo_jass[] =
    "globals\n"
    "    integer rlo_pt_count = 0\n"
    "    integer rlo_pt_ord = 0\n"
    "    real rlo_pt_x = 0.0\n"
    "    real rlo_pt_y = 0.0\n"
    "    integer rlo_tgt_count = 0\n"
    "    integer rlo_tgt_ord = 0\n"
    "    unit rlo_tgt_unit = null\n"
    "    destructable rlo_tgt_dest = null\n"
    "    real rlo_q_x = 0.0\n"
    "    real rlo_q_y = 0.0\n"
    "    unit rlo_q_ru = null\n"
    "    destructable rlo_q_rd = null\n"
    "    integer rlo_q_cur = 0\n"
    "endglobals\n"
    "function RloReset takes nothing returns nothing\n"
    "    set rlo_pt_count = 0\n"
    "    set rlo_pt_ord = 0\n"
    "    set rlo_pt_x = 0.0\n"
    "    set rlo_pt_y = 0.0\n"
    "    set rlo_tgt_count = 0\n"
    "    set rlo_tgt_ord = 0\n"
    "    set rlo_tgt_unit = null\n"
    "    set rlo_tgt_dest = null\n"
    "endfunction\n"
    "function RloOnPt takes nothing returns nothing\n"
    "    set rlo_pt_count = rlo_pt_count + 1\n"
    "    set rlo_pt_ord = GetIssuedOrderId()\n"
    "    set rlo_pt_x = GetOrderPointX()\n"
    "    set rlo_pt_y = GetOrderPointY()\n"
    "endfunction\n"
    "function RloOnTgt takes nothing returns nothing\n"
    "    set rlo_tgt_count = rlo_tgt_count + 1\n"
    "    set rlo_tgt_ord = GetIssuedOrderId()\n"
    "    set rlo_tgt_unit = GetOrderTargetUnit()\n"
    "    set rlo_tgt_dest = GetOrderTargetDestructable()\n"
    "endfunction\n"
    "function RloQueryRally takes unit b returns nothing\n"
    "    local location p = GetUnitRallyPoint(b)\n"
    "    set rlo_q_x = GetLocationX(p)\n"
    "    set rlo_q_y = GetLocationY(p)\n"
    "    set rlo_q_ru = GetUnitRallyUnit(b)\n"
    "    set rlo_q_rd = GetUnitRallyDestructable(b)\n"
    "    set rlo_q_cur = GetUnitCurrentOrder(b)\n"
    "    call RemoveLocation(p)\n"
    "endfunction\n"
    "function RloScriptPt takes unit b, integer ord, real x, real y returns nothing\n"
    "    call IssuePointOrderById(b, ord, x, y)\n"
    "endfunction\n"
    "function RloScriptTgt takes unit b, integer ord, widget w returns nothing\n"
    "    call IssueTargetOrderById(b, ord, w)\n"
    "endfunction\n"
    "function RloPtCount takes nothing returns integer\n    return rlo_pt_count\nendfunction\n"
    "function RloPtOrd takes nothing returns integer\n    return rlo_pt_ord\nendfunction\n"
    "function RloPtX takes nothing returns real\n    return rlo_pt_x\nendfunction\n"
    "function RloPtY takes nothing returns real\n    return rlo_pt_y\nendfunction\n"
    "function RloTgtCount takes nothing returns integer\n    return rlo_tgt_count\nendfunction\n"
    "function RloTgtOrd takes nothing returns integer\n    return rlo_tgt_ord\nendfunction\n"
    "function RloTgtUnit takes nothing returns unit\n    return rlo_tgt_unit\nendfunction\n"
    "function RloTgtDest takes nothing returns destructable\n    return rlo_tgt_dest\nendfunction\n"
    "function RloQX takes nothing returns real\n    return rlo_q_x\nendfunction\n"
    "function RloQY takes nothing returns real\n    return rlo_q_y\nendfunction\n"
    "function RloQRu takes nothing returns unit\n    return rlo_q_ru\nendfunction\n"
    "function RloQRd takes nothing returns destructable\n    return rlo_q_rd\nendfunction\n"
    "function RloQCur takes nothing returns integer\n    return rlo_q_cur\nendfunction\n"
    "function main takes nothing returns nothing\n"
    "    local trigger tp = CreateTrigger()\n"
    "    local trigger tt = CreateTrigger()\n"
    "    call TriggerRegisterPlayerUnitEvent(tp, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
    "    call TriggerAddAction(tp, function RloOnPt)\n"
    "    call TriggerRegisterPlayerUnitEvent(tt, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)\n"
    "    call TriggerAddAction(tt, function RloOnTgt)\n"
    "endfunction\n";

static int32_t rlo_jint(cstring_t fn) {
    int32_t v = 0;
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, fn));
    jass_call(level.vm, 0);
    v = jass_checkinteger(level.vm, -1);
    jass_pop(level.vm, 1);
    return v;
}

static float rlo_jreal(cstring_t fn) {
    float v = 0.0f;
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, fn));
    jass_call(level.vm, 0);
    v = jass_checknumber(level.vm, -1);
    jass_pop(level.vm, 1);
    return v;
}

static void *rlo_jhandle(cstring_t fn, cstring_t type) {
    void *h = NULL;
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, fn));
    jass_call(level.vm, 0);
    h = jass_checkhandle(level.vm, -1, type);
    jass_pop(level.vm, 1);
    return h;
}

static edict_t *rlo_setup(void) {
    reset_entities();
    setup_test_world();
    mapInfo_t *map = (mapInfo_t *)level.mapinfo;
    map->players[0].playerType = kPlayerTypeHuman;
    map->players[2].playerType = kPlayerTypeComputer;
    edict_t *clent = &g_edicts[0];
    clent->client = &game.clients[0];
    clent->inuse = clent->client->connected = true;
    clent->client->ps.number = 0;
    clent->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 5000;
    clent->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 5000;
    T_ASSERT(run_test_jass(rlo_jass));
    return clent;
}

static edict_t *rlo_unit(uint32_t id, uint32_t player, float x, float y, UnitProfile_t const *prof) {
    edict_t *u = alloc_test_unit(id, x, y);
    u->s.player = player;
    u->svflags |= SVF_MONSTER;
    u->health.value = u->health.max_value = 500.0f;
    u->stand = unit_stand;
    if (prof) u->data.UnitProfile = prof;
    unit_stand(u);
    gi.LinkEntity(u);
    return u;
}

static edict_t *rlo_tree(float x, float y) {
    static DestructableData_t const tree_data = { .walkable = 0 };
    edict_t *t = G_Spawn();
    t->class_id = MAKEFOURCC('L','T','l','t');
    t->data.DestructableData = &tree_data;
    t->s.origin = (vec3_t){ x, y, 0.0f };
    t->s.origin2 = (vec2_t){ x, y };
    t->targtype = TARG_TREE;
    t->health.value = t->health.max_value = 50.0f;
    G_AddDestructable(t);
    gi.LinkEntity(t);
    return t;
}

static void rlo_drain_reset(void) {
    G_RunEvents();
    jass_callbyname(level.vm, "RloReset", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

static void rlo_check_pt_ev(int32_t count, int32_t ord, float x, float y) {
    G_RunEvents();
    T_EQ(rlo_jint("RloPtCount"), count);
    T_EQ(rlo_jint("RloPtOrd"), ord);
    T_FEQ(rlo_jreal("RloPtX"), x, 1.0f);
    T_FEQ(rlo_jreal("RloPtY"), y, 1.0f);
}

static void rlo_check_tgt_unit_ev(int32_t count, int32_t ord, edict_t *expected) {
    G_RunEvents();
    T_EQ(rlo_jint("RloTgtCount"), count);
    T_EQ(rlo_jint("RloTgtOrd"), ord);
    T_ASSERT(rlo_jhandle("RloTgtUnit", "unit") == expected);
}

static void rlo_check_tgt_dest_ev(int32_t count, int32_t ord, edict_t *expected) {
    G_RunEvents();
    T_EQ(rlo_jint("RloTgtCount"), count);
    T_EQ(rlo_jint("RloTgtOrd"), ord);
    T_ASSERT(rlo_jhandle("RloTgtDest", "destructable") == expected);
}

static void rlo_check_rally(edict_t *b, float x, float y, edict_t *ru, edict_t *rd) {
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "RloQueryRally"));
    jass_pushlighthandle(level.vm, b, "unit");
    jass_call(level.vm, 1);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_FEQ(rlo_jreal("RloQX"), x, 1.0f);
    T_FEQ(rlo_jreal("RloQY"), y, 1.0f);
    T_ASSERT(rlo_jhandle("RloQRu", "unit") == ru);
    T_ASSERT(rlo_jhandle("RloQRd", "destructable") == rd);
    T_EQ(rlo_jint("RloQCur"), 0);
}

static void rlo_script_pt(edict_t *b, int32_t ord, float x, float y) {
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "RloScriptPt"));
    jass_pushlighthandle(level.vm, b, "unit");
    jass_pushinteger(level.vm, ord);
    jass_pushnumber(level.vm, x);
    jass_pushnumber(level.vm, y);
    jass_call(level.vm, 4);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

static void rlo_script_tgt(edict_t *b, int32_t ord, edict_t *w, cstring_t htype) {
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "RloScriptTgt"));
    jass_pushlighthandle(level.vm, b, "unit");
    jass_pushinteger(level.vm, ord);
    jass_pushlighthandle(level.vm, w, htype);
    jass_call(level.vm, 3);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

static bool rlo_card_has(edict_t *ent, cstring_t cmd) {
    gameCommandButton_t buttons[12];
    uint8_t const count = G_GetCommandButtons(ent, buttons, 12);
    FOR_LOOP(i, count) if (!strcmp(buttons[i].command, cmd)) return true;
    return false;
}

static void rlo_select_only(gameClient_t *client, edict_t *ent) {
    FOR_SELECTED_UNITS(client, s) G_DeselectEntity(client, s);
    G_SelectEntity(client, ent);
}

static void rlo_click_target(edict_t *clent, cstring_t cmd, edict_t *target) {
    char num[16];
    snprintf(num, sizeof(num), "%u", (unsigned)target->s.number);
    T_ASSERT(G_ClickTarget(clent->client, target->s.number) == target);
    G_ClientCommand(clent, 2, (cstring_t[]){ cmd, num });
}

static void rlo_begin_upgrade(edict_t *bldg, uint32_t target_id) {
    research_t *study = G_AddResearch(bldg);
    *study = (research_t){ .component = study->component, .upgrade = target_id,
                           .duration = 30.0f, .started = G_Time() };
    T_ASSERT(G_BuildingUpgradeActive(bldg));
}

static void rlo_begin_construction(edict_t *bldg) {
    construction_t *site = G_AddConstruction(bldg);
    *site = (construction_t){ .component = site->component, .duration_ms = 30000.0f };
    T_NOT_NULL(G_GetConstruction(bldg));
}

TEST(wc3_rally_orders, upgrading_and_constructing_buildings_expose_rally_and_accept_orders) {
    edict_t *clent = rlo_setup();
    T_ASSERT(G_TestPushAbilityConfig(rlo_cmd_txt));
    edict_t *hall = rlo_unit(MAKEFOURCC('h','t','o','w'), 0, -256.0f, 0.0f, &rlo_hall_profile);
    edict_t *con = rlo_unit(MAKEFOURCC('h','b','a','r'), 0, 0.0f, 256.0f, &rlo_barracks_profile);
    edict_t *bla = rlo_unit(MAKEFOURCC('h','b','l','a'), 0, 256.0f, 256.0f, &rlo_blacksmith_profile);
    edict_t *ally = rlo_unit(MAKEFOURCC('h','f','o','o'), 0, 320.0f, -128.0f, NULL);
    int32_t const smart = (int32_t)G_OrderId("smart");
    int32_t const setrally = (int32_t)G_OrderId("setrally");

    rlo_begin_upgrade(hall, MAKEFOURCC('h','k','e','e'));
    rlo_begin_construction(con);

    /* Upgrading Town Hall and constructing Barracks both expose CmdRally + CmdCancelBuild. */
    T_ASSERT(rlo_card_has(hall, STR_CmdRally));
    T_ASSERT(rlo_card_has(hall, STR_CmdCancelBuild));
    T_ASSERT(rlo_card_has(con, STR_CmdRally));
    T_ASSERT(rlo_card_has(con, STR_CmdCancelBuild));

    /* Negative control: non-rally Blacksmith exposes only CmdCancelBuild when upgrading. */
    rlo_begin_upgrade(bla, MAKEFOURCC('h','k','e','e'));
    T_ASSERT(!rlo_card_has(bla, STR_CmdRally));
    T_ASSERT(rlo_card_has(bla, STR_CmdCancelBuild));

    /* Upgrading Town Hall: right-click ground, Rally button ground, right-click ally, script. */
    rlo_select_only(clent->client, hall);
    rlo_drain_reset();
    G_ClientCommand(clent, 3, (cstring_t[]){ "smartpoint", "400", "200" });
    rlo_check_pt_ev(1, smart, 400.0f, 200.0f);
    rlo_check_rally(hall, 400.0f, 200.0f, NULL, NULL);

    rlo_drain_reset();
    G_ClientCommand(clent, 2, (cstring_t[]){ "button", STR_CmdRally });
    G_ClientCommand(clent, 3, (cstring_t[]){ "point", "520", "160" });
    rlo_check_pt_ev(1, setrally, 520.0f, 160.0f);
    rlo_check_rally(hall, 520.0f, 160.0f, NULL, NULL);

    rlo_drain_reset();
    rlo_click_target(clent, "smart", ally);
    rlo_check_tgt_unit_ev(1, smart, ally);
    rlo_check_rally(hall, 320.0f, -128.0f, ally, NULL);

    rlo_drain_reset();
    rlo_script_pt(hall, setrally, 611.0f, 222.0f);
    rlo_check_pt_ev(1, setrally, 611.0f, 222.0f);
    rlo_check_rally(hall, 611.0f, 222.0f, NULL, NULL);

    /* Constructing Barracks: right-click ground, Rally button ally. */
    rlo_select_only(clent->client, con);
    rlo_drain_reset();
    G_ClientCommand(clent, 3, (cstring_t[]){ "smartpoint", "700", "-100" });
    rlo_check_pt_ev(1, smart, 700.0f, -100.0f);
    rlo_check_rally(con, 700.0f, -100.0f, NULL, NULL);

    rlo_drain_reset();
    G_ClientCommand(clent, 2, (cstring_t[]){ "button", STR_CmdRally });
    rlo_click_target(clent, "select", ally);
    rlo_check_tgt_unit_ev(1, setrally, ally);
    rlo_check_rally(con, 320.0f, -128.0f, ally, NULL);

    /* Negative control: Blacksmith rejects all rally inputs and publishes no order events. */
    rlo_select_only(clent->client, bla);
    rlo_drain_reset();
    G_ClientCommand(clent, 3, (cstring_t[]){ "smartpoint", "400", "200" });
    rlo_click_target(clent, "smart", ally);
    rlo_script_pt(bla, setrally, 400.0f, 200.0f);
    rlo_script_tgt(bla, setrally, ally, "unit");
    rlo_check_pt_ev(0, 0, 0.0f, 0.0f);
    rlo_check_tgt_unit_ev(0, 0, NULL);

    G_TestPopAbilityConfig();
}

TEST(wc3_rally_orders, target_rally_publishes_events_for_click_button_and_script) {
    edict_t *clent = rlo_setup();
    edict_t *bar = rlo_unit(MAKEFOURCC('h','b','a','r'), 0, -256.0f, 0.0f, &rlo_barracks_profile);
    edict_t *ally = rlo_unit(MAKEFOURCC('h','f','o','o'), 0, 128.0f, 64.0f, NULL);
    edict_t *tree = rlo_tree(256.0f, -64.0f);
    int32_t const smart = (int32_t)G_OrderId("smart");
    int32_t const setrally = (int32_t)G_OrderId("setrally");

    rlo_select_only(clent->client, bar);

    /* Right-click ally & tree publish smart (851971) target order events. */
    rlo_drain_reset();
    rlo_click_target(clent, "smart", ally);
    rlo_check_tgt_unit_ev(1, smart, ally);
    rlo_check_rally(bar, 128.0f, 64.0f, ally, NULL);

    rlo_drain_reset();
    rlo_click_target(clent, "smart", tree);
    rlo_check_tgt_dest_ev(1, smart, tree);
    rlo_check_rally(bar, 256.0f, -64.0f, NULL, tree);

    /* Rally button on ground, ally & tree publish setrally (851980) point/target events. */
    rlo_drain_reset();
    G_ClientCommand(clent, 2, (cstring_t[]){ "button", STR_CmdRally });
    G_ClientCommand(clent, 3, (cstring_t[]){ "point", "384", "192" });
    rlo_check_pt_ev(1, setrally, 384.0f, 192.0f);
    rlo_check_rally(bar, 384.0f, 192.0f, NULL, NULL);

    rlo_drain_reset();
    G_ClientCommand(clent, 2, (cstring_t[]){ "button", STR_CmdRally });
    rlo_click_target(clent, "select", ally);
    rlo_check_tgt_unit_ev(1, setrally, ally);
    rlo_check_rally(bar, 128.0f, 64.0f, ally, NULL);

    rlo_drain_reset();
    G_ClientCommand(clent, 2, (cstring_t[]){ "button", STR_CmdRally });
    rlo_click_target(clent, "select", tree);
    rlo_check_tgt_dest_ev(1, setrally, tree);
    rlo_check_rally(bar, 256.0f, -64.0f, NULL, tree);

    /* Scripted IssueTargetOrderById publishes target order events too. */
    rlo_drain_reset();
    rlo_script_tgt(bar, setrally, ally, "unit");
    rlo_check_tgt_unit_ev(1, setrally, ally);
    rlo_check_rally(bar, 128.0f, 64.0f, ally, NULL);

    rlo_drain_reset();
    rlo_script_tgt(bar, smart, tree, "destructable");
    rlo_check_tgt_dest_ev(1, smart, tree);
    rlo_check_rally(bar, 256.0f, -64.0f, NULL, tree);
}

TEST(wc3_rally_orders, enemy_and_mine_clicks_convert_to_point_and_fire_target_order) {
    edict_t *clent = rlo_setup();
    slkTestData_t *rows = parse_slk_string(rlo_slk_abilities);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *bar = rlo_unit(MAKEFOURCC('h','b','a','r'), 0, -256.0f, 0.0f, &rlo_barracks_profile);
    edict_t *enemy = rlo_unit(MAKEFOURCC('h','f','o','o'), 2, 320.0f, 128.0f, NULL);
    edict_t *mine = rlo_unit(MAKEFOURCC('n','g','o','l'), PLAYER_NEUTRAL_PASSIVE, 512.0f, -128.0f, NULL);
    int32_t const smart = (int32_t)G_OrderId("smart");
    int32_t const setrally = (int32_t)G_OrderId("setrally");

    mine->data.UnitAbilities = &rlo_mine_abilities;
    mine->resources = 12500;
    rlo_select_only(clent->client, bar);

    /* Right-click enemy -> target event 851971, point rally at enemy origin. */
    rlo_drain_reset();
    rlo_click_target(clent, "smart", enemy);
    rlo_check_tgt_unit_ev(1, smart, enemy);
    rlo_check_rally(bar, 320.0f, 128.0f, NULL, NULL);

    /* Right-click Gold Mine -> target event 851971, point rally at mine origin. */
    rlo_drain_reset();
    rlo_click_target(clent, "smart", mine);
    rlo_check_tgt_unit_ev(1, smart, mine);
    rlo_check_rally(bar, 512.0f, -128.0f, NULL, NULL);

    /* Rally button + enemy -> target event 851980, point rally at enemy origin. */
    rlo_drain_reset();
    G_ClientCommand(clent, 2, (cstring_t[]){ "button", STR_CmdRally });
    rlo_click_target(clent, "select", enemy);
    rlo_check_tgt_unit_ev(1, setrally, enemy);
    rlo_check_rally(bar, 320.0f, 128.0f, NULL, NULL);

    /* Rally button + Gold Mine -> target event 851980, point rally at mine origin. */
    rlo_drain_reset();
    G_ClientCommand(clent, 2, (cstring_t[]){ "button", STR_CmdRally });
    rlo_click_target(clent, "select", mine);
    rlo_check_tgt_unit_ev(1, setrally, mine);
    rlo_check_rally(bar, 512.0f, -128.0f, NULL, NULL);

    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_rally_orders, self_rally_restores_default_and_publishes_target_order) {
    edict_t *clent = rlo_setup();
    edict_t *bar = rlo_unit(MAKEFOURCC('h','b','a','r'), 0, -256.0f, 64.0f, &rlo_barracks_profile);
    edict_t *trained = rlo_unit(MAKEFOURCC('h','f','o','o'), 0, -192.0f, 64.0f, NULL);
    int32_t const smart = (int32_t)G_OrderId("smart");
    int32_t const setrally = (int32_t)G_OrderId("setrally");

    rlo_select_only(clent->client, bar);
    T_ASSERT(G_SetRallyPoint(bar, &MAKE(vec2_t, 300.0f, 200.0f)));

    /* Right-click self restores default self-rally (0,0, ru=bar) and fires smart target event. */
    rlo_drain_reset();
    rlo_click_target(clent, "smart", bar);
    rlo_check_tgt_unit_ev(1, smart, bar);
    rlo_check_rally(bar, 0.0f, 0.0f, bar, NULL);
    T_EQ(G_ResolveRallyTarget(bar, NULL, NULL), RALLY_TARGET_SELF);
    T_ASSERT(!G_ApplyRallyOrder(bar, trained));

    /* Rally button + click self restores default self-rally and fires setrally target event. */
    T_ASSERT(G_SetRallyPoint(bar, &MAKE(vec2_t, 300.0f, 200.0f)));
    rlo_drain_reset();
    G_ClientCommand(clent, 2, (cstring_t[]){ "button", STR_CmdRally });
    rlo_click_target(clent, "select", bar);
    rlo_check_tgt_unit_ev(1, setrally, bar);
    rlo_check_rally(bar, 0.0f, 0.0f, bar, NULL);
    T_EQ(G_ResolveRallyTarget(bar, NULL, NULL), RALLY_TARGET_SELF);
}

TEST(wc3_rally_orders, rally_button_enables_minimap_point_targeting) {
    edict_t *clent = rlo_setup();
    edict_t *bar = rlo_unit(MAKEFOURCC('h','b','a','r'), 0, -256.0f, 0.0f, &rlo_barracks_profile);
    int32_t const setrally = (int32_t)G_OrderId("setrally");

    rlo_select_only(clent->client, bar);
    rlo_begin_upgrade(bar, MAKEFOURCC('h','k','e','e'));
    G_ClientCommand(clent, 2, (cstring_t[]){ "button", STR_CmdRally });
    UI_UpdateCursorPresentation(clent->client);
    T_ASSERT((clent->client->ps.stats[UI_PLAYERSTAT_CURSOR_FLAGS] & CURSOR_INPUT_MINIMAP_POINT) != 0);

    rlo_drain_reset();
    G_ClientCommand(clent, 3, (cstring_t[]){ "point", "640", "-320" });
    rlo_check_pt_ev(1, setrally, 640.0f, -320.0f);
    rlo_check_rally(bar, 640.0f, -320.0f, NULL, NULL);
}

TEST(wc3_rally_orders, rally_persists_across_upgrade_and_construction_completion) {
    edict_t *clent = rlo_setup();
    edict_t *hall = rlo_unit(MAKEFOURCC('h','t','o','w'), 0, -256.0f, 0.0f, &rlo_hall_profile);
    edict_t *ff = rlo_unit(MAKEFOURCC('h','b','a','r'), 0, 0.0f, 256.0f, &rlo_ff_tier1_profile);
    edict_t *con = rlo_unit(MAKEFOURCC('h','b','a','r'), 0, 256.0f, 0.0f, &rlo_barracks_profile);
    edict_t *ally = rlo_unit(MAKEFOURCC('h','f','o','o'), 0, 128.0f, -256.0f, NULL);
    int32_t const setrally = (int32_t)G_OrderId("setrally");

    /* 1. Town Hall upgrades to Keep: point rally set mid-upgrade persists after upgrade completes. */
    rlo_begin_upgrade(hall, MAKEFOURCC('h','k','e','e'));
    rlo_script_pt(hall, setrally, 611.0f, 222.0f);
    T_ASSERT(G_CompleteBuildingUpgrade(hall));
    hall->data.UnitProfile = &rlo_keep_profile;
    rlo_check_rally(hall, 611.0f, 222.0f, NULL, NULL);

    /* 2. Footmen Frenzy urev=1 Barracks upgrades: entity rally set mid-upgrade persists after upgrade completes. */
    rlo_begin_upgrade(ff, MAKEFOURCC('h','k','e','e'));
    rlo_select_only(clent->client, ff);
    rlo_click_target(clent, "smart", ally);
    T_ASSERT(G_CompleteBuildingUpgrade(ff));
    ff->data.UnitProfile = &rlo_ff_tier2_profile;
    rlo_check_rally(ff, 128.0f, -256.0f, ally, NULL);

    /* 3. Constructing Barracks: point rally set mid-construction persists when construction finishes. */
    rlo_begin_construction(con);
    rlo_script_pt(con, setrally, 733.0f, 344.0f);
    G_FreeConstruction(con);
    rlo_check_rally(con, 733.0f, 344.0f, NULL, NULL);
}

#endif

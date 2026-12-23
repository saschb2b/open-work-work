#ifdef BZ_TESTS
/* The order that has a building train, research or upgrade itself. 1.29.2 raises its issued-order event for a player's
 * click as for a script's order, runs its triggers and pays after them: one that takes the gold or removes the building
 * leaves nothing to begin, though the native answers true, and one that orders the same unit pays for both
 * (tools/parity/probes/input-production-orders.txt, order-event-purse.j). Ours raised it for scripts alone, after the
 * payment and the start. Letters: O the order and the gold its trigger reads, S a start and the gold, small where the
 * building reads no current order, C the Cancel button's order, X a cancelled upgrade.
 * See docs/games/warcraft-3/issued-target-order-events.md#production-orders. */
#include "t_utils.h"

void free_slk_rows(slkTestData_t *rows);

#define PDO_GOLD (game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD])

static cstring_t const pdo_tables[] = { "UnitBalance", "UpgradeData" };
static cstring_t const pdo_sheets[] = {
    "ID;PWXL;N;E\nB;X6;Y5;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"realHP\"\n"
    "C;X5;K\"bldtm\"\nC;X6;K\"isbldg\"\n"
    "C;X1;Y2;K\"htow\"\nC;X2;K385\nC;X3;K205\nC;X4;K1500\nC;X5;K180\nC;X6;K1\n"
    "C;X1;Y3;K\"hkee\"\nC;X2;K705\nC;X3;K415\nC;X4;K2000\nC;X5;K140\nC;X6;K1\n"
    "C;X1;Y4;K\"hfoo\"\nC;X2;K135\nC;X3;K0\nC;X4;K420\nC;X5;K20\nC;X6;K0\n"
    "C;X1;Y5;K\"hpea\"\nC;X2;K75\nC;X3;K0\nC;X4;K220\nC;X5;K15\nC;X6;K0\nE\n",
    "ID;PWXL;N;E\nB;X6;Y2;D0\n"
    "C;X1;Y1;K\"upgradeid\"\nC;X2;K\"class\"\nC;X3;K\"maxlevel\"\n"
    "C;X4;K\"goldbase\"\nC;X5;K\"lumberbase\"\nC;X6;K\"timebase\"\n"
    "C;X1;Y2;K\"Rhme\"\nC;X2;K\"melee\"\nC;X3;K3\nC;X4;K100\nC;X5;K50\nC;X6;K60\nE\n",
};

/* `act` is what the order's trigger does once: 1 takes the gold, 2 orders the same again, 3 removes the building,
 * 4 orders a Peasant. */
static cstring_t const pdo_script =
    "globals\n"
    "  string seen = \"\"\n"
    "  integer act = 0\n"
    "endglobals\n"
    "function pdo_gold takes nothing returns string\n"
    "  return I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)) + \" \"\n"
    "endfunction\n"
    "function pdo_order takes nothing returns nothing\n"
    "  local unit u = GetTriggerUnit()\n"
    "  local integer did = act\n"
    "  set act = 0\n"
    "  if GetIssuedOrderId() == 851976 then\n"
    "    call BJassAssert(GetUnitCurrentOrder(u) == 851976, \"Cancel is the current order inside\")\n"
    "    set seen = seen + \"C \"\n"
    "    return\n"
    "  endif\n"
    "  if GetUnitCurrentOrder(u) == GetIssuedOrderId() then\n"
    "    set seen = seen + \"O\" + pdo_gold()\n"
    "  else\n"
    "    set seen = seen + \"o\" + pdo_gold()\n"
    "  endif\n"
    "  if did == 1 then\n"
    "    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 0)\n"
    "  elseif did == 2 then\n"
    "    call BJassAssert(IssueImmediateOrderById(u, GetIssuedOrderId()), \"the second order\")\n"
    "  elseif did == 3 then\n"
    "    call RemoveUnit(u)\n"
    "  elseif did == 4 then\n"
    "    call BJassAssert(IssueImmediateOrderById(u, 'hpea'), \"the Peasant\")\n"
    "  endif\n"
    "endfunction\n"
    "function pdo_start takes nothing returns nothing\n"
    "  if GetUnitCurrentOrder(GetTriggerUnit()) == 0 then\n"
    "    set seen = seen + \"s\" + pdo_gold()\n"
    "  else\n"
    "    set seen = seen + \"S\" + pdo_gold()\n"
    "  endif\n"
    "endfunction\n"
    "function pdo_cancel takes nothing returns nothing\n"
    "  set seen = seen + \"X \"\n"
    "endfunction\n"
    "function pdo_hear takes integer id, code func returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), ConvertPlayerUnitEvent(id), null)\n"
    "  call TriggerAddAction(t, func)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  call pdo_hear(38, function pdo_order)\n"
    "  call pdo_hear(32, function pdo_start)\n"
    "  call pdo_hear(29, function pdo_start)\n"
    "  call pdo_hear(35, function pdo_start)\n"
    "  call pdo_hear(30, function pdo_cancel)\n"
    "endfunction\n"
    "function pdo_act takes integer what returns nothing\n"
    "  set act = what\n"
    "endfunction\n"
    "function pdo_check takes string want returns nothing\n"
    "  call BJassAssert(seen == want, \"seen \" + seen)\n"
    "endfunction\n";

typedef struct {
    slkTestData_t *rows[2], *old[2];
    bool connected;
    edict_t *building;
} pdoFix_t;

static UnitProfile_t const pdo_profile = { .trains = "hfoo,hpea", .researches = "Rhme", .upgrade = "hkee" };

/* Runs the script function on the stack with its one argument. */
static void pdo_call(void) {
    jass_call(level.vm, 1);
    T_STREQ(jass_rterror_pending(level.vm) ? jass_rterror_message(level.vm) : "", "");
}

/* A building of Player 0 with 5000 gold and a script that listens. `act` is what its order trigger does. */
static void pdo_setup(pdoFix_t *fix, uint32_t type, int32_t act) {
    gameClient_t *client = &game.clients[0];
    reset_entities();
    setup_test_world();
    client->ps.number = 0;
    currentplayer = NULL;
    fix->connected = client->connected;
    client->connected = false; /* no HUD: the events and the purse are the contract here */
    FOR_LOOP(i, 2) fix->old[i] = G_SetSLKRows(pdo_tables[i], fix->rows[i] = parse_slk_string(pdo_sheets[i]));
    memset(client->tech, 0, sizeof(client->tech));
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 5000;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    fix->building = alloc_test_unit(type, 0, 0);
    fix->building->svflags |= SVF_MONSTER;
    fix->building->s.flags |= EF_BUILDING;
    fix->building->runtime.flags |= UNIT_BALANCE_BUILDING;
    fix->building->data.UnitProfile = &pdo_profile;
    fix->building->stand = unit_stand;
    level.started = level.scriptsStarted = true;
    T_ASSERT(run_test_jass(pdo_script));
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "pdo_act"));
    jass_pushinteger(level.vm, act);
    pdo_call();
}

static void pdo_done(pdoFix_t *fix) {
    FOR_LOOP(i, 2) {
        G_SetSLKRows(pdo_tables[i], fix->old[i]);
        free_slk_rows(fix->rows[i]);
    }
    game.clients[0].connected = fix->connected;
    memset(game.clients[0].tech, 0, sizeof(game.clients[0].tech));
    reset_entities();
}

static void pdo_click(pdoFix_t *fix, cstring_t command, cstring_t code) {
    G_SelectEntity(&game.clients[0], fix->building);
    G_ClientCommand(&g_edicts[0], 2, (cstring_t[]){ command, code });
}

/* What the triggers saw, the next frame's events included. */
static void pdo_saw(cstring_t want) {
    level.time += FRAMETIME;
    globals.RunFrame();
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "pdo_check"));
    jass_pushstring(level.vm, want);
    pdo_call();
}

TEST(wc3_production_orders, a_click_raises_its_order_before_the_payment) {
    pdoFix_t fix;
    pdo_setup(&fix, MAKEFOURCC('h','b','a','r'), 0);
    pdo_click(&fix, "button", "hfoo");
    T_EQ(G_ProductionQueueCount(fix.building), 1);
    T_EQ(G_GetCurrentOrderId(fix.building), 0);
    pdo_saw("o5000 s4865 ");
    pdo_done(&fix);
}

TEST(wc3_production_orders, a_scripts_order_raises_it_there_too) {
    pdoFix_t fix;
    pdo_setup(&fix, MAKEFOURCC('h','b','a','r'), 0);
    T_ASSERT(G_IssueImmediateOrderById(fix.building, MAKEFOURCC('h','f','o','o')));
    T_ASSERT(G_IssueImmediateOrderById(fix.building, MAKEFOURCC('R','h','m','e')));
    T_EQ(G_ProductionQueueCount(fix.building), 2);
    pdo_saw("O5000 S4865 O4865 ");
    pdo_done(&fix);
}

TEST(wc3_production_orders, a_trigger_that_takes_the_gold_leaves_nothing_to_begin) {
    uint32_t const orders[] = { MAKEFOURCC('h','f','o','o'), MAKEFOURCC('R','h','m','e'), MAKEFOURCC('h','k','e','e') };
    FOR_LOOP(i, 3) {
        pdoFix_t fix;
        pdo_setup(&fix, i == 2 ? MAKEFOURCC('h','t','o','w') : MAKEFOURCC('h','b','a','r'), 1);
        T_ASSERT(G_IssueImmediateOrderById(fix.building, orders[i]));
        T_EQ(G_ProductionQueueCount(fix.building), 0);
        T_ASSERT(!G_BuildingUpgradeActive(fix.building));
        T_EQ(G_GetCurrentOrderId(fix.building), 0);
        T_EQ(PDO_GOLD, 0);
        pdo_saw("O5000 ");
        pdo_done(&fix);
    }
}

TEST(wc3_production_orders, a_second_order_inside_pays_for_both) {
    pdoFix_t fix;
    pdo_setup(&fix, MAKEFOURCC('h','b','a','r'), 2);
    T_ASSERT(G_IssueImmediateOrderById(fix.building, MAKEFOURCC('h','f','o','o')));
    T_EQ(G_ProductionQueueCount(fix.building), 2);
    T_EQ(PDO_GOLD, 5000 - 2 * 135);
    pdo_done(&fix);
}

TEST(wc3_production_orders, a_removed_building_pays_nothing) {
    pdoFix_t fix;
    pdo_setup(&fix, MAKEFOURCC('h','b','a','r'), 3);
    T_ASSERT(G_IssueImmediateOrderById(fix.building, MAKEFOURCC('h','f','o','o')));
    T_EQ(PDO_GOLD, 5000);
    pdo_saw("O5000 ");
    pdo_done(&fix);
}

/* order-event-purse.j case keeppeasant: the Town Hall trains the Peasant and does not become a Keep. */
TEST(wc3_production_orders, a_hall_that_trains_inside_does_not_upgrade) {
    pdoFix_t fix;
    pdo_setup(&fix, MAKEFOURCC('h','t','o','w'), 4);
    T_ASSERT(G_IssueImmediateOrderById(fix.building, MAKEFOURCC('h','k','e','e')));
    T_ASSERT(!G_BuildingUpgradeActive(fix.building));
    T_EQ(G_ProductionQueueCount(fix.building), 1);
    T_EQ(PDO_GOLD, 5000 - 75);
    pdo_done(&fix);
}

TEST(wc3_production_orders, a_clicked_upgrade_and_its_cancel_raise_their_orders) {
    pdoFix_t fix;
    pdo_setup(&fix, MAKEFOURCC('h','t','o','w'), 0);
    pdo_click(&fix, "upgrade", "hkee");
    T_ASSERT(G_BuildingUpgradeActive(fix.building));
    pdo_saw("O5000 S4680 ");
    pdo_click(&fix, "button", "CmdCancelBuild");
    T_ASSERT(!G_BuildingUpgradeActive(fix.building));
    T_EQ(G_GetCurrentOrderId(fix.building), 0);
    pdo_saw("O5000 S4680 C X ");
    pdo_done(&fix);
}
#endif

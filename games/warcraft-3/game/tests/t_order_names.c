#ifdef BZ_TESTS
/*
 * t_order_names.c — the strings orders go by: OrderId, OrderId2String and the string-order natives.
 *
 * Retail (Warcraft III.exe 1.29.2): OrderId (0x004A3BE0) and OrderId2String (0x004A3BA0) read only the order table
 * and return 0 and null outside it. Issue*Order and Group*Order with a string (IssueImmediateOrder 0x0049A610 and
 * its siblings) look the string up in the order table, then in the UnitUI name table (0x004770C0, UnitId's), and
 * issue the id exactly as their ById sibling, so "peasant" trains and "barracks" builds. Blizzard.j's
 * String2OrderIdBJ and OrderId2StringBJ write that layering out for scripts. A train, upgrade or research order's
 * id is the produced type's rawcode. The engine suite runs these in its ROC and TFT shards.
 *
 * Fixture (Units folder): townhall (htow) trains peasant (hpea) and upgrades to keep (hkee), Rhme is an upgrade,
 * barracks (hbar) a building and footman (hfoo) a unit nothing here trains.
 *
 * Covered:
 *   Order table   — retail's 348 orders, names without case, nothing outside it (OrderId, OrderId2String, BJs)
 *   Immediate     — train by name and by id, upgrade by name, research by id, issued order ids, rejected strings
 *   Point, target — build by name, orders by name without case, unit names that are no order of the unit
 *   Group         — every string and ById group native, the ById ones no longer stubs
 */

#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void setup_test_world(void);
void reset_entities(void);

static edict_t *orders_find_unit(uint32_t player, uint32_t class_id, uint32_t skip) {
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].class_id == class_id && g_edicts[i].s.player == player && !skip--)
            return g_edicts + i;
    return NULL;
}

/* Gold, lumber and food for any order below; the fixture's costs are far lower. */
static void orders_fund_player(void) {
    gameClient_t *client = &game.clients[0];
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 5000;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 5000;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    memset(client->tech, 0, sizeof(client->tech));
}

/* The fixture has no UnitWeapons.slk, so its footmen carry no weapon: give one alloc_test_unit's enabled slots and
 * the melee attack t_order_lifecycle.c's units have, so "attack" can take a target. */
static void orders_arm(edict_t *ent) {
    static UnitWeapons_t const weapons = { .attacksEnabled = 3 };
    ((mapInfo_t *)level.mapinfo)->players[ent->s.player].playerType = kPlayerTypeHuman;
    ent->data.UnitWeapons = &weapons;
    ent->unit_state->attack1.type = ATK_NORMAL;
    ent->unit_state->attack1.range = 30;
    ent->unit_state->attack1.cooldown = 1;
    ent->unit_state->attack1.damageBase = 10;
    ent->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND | WC3_TARGET_FLAG_STRUCTURE;
    ent->targtype = TARG_GROUND;
}

/* Runs one script function (queued, so the first jass_runevents runs it), then the trigger actions of the events it
 * raised; a failed BJassAssert names itself on stderr. */
static void orders_call(cstring_t function) {
    jass_callbyname(level.vm, function, true);
    jass_runevents(level.vm);
    G_RunEvents();
    jass_runevents(level.vm);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s: %s\n", function, jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* OrderId and OrderId2String know only orders; the BJ wrappers add the unit names. Before, an unknown string's
 * first four bytes became its id ("footman" gave 'foot', "harvest" 'harv') and OrderId2String echoed rawcodes. */
TEST(wc3_order_names, order_id_reads_only_the_order_table) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(OrderId(\"stop\") == 851972, \"stop\")\n"
        "  call BJassAssert(OrderId(\"Stop\") == 851972, \"names compare without case\")\n"
        "  call BJassAssert(OrderId(\"harvest\") == 852018, \"harvest has its retail id\")\n"
        "  call BJassAssert(OrderId(\"setrally\") == 851980, \"setrally\")\n"
        "  call BJassAssert(OrderId(\"footman\") == 0, \"a unit name is no order\")\n"
        "  call BJassAssert(OrderId(\"hfoo\") == 0, \"nor is a rawcode\")\n"
        "  call BJassAssert(OrderId(\"abcd\") == 0, \"an unknown string\")\n"
        "  call BJassAssert(OrderId(\"\") == 0, \"empty\")\n"
        "  call BJassAssert(OrderId2String(852018) == \"harvest\", \"OrderId2String\")\n"
        "  call BJassAssert(OrderId2String(OrderId(\"aimove\")) == \"AImove\", \"the table's spelling\")\n"
        "  call BJassAssert(OrderId2String('hfoo') == null, \"a rawcode is no order\")\n"
        "  call BJassAssert(OrderId2String(851970) == null, \"an id between orders\")\n"
        "  call BJassAssert(OrderId2String(0) == null, \"zero\")\n"
        "  call BJassAssert(String2OrderIdBJ(\"footman\") == 'hfoo', \"String2OrderIdBJ asks UnitId next\")\n"
        "  call BJassAssert(String2OrderIdBJ(\"stop\") == 851972, \"String2OrderIdBJ of an order\")\n"
        "  call BJassAssert(String2OrderIdBJ(\"abcd\") == 0, \"String2OrderIdBJ of nothing\")\n"
        "  call BJassAssert(OrderId2StringBJ('hfoo') == \"footman\", \"OrderId2StringBJ asks UnitId2String next\")\n"
        "  call BJassAssert(OrderId2StringBJ(851972) == \"stop\", \"OrderId2StringBJ of an order\")\n"
        "  call BJassAssert(OrderId2StringBJ('zzzz') == \"\", \"OrderId2StringBJ of nothing\")\n"
        "endfunction\n"));
}

/* The table is retail's: 348 orders (three spell orders twice, for two stock abilities each), every row found by
 * its name and its id, and every order the engine dispatches by name has an id, so its issued-order event
 * carries one. */
TEST(wc3_order_names, order_table_holds_every_retail_order) {
    static cstring_t const engine_orders[] = {
        "smart", "stop", "attack", "move", "patrol", "holdposition", "setrally", "build", "harvest",
        "returnresources", "autoharvestgold", "autoharvestlumber", "repair", "repairon", "repairoff", "grabtree",
        "root", "unroot", "ravenform", "unravenform", "burrow", "unburrow", "submerge", "unsubmerge", "stoneform",
        "unstoneform", "corporealform", "uncorporealform", "etherealform", "unetherealform", "barkskinon",
        "barkskinoff", "manashieldon", "manashieldoff", "manaflareon", "manaflareoff", "replenishlifeon",
        "replenishlifeoff", "replenishmanaon", "replenishmanaoff", "entangle", "entangleinstant", "autoentangle",
        "autoentangleinstant", "ambush",
    };
    uint32_t ids[400], distinct = 0;

    T_EQ(G_OrderDefinitionCount(), 351);
    FOR_LOOP(i, G_OrderDefinitionCount()) {
        uint32_t id = 0;
        cstring_t name = NULL;
        bool seen = false;
        T_ASSERT(G_OrderDefinitionInfo(i, &id, &name, NULL));
        T_EQ(G_OrderId(name), id);
        T_EQ(G_OrderId(G_OrderId2String(id)), id);
        FOR_LOOP(k, distinct) seen |= ids[k] == id;
        if (!seen && distinct < sizeof(ids) / sizeof(ids[0])) ids[distinct++] = id;
    }
    T_EQ(distinct, 348);
    T_EQ(G_OrderId("militia"), 852072);
    T_EQ(G_OrderId("AImove"), 851988);
    T_EQ(G_OrderId("resumebuild"), 851999);
    FOR_LOOP(i, sizeof(engine_orders) / sizeof(engine_orders[0])) {
        if (!G_OrderId(engine_orders[i])) fprintf(stderr, "no order id for \"%s\"\n", engine_orders[i]);
        T_ASSERT(G_OrderId(engine_orders[i]) != 0);
    }
}

/* A producer trains, upgrades and researches by immediate order; the id is the produced type's rawcode, and the
 * issued-order event reports it. A string that is neither an order nor a UnitUI name is refused. */
TEST(wc3_order_names, immediate_orders_train_upgrade_and_research_by_name_and_id) {
    gameClient_t *client = &game.clients[0];
    UnitProfile_t profile = { .researches = "Rhme" };
    uint32_t const peasant = MAKEFOURCC('h','p','e','a'), keep = MAKEFOURCC('h','k','e','e');
    uint32_t const rhme = MAKEFOURCC('R','h','m','e');
    edict_t *trainer, *upgrader, *researcher;
    uint32_t queued = 0;
    float progress = 0.0f;

    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit trainer = null\n"
        "  unit upgrader = null\n"
        "  unit researcher = null\n"
        "  integer issued = 0\n"
        "  integer events = 0\n"
        "endglobals\n"
        "function RecordOrder takes nothing returns nothing\n"
        "  set issued = GetIssuedOrderId()\n"
        "  set events = events + 1\n"
        "endfunction\n"
        "function train takes nothing returns nothing\n"
        "  call BJassAssert(not IssueImmediateOrder(trainer, \"hpea\"), \"a rawcode string names nothing\")\n"
        "  call BJassAssert(not IssueImmediateOrder(trainer, \"abcd\"), \"an unknown string\")\n"
        "  call BJassAssert(not IssueImmediateOrder(trainer, \"footman\"), \"a type the hall does not train\")\n"
        "  call BJassAssert(not IssueImmediateOrderById(trainer, 'hfoo'), \"nor by id\")\n"
        "  call BJassAssert(IssueImmediateOrder(trainer, \"Peasant\"), \"train by name\")\n"
        "  call BJassAssert(IssueImmediateOrderById(trainer, 'hpea'), \"train by id\")\n"
        "  call BJassAssert(IssueTrainOrderByIdBJ(trainer, 'hpea'), \"IssueTrainOrderByIdBJ\")\n"
        "  call BJassAssert(IssueImmediateOrder(upgrader, \"keep\"), \"upgrade by name\")\n"
        "  call BJassAssert(not IssueImmediateOrder(researcher, \"Rhme\"), \"an upgrade has no name\")\n"
        "  call BJassAssert(IssueImmediateOrderById(researcher, 'Rhme'), \"research by id\")\n"
        "endfunction\n"
        "function checkEvents takes nothing returns nothing\n"
        "  call BJassAssert(events == 3, \"one event per train order, got \" + I2S(events))\n"
        "  call BJassAssert(issued == 'hpea', \"the issued order is the trained type\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  set trainer = CreateUnit(Player(0), 'htow', 0.0, 0.0, 0.0)\n"
        "  set upgrader = CreateUnit(Player(0), 'htow', 1024.0, 0.0, 0.0)\n"
        "  set researcher = CreateUnit(Player(0), 'htow', 0.0, 1024.0, 0.0)\n"
        "  call TriggerRegisterUnitEvent(t, trainer, EVENT_UNIT_ISSUED_ORDER)\n"
        "  call TriggerAddAction(t, function RecordOrder)\n"
        "endfunction\n"));
    trainer = orders_find_unit(0, MAKEFOURCC('h','t','o','w'), 0);
    upgrader = orders_find_unit(0, MAKEFOURCC('h','t','o','w'), 1);
    researcher = orders_find_unit(0, MAKEFOURCC('h','t','o','w'), 2);
    T_NOT_NULL(trainer);
    T_NOT_NULL(upgrader);
    T_NOT_NULL(researcher);
    if (!trainer || !upgrader || !researcher) return;
    researcher->data.UnitProfile = &profile;
    orders_fund_player();

    orders_call("train");
    T_EQ(G_ProductionQueueCount(trainer), 3);
    T_ASSERT(G_GetProductionQueueOrder(trainer, 0, &queued, &progress));
    T_EQ(queued, peasant);
    T_EQ(G_GetIssuedOrderId(trainer), peasant);
    T_ASSERT(G_BuildingUpgradeActive(upgrader));
    if (G_GetResearch(upgrader)) T_EQ(G_GetResearch(upgrader)->upgrade, keep);
    T_EQ(G_GetIssuedOrderId(upgrader), keep);
    T_EQ(G_GetPlayerTechInProgress(client, rhme), 1);
    T_EQ(G_GetIssuedOrderId(researcher), rhme);
    orders_call("checkEvents");
}

/* Point and target orders by string: a building's name builds, an order's name works in any case, and a unit
 * name that is no build here, or a rawcode string, is refused. */
TEST(wc3_order_names, point_and_target_orders_resolve_names) {
    UnitProfile_t profile = { .builds = "hbar" };
    uint32_t const barracks = MAKEFOURCC('h','b','a','r');
    edict_t *builder, *footman, *enemy;

    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit builder = null\n"
        "  unit footman = null\n"
        "  unit enemy = null\n"
        "endglobals\n"
        "function order takes nothing returns nothing\n"
        "  call BJassAssert(not IssuePointOrder(builder, \"hbar\", 64.0, 64.0), \"a rawcode string names nothing\")\n"
        "  call BJassAssert(not IssuePointOrder(builder, \"footman\", 64.0, 64.0), \"a unit that is no building\")\n"
        "  call BJassAssert(not IssuePointOrder(footman, \"barracks\", 64.0, 64.0), \"a unit that cannot build\")\n"
        "  call BJassAssert(not IssuePointOrder(builder, \"Barracks\", 64.0, 64.0), \"a build by name answers false\")\n"
        "  call BJassAssert(not IssueTargetOrder(footman, \"footman\", enemy), \"a unit name as a target order\")\n"
        "  call BJassAssert(IssueTargetOrder(footman, \"ATTACK\", enemy), \"an order in any case\")\n"
        "  call BJassAssert(GetUnitCurrentOrder(footman) == OrderId(\"attack\"), \"attacking\")\n"
        "  call BJassAssert(IssuePointOrderLoc(footman, \"Move\", Location(256.0, 256.0)), \"IssuePointOrderLoc\")\n"
        "  call BJassAssert(GetUnitCurrentOrder(footman) == OrderId(\"move\"), \"moving\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set builder = CreateUnit(Player(0), 'hpea', -128.0, -128.0, 0.0)\n"
        "  set footman = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  set enemy = CreateUnit(Player(1), 'hfoo', 300.0, 0.0, 0.0)\n"
        "endfunction\n"));
    builder = orders_find_unit(0, MAKEFOURCC('h','p','e','a'), 0);
    footman = orders_find_unit(0, MAKEFOURCC('h','f','o','o'), 0);
    enemy = orders_find_unit(1, MAKEFOURCC('h','f','o','o'), 0);
    T_NOT_NULL(builder);
    T_NOT_NULL(footman);
    T_NOT_NULL(enemy);
    if (!builder || !footman || !enemy) return;
    builder->data.UnitProfile = &profile;
    orders_arm(footman);
    orders_arm(enemy);
    orders_fund_player();

    orders_call("order");
    T_NOT_NULL(builder->orders);
    if (builder->orders) T_EQ(builder->orders->build_project, barracks);
    T_EQ(G_GetIssuedOrderId(builder), barracks);
    T_EQ(G_GetIssuedOrderId(footman), 851986);
}

/* Every group order native, string and ById: the string resolves as for one unit, and the result says whether any
 * unit took the order. The ById natives were placeholders that always returned false. */
TEST(wc3_order_names, group_orders_resolve_names_and_ids) {
    uint32_t const peasant = MAKEFOURCC('h','p','e','a');
    edict_t *hall, *first, *second, *enemy;

    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  group halls = null\n"
        "  group footmen = null\n"
        "  unit enemy = null\n"
        "endglobals\n"
        "function order takes nothing returns nothing\n"
        "  call BJassAssert(not GroupImmediateOrder(halls, \"abcd\"), \"an unknown string\")\n"
        "  call BJassAssert(GroupImmediateOrder(halls, \"peasant\"), \"train by name\")\n"
        "  call BJassAssert(GroupImmediateOrderById(halls, 'hpea'), \"train by id\")\n"
        "  call BJassAssert(not GroupImmediateOrder(footmen, \"peasant\"), \"footmen train nothing\")\n"
        "  call BJassAssert(GroupPointOrder(footmen, \"move\", 200.0, 200.0), \"GroupPointOrder\")\n"
        "  call BJassAssert(GroupPointOrderById(footmen, 851986, 220.0, 220.0), \"GroupPointOrderById\")\n"
        "  call BJassAssert(GroupPointOrderLoc(footmen, \"move\", Location(240.0, 240.0)), \"GroupPointOrderLoc\")\n"
        "  call BJassAssert(GroupPointOrderByIdLoc(footmen, 851986, Location(260.0, 260.0)), \"ByIdLoc\")\n"
        "  call BJassAssert(not GroupPointOrder(footmen, \"footman\", 200.0, 200.0), \"no building\")\n"
        "  call BJassAssert(GroupImmediateOrderById(footmen, 851972), \"GroupImmediateOrderById\")\n"
        "  call BJassAssert(GroupTargetOrder(footmen, \"attack\", enemy), \"GroupTargetOrder\")\n"
        "  call BJassAssert(GroupImmediateOrder(footmen, \"stop\"), \"GroupImmediateOrder\")\n"
        "  call BJassAssert(GroupTargetOrderById(footmen, 851983, enemy), \"GroupTargetOrderById\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set halls = CreateGroup()\n"
        "  set footmen = CreateGroup()\n"
        "  call GroupAddUnit(halls, CreateUnit(Player(0), 'htow', 0.0, 0.0, 0.0))\n"
        "  call GroupAddUnit(footmen, CreateUnit(Player(0), 'hfoo', 600.0, 0.0, 0.0))\n"
        "  call GroupAddUnit(footmen, CreateUnit(Player(0), 'hfoo', 600.0, 64.0, 0.0))\n"
        "  set enemy = CreateUnit(Player(1), 'hfoo', 900.0, 0.0, 0.0)\n"
        "endfunction\n"));
    hall = orders_find_unit(0, MAKEFOURCC('h','t','o','w'), 0);
    first = orders_find_unit(0, MAKEFOURCC('h','f','o','o'), 0);
    second = orders_find_unit(0, MAKEFOURCC('h','f','o','o'), 1);
    enemy = orders_find_unit(1, MAKEFOURCC('h','f','o','o'), 0);
    T_NOT_NULL(hall);
    T_NOT_NULL(first);
    T_NOT_NULL(second);
    T_NOT_NULL(enemy);
    if (!hall || !first || !second || !enemy) return;
    orders_arm(first);
    orders_arm(second);
    orders_arm(enemy);
    orders_fund_player();

    orders_call("order");
    T_EQ(G_ProductionQueueCount(hall), 2);
    T_EQ(G_GetIssuedOrderId(hall), peasant);
    T_EQ(G_GetIssuedOrderId(first), 851983);
    T_EQ(G_GetIssuedOrderId(second), 851983);
    T_EQ(G_GetIssuedOrderTarget(first), enemy);
    T_EQ(G_GetIssuedOrderTarget(second), enemy);
}

#endif /* BZ_TESTS */

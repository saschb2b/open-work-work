#ifdef BZ_TESTS
/* #3328: the orders a worker gets inside a Gold Mine. 1.29.2 takes a building's cost at once, lets the worker finish its
 * second and issues the order as it comes out; a later order inside gives the cost back (build-from-mine.j,
 * input-mine-select.j stage 24). Ours refused a player's building, let a script's end the stay, and issued every other
 * order at once and a second time at the exit. See docs/games/warcraft-3/selection-and-control.md. */
#include "t_utils.h"

#define MOR_STAY 14 // server frames of 100 ms that outlast the 1.0 s inside, and no walk to the site 600 away
static uint32_t const mor_barracks = MAKEFOURCC('h','b','a','r');

static char const mor_rows[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\nC;X5;K\"DataC1\"\n"
    "C;X1;Y2;K\"Agld\"\nC;X2;K\"Agld\"\nC;X3;K12500\nC;X4;K1\nC;X5;K1\n"
    "C;X1;Y3;K\"Ahar\"\nC;X2;K\"Ahar\"\nC;X3;K10\nC;X4;K10\nC;X5;K10\nE\n";

typedef struct {
    slkTestData_t *rows, *old;
    edict_t *peasant, *mine;
    uint32_t seen; /* events read so far */
} morFix_t;

static edict_t *mor_unit(uint32_t type, uint32_t owner, float x, UnitAbilities_t const *abilities) {
    edict_t *ent = alloc_test_unit(type, x, 0);
    ent->svflags |= SVF_MONSTER, ent->s.player = owner, ent->targtype = TARG_GROUND;
    ent->data.UnitAbilities = (UnitAbilities_t *)abilities;
    ent->health.value = ent->health.max_value = 500.0f;
    ent->stand = unit_stand, ent->die = unit_die;
    unit_stand(ent);
    return ent;
}

static void mor_frames(uint32_t count) {
    FOR_LOOP(i, count) level.time += FRAMETIME, G_RunEntities();
}

static int32_t mor_gold(void) { return game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD]; }
static int32_t mor_cost(void) { return G_UnitBalance(mor_barracks)->goldCost; }

/* Player 0's Peasant, which builds a Barracks, inside a Gold Mine, with 1000 gold and lumber in hand. */
static void mor_begin(morFix_t *fix) {
    static UnitAbilities_t const gold = { .abilList = "Agld" }, harvest = { .abilList = "Ahar" };
    static UnitProfile_t const builds = { .builds = "hbar" };
    gameClient_t *const client = &game.clients[0];
    memset(fix, 0, sizeof(*fix));
    reset_entities(); setup_test_world(); level.time = 1000;
    client->ps.number = 0;
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 1000;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    fix->rows = parse_slk_string(mor_rows), fix->old = G_SetSLKRows("AbilityData", fix->rows);
    fix->mine = mor_unit(MAKEFOURCC('n','g','o','l'), PLAYER_NEUTRAL_PASSIVE, -480.0f, &gold);
    fix->mine->resources = 12500, fix->mine->collision = 64.0f, fix->mine->movetype = MOVETYPE_NONE;
    gi.LinkEntity(fix->mine);
    fix->peasant = mor_unit(MAKEFOURCC('h','p','e','a'), 0, -390.0f, &harvest);
    fix->peasant->data.UnitProfile = (UnitProfile_t *)&builds;
    fix->peasant->collision = 16.0f, fix->peasant->movetype = MOVETYPE_STEP, fix->peasant->think = monster_think;
    fix->peasant->unitinfo.MoveSpeed = 190.0f;
    gi.LinkEntity(fix->peasant);
    T_ASSERT(unit_issuetargetorder(fix->peasant, "harvest", fix->mine));
    for (uint32_t i = 0; i < 10 && !S_GoldMineWorkerIsInside(fix->peasant); i++) mor_frames(1);
    T_ASSERT(S_GoldMineWorkerIsInside(fix->peasant));
    fix->seen = level.events.write;
}

static void mor_end(morFix_t *fix) {
    reset_entities();
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
}

/* The orders the Peasant issued since the last call, by id; `last` is the latest one. */
static uint32_t mor_issued(morFix_t *fix, uint32_t *last) {
    uint32_t n = 0;
    for (; fix->seen < level.events.write; fix->seen++) {
        gameEvent_t const *event = G_QueuedEvent(fix->seen);
        if (event->edict == fix->peasant && (event->type == EVENT_PLAYER_UNIT_ISSUED_ORDER ||
            event->type == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER || event->type == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER))
            n++, *last = (uint32_t)event->value;
    }
    return n;
}

/* It stays inside under its harvest with nothing issued, and after its second issued `order` alone. */
static void mor_waits_for(morFix_t *fix, uint32_t order) {
    uint32_t last = 0;
    T_ASSERT(S_GoldMineWorkerIsInside(fix->peasant));
    T_EQ(G_GetCurrentOrderId(fix->peasant), G_OrderId("harvest"));
    T_EQ(mor_issued(fix, &last), 0u);
    mor_frames(MOR_STAY);
    T_ASSERT(!S_GoldMineWorkerIsInside(fix->peasant));
    T_EQ(mor_issued(fix, &last), 1u);
    T_EQ(last, order);
    T_EQ(fix->peasant->harvest ? fix->peasant->harvest->gold : 0, 10); /* it keeps the gold */
}

/* `script` picks who orders: the native, or the player's click. */
static bool mor_build(morFix_t *fix, bool script, vec2_t const *at) {
    return script ? G_IssueBuildOrder(fix->peasant, mor_barracks, at)
                  : G_IssueUnitBuildOrder(fix->peasant, mor_barracks, at, false, 0);
}

TEST(wc3_mine_orders, a_building_is_paid_inside_and_begun_outside) {
    vec2_t const site = { 256.0f, 64.0f };
    FOR_LOOP(script, 2) {
        morFix_t fix;
        mor_begin(&fix);
        T_ASSERT(mor_cost() > 0);
        T_ASSERT(mor_build(&fix, script, &site));
        T_EQ(mor_gold(), 1000 - mor_cost());
        mor_waits_for(&fix, mor_barracks);
        T_EQ(mor_gold(), 1000 - mor_cost());
        T_EQ(G_GetCurrentOrderId(fix.peasant), mor_barracks);
        T_EQ(fix.peasant->orders->build_project, mor_barracks);
        T_ASSERT(fix.peasant->orders->build_paid);
        mor_end(&fix);
    }
}

/* A second building, Stop and Move give the first one's cost back inside, and are what it does outside. */
TEST(wc3_mine_orders, a_later_order_inside_takes_the_buildings_place) {
    vec2_t const site = { 256.0f, 64.0f }, other = { 256.0f, -448.0f };
    FOR_LOOP(i, 3) {
        morFix_t fix;
        mor_begin(&fix);
        T_ASSERT(mor_build(&fix, true, &site));
        if (i == 0) T_ASSERT(mor_build(&fix, true, &other));
        if (i == 1) T_ASSERT(unit_issueimmediateorder(fix.peasant, "stop"));
        if (i == 2) T_ASSERT(unit_issueorder(fix.peasant, "move", &other));
        T_EQ(mor_gold(), i ? 1000 : 1000 - mor_cost());
        T_EQ(G_UnitQueuedOrderCount(fix.peasant), 1u);
        mor_waits_for(&fix, i == 0 ? mor_barracks : G_OrderId(i == 1 ? "stop" : "move"));
        T_EQ(mor_gold(), i ? 1000 : 1000 - mor_cost());
        T_EQ(fix.peasant->orders->build_project, i ? 0u : mor_barracks);
        if (!i) T_ASSERT(fix.peasant->goalentity && fix.peasant->goalentity->s.origin2.y < -300.0f);
        mor_end(&fix);
    }
}

/* With Shift the building waits behind what the Peasant has to do already. */
TEST(wc3_mine_orders, a_shift_building_waits_its_turn) {
    vec2_t const site = { 256.0f, 64.0f }, away = { -100.0f, 300.0f };
    morFix_t fix;
    mor_begin(&fix);
    T_ASSERT(unit_issueorder(fix.peasant, "move", &away));
    T_ASSERT(G_IssueUnitBuildOrder(fix.peasant, mor_barracks, &site, true, 0));
    T_EQ(G_UnitQueuedOrderCount(fix.peasant), 2u);
    T_EQ(mor_gold(), 1000 - mor_cost());
    mor_waits_for(&fix, G_OrderId("move"));
    T_EQ(G_UnitQueuedOrderCount(fix.peasant), 1u);
    mor_end(&fix);
}

/* A script's order without the money is taken inside, and issued outside where nothing comes of it. A player's is
 * refused, and so is one at a blocked site: both leave the earlier order alone. */
TEST(wc3_mine_orders, a_building_without_the_money_lapses_outside) {
    vec2_t const site = { 256.0f, 64.0f }, away = { -100.0f, 300.0f };
    morFix_t fix;
    mor_begin(&fix);
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 10;
    T_ASSERT(mor_build(&fix, true, &site));
    T_EQ(mor_gold(), 10);
    mor_waits_for(&fix, mor_barracks);
    T_EQ(mor_gold(), 10);
    T_EQ(G_GetCurrentOrderId(fix.peasant), 0u);
    T_EQ(fix.peasant->orders->build_project, 0u);
    mor_end(&fix);

    mor_begin(&fix);
    T_ASSERT(unit_issueorder(fix.peasant, "move", &away));
    T_ASSERT(!mor_build(&fix, true, &fix.mine->s.origin2));
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 10;
    T_ASSERT(!mor_build(&fix, false, &site));
    T_EQ(mor_gold(), 10);
    mor_waits_for(&fix, G_OrderId("move"));
    mor_end(&fix);
}

/* Every other order inside is issued once, as the worker comes out; ours issued it at the click as well. */
TEST(wc3_mine_orders, an_order_inside_is_issued_as_the_worker_comes_out) {
    static cstring_t const orders[] = { "stop", "holdposition", "move", "smart", "patrol", "harvest" };
    vec2_t const away = { -100.0f, 300.0f };
    FOR_LOOP(i, sizeof(orders) / sizeof(*orders)) {
        morFix_t fix;
        mor_begin(&fix);
        T_ASSERT(i < 2 ? unit_issueimmediateorder(fix.peasant, orders[i]) :
                 i < 5 ? unit_issueorder(fix.peasant, orders[i], &away) :
                 unit_issuetargetorder(fix.peasant, orders[i], fix.mine));
        mor_waits_for(&fix, G_OrderId(orders[i]));
        T_EQ(fix.peasant->orders->holding_position, i == 1);
        mor_end(&fix);
    }
}

/* Loaded inside the mine, a paid building still gives its cost back at Stop, and one that was not paid nothing. */
TEST(wc3_mine_orders, a_save_keeps_what_was_paid_inside) {
    cstring_t const filename = Test_TempPath("wc3-mine-orders-save.bin");
    vec2_t const site = { 256.0f, 64.0f };
    FOR_LOOP(poor, 2) {
        morFix_t fix;
        mor_begin(&fix);
        int32_t const held = poor ? 10 : 1000;
        uint32_t const index = (uint32_t)(fix.peasant - g_edicts);
        game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = held;
        T_ASSERT(mor_build(&fix, true, &site));
        T_ASSERT(WriteGame(filename));
        G_ClearUnitOrderQueue(fix.peasant);
        T_ASSERT(ReadGame(filename));
        fix.peasant = g_edicts + index;
        T_EQ(G_UnitQueuedOrderCount(fix.peasant), 1u);
        T_EQ(mor_gold(), poor ? held : held - mor_cost());
        T_ASSERT(unit_issueimmediateorder(fix.peasant, "stop"));
        T_EQ(mor_gold(), held);
        remove(filename);
        mor_end(&fix);
    }
}

/* A Peasant that dies inside gives the cost back. */
TEST(wc3_mine_orders, a_death_inside_gives_the_cost_back) {
    vec2_t const site = { 256.0f, 64.0f };
    morFix_t fix;
    mor_begin(&fix);
    T_ASSERT(mor_build(&fix, true, &site));
    unit_die(fix.peasant, NULL);
    T_EQ(mor_gold(), 1000);
    mor_end(&fix);
}
#endif

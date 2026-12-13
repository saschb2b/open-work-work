#ifdef BZ_TESTS
/*
 * t_current_order_idle.c — GetUnitCurrentOrder reads 0 once a unit's order has ended (issue #683).
 *
 * Measured in 1.29.2 (tools/parity/probes/routes.j, docs/games/warcraft-3/route-traces.md): every one of the 64 units
 * of the route traces read 0 once it had stopped, those ordered to an unreachable point too, and so did an idle
 * builder after Build or Repair. Maps test GetUnitCurrentOrder(u) == 0 to find idle units. Open Work Work kept the
 * last issued order (851986, move) for good.
 *
 * Covered (real G_RunFrame scheduler and the JASS natives): a Footman's move reads 851986 while it walks and 0 once
 * it stands, while the issued order GetIssuedOrderId and GetOrderPointX read stays; a Peasant reads 0
 * once its Repair has mended the building; a Shift-queued order still reads as the current order when the first ends.
 */

#include <string.h>
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

bool run_test_jass(cstring_t src);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define CO_MOVE_ID 851986u // the move order's id
#define CO_REPAIR_ID 852024u // the repair order's id
#define CO_WALK_TICKS 40 // ticks of 100 ms; a Footman walks 200 in well under 2 s
#define CO_REPAIR_TICKS 400 // thinks; a repair of 10 s at 0.1 s a think finishes well within

static char const co_repair_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Rng1\"\n"
    "C;X5;K\"DataA1\"\nC;X6;K\"DataB1\"\nC;X7;K\"DataC1\"\nC;X8;K\"DataD1\"\n"
    "C;X1;Y2;K\"Ahrp\"\nC;X2;K\"Arep\"\nC;X3;K\"mechanical,friend,nonancient,ground,air,structure\"\nC;X4;K50\n"
    "C;X5;K0.35\nC;X6;K1.5\nC;X7;K0.15\nC;X8;K0.6\n"
    "E\n";

static edict_t *co_find(uint32_t class_id) {
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].class_id == class_id) return g_edicts + i;
    return NULL;
}

static void co_run_frame(void) {
    level.started = level.scriptsStarted = true;
    level.time += FRAMETIME;
    globals.RunFrame();
}

static void co_call(cstring_t function) {
    jass_callbyname(level.vm, function, true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* The issue's case: a Footman ordered to move 200 reads 851986 while walking and 0 once it stands. The issued order
 * a trigger's response reads (GetIssuedOrderId, GetOrderPointX) stays as it was. */
TEST(wc3_current_order_idle, a_finished_move_reads_zero) {
    edict_t *foot;
    int tick;

    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit coFoot = null\n"
        "endglobals\n"
        "function coOrder takes nothing returns nothing\n"
        "  call BJassAssert(IssuePointOrder(coFoot, \"move\", 200.0, 0.0), \"move order taken\")\n"
        "endfunction\n"
        "function coWalking takes nothing returns nothing\n"
        "  call BJassAssert(GetUnitCurrentOrder(coFoot) == 851986, \"walking: move\")\n"
        "endfunction\n"
        "function coIdle takes nothing returns nothing\n"
        "  call BJassAssert(GetUnitCurrentOrder(coFoot) == 0, \"standing: no order\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set coFoot = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "endfunction\n"));
    foot = co_find(MAKEFOURCC('h','f','o','o'));
    T_NOT_NULL(foot);
    if (!foot) return;
    co_call("coOrder");
    co_run_frame();
    T_ASSERT(foot->currentmove && foot->currentmove->travel);
    co_call("coWalking");
    for (tick = 0; tick < CO_WALK_TICKS && foot->currentmove && foot->currentmove->travel; tick++)
        co_run_frame();
    T_ASSERT(tick < CO_WALK_TICKS);
    co_call("coIdle");
    T_EQ(G_GetIssuedOrderId(foot), CO_MOVE_ID); /* GetIssuedOrderId and GetOrderPoint* read this record */
    T_EQ(G_GetCurrentOrderId(foot), 0u);
}

/* 1.29.2 reads 0 for an idle builder after Repair: once the building is whole the Peasant stands with no order. */
TEST(wc3_current_order_idle, a_finished_repair_reads_zero) {
    gameClient_t *client = &game.clients[0];
    slkTestData_t *rows = parse_slk_string(co_repair_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    UnitAbilities_t abilities = { .abilList = "Ahrp" };
    UnitBalance_t balance;
    gameClient_t *saved;
    edict_t *worker, *hall;
    int think;

    setup_test_world();
    worker = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 0, 0);
    hall = alloc_test_unit(MAKEFOURCC('h','b','a','r'), 64, 0);
    worker->data.UnitAbilities = &abilities;
    worker->stand = unit_stand; /* a spawned unit's, which ends the order */
    worker->collision = 16.0f, hall->collision = 32.0f;
    worker->s.player = hall->s.player = client->ps.number;
    balance = *hall->data.UnitBalance;
    balance.reptm = 10, balance.goldRep = 0, balance.lumberRep = 0;
    hall->data.UnitBalance = &balance;
    hall->health.max_value = 500.0f, hall->health.value = 450.0f;
    hall->svflags |= SVF_MONSTER;
    T_ASSERT(unit_issuetargetorder(worker, "repair", hall));
    T_EQ(G_GetCurrentOrderId(worker), CO_REPAIR_ID);
    saved = g_edicts[0].client, g_edicts[0].client = NULL;
    for (think = 0; think < CO_REPAIR_TICKS && hall->health.value < hall->health.max_value; think++)
        worker->currentmove->think(worker);
    worker->currentmove->think(worker);
    g_edicts[0].client = saved;
    T_FEQ(hall->health.value, hall->health.max_value, 0.01f);
    T_EQ(G_GetCurrentOrderId(worker), 0u);
    G_SetSLKRows("AbilityData", old), free_slk_rows(rows);
}

/* A Shift-queued order is not an end: when the first move ends the queued one starts and reads as the order. */
TEST(wc3_current_order_idle, a_queued_order_follows_without_reading_zero) {
    vec2_t const first = { 120.0f, 0.0f }, second = { 120.0f, 160.0f };
    edict_t *foot;
    int tick;

    setup_test_world();
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "  call CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
                           "endfunction\n"));
    foot = co_find(MAKEFOURCC('h','f','o','o'));
    T_NOT_NULL(foot);
    if (!foot) return;
    T_ASSERT(G_IssueUnitPointOrder(foot, "move", &first, false, 0, 0.0f));
    T_ASSERT(G_IssueUnitPointOrder(foot, "patrol", &second, true, 0, 0.0f));
    for (tick = 0; tick < CO_WALK_TICKS && G_UnitQueuedOrderCount(foot); tick++) {
        co_run_frame();
        T_ASSERT(G_GetCurrentOrderId(foot) != 0);
    }
    T_ASSERT(tick < CO_WALK_TICKS);
    T_ASSERT(G_GetCurrentOrderId(foot) != 0);
}
#endif

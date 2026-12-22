#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

/* Warcraft III 1.29.2 takes a building's cost when the build order is given, not when the worker reaches the site
 * (#1704). Retail, build-pay probe on Lost Temple, Player 0 at 5000/5000: a Peasant ordered to build a Farm 1250
 * away paid 80/20 in the frame of the order; construction starting ~6 s later took nothing more. */

void build_build(edict_t *ent);

static uint32_t const bco_barracks = MAKEFOURCC('h', 'b', 'a', 'r');

static edict_t *bco_worker(void) {
    gameClient_t *client = &game.clients[0];
    edict_t *worker;
    static UnitProfile_t profile = { .builds = "hbar" };

    setup_test_world();
    worker = alloc_test_unit(MAKEFOURCC('h', 'p', 'e', 'a'), -128.0f, -128.0f);
    worker->data.UnitProfile = &profile;
    worker->s.player = client->ps.number;
    worker->svflags |= SVF_MONSTER;
    worker->movetype = MOVETYPE_STEP;
    worker->stand = unit_stand;
    worker->think = monster_think;
    worker->collision = 16.0f;
    gi.LinkEntity(worker);
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 1000;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    return worker;
}

static int32_t bco_gold(void) { return game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD]; }
static int32_t bco_lumber(void) { return game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_LUMBER]; }

TEST(wc3_build_cost, order_takes_the_cost_and_arrival_takes_nothing_more) {
    edict_t *worker = bco_worker();
    UnitBalance_t const *b = G_UnitBalance(bco_barracks);
    vec2_t point = { 64.0f, 64.0f };

    T_ASSERT(b->goldCost > 0 && b->lumberCost > 0);
    T_ASSERT(G_IssueBuildOrder(worker, bco_barracks, &point));
    T_EQ(bco_gold(), 1000 - b->goldCost);
    T_EQ(bco_lumber(), 1000 - b->lumberCost);
    worker->s.origin2 = worker->goalentity->s.origin2;
    build_build(worker);
    T_NOT_NULL(worker->build);
    T_EQ(bco_gold(), 1000 - b->goldCost);
    T_EQ(bco_lumber(), 1000 - b->lumberCost);
}

/* The issued-order event comes first and the payment after it, both before the native returns: a trigger there still
 * found 1000/1000 and the script 920/980 (build-from-mine.j, case "out", #3360). Ours paid ahead of the event. */
static cstring_t const bco_script =
    "globals\n"
    "  string seen = \"\"\n"
    "  integer act = 0\n"
    "endglobals\n"
    "function bco_ordered takes nothing returns nothing\n"
    "  local integer now = act\n"
    "  set seen = seen + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)) + \"/\"\n"
    "  set seen = seen + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER)) + \" \"\n"
    "  set act = 0\n"
    "  if now == 1 then\n"
    "    call IssueImmediateOrder(GetTriggerUnit(), \"stop\")\n"
    "  elseif now == 2 then\n"
    "    call IssueBuildOrderById(GetTriggerUnit(), 'hbar', 512.0, 64.0)\n"
    "  elseif now == 3 then\n"
    "    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 1)\n"
    "  endif\n"
    "endfunction\n"
    "function bco_stops takes nothing returns nothing\n"
    "  set act = 1\n"
    "endfunction\n"
    "function bco_sends takes nothing returns nothing\n"
    "  set act = 2\n"
    "endfunction\n"
    "function bco_spends takes nothing returns nothing\n"
    "  set act = 3\n"
    "endfunction\n"
    "function bco_check takes string expected returns nothing\n"
    "  call BJassAssert(seen == expected, \"seen \" + seen)\n"
    "  set seen = \"\"\n"
    "endfunction\n"
    "function bco_once takes nothing returns nothing\n"
    "  call bco_check(\"1000/1000 \")\n"
    "endfunction\n"
    "function bco_twice takes nothing returns nothing\n"
    "  call bco_check(\"1000/1000 1000/1000 \")\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
    "  call TriggerAddAction(t, function bco_ordered)\n"
    "endfunction\n";

static void bco_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    T_STREQ(jass_rterror_pending(level.vm) ? jass_rterror_message(level.vm) : "", "");
}

TEST(wc3_build_cost, the_order_event_comes_before_the_payment) {
    UnitBalance_t const *b = G_UnitBalance(bco_barracks);
    vec2_t const point = { 64.0f, 64.0f };
    edict_t *worker = bco_worker();

    T_ASSERT(run_test_jass(bco_script));
    T_ASSERT(G_IssueBuildOrder(worker, bco_barracks, &point)); /* a script's order */
    bco_call("bco_once");
    T_EQ(bco_gold(), 1000 - b->goldCost);
    T_ASSERT(unit_issueimmediateorder(worker, "stop"));
    bco_call("bco_stops");
    T_ASSERT(G_IssueUnitBuildOrder(worker, bco_barracks, &point, false, 0)); /* a click, stopped by the trigger */
    bco_call("bco_once");
    T_EQ(bco_gold(), 1000);
    T_EQ(bco_lumber(), 1000);
    T_ASSERT(!worker->orders->build_project);
    bco_call("bco_sends");
    T_ASSERT(G_IssueBuildOrder(worker, bco_barracks, &point)); /* the trigger orders another site, which is paid once */
    bco_call("bco_twice");
    T_EQ(bco_gold(), 1000 - b->goldCost);
    T_EQ(bco_lumber(), 1000 - b->lumberCost);
    T_FEQ(worker->goalentity->s.origin2.x, 512.0f, 0.01f);
    T_ASSERT(worker->orders->build_paid && unit_issueimmediateorder(worker, "stop"));
    T_EQ(bco_gold(), 1000);
}

/* Not measured in 1.29.2: a trigger that empties the purse. The worker sets off unpaid and is refused at the site. */
TEST(wc3_build_cost, a_purse_emptied_by_the_event_pays_nothing) {
    vec2_t const point = { 64.0f, 64.0f };
    edict_t *worker = bco_worker();

    T_ASSERT(run_test_jass(bco_script));
    bco_call("bco_spends");
    T_ASSERT(G_IssueBuildOrder(worker, bco_barracks, &point));
    T_EQ(bco_gold(), 1);
    T_EQ(bco_lumber(), 1000);
    T_ASSERT(!worker->orders->build_paid);
    worker->s.origin2 = worker->goalentity->s.origin2;
    build_build(worker);
    T_ASSERT(!worker->build);
    T_EQ(bco_gold(), 1);
    T_EQ(bco_lumber(), 1000);
}

/* Retail: Stop 1 s after a Farm order gave back all of its 80/20 in that frame. */
TEST(wc3_build_cost, stop_before_the_site_gives_the_cost_back) {
    edict_t *worker = bco_worker();
    vec2_t point = { 64.0f, 64.0f };

    T_ASSERT(G_IssueBuildOrder(worker, bco_barracks, &point));
    T_ASSERT(bco_gold() < 1000);
    T_ASSERT(unit_issueimmediateorder(worker, "stop"));
    T_EQ(bco_gold(), 1000);
    T_EQ(bco_lumber(), 1000);
    T_ASSERT(!worker->orders->build_paid && !worker->orders->build_project);
}

/* Retail: KillUnit on the Peasant 1 s after an Altar order gave back all of its 180/50 in that frame. */
TEST(wc3_build_cost, the_workers_death_gives_the_cost_back) {
    edict_t *worker = bco_worker();
    vec2_t point = { 64.0f, 64.0f };

    worker->die = unit_die;
    T_ASSERT(G_IssueBuildOrder(worker, bco_barracks, &point));
    T_ASSERT(bco_gold() < 1000);
    unit_die(worker, NULL);
    T_EQ(bco_gold(), 1000);
    T_EQ(bco_lumber(), 1000);
}

/* A second build order replaces the first: the purse holds only the second one's cost, and one indicator stands. */
TEST(wc3_build_cost, a_second_build_order_gives_the_first_ones_cost_back) {
    edict_t *worker = bco_worker();
    UnitBalance_t const *b = G_UnitBalance(bco_barracks);
    vec2_t point = { 64.0f, 64.0f }, other = { 512.0f, 64.0f };
    uint32_t previews = 0;

    T_ASSERT(G_IssueBuildOrder(worker, bco_barracks, &point));
    T_ASSERT(G_IssueBuildOrder(worker, bco_barracks, &other));
    T_EQ(bco_gold(), 1000 - b->goldCost);
    T_EQ(bco_lumber(), 1000 - b->lumberCost);
    FILTER_EDICTS(ent, ent->inuse && ent->s.class_id == bco_barracks) previews++;
    T_EQ(previews, 1u);
}

/* Retail, a player's Peasant given B, F and two Shift-clicks: each Farm's 80/20 went at its click, the second while
 * the Peasant still walked to the first. Stop clears both and gives both back. */
TEST(wc3_build_cost, a_shift_queued_site_is_paid_at_the_click_and_stop_gives_both_back) {
    edict_t *worker = bco_worker();
    UnitBalance_t const *b = G_UnitBalance(bco_barracks);
    vec2_t point = { 64.0f, 64.0f }, other = { 512.0f, 64.0f };

    T_ASSERT(G_IssueUnitBuildOrder(worker, bco_barracks, &point, false, worker->s.player));
    T_ASSERT(G_IssueUnitBuildOrder(worker, bco_barracks, &other, true, worker->s.player));
    T_EQ(G_UnitQueuedOrderCount(worker), 1u);
    T_EQ(bco_gold(), 1000 - 2 * b->goldCost);
    T_EQ(bco_lumber(), 1000 - 2 * b->lumberCost);
    T_ASSERT(unit_issueimmediateorder(worker, "stop"));
    T_EQ(G_UnitQueuedOrderCount(worker), 0u);
    T_EQ(bco_gold(), 1000);
    T_EQ(bco_lumber(), 1000);
}

/* A queued site that cannot be paid at the click is refused there, as an unqueued order is. */
TEST(wc3_build_cost, a_shift_queued_site_that_cannot_be_paid_is_refused) {
    edict_t *worker = bco_worker();
    UnitBalance_t const *b = G_UnitBalance(bco_barracks);
    vec2_t point = { 64.0f, 64.0f }, other = { 512.0f, 64.0f };

    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 2 * b->goldCost - 1;
    T_ASSERT(G_IssueUnitBuildOrder(worker, bco_barracks, &point, false, worker->s.player));
    T_ASSERT(!G_IssueUnitBuildOrder(worker, bco_barracks, &other, true, worker->s.player));
    T_EQ(G_UnitQueuedOrderCount(worker), 0u);
    T_EQ(bco_gold(), b->goldCost - 1);
}

/* When the queued entry starts it keeps its one payment: the purse is not charged a second time. */
TEST(wc3_build_cost, a_started_queued_site_is_not_paid_twice) {
    edict_t *worker = bco_worker();
    UnitBalance_t const *b = G_UnitBalance(bco_barracks);
    vec2_t point = { 64.0f, 64.0f }, other = { 512.0f, 64.0f };

    T_ASSERT(G_IssueUnitBuildOrder(worker, bco_barracks, &point, false, worker->s.player));
    T_ASSERT(G_IssueUnitBuildOrder(worker, bco_barracks, &other, true, worker->s.player));
    worker->s.origin2 = worker->goalentity->s.origin2;
    build_build(worker);
    T_NOT_NULL(worker->build);
    T_ASSERT(G_UnitStartNextQueuedOrder(worker));
    T_EQ(G_UnitQueuedOrderCount(worker), 0u);
    T_EQ(worker->orders->build_project, bco_barracks);
    T_ASSERT(worker->orders->build_paid);
    T_EQ(bco_gold(), 1000 - 2 * b->goldCost);
    T_EQ(bco_lumber(), 1000 - 2 * b->lumberCost);
}

/* A paid pending order keeps its paid state through a save, so a Stop after the load still gives the cost back. */
TEST(wc3_build_cost, a_paid_order_stays_paid_through_a_save) {
    cstring_t const filename = Test_TempPath("wc3-build-cost-save.bin");
    edict_t *worker = bco_worker();
    vec2_t point = { 64.0f, 64.0f };
    uint32_t const index = (uint32_t)(worker - g_edicts);

    T_ASSERT(G_IssueBuildOrder(worker, bco_barracks, &point));
    T_ASSERT(worker->orders->build_paid);
    T_ASSERT(WriteGame(filename));
    worker->orders->build_paid = false;
    T_ASSERT(ReadGame(filename));
    T_ASSERT(g_edicts[index].orders && g_edicts[index].orders->build_paid);
    remove(filename);
}

TEST(wc3_build_cost, order_refused_when_the_cost_cannot_be_paid) {
    edict_t *worker = bco_worker();
    vec2_t point = { 64.0f, 64.0f };

    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = G_UnitBalance(bco_barracks)->goldCost - 1;
    T_ASSERT(!G_IssueBuildOrder(worker, bco_barracks, &point));
    T_EQ(bco_gold(), G_UnitBalance(bco_barracks)->goldCost - 1);
    T_EQ(bco_lumber(), 1000);
}
#endif

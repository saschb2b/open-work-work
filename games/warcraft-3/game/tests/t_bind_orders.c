#ifdef BZ_TESTS
/*
 * What a unit that is held keeps of its order (#2139), as 1.29.2's player units did under a net, Entangling Roots,
 * Purge and Cyclone (tools/parity/probes/hold-keeps-order.j and net-on-workers.j, docs/games/warcraft-3/bound-units.md
 * and held-orders.md). A net took the goal away under whatever its victim did: a Peasant caught between two chops
 * crashed the game.
 */
#include "t_bind_fixture.h"
#include "../core/map_control.h"
#include "../units/script_order.h"

/* A walking unit is held: it stands where it is under its order and walks on once it is free. Only the Cyclone, a stun,
 * raises events, its own and the walk's again (#3368, t_stun_orders.c). */
static void bo_walk_goes_on(uint32_t code) {
    bool const stuns = code == BO_CYCLONE;
    edict_t *unit = bo_begin(MAKEFOURCC('h','f','o','o'));
    T_ASSERT(bo_walk(unit, BO_FAR));
    bo_run(unit, 10);
    float const at = unit->s.origin2.x;
    T_ASSERT(at > 100.0f);
    bo_hold(unit, code);
    T_STREQ(bo_seen, stuns ? "t851973 " : "");
    bo_run(unit, BO_HELD - 2);
    T_FEQ(unit->s.origin2.x, at, 0.001f);
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("move"));
    T_STREQ(bo_seen, "");
    T_ASSERT(G_AnimationHasPrimary(unit->animation, "stand"));
    bo_run(unit, 20);
    T_STREQ(bo_seen, stuns ? "p851986 " : "");
    T_ASSERT(unit->s.origin2.x > at + 50.0f);
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("move"));
    T_ASSERT(G_AnimationHasPrimary(unit->animation, "walk"));
    bo_end();
}

TEST(wc3_bind_orders, a_netted_walker_stands_and_walks_on) { bo_walk_goes_on(BO_NET); }
TEST(wc3_bind_orders, a_purged_walker_stands_and_walks_on) { bo_walk_goes_on(BO_PURGE); }
TEST(wc3_bind_orders, a_cycloned_walker_walks_on) { bo_walk_goes_on(BO_CYCLONE); }

/* Told to walk while it is held, a unit takes the order at once, turns to its way and walks once it is free. */
static void bo_new_walk_waits(uint32_t code) {
    edict_t *unit = bo_begin(MAKEFOURCC('h','f','o','o'));
    bo_hold(unit, code);
    bo_run(unit, 2);
    T_ASSERT(bo_walk(unit, -BO_FAR));
    bo_run(unit, BO_HELD - 5);
    T_FEQ(unit->s.origin2.x, 0.0f, 0.001f);
    T_FEQ(fabsf(unit->facing), (float)M_PI, 0.01f);
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("move"));
    bo_run(unit, 20);
    T_ASSERT(unit->s.origin2.x < -50.0f);
    bo_end();
}

TEST(wc3_bind_orders, a_netted_unit_takes_a_walk_for_later) { bo_new_walk_waits(BO_NET); }
TEST(wc3_bind_orders, a_rooted_unit_takes_a_walk_for_later) { bo_new_walk_waits(BO_ROOTS); }
TEST(wc3_bind_orders, a_purged_unit_takes_a_walk_for_later) { bo_new_walk_waits(BO_PURGE); }

/* Entangling Roots end the walk for good, and Defend issues its off order there. */
TEST(wc3_bind_orders, roots_end_a_walk) {
    static UnitAbilities_t abilities = { .abilList = "Adef" };
    edict_t *unit = bo_begin(MAKEFOURCC('h','f','o','o'));
    T_ASSERT(G_TestPushAbilityConfig("[Adef]\nOrder=defend\nUnorder=undefend\n"));
    unit->data.UnitAbilities = &abilities;
    T_ASSERT(bo_walk(unit, BO_FAR));
    bo_run(unit, 10);
    float const at = unit->s.origin2.x;
    bo_hold(unit, BO_ROOTS);
    T_STREQ(bo_seen, "o852056 "); /* undefend */
    T_EQ(G_GetCurrentOrderId(unit), 0);
    bo_run(unit, BO_HELD + 20);
    T_FEQ(unit->s.origin2.x, at, 0.001f);
    T_EQ(G_GetCurrentOrderId(unit), 0);
    G_TestPopAbilityConfig();
    bo_end();
}

/* A Footman whose blow at the enemy beside it has just landed. */
static edict_t *bo_fighter(edict_t **farm) {
    edict_t *unit = bo_begin(MAKEFOURCC('h','f','o','o'));
    unit->unit_state->attack1 = bo_blow;
    *farm = bo_unit(MAKEFOURCC('h','f','o','o'), 1, 60.0f, 0.0f);
    (*farm)->think = NULL;
    T_ASSERT(G_IssueTargetOrderById(unit, G_OrderId("attack"), *farm));
    FOR_LOOP(i, 20) {
        bo_run(unit, 1);
        if ((*farm)->health.value < 1000.0f) break;
    }
    T_ASSERT((*farm)->health.value < 1000.0f);
    return unit;
}

/* A fight beside the unit goes on under a net and Purge, and ends for good with Entangling Roots. */
static void bo_fight(uint32_t code, bool goes_on) {
    edict_t *farm, *unit = bo_fighter(&farm);
    bo_hold(unit, code);
    T_STREQ(bo_seen, "");
    T_EQ(G_GetCurrentOrderId(unit), goes_on ? G_OrderId("attack") : 0);
    float const held = farm->health.value;
    bo_run(unit, BO_HELD - 2);
    T_EQ(farm->health.value < held, goes_on);
    float const freed = farm->health.value;
    bo_run(unit, 30);
    T_EQ(farm->health.value < freed, goes_on);
    bo_end();
}

TEST(wc3_bind_orders, a_netted_unit_fights_on) { bo_fight(BO_NET, true); }
TEST(wc3_bind_orders, a_purged_unit_fights_on) { bo_fight(BO_PURGE, true); }
TEST(wc3_bind_orders, roots_end_a_fight) { bo_fight(BO_ROOTS, false); }

/* Runs a stun or a pause of one second on a unit at work: it stands all the while. */
static void bo_stopped(edict_t *unit, bool paused) {
    if (paused) G_PauseUnit(unit, true);
    else T_NOT_NULL(unit_applystatus(unit, &(status_application_t){ .buff = "Bstu", .level = 1, .duration = 1.0f }));
    FOR_LOOP(i, 9) {
        bo_run(unit, 1);
        T_ASSERT(G_AnimationHasPrimary(unit->animation, "stand"));
    }
    if (paused) G_PauseUnit(unit, false);
    bo_run(unit, 1);
}

/* Fix (#2139): a swing that a stun or a pause stops is over. The unit stands, and afterwards it swings anew: 0.4 s to its
 * damage point, wherever the swing was. 1.29.2 shows the stand (input-held-poses.j) and issues the order again. Ours froze
 * in the pose and dealt the blow with what was left of the swing. */
static void bo_swing_begins_anew(bool paused) {
    edict_t *farm, *unit = bo_fighter(&farm);
    float const life = farm->health.value; /* it regains a little of it all the time */
    uint32_t const last = unit->unit_state->attack_hit_time;
    FOR_LOOP(i, 20) { /* on to 0.1 s before the next blow */
        if (unit->unit_state->attack_hit_time != last && unit->wait < 0.15f) break;
        bo_run(unit, 1);
    }
    T_ASSERT(G_AnimationHasPrimary(unit->animation, "attack"));
    T_ASSERT(farm->health.value > life - 1.0f);
    bo_stopped(unit, paused);
    T_ASSERT(G_AnimationHasPrimary(unit->animation, "attack"));
    bo_run(unit, 3);
    T_ASSERT(farm->health.value > life - 1.0f);
    bo_run(unit, 2);
    T_ASSERT(farm->health.value < life - 5.0f);
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("attack"));
    bo_end();
}

TEST(wc3_bind_orders, a_stunned_fighter_stands_and_swings_anew) { bo_swing_begins_anew(false); }
TEST(wc3_bind_orders, a_paused_fighter_stands_and_swings_anew) { bo_swing_begins_anew(true); }

/* A Peasant told to harvest the tree `at` world units east of it. */
static edict_t *bo_lumberjack(float at, edict_t **tree) {
    edict_t *unit = bo_begin(MAKEFOURCC('h','p','e','a'));
    bo_worker(unit);
    *tree = bo_tree(at);
    T_ASSERT(G_IssueTargetOrderById(unit, G_OrderId("harvest"), *tree));
    return unit;
}

/* One at its tree, `phase` frames into its work there. */
static edict_t *bo_chopper(uint32_t phase, edict_t **tree) {
    edict_t *unit = bo_lumberjack(150.0f, tree);
    FOR_LOOP(i, 40) {
        bo_run(unit, 1);
        if ((*tree)->health.value < 500.0f) break;
    }
    T_ASSERT((*tree)->health.value < 500.0f);
    bo_run(unit, phase);
    return unit;
}

/* Wherever its swing is, a net and roots end the Peasant's chopping for good, with the order's event once more. The net
 * crashed the game in the backswing. */
static void bo_chopping_ends(uint32_t code) {
    FOR_LOOP(phase, 11) {
        edict_t *tree, *unit = bo_chopper(phase, &tree);
        float const life = tree->health.value;
        bo_hold(unit, code);
        T_STREQ(bo_seen, "t852018 "); /* harvest */
        T_EQ(G_GetCurrentOrderId(unit), 0);
        bo_run(unit, BO_HELD + 30);
        T_FEQ(tree->health.value, life, 0.001f);
        T_EQ(G_GetCurrentOrderId(unit), 0);
        bo_end();
    }
}

TEST(wc3_bind_orders, a_net_ends_the_chopping) { bo_chopping_ends(BO_NET); }
TEST(wc3_bind_orders, roots_end_the_chopping) { bo_chopping_ends(BO_ROOTS); }

/* Purge does not keep a Peasant from its tree. */
TEST(wc3_bind_orders, a_purged_peasant_chops_on) {
    edict_t *tree, *unit = bo_chopper(5, &tree);
    float const life = tree->health.value;
    bo_hold(unit, BO_PURGE);
    bo_run(unit, BO_HELD - 5);
    T_ASSERT(tree->health.value < life - 1.0f);
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("harvest"));
    bo_end();
}

/* A Cyclone holds the chopping, wherever the swing is, and lets it go on. */
TEST(wc3_bind_orders, a_cycloned_peasant_chops_on_when_it_is_down) {
    FOR_LOOP(phase, 11) {
        edict_t *tree, *unit = bo_chopper(phase, &tree);
        float const life = tree->health.value;
        bo_hold(unit, BO_CYCLONE);
        bo_run(unit, 1);
        T_ASSERT(G_AnimationHasPrimary(unit->animation, "stand"));
        bo_run(unit, BO_HELD - 3);
        T_ASSERT(G_AnimationHasPrimary(unit->animation, "stand"));
        T_FEQ(tree->health.value, life, 0.001f);
        T_EQ(G_GetCurrentOrderId(unit), G_OrderId("harvest"));
        bo_run(unit, 30);
        T_ASSERT(tree->health.value < life);
        bo_end();
    }
}

/* One stunned after its last chop does not chop once more: it goes home with its load, or stands without a home. */
TEST(wc3_bind_orders, a_stun_after_the_last_chop_leaves_the_tree) {
    edict_t *tree, *unit = bo_chopper(0, &tree);
    S_SetCarriedResource(unit, RETURN_RESOURCE_LUMBER, 10);
    float const life = tree->health.value;
    bo_stopped(unit, false);
    bo_run(unit, 20);
    T_FEQ(tree->health.value, life, 0.001f);
    T_EQ(unit->harvest->lumber, 10u);
    bo_end();
}

/* The way to the tree is a walk: a net leaves it, roots end it, neither with an event. */
static void bo_way_to_the_tree(uint32_t code, bool goes_on) {
    edict_t *tree, *unit = bo_lumberjack(800.0f, &tree);
    bo_run(unit, 10);
    float const at = unit->s.origin2.x;
    T_ASSERT(at > 100.0f && at < 400.0f);
    bo_hold(unit, code);
    T_STREQ(bo_seen, "");
    T_EQ(G_GetCurrentOrderId(unit), goes_on ? G_OrderId("harvest") : 0);
    bo_run(unit, BO_HELD - 2);
    T_FEQ(unit->s.origin2.x, at, 0.001f);
    T_ASSERT(G_AnimationHasPrimary(unit->animation, "stand"));
    bo_run(unit, 50);
    T_EQ(tree->health.value < 500.0f, goes_on);
    T_EQ(G_GetCurrentOrderId(unit), goes_on ? G_OrderId("harvest") : 0);
    bo_end();
}

TEST(wc3_bind_orders, a_net_leaves_the_way_to_the_tree) { bo_way_to_the_tree(BO_NET, true); }
TEST(wc3_bind_orders, roots_end_the_way_to_the_tree) { bo_way_to_the_tree(BO_ROOTS, false); }

/* A Peasant at the repair of a Farm that has 100 life. */
static edict_t *bo_repairer(edict_t **farm) {
    edict_t *unit = bo_begin(MAKEFOURCC('h','p','e','a'));
    bo_worker(unit);
    *farm = bo_hurt_farm(70.0f);
    T_ASSERT(S_OrderRepair(unit, *farm, MAKEFOURCC('A','h','r','p')));
    G_RecordNonpointOrder(unit, G_OrderId("repair"), *farm);
    bo_run(unit, 10);
    T_ASSERT((*farm)->health.value > 101.0f);
    return unit;
}

/* A net and roots end a repair for good, without an event. */
static void bo_repair_ends(uint32_t code) {
    edict_t *farm, *unit = bo_repairer(&farm);
    float const life = farm->health.value;
    bo_hold(unit, code);
    T_STREQ(bo_seen, "");
    T_EQ(G_GetCurrentOrderId(unit), 0);
    bo_run(unit, BO_HELD + 20);
    T_FEQ(farm->health.value, life, 0.001f);
    T_EQ(G_GetCurrentOrderId(unit), 0);
    bo_end();
}

TEST(wc3_bind_orders, a_net_ends_a_repair) { bo_repair_ends(BO_NET); }
TEST(wc3_bind_orders, roots_end_a_repair) { bo_repair_ends(BO_ROOTS); }

/* A Peasant who puts the building up himself is told of it under roots: `stop` and the `repair` of his site, which are
 * over as well (net-on-workers.j, #3368). A net tells him nothing. */
static void bo_building_ends(uint32_t code, cstring_t seen) {
    edict_t *farm, *unit = bo_repairer(&farm);
    G_AddConstruction(farm)->primary_builder = unit;
    bo_hold(unit, code);
    T_STREQ(bo_seen, seen);
    T_EQ(G_GetCurrentOrderId(unit), 0);
    bo_end();
}

TEST(wc3_bind_orders, a_net_ends_the_building_without_an_event) { bo_building_ends(BO_NET, ""); }
TEST(wc3_bind_orders, roots_end_the_building_with_stop_and_repair) { bo_building_ends(BO_ROOTS, "o851972 t852024 "); }

/* A stun interrupts the repair and lets it go on. */
TEST(wc3_bind_orders, a_stunned_peasant_repairs_on) {
    edict_t *farm, *unit = bo_repairer(&farm);
    float const life = farm->health.value;
    umove_t const *const work = unit->currentmove;
    bo_stopped(unit, false);
    T_ASSERT(unit->currentmove == work);
    T_ASSERT(farm->health.value < life + 1.0f);
    bo_run(unit, 10);
    T_ASSERT(farm->health.value > life + 1.0f);
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("repair"));
    bo_end();
}

/* A net and roots end a channel with a `stop`. */
static void bo_channel_ends(uint32_t code) {
    edict_t *unit = bo_begin(MAKEFOURCC('H','a','m','g'));
    vec2_t const at = { 500.0f, 0.0f };
    G_AddChannel(unit);
    G_GetChannel(unit)->code = MAKEFOURCC('A','H','b','z');
    G_RecordPointOrder(unit, G_OrderId("blizzard"), &at);
    bo_hold(unit, code);
    T_STREQ(bo_seen, "o851972 "); /* stop */
    T_EQ(G_GetCurrentOrderId(unit), 0);
    T_ASSERT(!G_GetChannel(unit) || !G_GetChannel(unit)->code);
    bo_end();
}

TEST(wc3_bind_orders, a_net_ends_a_channel) { bo_channel_ends(BO_NET); }
TEST(wc3_bind_orders, roots_end_a_channel) { bo_channel_ends(BO_ROOTS); }

/* A computer sees to its unit in a net at once: `stop`, then the order it had once more (ensnare-order.j, #3368). */
static void bo_computers(edict_t *unit, cstring_t seen) {
    game.clients[0].ps.number = 0, game.clients[0].jass.controller = MAP_CONTROL_COMPUTER;
    bo_hold(unit, BO_NET);
    T_STREQ(bo_seen, seen);
}

static void bo_computers_end(void) {
    game.clients[0].jass.controller = MAP_CONTROL_USER;
    bo_end();
}

/* Its walk goes on afterwards by itself. */
TEST(wc3_bind_orders, a_computers_netted_walker_gets_its_walk_again) {
    edict_t *unit = bo_begin(MAKEFOURCC('h','f','o','o'));
    T_ASSERT(bo_walk(unit, BO_FAR));
    bo_run(unit, 10);
    float const at = unit->s.origin2.x;
    bo_computers(unit, "o851972 p851986 ");
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("move"));
    bo_run(unit, BO_HELD + 20);
    T_STREQ(bo_seen, "");
    T_ASSERT(unit->s.origin2.x > at + 50.0f);
    bo_computers_end();
}

/* A unit without an order gets 851974 as the net goes. A second net over the first one is no end of it. */
TEST(wc3_bind_orders, a_computers_netted_idle_unit_is_told_of_the_end) {
    edict_t *unit = bo_begin(MAKEFOURCC('h','f','o','o'));
    bo_computers(unit, "o851972 ");
    bo_run(unit, BO_HELD / 2);
    T_STREQ(bo_seen, "");
    bo_computers(unit, "o851972 ");
    bo_run(unit, BO_HELD - 2);
    T_STREQ(bo_seen, "");
    bo_run(unit, 4);
    T_STREQ(bo_seen, "o851974 ");
    T_EQ(G_GetCurrentOrderId(unit), 0);
    bo_computers_end();
}

/* A worker does not go back to its tree by itself: the computer has a new job for it once it is free. */
static void bo_computers_worker(edict_t *unit, edict_t *tree, cstring_t seen) {
    bo_computers(unit, seen);
    float const life = tree->health.value;
    T_EQ(G_GetCurrentOrderId(unit), 0);
    bo_run(unit, BO_HELD + 20);
    T_STREQ(bo_seen, "o851974 ");
    T_FEQ(tree->health.value, life, 0.001f);
    bo_computers_end();
}

TEST(wc3_bind_orders, a_computers_netted_worker_on_its_way_waits_for_a_job) {
    edict_t *tree, *unit = bo_lumberjack(800.0f, &tree);
    bo_run(unit, 10);
    bo_computers_worker(unit, tree, "o851972 t852018 ");
}

TEST(wc3_bind_orders, a_computers_netted_chopper_waits_for_a_job) {
    edict_t *tree, *unit = bo_chopper(5, &tree);
    bo_computers_worker(unit, tree, "t852018 o851972 ");
}
#endif

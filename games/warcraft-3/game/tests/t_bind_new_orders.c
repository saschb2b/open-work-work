#ifdef BZ_TESTS
/*
 * What a unit that a net, Entangling Roots or the pause of a Purge holds does with a new order, what an idle one does
 * about a hit, and how far a netted one reaches (#2139): 1.29.2's player units in tools/parity/probes/net-new-orders.j,
 * net-hit.j, net-acquire.j and net-range.j (docs/games/warcraft-3/bound-units.md). Ours took every order and marched on
 * the spot to its tree, ran on the spot from a hit, and a Rifleman under a net shot no further than a Footman strikes.
 */
#include "t_bind_fixture.h"
#include "../units/script_order.h"

#define BN_REACH 122.0f // world units between centres; bo_blow's 90 and the collision of both, 16 each
#define BN_NET_REACH 160.0f // the same under a net, whose Melee Attack Range is 128

static uint32_t const bn_all[] = { BO_NET, BO_ROOTS, BO_PURGE };

/* A script gives the unit an order at a widget. bo_seen has its events. */
static bool bn_tell(edict_t *unit, cstring_t order, edict_t *target) {
    uint32_t const seen = level.events.write;
    bool const taken = G_ScriptTargetOrder(unit, G_OrderId(order), target);
    bo_seen[0] = '\0', bo_note(unit, seen);
    return taken;
}

/* A unit of player 0 under a hold, beside nobody. */
static edict_t *bn_held(uint32_t class_id, uint32_t code) {
    edict_t *unit = bo_begin(class_id);
    unit->unit_state->attack1 = bo_blow;
    bo_hold(unit, code);
    T_ASSERT(S_UnitIsBound(unit));
    return unit;
}

/* An enemy that does nothing. */
static edict_t *bn_foe(float x) {
    edict_t *foe = bo_unit(MAKEFOURCC('h','f','o','o'), 1, x, 0.0f);
    foe->think = NULL;
    return foe;
}

/* The order was refused: no event, and the unit reads what it read. */
static void bn_refused(edict_t *unit, cstring_t order, edict_t *target, uint32_t reads) {
    T_ASSERT(!bn_tell(unit, order, target));
    T_STREQ(bo_seen, "");
    T_EQ(G_GetCurrentOrderId(unit), reads);
}

/* An `attack` at an enemy out of reach is an order at the enemy's place, where the unit walks when it is free. */
static void bn_far_attack(uint32_t code) {
    edict_t *unit = bn_held(MAKEFOURCC('h','f','o','o'), code), *foe = bn_foe(800.0f);
    T_ASSERT(bn_tell(unit, "attack", foe));
    T_STREQ(bo_seen, "p851983 ");
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("attack"));
    T_NULL(G_GetIssuedOrderTarget(unit));
    bo_run(unit, BO_HELD - 5);
    T_FEQ(unit->s.origin2.x, 0.0f, 0.001f);
    bo_run(unit, 20);
    T_ASSERT(unit->s.origin2.x > 50.0f);
    bo_end();
}

TEST(wc3_bind_new_orders, a_netted_units_far_attack_goes_to_the_place) { bn_far_attack(BO_NET); }
TEST(wc3_bind_new_orders, a_rooted_units_far_attack_goes_to_the_place) { bn_far_attack(BO_ROOTS); }
TEST(wc3_bind_new_orders, a_purged_units_far_attack_goes_to_the_place) { bn_far_attack(BO_PURGE); }

/* `smart` at an enemy out of reach is refused, and the order before it stays. */
TEST(wc3_bind_new_orders, a_held_unit_refuses_smart_at_a_far_enemy) {
    FOR_LOOP(i, sizeof(bn_all) / sizeof(*bn_all)) {
        edict_t *unit = bn_held(MAKEFOURCC('h','f','o','o'), bn_all[i]), *foe = bn_foe(800.0f);
        T_ASSERT(bo_walk(unit, -BO_FAR));
        bn_refused(unit, "smart", foe, G_OrderId("move"));
        bo_run(unit, BO_HELD + 10);
        T_ASSERT(unit->s.origin2.x < -50.0f);
        bo_end();
    }
}

/* It strikes the enemy it reaches. */
TEST(wc3_bind_new_orders, a_held_unit_strikes_what_it_reaches) {
    static uint32_t const holds[] = { BO_NET, BO_PURGE };
    static cstring_t const orders[] = { "attack", "smart" };
    FOR_LOOP(i, 4) {
        edict_t *unit = bn_held(MAKEFOURCC('h','f','o','o'), holds[i % 2]), *foe = bn_foe(100.0f);
        T_ASSERT(bn_tell(unit, orders[i / 2], foe));
        T_STREQ(bo_seen, i / 2 ? "t851971 " : "t851983 ");
        bo_run(unit, 10);
        T_ASSERT(foe->health.value < 1000.0f);
        bo_end();
    }
}

/* A net and roots keep a worker from gathering and repairing, far or near. */
static void bn_no_work(uint32_t code) {
    static cstring_t const orders[] = { "harvest", "smart" };
    static float const ways[] = { 110.0f, 600.0f };
    FOR_LOOP(i, 4) {
        edict_t *unit = bn_held(MAKEFOURCC('h','p','e','a'), code);
        bo_worker(unit);
        bn_refused(unit, orders[i / 2], bo_tree(ways[i % 2]), 0);
        bo_end();
    }
    FOR_LOOP(i, 2) {
        edict_t *unit = bn_held(MAKEFOURCC('h','p','e','a'), code);
        bo_worker(unit);
        bn_refused(unit, "repair", bo_hurt_farm(i ? 600.0f : 70.0f), 0);
        bo_end();
    }
}

TEST(wc3_bind_new_orders, a_netted_worker_refuses_work) { bn_no_work(BO_NET); }
TEST(wc3_bind_new_orders, a_rooted_worker_refuses_work) { bn_no_work(BO_ROOTS); }

/* Purge does not: a tree far or near, and the Farm in reach. A Farm it had to walk to is refused. */
TEST(wc3_bind_new_orders, a_purged_worker_works_where_it_stands) {
    static float const ways[] = { 110.0f, 600.0f };
    FOR_LOOP(i, 2) {
        edict_t *unit = bn_held(MAKEFOURCC('h','p','e','a'), BO_PURGE), *tree = bo_tree(ways[i]);
        bo_worker(unit);
        T_ASSERT(bn_tell(unit, "harvest", tree));
        T_STREQ(bo_seen, "t852018 ");
        bo_run(unit, BO_HELD - 5);
        T_EQ(tree->health.value < 500.0f, i == 0);
        bo_end();
    }
    FOR_LOOP(i, 2) {
        edict_t *unit = bn_held(MAKEFOURCC('h','p','e','a'), BO_PURGE), *farm = bo_hurt_farm(i ? 600.0f : 70.0f);
        bo_worker(unit);
        T_EQ(bn_tell(unit, "repair", farm), i == 0);
        T_STREQ(bo_seen, i ? "" : "t852024 ");
        bo_run(unit, 10);
        T_EQ(farm->health.value > 101.0f, i == 0);
        bo_end();
    }
}

/* `smart` at the hurt Farm answers true, raises its event and is over: it neither repairs nor walks there. It turns to
 * the Farm all the same (input-held-clicks.j). */
TEST(wc3_bind_new_orders, a_held_workers_smart_at_a_hurt_farm_is_lost) {
    FOR_LOOP(i, sizeof(bn_all) / sizeof(*bn_all)) {
        edict_t *unit = bn_held(MAKEFOURCC('h','p','e','a'), bn_all[i]), *farm = bo_hurt_farm(600.0f);
        bo_worker(unit);
        unit->facing = (float)M_PI_2;
        T_ASSERT(bn_tell(unit, "smart", farm));
        T_STREQ(bo_seen, "t851971 ");
        T_EQ(G_GetCurrentOrderId(unit), 0);
        bo_run(unit, 5);
        T_FEQ(unit->facing, 0.0f, 0.2f);
        bo_run(unit, BO_HELD + 5);
        T_FEQ(unit->s.origin2.x, 0.0f, 0.001f);
        bo_end();
    }
}

/* So is a patrol. */
TEST(wc3_bind_new_orders, a_held_units_patrol_is_lost) {
    FOR_LOOP(i, sizeof(bn_all) / sizeof(*bn_all)) {
        edict_t *unit = bn_held(MAKEFOURCC('h','f','o','o'), bn_all[i]);
        uint32_t const seen = level.events.write;
        bool held;
        T_ASSERT(G_ScriptPointOrder(unit, G_OrderId("patrol"), &MAKE(vec2_t, 600.0f, 0.0f), &held));
        bo_seen[0] = '\0', bo_note(unit, seen);
        T_STREQ(bo_seen, "p851990 ");
        T_EQ(G_GetCurrentOrderId(unit), 0);
        bo_run(unit, BO_HELD + 10);
        T_FEQ(unit->s.origin2.x, 0.0f, 0.001f);
        bo_end();
    }
}

/* And `smart` at an item, under a net and roots. */
TEST(wc3_bind_new_orders, a_held_heros_way_to_an_item_is_lost) {
    static uint32_t const holds[] = { BO_NET, BO_ROOTS };
    FOR_LOOP(i, 2) {
        edict_t *unit = bn_held(MAKEFOURCC('H','p','a','l'), holds[i]);
        edict_t *item = alloc_test_unit(MAKEFOURCC('r','a','t','f'), 600.0f, 0.0f);
        SP_SpawnItem(item), gi.LinkEntity(item);
        T_ASSERT(bn_tell(unit, "smart", item));
        T_STREQ(bo_seen, "t851971 ");
        T_EQ(G_GetCurrentOrderId(unit), 0);
        bo_run(unit, BO_HELD + 10);
        T_FEQ(unit->s.origin2.x, 0.0f, 0.001f);
        bo_end();
    }
}

/* A `move` at a unit follows it once the hold is over. */
TEST(wc3_bind_new_orders, a_held_unit_follows_when_it_is_free) {
    FOR_LOOP(i, sizeof(bn_all) / sizeof(*bn_all)) {
        edict_t *unit = bn_held(MAKEFOURCC('h','f','o','o'), bn_all[i]);
        edict_t *friend = bo_unit(MAKEFOURCC('h','f','o','o'), 0, 800.0f, 0.0f);
        T_ASSERT(bn_tell(unit, "move", friend));
        T_STREQ(bo_seen, "t851986 ");
        bo_run(unit, BO_HELD - 5);
        T_EQ(G_GetCurrentOrderId(unit), G_OrderId("move"));
        T_FEQ(unit->s.origin2.x, 0.0f, 0.001f);
        bo_run(unit, 20);
        T_ASSERT(unit->s.origin2.x > 50.0f);
        bo_end();
    }
}

/* A building is refused under a net and roots, and taken in Purge's pause. */
TEST(wc3_bind_new_orders, a_netted_worker_refuses_to_build) {
    static UnitProfile_t const profile = { .builds = "hhou" };
    uint32_t const farm = MAKEFOURCC('h','h','o','u');
    vec2_t const site = { 704.0f, 0.0f };
    FOR_LOOP(i, sizeof(bn_all) / sizeof(*bn_all)) {
        edict_t *unit = bn_held(MAKEFOURCC('h','p','e','a'), bn_all[i]);
        bool const taken = bn_all[i] == BO_PURGE;
        unit->data.UnitProfile = &profile;
        G_GetPlayerByNumber(0)->stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
        G_GetPlayerByNumber(0)->stats[PLAYERSTATE_RESOURCE_LUMBER] = 1000;
        T_EQ(G_IssueBuildOrder(unit, farm, &site), taken);
        T_EQ(G_GetCurrentOrderId(unit), taken ? farm : 0);
        T_EQ(unit->orders->build_project, taken ? farm : 0);
        bo_end();
    }
}

/* A worker's class and its courage. */
static void bn_timid(edict_t *unit) {
    static UnitData_t data;
    data = *unit->data.UnitData, data.canFlee = true;
    unit->data.UnitData = &data;
    unit->script_unit_types |= 1u << WC3_UNIT_TYPE_PEON;
}

static void bn_hit(edict_t *unit, edict_t *foe) {
    bn_timid(unit);
    uint32_t const seen = level.events.write;
    T_Damage(unit, foe, 5);
    bo_run(unit, 10);
    bo_seen[0] = '\0', bo_note(unit, seen);
}

/* Under a net and in Purge's pause an idle Peasant that is hit does not run: it strikes back at the enemy beside it, and
 * stands under fire. */
TEST(wc3_bind_new_orders, a_held_worker_does_not_run_from_a_hit) {
    static uint32_t const holds[] = { BO_NET, BO_PURGE };
    FOR_LOOP(i, 4) {
        bool const near = i / 2 == 0;
        edict_t *unit = bn_held(MAKEFOURCC('h','p','e','a'), holds[i % 2]), *foe = bn_foe(near ? 100.0f : 400.0f);
        bn_hit(unit, foe);
        T_STREQ(bo_seen, "");
        T_EQ(G_GetCurrentOrderId(unit), 0);
        T_EQ(foe->health.value < 1000.0f, near);
        bo_run(unit, BO_HELD);
        T_FEQ(unit->s.origin2.x, 0.0f, 0.001f);
        bo_end();
    }
}

/* Nor from the spell that holds it, which begins with a hit for nothing. */
TEST(wc3_bind_new_orders, a_worker_does_not_run_from_the_hold) {
    FOR_LOOP(i, sizeof(bn_all) / sizeof(*bn_all)) {
        edict_t *unit = bo_begin(MAKEFOURCC('h','p','e','a'));
        edict_t *caster = bo_unit(MAKEFOURCC('o','r','a','i'), 1, 300.0f, 0.0f);
        bn_timid(unit);
        caster->unit_state->ranks[0] = MAKE(heroability_t, .code = bn_all[i], .level = 1);
        caster->mana.value = caster->mana.max_value = 500.0f;
        T_ASSERT(S_CastUnitTargetSpell(caster, bn_all[i], unit));
        bo_run(unit, 5);
        T_ASSERT(S_UnitIsBound(unit));
        T_STREQ(bo_seen, "");
        T_EQ(G_GetCurrentOrderId(unit), 0);
        bo_run(unit, BO_HELD + 10);
        T_FEQ(unit->s.origin2.x, 0.0f, 0.001f);
        bo_end();
    }
}

/* A rooted one does nothing. */
TEST(wc3_bind_new_orders, a_rooted_worker_bears_a_hit) {
    edict_t *unit = bn_held(MAKEFOURCC('h','p','e','a'), BO_ROOTS), *foe = bn_foe(100.0f);
    bn_hit(unit, foe);
    T_STREQ(bo_seen, "");
    T_EQ(G_GetCurrentOrderId(unit), 0);
    bo_run(unit, 10);
    T_FEQ(foe->health.value, 1000.0f, 0.001f);
    T_FEQ(unit->s.origin2.x, 0.0f, 0.001f);
    bo_end();
}

/* An idle unit under a net or in Purge's pause takes on the enemy it reaches, not one it would have to walk to, and goes
 * for that one once it is free. Under roots it takes on nobody (net-acquire.j). */
TEST(wc3_bind_new_orders, an_idle_held_unit_takes_on_what_it_reaches) {
    FOR_LOOP(i, sizeof(bn_all) / sizeof(*bn_all)) {
        edict_t *unit = bn_held(MAKEFOURCC('h','f','o','o'), bn_all[i]), *far = bn_foe(-400.0f), *near;
        unit->runtime.acquisition_range = 500.0f;
        bo_run(unit, 8);
        T_ASSERT(unit->goalentity != far);
        near = bn_foe(100.0f);
        bo_run(unit, 12);
        T_EQ(near->health.value < 1000.0f, bn_all[i] != BO_ROOTS);
        T_STREQ(bo_seen, "");
        G_FreeEdict(near);
        bo_run(unit, BO_HELD);
        T_EQ(unit->goalentity, far);
        T_ASSERT(unit->s.origin2.x < -50.0f);
        bo_end();
    }
}

/* A Footman on his way to an enemy 700 west, told to or by himself, as the hold falls. */
static edict_t *bn_chaser(uint32_t code, bool ordered) {
    edict_t *unit = bo_begin(MAKEFOURCC('h','f','o','o')), *far = bn_foe(-700.0f);
    unit->unit_state->attack1 = bo_blow;
    if (ordered) T_ASSERT(bn_tell(unit, "attack", far));
    else order_attack(unit, far);
    bo_run(unit, 10);
    T_ASSERT(unit->s.origin2.x < -50.0f);
    bo_hold(unit, code);
    unit->runtime.acquisition_range = 800.0f;
    return unit;
}

/* A net ends the way: no order, no event, an eye for the enemy that comes up, and the far one again afterwards. */
TEST(wc3_bind_new_orders, a_net_ends_the_way_to_an_enemy) {
    FOR_LOOP(ordered, 2) {
        edict_t *unit = bn_chaser(BO_NET, ordered), *near = bn_foe(unit->s.origin2.x + 100.0f);
        float const x = unit->s.origin2.x;
        T_STREQ(bo_seen, "");
        T_EQ(G_GetCurrentOrderId(unit), 0);
        bo_run(unit, 12);
        T_ASSERT(near->health.value < 1000.0f);
        G_FreeEdict(near);
        bo_run(unit, BO_HELD);
        T_EQ(G_GetCurrentOrderId(unit), 0);
        T_ASSERT(unit->s.origin2.x < x - 50.0f);
        bo_end();
    }
}

/* Purge's pause leaves it. The Footman who chose the enemy himself strikes the nearer one meanwhile, the one who was told
 * to does not. */
TEST(wc3_bind_new_orders, a_purge_leaves_the_way_to_an_enemy) {
    FOR_LOOP(ordered, 2) {
        edict_t *unit = bn_chaser(BO_PURGE, ordered), *near = bn_foe(unit->s.origin2.x + 100.0f);
        float const x = unit->s.origin2.x;
        T_STREQ(bo_seen, "");
        T_EQ(G_GetCurrentOrderId(unit), ordered ? G_OrderId("attack") : 0);
        bo_run(unit, 15);
        T_EQ(near->health.value < 1000.0f, !ordered);
        T_FEQ(unit->s.origin2.x, x, 0.001f);
        G_FreeEdict(near);
        bo_run(unit, BO_HELD);
        T_EQ(G_GetCurrentOrderId(unit), ordered ? G_OrderId("attack") : 0);
        T_ASSERT(unit->s.origin2.x < x - 20.0f);
        bo_end();
    }
}

/* A computer's unit gets its order again under a net, and a camp's creep has a rule of its own for the next enemy. */
TEST(wc3_bind_new_orders, a_computers_and_a_creeps_way_to_an_enemy_outlast_a_net) {
    FOR_LOOP(creep, 2) {
        edict_t *unit = bo_begin(MAKEFOURCC('h','f','o','o')), *far = bn_foe(-700.0f);
        gameClient_t *client = &game.clients[0];
        uint32_t const controller = client->jass.controller;
        unit->unit_state->attack1 = bo_blow;
        order_attack(unit, far);
        if (creep) unit->orders->creep_guard_enabled = true;
        else client->ps.number = 0, client->jass.controller = 1; /* MAP_CONTROL_COMPUTER */
        bo_hold(unit, BO_NET);
        T_EQ(unit->goalentity, far);
        client->jass.controller = controller;
        bo_end();
    }
}

/* The net's Melee Attack Range is the least a unit under it reaches. */
TEST(wc3_bind_new_orders, a_net_lengthens_a_short_reach) {
    float const ways[] = { BN_REACH + 2.0f, BN_NET_REACH - 2.0f, BN_NET_REACH + 2.0f };
    FOR_LOOP(i, 3) {
        edict_t *unit = bn_held(MAKEFOURCC('h','f','o','o'), BO_NET), *foe = bn_foe(ways[i]);
        T_ASSERT(bn_tell(unit, "attack", foe));
        T_STREQ(bo_seen, i < 2 ? "t851983 " : "p851983 ");
        bo_run(unit, 10);
        T_EQ(foe->health.value < 1000.0f, i < 2);
        T_FEQ(unit->s.origin2.x, 0.0f, 0.001f);
        bo_end();
    }
}

/* Purge's pause does not lengthen it. */
TEST(wc3_bind_new_orders, a_purged_unit_keeps_its_reach) {
    float const ways[] = { BN_REACH - 2.0f, BN_REACH + 2.0f };
    FOR_LOOP(i, 2) {
        edict_t *unit = bn_held(MAKEFOURCC('h','f','o','o'), BO_PURGE), *foe = bn_foe(ways[i]);
        T_ASSERT(bn_tell(unit, "attack", foe));
        T_STREQ(bo_seen, i ? "p851983 " : "t851983 ");
        bo_end();
    }
}

/* It shortens nobody's: a shooter shoots on as far as its weapon goes. */
TEST(wc3_bind_new_orders, a_netted_shooter_keeps_its_range) {
    edict_t *unit = bn_held(MAKEFOURCC('h','r','i','f'), BO_NET), *foe = bn_foe(400.0f);
    unit->unit_state->attack1.weapon = WPN_INSTANT, unit->unit_state->attack1.range = 400.0f;
    T_ASSERT(bn_tell(unit, "attack", foe));
    T_STREQ(bo_seen, "t851983 ");
    bo_run(unit, 10);
    T_ASSERT(foe->health.value < 1000.0f);
    bo_end();
}
#endif

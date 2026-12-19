#ifdef BZ_TESTS
/* #3096, #3132: a script's orders without the target they need, and the order ids without a name. 1.29.2, measured for
 * every id of the order table on 23 unit types (tools/parity/probes/order-table.j, order-bare.j): a unit takes the
 * orders it has, the issued event fires and it stands with no current order; the others are refused without an event.
 * The engine refused them all, so IssueImmediateOrder(u, "move") did not stop u. Expected rows read: the answer, the
 * events (o no target, p point, t target, each with its id) and the script's current order right after the call. */
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"
#include "../units/bare_order.h"
#include "../units/script_order.h"

#define BOR_MOVE 851986 // order id; "move"
#define BOR_TOWN_TIME 5000 // ms; the level's clock as a test begins

static char bor_log[256];

static void bor_begin(void) {
    reset_entities();
    setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    level.time = BOR_TOWN_TIME;
    game.clients[0].ps.number = 0;
    game.clients[1].ps.number = 1;
    level.events.read = level.events.write;
}

/* A live unit of `player` at (x, 0) on the ordinary thinker that acquires nobody, with these abilities and a blow. */
static edict_t *bor_unit(uint32_t class_id, UnitAbilities_t const *abilities, uint32_t player, float x) {
    static UnitWeapons_t const weapons = { .attacksEnabled = 1 };
    edict_t *unit = alloc_test_unit(class_id, x, 0.0f);
    unit->spawn_time = G_Time();
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->targtype = TARG_GROUND;
    unit->stand = unit_stand, unit->die = unit_die, unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->runtime.acquisition_range = 0.0f;
    unit->health.value = unit->health.max_value = 400.0f;
    unit->data.UnitWeapons = &weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10,
        .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.0f, .damagePoint = 0.3f, .range = 100.0f,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    if (abilities) unit->data.UnitAbilities = abilities;
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

static edict_t *bor_building(uint32_t class_id, UnitProfile_t const *profile) {
    edict_t *unit = bor_unit(class_id, NULL, 0, 0.0f);
    unit->data.UnitProfile = profile;
    unit->s.flags |= EF_BUILDING;
    unit->runtime.flags |= UNIT_BALANCE_BUILDING;
    unit->aiflags |= AI_IMMOBILE;
    unit->unit_state->attack1 = MAKE(unitAttack_t, 0);
    return unit;
}

/* The answer, the events of `unit` since `mark` and its current order, as a probe's row. */
static cstring_t bor_row(edict_t *unit, bool answer, uint32_t mark) {
    size_t len = (size_t)snprintf(bor_log, sizeof(bor_log), "%s", answer ? "true" : "false");
    for (uint32_t i = mark; i < level.events.write; i++) {
        gameEvent_t const *event = G_QueuedEvent(i);
        char const kind = event->type == EVENT_PLAYER_UNIT_ISSUED_ORDER ? 'o' :
            event->type == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER ? 'p' :
            event->type == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER ? 't' : 0;
        if (kind && event->edict == unit)
            len += (size_t)snprintf(bor_log + len, sizeof(bor_log) - len, " %c%d", kind, (int)event->value);
    }
    snprintf(bor_log + len, sizeof(bor_log) - len, " now %u", (unsigned)G_ScriptCurrentOrderId(unit));
    return bor_log;
}

static cstring_t bor_bare(edict_t *unit, uint32_t id) {
    uint32_t const mark = level.events.write;
    return bor_row(unit, G_ScriptImmediateOrder(unit, id), mark);
}

static cstring_t bor_at(edict_t *unit, uint32_t id, edict_t *target) {
    uint32_t const mark = level.events.write;
    return bor_row(unit, G_ScriptTargetOrder(unit, id, target), mark);
}

static cstring_t bor_point(edict_t *unit, uint32_t id, float x) {
    bool held;
    uint32_t const mark = level.events.write;
    return bor_row(unit, G_ScriptPointOrder(unit, id, &MAKE(vec2_t, x, 0.0f), &held), mark);
}

static void bor_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
        level.events.read = level.events.write; /* nobody listens */
    }
}

/* `unit` takes `id` without a target: the event, no current order, and it stands where it was. */
static void bor_takes(edict_t *unit, uint32_t id) {
    char want[64];
    snprintf(want, sizeof(want), "true o%u now 0", (unsigned)id);
    T_STREQ(bor_bare(unit, id), want);
}

static void bor_refuses(edict_t *unit, uint32_t id) {
    char want[64];
    snprintf(want, sizeof(want), "false now %u", (unsigned)G_ScriptCurrentOrderId(unit));
    T_STREQ(bor_bare(unit, id), want);
}

/* IssueImmediateOrder(u, "move") and its kind stop a walking Footman; the orders he does not have let him walk on. */
TEST(wc3_bare_orders, an_order_without_its_target_stops_a_walking_unit) {
    static uint32_t const takes[] = { 851973, 851983, 851984, 851985, 851986, 851987, 851990, 851991 };
    static uint32_t const refuses[] = { 851970, 851971, 851974, 851975, 851976, 851978, 851980, 851981, 851988, 851994,
                                        852000, 852018, 852021, 852024, 852025, 852046, 852290, 852460, 852607 };
    static UnitAbilities_t const none = { .abilList = "_" };
    bor_begin();
    edict_t *unit = bor_unit(MAKEFOURCC('h','f','o','o'), &none, 0, 0.0f);
    FOR_LOOP(i, sizeof(takes) / sizeof(takes[0])) {
        T_STREQ(bor_point(unit, BOR_MOVE, 2000.0f), "true p851986 now 851986");
        bor_run(3);
        bor_takes(unit, takes[i]);
        float const x = unit->s.origin2.x;
        bor_run(5);
        T_FEQ(unit->s.origin2.x, x, 0.01f);
    }
    T_ASSERT(unit->s.origin2.x > 50.0f);
    T_STREQ(bor_point(unit, BOR_MOVE, 2000.0f), "true p851986 now 851986");
    FOR_LOOP(i, sizeof(refuses) / sizeof(refuses[0])) bor_refuses(unit, refuses[i]);
    float const x = unit->s.origin2.x;
    bor_run(5);
    T_ASSERT(unit->s.origin2.x > x + 50.0f);
    reset_entities();
}

/* A paused unit and a dead one take none. */
TEST(wc3_bare_orders, a_paused_or_dead_unit_refuses_them) {
    bor_begin();
    edict_t *unit = bor_unit(MAKEFOURCC('h','f','o','o'), NULL, 0, 0.0f);
    G_SetUnitFlag(unit, UNIT_FLAG_SCRIPT_PAUSED, true);
    bor_refuses(unit, BOR_MOVE);
    G_SetUnitFlag(unit, UNIT_FLAG_SCRIPT_PAUSED, false);
    bor_takes(unit, BOR_MOVE);
    unit->health.value = 0.0f;
    bor_refuses(unit, BOR_MOVE);
    reset_entities();
}

/* Ordered to attack and then stopped so, a Footman stands beside its enemy (order-bare.j: no blow in 3 s); one that had
 * no order fights on by itself. */
TEST(wc3_bare_orders, a_fight_ended_so_is_not_taken_up_again) {
    static UnitAbilities_t const none = { .abilList = "_" };
    FOR_LOOP(ordered, 2) {
        bor_begin();
        edict_t *unit = bor_unit(MAKEFOURCC('h','f','o','o'), &none, 0, 0.0f);
        edict_t *foe = bor_unit(MAKEFOURCC('h','f','o','o'), &none, 1, 90.0f);
        unit->runtime.acquisition_range = 500.0f;
        G_SetUnitFlag(foe, UNIT_FLAG_PAUSED, true);
        if (ordered) T_ASSERT(G_IssueTargetOrderById(unit, 851983, foe));
        bor_takes(unit, BOR_MOVE);
        bor_run(60);
        T_ASSERT(ordered ? foe->health.value == 400.0f : foe->health.value < 400.0f);
    }
    reset_entities();
}

/* A computer's unit ends an attack with 851974, but only one that had a target: 1.29.2's took "attack" alone and raised
 * nothing after it (neutral-orders.j, row 123). Ours raised both. */
TEST(wc3_bare_orders, a_computers_unit_ends_no_attack_it_had_not) {
    bor_begin();
    uint32_t const human = game.clients[0].jass.controller;
    game.clients[0].jass.controller = 1; /* MAP_CONTROL_COMPUTER */
    edict_t *unit = bor_unit(MAKEFOURCC('h','f','o','o'), NULL, 0, 0.0f);
    bor_takes(unit, 851983);
    T_STREQ(bor_point(unit, 851983, 900.0f), "true p851983 now 851983");
    uint32_t const mark = level.events.write;
    G_EndCurrentOrder(unit);
    T_STREQ(bor_row(unit, true, mark), "true o851974 now 0");
    game.clients[0].jass.controller = human;
    reset_entities();
}

/* A worker has the build menus, harvest and repair. */
TEST(wc3_bare_orders, a_worker_takes_its_work_without_a_place) {
    static UnitAbilities_t const abilities = { .abilList = "Ahar,Arep" };
    static UnitProfile_t const profile = { .builds = "hhou" };
    static uint32_t const takes[] = { 851975, 851986, 851994, 851995, 851996, 851997, 851998, 852018, 852019, 852021,
                                      852022, 852024, 852467 };
    static uint32_t const refuses[] = { 851976, 851978, 852000, 852048, 852161, 852202, 852290 };
    bor_begin();
    edict_t *unit = bor_unit(MAKEFOURCC('h','p','e','a'), &abilities, 0, 0.0f);
    unit->data.UnitProfile = &profile;
    FOR_LOOP(i, sizeof(takes) / sizeof(takes[0])) bor_takes(unit, takes[i]);
    FOR_LOOP(i, sizeof(refuses) / sizeof(refuses[0])) bor_refuses(unit, refuses[i]);
    reset_entities();
}

/* With a mine or a tree to go to, the order raises "harvest" at it, the order that stays. */
TEST(wc3_bare_orders, autoharvest_goes_on_as_harvest_at_what_it_found) {
    static UnitAbilities_t const abilities = { .abilList = "Ahar" }, mine_abilities = { .abilList = "Agld" };
    bor_begin();
    edict_t *unit = bor_unit(MAKEFOURCC('h','p','e','a'), &abilities, 0, 0.0f);
    edict_t *mine = bor_unit(MAKEFOURCC('n','g','o','l'), &mine_abilities, PLAYER_NEUTRAL_PASSIVE, 400.0f);
    mine->resources = 5000;
    T_STREQ(bor_bare(unit, 852021), "true o852021 t852018 now 852018");
    T_ASSERT(G_GetIssuedOrderTarget(unit) == mine);
    edict_t *tree = G_Spawn();
    tree->s.origin2 = MAKE(vec2_t, -300.0f, 0.0f);
    tree->targtype = TARG_TREE;
    tree->health.value = tree->health.max_value = 50.0f;
    T_STREQ(bor_bare(unit, 852022), "true o852022 t852018 now 852018");
    T_ASSERT(G_GetIssuedOrderTarget(unit) == tree);
    reset_entities();
}

/* It looks 2000 around the worker and finds only what its player sees now (harvest-reach.j); ours sent the worker to
 * the nearest mine or tree of the whole map. */
TEST(wc3_bare_orders, autoharvest_finds_what_is_near_and_seen) {
    static UnitAbilities_t const peasant = { .abilList = "Ahar" }, mine_abilities = { .abilList = "Agld" };
    bor_begin();
    edict_t *unit = bor_unit(MAKEFOURCC('h','p','e','a'), &peasant, 0, 0.0f);
    edict_t *mine = bor_unit(MAKEFOURCC('n','g','o','l'), &mine_abilities, PLAYER_NEUTRAL_PASSIVE, 2088.0f);
    edict_t *tree = G_Spawn();
    mine->resources = 5000;
    tree->s.origin2 = MAKE(vec2_t, -2088.0f, 0.0f);
    tree->targtype = TARG_TREE;
    tree->health.value = tree->health.max_value = 50.0f;
    T_STREQ(bor_bare(unit, 852021), "true o852021 now 0");
    T_STREQ(bor_bare(unit, 852022), "true o852022 now 0");
    mine->s.origin2.x = 1960.0f;
    tree->s.origin2.x = -1960.0f;
    T_STREQ(bor_bare(unit, 852021), "true o852021 t852018 now 852018");
    T_STREQ(bor_bare(unit, 852022), "true o852022 t852018 now 852018");
    mine->s.origin2.x = 400.0f;
    tree->s.origin2.x = -400.0f;
    T_ASSERT(S_HarvestAutoFinds(unit, mine) && S_HarvestAutoFinds(unit, tree));
    G_FowInit();
    G_FowConnectPlayer(0);
    game.clients[0].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK);
    G_FowSetStateRect(&MAKE(fogWrite_t, 0, WC3_FOG_STATE_FOGGED, false), &MAKE(box2_t, { -900.0f, -900.0f }, { 900.0f, 900.0f }));
    T_ASSERT(!S_HarvestAutoFinds(unit, mine) && !S_HarvestAutoFinds(unit, tree));
    T_STREQ(bor_bare(unit, 852021), "true o852021 now 0");
    T_STREQ(bor_bare(unit, 852022), "true o852022 now 0");
    G_FowSetStateRect(&MAKE(fogWrite_t, 0, WC3_FOG_STATE_VISIBLE, false), &MAKE(box2_t, { -900.0f, -900.0f }, { 900.0f, 900.0f }));
    T_ASSERT(S_HarvestAutoFinds(unit, mine) && S_HarvestAutoFinds(unit, tree));
    G_FowShutdown();
    G_DeferFreeEdict(mine);
    T_STREQ(bor_bare(unit, 852021), "true o852021 now 0");
    reset_entities();
}

/* The Meat Wagon's Get Corpse starts off and is switched by two ids without a name (order-bare.j). */
TEST(wc3_bare_orders, a_meat_wagon_switches_its_corpses) {
    static UnitAbilities_t const wagon = { .abilList = "Amel" };
    uint32_t const corpses = MAKEFOURCC('A','m','e','l');
    bor_begin();
    edict_t *unit = bor_unit(MAKEFOURCC('u','m','t','w'), &wagon, 0, 0.0f);
    bor_refuses(unit, 852050); /* loadcorpse */
    bor_refuses(unit, 852052);
    bor_takes(unit, 852051);
    T_ASSERT(G_UnitAutocastIsOn(unit, corpses));
    bor_refuses(unit, 852051);
    bor_takes(unit, 852052);
    T_ASSERT(!G_UnitAutocastIsOn(unit, corpses));
    reset_entities();
}

/* Each ability has its orders; a unit without it refuses them. */
TEST(wc3_bare_orders, an_ability_brings_its_orders) {
    static struct { cstring_t ability; uint32_t ids[4]; } const rows[] = {
        { "Ahrl", { 852018, 852019, 852022 } },
        { "Awha", { 852018, 852019, 852021, 852022 } },
        { "Aaha", { 852018, 852021 } },
        { "Aren", { 852161 } },
        { "Arst", { 852202 } },
        { "Aloa", { 852046 } },
        { "Adro", { 852048 } },
        { "Amed", { 852054 } },
        { "Aent", { 852147, 852148 } },
        { "Acoi", { 852607 } },
    };
    static UnitAbilities_t const none = { .abilList = "_" };
    UnitAbilities_t list[sizeof(rows) / sizeof(rows[0])] = { 0 };
    bor_begin();
    edict_t *bare = bor_unit(MAKEFOURCC('h','f','o','o'), &none, 0, 0.0f);
    FOR_LOOP(i, sizeof(rows) / sizeof(rows[0])) {
        list[i].abilList = rows[i].ability;
        edict_t *unit = bor_unit(MAKEFOURCC('h','f','o','o'), list + i, 0, 100.0f + 100.0f * i);
        FOR_LOOP(k, 4) {
            if (!rows[i].ids[k]) continue;
            bor_takes(unit, rows[i].ids[k]);
            bor_refuses(bare, rows[i].ids[k]);
        }
    }
    reset_entities();
}

TEST(wc3_bare_orders, heroes_flyers_and_the_unarmed) {
    static UnitAbilities_t const none = { .abilList = "_" };
    static UnitWeapons_t const no_weapon = { .attacksEnabled = 0 };
    bor_begin();
    edict_t *hero = bor_unit(MAKEFOURCC('H','p','a','l'), &none, 0, 0.0f);
    bor_takes(hero, 851975);
    bor_takes(hero, 852000);
    edict_t *unit = bor_unit(MAKEFOURCC('h','f','o','o'), &none, 0, 200.0f);
    unit->aiflags |= AI_FLYING;
    bor_takes(unit, 852290);
    unit->data.UnitWeapons = &no_weapon;
    bor_takes(unit, BOR_MOVE);
    bor_takes(unit, 851990);
    bor_refuses(unit, 851983);
    bor_refuses(unit, 851985);
    bor_refuses(unit, 851987);
    reset_entities();
}

/* Who trains takes the rally orders, who only researches the Cancel order's, a Farm neither. */
TEST(wc3_bare_orders, buildings) {
    static UnitProfile_t const barracks = { .trains = "hfoo" }, mill = { .researches = "Rhlh" }, farm = { 0 };
    static struct { UnitProfile_t const *profile; bool cancel, rally; } const rows[] = {
        { &barracks, true, true }, { &mill, true, false }, { &farm, false, false },
    };
    bor_begin();
    FOR_LOOP(i, sizeof(rows) / sizeof(rows[0])) {
        edict_t *unit = bor_building(MAKEFOURCC('h','b','a','r'), rows[i].profile);
        bor_takes(unit, 851973);
        bor_refuses(unit, BOR_MOVE);
        bor_refuses(unit, 851990);
        if (rows[i].cancel) bor_takes(unit, 851976), bor_takes(unit, 851978);
        else bor_refuses(unit, 851976), bor_refuses(unit, 851978);
        if (rows[i].rally) bor_takes(unit, 851980);
        else bor_refuses(unit, 851980);
        T_STREQ(bor_point(unit, 851991, 500.0f), "false now 0");
        T_STREQ(bor_point(unit, 851970, 500.0f), "false now 0");
    }
    reset_entities();
}

/* 851970 attacks an enemy and keeps its id; an own unit it follows. */
TEST(wc3_bare_orders, the_nameless_attack) {
    bor_begin();
    edict_t *unit = bor_unit(MAKEFOURCC('h','f','o','o'), NULL, 0, 0.0f);
    edict_t *foe = bor_unit(MAKEFOURCC('h','f','o','o'), NULL, 1, 300.0f);
    edict_t *own = bor_unit(MAKEFOURCC('h','f','o','o'), NULL, 0, -600.0f);
    T_STREQ(bor_at(unit, ORDER_ID_AI_ATTACK, foe), "true t851970 now 851970");
    T_ASSERT(unit->goalentity == foe);
    bor_run(40);
    T_ASSERT(foe->health.value < 400.0f);
    T_EQ(G_ScriptCurrentOrderId(unit), ORDER_ID_AI_ATTACK);
    T_STREQ(bor_at(unit, ORDER_ID_AI_ATTACK, own), "true t851970 now 851970");
    T_ASSERT(unit->orders->follow_target == own);
    bor_run(30);
    T_FEQ(own->health.value, 400.0f, 0.01f);
    T_STREQ(bor_at(unit, ORDER_ID_AI_ATTACK, unit), "false now 851970");
    reset_entities();
}

/* "AImove" follows a unit as a move at it does, "AImove" and 851970 at a point go there, though the answer is false. */
TEST(wc3_bare_orders, ai_move_and_the_point_forms) {
    bor_begin();
    edict_t *unit = bor_unit(MAKEFOURCC('h','f','o','o'), NULL, 0, 0.0f);
    edict_t *foe = bor_unit(MAKEFOURCC('h','f','o','o'), NULL, 1, 1000.0f);
    T_STREQ(bor_at(unit, ORDER_ID_AI_MOVE, foe), "true t851988 now 851988");
    T_ASSERT(unit->orders->follow_target == foe);
    T_STREQ(bor_point(unit, ORDER_ID_AI_MOVE, 400.0f), "false p851988 now 851988");
    bor_run(30);
    T_FEQ(unit->s.origin2.x, 400.0f, 40.0f);
    T_EQ(G_ScriptCurrentOrderId(unit), 0);
    T_STREQ(bor_point(unit, ORDER_ID_AI_ATTACK, 900.0f), "false p851970 now 851970");
    T_ASSERT(unit->orders->attackmove_waypoint != NULL);
    reset_entities();
}

/* 852460 at a unit stops a walking one; so does "unload" at a unit that is not aboard. */
TEST(wc3_bare_orders, orders_at_a_unit_that_only_stop) {
    static UnitAbilities_t const none = { .abilList = "_" }, drop = { .abilList = "Adro" };
    bor_begin();
    edict_t *own = bor_unit(MAKEFOURCC('h','f','o','o'), &none, 0, 600.0f);
    edict_t *unit = bor_unit(MAKEFOURCC('h','f','o','o'), &none, 0, 0.0f);
    edict_t *ship = bor_unit(MAKEFOURCC('h','f','o','o'), &drop, 0, 0.0f);
    T_STREQ(bor_point(unit, BOR_MOVE, 2000.0f), "true p851986 now 851986");
    T_STREQ(bor_at(unit, 852047, own), "false now 851986");
    T_STREQ(bor_at(unit, 852460, own), "true t852460 now 0");
    T_STREQ(bor_at(ship, 852047, own), "true t852047 now 0");
    bor_run(5);
    T_FEQ(unit->s.origin2.x, 0.0f, 0.01f);
    reset_entities();
}

/* An autocast answers its own two orders, and only the one that changes something. */
TEST(wc3_bare_orders, autocast_orders_that_change_nothing_are_refused) {
    static UnitAbilities_t const none = { .abilList = "_" }, wisp = { .abilList = "Aren" };
    bor_begin();
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n")); /* events run with a script */
    T_ASSERT(G_TestPushAbilityConfig("[Aren]\nOrder=renew\nOrderon=renewon\nOrderoff=renewoff\n"));
    edict_t *unit = bor_unit(MAKEFOURCC('e','w','s','p'), &wisp, 0, 0.0f);
    bor_refuses(unit, 852025); /* repairon */
    bor_refuses(unit, 852026);
    bor_refuses(unit, 852163); /* renewoff */
    T_STREQ(bor_point(unit, BOR_MOVE, 2000.0f), "true p851986 now 851986");
    T_STREQ(bor_bare(unit, 852162), "true o852162 now 852162"); /* until its event has run (#1856) */
    G_RunEventsNow();
    bor_refuses(unit, 852162);
    T_EQ(G_ScriptCurrentOrderId(unit), 0);
    T_STREQ(bor_bare(unit, 852163), "true o852163 now 852163");
    G_RunEventsNow();
    edict_t *foot = bor_unit(MAKEFOURCC('h','f','o','o'), &none, 0, 300.0f);
    bor_refuses(foot, G_OrderId("barkskinoff"));
    bor_refuses(foot, G_OrderId("replenishlifeoff"));
    G_TestPopAbilityConfig();
    reset_entities();
}

/* "attackonce" at a point is refused by a unit without a weapon, as at a unit. */
TEST(wc3_bare_orders, the_unarmed_refuse_attackonce_at_a_point) {
    static UnitWeapons_t const no_weapon = { .attacksEnabled = 0 };
    bor_begin();
    edict_t *unit = bor_unit(MAKEFOURCC('h','f','o','o'), NULL, 0, 0.0f);
    T_STREQ(bor_point(unit, 851985, 900.0f), "true p851985 now 851985");
    unit->data.UnitWeapons = &no_weapon;
    T_STREQ(bor_point(unit, 851985, 900.0f), "false now 851985");
    reset_entities();
}
#endif

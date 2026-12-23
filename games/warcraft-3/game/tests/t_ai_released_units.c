/* #2139. A script takes a computer's unit into its own hands with RemoveGuardPosition, ShowUnit(false) or an order.
 * 1.29.2's harvest passes leave such a worker alone, and a captain neither keeps nor takes a released unit until
 * RecycleGuardPosition gives it back (Plunder Isle, tools/parity/probes/ai-harvest-released.j and
 * ai-captain-released.j). The engine took all of them: the hidden Wisps that the community's AMAI sends out to
 * measure paths went to the trees, so it never found an expansion or a shop. */
#ifdef BZ_TESTS
#include "t_captain_fixture.h"
#include "../ai/bot_spawn_guard.h"

void SP_monster_tree(edict_t *self);

#define ARU_BOT CAPT_BOT // player slot; the computer, as in the captain fixture

/* The columns of 1.29.2's Awha and Ahrl that a Wisp and a Ghoul gather wood with. */
static char const aru_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Rng1\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\n"
    "C;Y1;X6;K\"Dur1\"\n"
    "C;Y2;X1;K\"Awha\"\nC;Y2;X2;K\"Awha\"\nC;Y2;X3;K900\nC;Y2;X4;K5\nC;Y2;X6;K8\n"
    "C;Y3;X1;K\"Ahrl\"\nC;Y3;X2;K\"Ahrl\"\nC;Y3;X3;K128\nC;Y3;X4;K3\nC;Y3;X5;K20\nC;Y3;X6;K1\nE\n";

static UnitAbilities_t const aru_deposit = { .abilList = "Agld" };
static UnitAbilities_t const aru_peasant = { .abilList = "Ahar" };
static UnitAbilities_t const aru_wisp = { .abilList = "Awha" };

static slkTestData_t *aru_rows, *aru_old;
static edict_t *aru_tree, *aru_mine;

/* A computer's hall at the origin, a mine and a tree. */
static void aru_begin(void) {
    reset_entities();
    setup_test_world();
    aru_rows = parse_slk_string(aru_slk);
    aru_old = G_SetSLKRows("AbilityData", aru_rows);
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[ARU_BOT].playerType = kPlayerTypeComputer;
    game.clients[ARU_BOT].jass.controller = 1;
    game.clients[ARU_BOT].ps.number = ARU_BOT;
    edict_t *hall = alloc_test_unit(MAKEFOURCC('h','t','o','w'), 0, 0);
    hall->s.player = ARU_BOT; hall->svflags |= SVF_MONSTER; hall->stand = unit_stand;
    hall->script_unit_types |= 1u << WC3_UNIT_TYPE_TOWNHALL;
    aru_mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), 512, 576);
    aru_mine->s.player = PLAYER_NEUTRAL_PASSIVE; aru_mine->svflags |= SVF_MONSTER;
    aru_mine->data.UnitAbilities = &aru_deposit; aru_mine->resources = 10000;
    aru_tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), -704, 448);
    SP_monster_tree(aru_tree);
    G_AddDestructable(aru_tree);
    G_GetDestructable(aru_tree)->item_table = (uint32_t)-1;
    aru_tree->targtype = TARG_TREE; aru_tree->health.value = aru_tree->health.max_value = 100;
}

static void aru_end(void) {
    G_BotStop(ARU_BOT);
    game.clients[ARU_BOT].jass.controller = 0;
    reset_entities();
    G_SetSLKRows("AbilityData", aru_old);
    free_slk_rows(aru_rows);
}

/* An idle worker, taken off the job it gets as it comes into play. */
static edict_t *aru_worker(uint32_t class_id, UnitAbilities_t const *abilities, float y) {
    edict_t *worker = unit_create(ARU_BOT, class_id, &MAKE(vec2_t, -768, y), 270);
    worker->svflags |= SVF_MONSTER; /* the fixture's data has no Wisp and no Ghoul */
    worker->data.UnitAbilities = abilities;
    worker->health.value = worker->health.max_value = 100;
    worker->stand = unit_stand;
    worker->unitinfo.MoveSpeed = 190.0f;
    worker->script_unit_types |= 1u << WC3_UNIT_TYPE_PEON;
    T_ASSERT(unit_issueimmediateorder(worker, "stop"));
    G_EndCurrentOrder(worker);
    return worker;
}

/* One pass of a script's loop that asks for `peons` workers. */
static void aru_pass(int32_t peons, bool gold) {
    G_BotClearHarvest(&game.clients[ARU_BOT].ps);
    G_BotHarvest(&game.clients[ARU_BOT].ps, 0, peons, gold);
}

/* On its way to the tree or the mine because a pass sent it. */
static bool aru_gathers(edict_t *worker, edict_t const *target) {
    return G_BotGatherer(worker, NULL) && G_GetCurrentOrderId(worker) && G_GetIssuedOrderTarget(worker) == target;
}

/* The Stop orders `unit` issued since the event `from`. */
static uint32_t aru_stops(edict_t *unit, uint32_t from) {
    uint32_t count = 0;
    for (uint32_t i = from; i < level.events.write; ++i) {
        gameEvent_t const *event = G_QueuedEvent(i);
        if (event->edict == unit && event->type == EVENT_PLAYER_UNIT_ISSUED_ORDER && event->value == 851972) count++;
    }
    return count;
}

static void aru_harvest(uint32_t class_id, UnitAbilities_t const *abilities, bool gold) {
    static cstring_t const orders[] = {"move", "patrol", "attack"};
    enum { PLAIN, HIDDEN, RELEASED, ORDERED, KINDS = ORDERED + 3 };
    vec2_t const away = { -2000, -900 };
    edict_t *worker[KINDS], *target;
    aru_begin();
    target = gold ? aru_mine : aru_tree;
    FOR_LOOP(i, KINDS) worker[i] = aru_worker(class_id, abilities, -64.0f * (float)i);
    G_SetUnitFlag(worker[HIDDEN], UNIT_FLAG_SCRIPT_HIDDEN, true);
    worker[HIDDEN]->s.renderfx |= RF_HIDDEN;
    G_BotRemoveGuardPosition(worker[RELEASED]);
    FOR_LOOP(i, 3) T_ASSERT(unit_issueorder(worker[ORDERED + i], orders[i], &away));
    aru_pass(20, gold);
    FOR_LOOP(i, KINDS) T_EQ(aru_gathers(worker[i], target), i == PLAIN);
    FOR_LOOP(i, 3) T_EQ(G_GetCurrentOrderId(worker[ORDERED + i]), G_OrderId(orders[i]));

    /* Shown, recycled and done with its order, each is the AI's again. */
    G_SetUnitFlag(worker[HIDDEN], UNIT_FLAG_SCRIPT_HIDDEN, false);
    worker[HIDDEN]->s.renderfx &= ~RF_HIDDEN;
    G_BotRecycleGuardPosition(worker[RELEASED]);
    FOR_LOOP(i, 3) {
        T_ASSERT(unit_issueimmediateorder(worker[ORDERED + i], "stop"));
        G_EndCurrentOrder(worker[ORDERED + i]);
    }
    aru_pass(20, gold);
    FOR_LOOP(i, KINDS) T_ASSERT(aru_gathers(worker[i], target));
    aru_end();
}

TEST(wc3_ai_released_units, a_wood_pass_leaves_the_scripts_peasants_alone) {
    aru_harvest(MAKEFOURCC('h','p','e','a'), &aru_peasant, false);
}

TEST(wc3_ai_released_units, a_gold_pass_leaves_the_scripts_peasants_alone) {
    aru_harvest(MAKEFOURCC('h','p','e','a'), &aru_peasant, true);
}

TEST(wc3_ai_released_units, a_wood_pass_leaves_the_scripts_wisps_alone) {
    aru_harvest(MAKEFOURCC('e','w','s','p'), &aru_wisp, false);
}

/* A Ghoul gathers wood but is no worker by its classification: 1.29.2's pass takes it from a Move or a Patrol and
 * while it is hidden, unless it is hidden and on an order. An Attack of the script's keeps it, the AI's own AImove does
 * not, on a march of its captain's either (ai-captain-pass.j). */
TEST(wc3_ai_released_units, a_wood_pass_leaves_fewer_ghouls_to_the_script) {
    enum { HIDDEN, MOVING, PATROLLING, MARCHING, RELEASED, ATTACKING, HIDDEN_MOVING, KINDS };
    static UnitAbilities_t const gather = { .abilList = "Ahrl" };
    vec2_t const away = { -2000, -900 };
    edict_t *ghoul[KINDS];
    aru_begin();
    FOR_LOOP(i, KINDS) {
        ghoul[i] = aru_worker(MAKEFOURCC('u','g','h','o'), &gather, -64.0f * (float)i);
        ghoul[i]->script_unit_types &= ~(1u << WC3_UNIT_TYPE_PEON);
    }
    G_SetUnitFlag(ghoul[HIDDEN], UNIT_FLAG_SCRIPT_HIDDEN, true);
    G_SetUnitFlag(ghoul[HIDDEN_MOVING], UNIT_FLAG_SCRIPT_HIDDEN, true);
    G_BotRemoveGuardPosition(ghoul[RELEASED]);
    T_ASSERT(unit_issueorder(ghoul[MOVING], "move", &away));
    T_ASSERT(unit_issueorder(ghoul[PATROLLING], "patrol", &away));
    T_ASSERT(unit_issueorder(ghoul[ATTACKING], "attack", &away));
    T_ASSERT(unit_issueorder(ghoul[HIDDEN_MOVING], "move", &away));
    order_attackmove(ghoul[MARCHING], Waypoint_addShared(&away));
    G_PublishIssuedPointOrder(ghoul[MARCHING], G_OrderId("AImove"), &away, ARU_BOT, "AImove");
    aru_pass(20, false);
    FOR_LOOP(i, KINDS) T_EQ(aru_gathers(ghoul[i], aru_tree), i < RELEASED);
    aru_end();
}

/* On whole game seconds the AI gathers its new units at its home (t_computer_unit_gather.c). 1.29.2's left a Ghoul at
 * the tree its harvest pass had sent it to, near the home or far from it, and gathered the others meanwhile. */
TEST(wc3_ai_released_units, the_gathering_leaves_a_ghoul_at_its_tree) {
    enum { WOOD, FAR_WOOD, IDLE, KINDS };
    static UnitAbilities_t const gather = { .abilList = "Ahrl" };
    edict_t *ghoul[KINDS];
    aru_begin();
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    T_ASSERT(G_BotStart(&game.clients[ARU_BOT].ps, "test_idle.ai", BOT_MELEE));
    level.started = level.scriptsStarted = true;
    level.time = 1500;
    FOR_LOOP(i, KINDS) {
        ghoul[i] = aru_worker(MAKEFOURCC('u','g','h','o'), i == IDLE ? NULL : &gather, -64.0f * (float)i);
        ghoul[i]->script_unit_types &= ~(1u << WC3_UNIT_TYPE_PEON);
        ghoul[i]->s.origin2.x = i == FAR_WOOD ? -1200 : -340; /* the home is at (256, 288) and takes from 856 around it */
    }
    aru_pass(2, false);
    FOR_LOOP(i, 15) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
    T_ASSERT(aru_gathers(ghoul[WOOD], aru_tree));
    T_ASSERT(aru_gathers(ghoul[FAR_WOOD], aru_tree));
    T_EQ(G_GetIssuedOrderId(ghoul[IDLE]), G_OrderId("AImove"));
    aru_end();
}

/* A worker released at its tree leaves the pass's count, so the pass sends another one. */
TEST(wc3_ai_released_units, a_released_woodcutter_is_no_longer_counted) {
    edict_t *first, *second;
    aru_begin();
    first = aru_worker(MAKEFOURCC('h','p','e','a'), &aru_peasant, 0);
    aru_pass(1, false);
    T_ASSERT(aru_gathers(first, aru_tree));
    second = aru_worker(MAKEFOURCC('h','p','e','a'), &aru_peasant, -64);
    G_BotRemoveGuardPosition(first);
    T_ASSERT(unit_issuetargetorder(first, "harvest", aru_tree)); /* the script's own order, not the pass's */
    aru_pass(1, false);
    T_ASSERT(aru_gathers(second, aru_tree));
    T_ASSERT(!aru_gathers(first, aru_tree));
    aru_end();
}

/* Every kind of unit stops as it is released, and only then: a second release finds no guard position left. */
TEST(wc3_ai_released_units, releasing_a_unit_stops_it_once) {
    edict_t *unit[3];
    aru_begin();
    T_ASSERT(G_BotStart(&game.clients[ARU_BOT].ps, "test_idle.ai", BOT_MELEE));
    unit[0] = aru_worker(MAKEFOURCC('h','p','e','a'), &aru_peasant, 0);
    unit[1] = aru_worker(MAKEFOURCC('e','w','s','p'), &aru_wisp, -64);
    unit[2] = unit_create(ARU_BOT, CAPT_FOOT, &MAKE(vec2_t, -768, -128), 270);
    FOR_LOOP(i, 3) {
        uint32_t const from = level.events.write;
        G_BotRemoveGuardPosition(unit[i]);
        T_EQ(aru_stops(unit[i], from), 1);
        T_EQ(G_BotGuardRemoved(unit[i]), true);
        G_BotRemoveGuardPosition(unit[i]);
        T_EQ(aru_stops(unit[i], from), 1);
        G_BotRecycleGuardPosition(unit[i]);
        T_EQ(G_BotGuardRemoved(unit[i]), false);
        /* Given back it takes its guard orders again, so a second stop: a worker around its two jobs. */
        T_EQ(aru_stops(unit[i], from), 2);
    }
    T_EQ(G_GetIssuedOrderTarget(unit[0]), aru_mine);
    T_EQ(G_GetIssuedOrderTarget(unit[1]), aru_tree);
    T_EQ(G_GetIssuedOrderId(unit[1]), G_OrderId("smart"));
    aru_end();
}

/* 1.29.2's group of eight was four after the release of four, and still four once they were recycled: only the next
 * AddAssault takes a unit back. */
TEST(wc3_ai_released_units, a_captain_drops_a_released_unit_until_it_is_recycled_and_asked_for) {
    player_t *player = &game.clients[CAPT_BOT].ps;
    edict_t *released;
    reset_entities();
    setup_test_world();
    game.clients[CAPT_BOT].jass.controller = 1;
    capt_attack();
    released = level.bots[CAPT_BOT].captains[BOT_CAPTAIN_ATTACK].units[1];
    G_BotRemoveGuardPosition(released);
    T_EQ(G_BotCaptainGroupSize(player), 3);
    FOR_LOOP(i, 5) capt_frame();
    T_EQ(G_GetIssuedOrderId(released), G_OrderId("stop"));
    G_BotInitAssault(player);
    T_ASSERT(!G_BotAddAssault(player, 4, CAPT_FOOT));
    T_EQ(G_BotCaptainGroupSize(player), 3);
    T_ASSERT(!G_BotAddDefenders(player, 1, CAPT_FOOT));
    G_BotRecycleGuardPosition(released);
    T_EQ(G_BotCaptainGroupSize(player), 3);
    T_ASSERT(G_BotAddAssault(player, 1, CAPT_FOOT));
    T_EQ(G_BotCaptainGroupSize(player), 4);
    G_BotStop(CAPT_BOT);
    game.clients[CAPT_BOT].jass.controller = 0;
    reset_entities();
}
#endif

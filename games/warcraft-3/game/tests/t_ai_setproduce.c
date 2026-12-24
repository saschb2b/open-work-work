#ifdef BZ_TESTS
/*
 * What SetProduce and SetUpgrade answer (#2905). common.ai's OneBuildLoop leaves its pass on a false StartUnit, which
 * is SetProduce's own answer, so each answer decides whether the rest of the build order is asked for. 1.29.2
 * (tools/parity/probes/produce-answers.j and produce-buildings.j) answers true when the whole request started, and
 * for a trained unit also while a finished trainer of it stands idle or a dead Hero of it waits to be revived. The
 * native answered true for nearly every unit it knew, read from common.ai's comment on that call.
 */
#include "../g_local.h"
#include "../core/g_event_order.h"
#include "t_utils.h"
#include "jass/jass.h"
#include "shared/test.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_pathmap(uint32_t width, uint32_t height, uint8_t const *cells);
void setup_test_world(void);
void unit_stand(edict_t *self);

enum {
    SPR_HALL = MAKEFOURCC('h','t','o','w'),
    SPR_ALTAR = MAKEFOURCC('h','a','l','t'),
    SPR_FARM = MAKEFOURCC('h','h','o','u'),
    SPR_PEASANT = MAKEFOURCC('h','p','e','a'),
    SPR_HERO = MAKEFOURCC('H','p','a','l'),
    SPR_PLAYER = 2, // player slot; the bot fixtures' usual computer player
    SPR_CELLS = 128, // pathmap cells per side; 4096 world units, room for the build search around the hall
};

/* The commands of test_set_produce_answers.ai; +1 when the answer must be true. */
typedef enum {
    SPR_ASK_ONE = 10, /* SetProduce(1, id, -1) */
    SPR_ASK_TWO = 20, /* SetProduce(2, id, -1) */
} sprAsk_t;

static const char spr_balance_slk[] =
    "ID;PWXL;N;E\nB;X8;Y6;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"realHP\"\n"
    "C;X5;K\"bldtm\"\nC;X6;K\"isbldg\"\nC;X7;K\"type\"\nC;X8;K\"fused\"\n"
    "C;X1;Y2;K\"htow\"\nC;X2;K400\nC;X3;K200\nC;X4;K1500\nC;X5;K180\nC;X6;K1\nC;X7;K\"TownHall,Mechanical\"\n"
    "C;X1;Y3;K\"halt\"\nC;X2;K180\nC;X3;K50\nC;X4;K900\nC;X5;K60\nC;X6;K1\n"
    "C;X1;Y4;K\"hhou\"\nC;X2;K80\nC;X3;K20\nC;X4;K500\nC;X5;K35\nC;X6;K1\n"
    "C;X1;Y5;K\"hpea\"\nC;X2;K75\nC;X4;K220\nC;X5;K15\nC;X8;K1\n"
    "C;X1;Y6;K\"Hpal\"\nC;X2;K425\nC;X3;K100\nC;X4;K650\nC;X5;K55\nC;X8;K5\nE\n";
static const char spr_ui_slk[] =
    "ID;PWXL;N;E\nB;X3;Y6;D0\n"
    "C;X1;Y1;K\"unitUIID\"\nC;X2;K\"isbldg\"\nC;X3;K\"file\"\n"
    "C;X1;Y2;K\"htow\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y3;K\"halt\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y4;K\"hhou\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y5;K\"hpea\"\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y6;K\"Hpal\"\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\nE\n";
/* HumanUnitFunc.txt's shape: the hall trains Peasants, the Altar the Paladin, the Peasant builds all three. */
static const char spr_profile_slk[] =
    "ID;PWXL;N;E\nB;X4;Y6;D0\n"
    "C;X1;Y1;K\"id\"\nC;X2;K\"Trains\"\nC;X3;K\"Builds\"\nC;X4;K\"Revive\"\n"
    "C;X1;Y2;K\"htow\"\nC;X2;K\"hpea\"\n"
    "C;X1;Y3;K\"halt\"\nC;X2;K\"Hpal\"\nC;X4;K\"1\"\n"
    "C;X1;Y4;K\"hhou\"\n"
    "C;X1;Y5;K\"hpea\"\nC;X3;K\"htow,halt,hhou\"\n"
    "C;X1;Y6;K\"Hpal\"\nE\n";

static UnitAbilities_t const spr_peasant_abilities = { .abilList = "Ahar" };

/* The swapped-in unit tables of one test and the ones they replaced. */
typedef struct {
    slkTestData_t *balance, *ui, *profile, *old_balance, *old_ui, *old_profile;
    player_t *player;
} sprFix_t;

static sprFix_t spr_install(void) {
    static uint8_t pathmap[SPR_CELLS * SPR_CELLS];
    sprFix_t f = { parse_slk_string(spr_balance_slk), parse_slk_string(spr_ui_slk), parse_slk_string(spr_profile_slk) };
    gameClient_t *client = &game.clients[SPR_PLAYER];
    reset_entities();
    setup_test_world();
    setup_test_pathmap(SPR_CELLS, SPR_CELLS, pathmap);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-512.0f, -512.0f}, .max = {3584.0f, 3584.0f}));
    f.old_balance = G_SetSLKRows("UnitBalance", f.balance);
    f.old_ui = G_SetSLKRows("UnitUI", f.ui);
    f.old_profile = G_SetProfileRows(f.profile);
    client->ps.number = SPR_PLAYER;
    memset(client->tech, 0, sizeof(client->tech));
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 5000;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 5000;
    client->ps.stats[PLAYERSTATE_RESOURCE_HERO_TOKENS] = 0;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 0;
    f.player = &client->ps;
    return f;
}

static void spr_restore(sprFix_t f) {
    G_BotStop(SPR_PLAYER);
    reset_entities();
    G_SetProfileRows(f.old_profile);
    G_SetSLKRows("UnitUI", f.old_ui);
    G_SetSLKRows("UnitBalance", f.old_balance);
    free_slk_rows(f.profile);
    free_slk_rows(f.ui);
    free_slk_rows(f.balance);
}

static edict_t *spr_unit(uint32_t class_id, float x, float y) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = SPR_PLAYER; unit->svflags |= SVF_MONSTER;
    unit->health.value = unit->health.max_value = 1000; unit->stand = unit_stand; unit->targtype = TARG_GROUND;
    if (class_id == SPR_PEASANT) unit->data.UnitAbilities = &spr_peasant_abilities;
    return unit;
}

static int32_t spr_count(uint32_t class_id) {
    int32_t count = 0;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == class_id) count++;
    return count;
}

/* Starts the script and runs its first pass; a script that hit MissingAIAction has a pending runtime error. */
static bool spr_script(sprFix_t const *f, cstring_t script) {
    if (!G_BotStart(f->player, script, BOT_MELEE)) return false;
    G_BotRunFrame();
    return level.bots[SPR_PLAYER].vm && !jass_rterror_pending(level.bots[SPR_PLAYER].vm);
}

/* human.ai's opening: SetBuildUnit(1, hero_id), then Peasants, Footmen and Farms, while the Altar is being built. */
TEST(wc3_ai_setproduce, a_hero_whose_altar_is_unfinished_is_refused_and_costs_nothing) {
    sprFix_t f = spr_install();
    edict_t *hall = spr_unit(SPR_HALL, 1024, 1024), *altar = spr_unit(SPR_ALTAR, 1024, 1536);

    G_AddConstruction(altar);
    T_ASSERT(spr_script(&f, "test_set_produce_waiting.ai"));
    T_NULL(altar->build);
    T_EQ(spr_count(SPR_HERO), 0);
    T_EQ(G_ProductionQueueCount(hall), 1);
    if (hall->build) T_EQ(hall->build->class_id, SPR_PEASANT);
    T_EQ(f.player->stats[PLAYERSTATE_RESOURCE_GOLD], 5000 - 75); /* one Peasant */
    spr_restore(f);
}

/* Building placement is one footprint at a time, in 1.29.2 too: a second idle Peasant is not sent, whatever the
 * building, and the request is refused. */
TEST(wc3_ai_setproduce, a_building_behind_a_pending_footprint_is_refused_and_orders_nothing) {
    sprFix_t f = spr_install();
    edict_t *hall = spr_unit(SPR_HALL, 1024, 1024);
    edict_t *first = spr_unit(SPR_PEASANT, 1024, 1024 - 200), *second = spr_unit(SPR_PEASANT, 1024 + 64, 1024 - 200);
    uint32_t projects[2];

    T_ASSERT(spr_script(&f, "test_set_produce_builders.ai"));
    projects[0] = first->orders ? first->orders->build_project : 0;
    projects[1] = second->orders ? second->orders->build_project : 0;
    T_ASSERT((projects[0] == SPR_ALTAR && !projects[1]) || (projects[1] == SPR_ALTAR && !projects[0]));
    T_EQ(G_ProductionQueueCount(hall), 1);
    /* One Peasant and the one Altar order were paid for (a building is charged at its order, #1704); no Farm was
     * ordered at all. */
    T_EQ(f.player->stats[PLAYERSTATE_RESOURCE_GOLD], 5000 - 75 - G_UnitBalance(SPR_ALTAR)->goldCost);
    T_EQ(spr_count(SPR_FARM), 0);
    spr_restore(f);
}

/* Asks through the native; the script fails when the answer is not `want` (test_set_produce_answers.ai). A script holds
 * a rawcode in the other byte order than the engine. */
static bool spr_answers(sprFix_t const *f, sprAsk_t ask, uint32_t id, bool want) {
    jass_t *vm;
    T_ASSERT(G_BotPushCommand(f->player, ask + want, (int32_t)jass_rawcode_swap(id)));
    level.time += FRAMETIME;
    G_BotRunFrame();
    vm = level.bots[SPR_PLAYER].vm;
    return vm && !jass_rterror_pending(vm) && !G_BotCommandsWaiting(f->player);
}

/* An idle trainer that cannot start the unit now (food, gold, a limit) keeps the request waiting; a training,
 * unfinished or missing one refuses it. */
TEST(wc3_ai_setproduce, a_unit_waits_only_for_an_idle_finished_trainer) {
    sprFix_t f = spr_install();
    edict_t *hall = spr_unit(SPR_HALL, 1024, 1024), *second;

    T_ASSERT(spr_script(&f, "test_set_produce_answers.ai"));
    f.player->stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 0;
    T_ASSERT(spr_answers(&f, SPR_ASK_ONE, SPR_PEASANT, true));
    f.player->stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    f.player->stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    T_ASSERT(spr_answers(&f, SPR_ASK_ONE, SPR_PEASANT, true));
    T_EQ(G_ProductionQueueCount(hall), 0);
    f.player->stats[PLAYERSTATE_RESOURCE_GOLD] = 5000;
    /* Two asked of one hall: one starts, and no idle hall is left for the other. */
    T_ASSERT(spr_answers(&f, SPR_ASK_TWO, SPR_PEASANT, false));
    T_EQ(G_ProductionQueueCount(hall), 1);
    T_ASSERT(spr_answers(&f, SPR_ASK_ONE, SPR_PEASANT, false));
    second = spr_unit(SPR_HALL, 1024, 2048);
    G_AddConstruction(second);
    T_ASSERT(spr_answers(&f, SPR_ASK_ONE, SPR_PEASANT, false));
    G_FreeEdict(hall);
    G_FreeEdict(second);
    T_ASSERT(spr_answers(&f, SPR_ASK_ONE, SPR_PEASANT, false));
    spr_restore(f);
}

/* A new Hero is asked for like any unit: no Altar or a training one refuses it, an idle one that may not train it
 * (here the type limit of a melee game) lets it wait. */
TEST(wc3_ai_setproduce, a_new_hero_is_answered_like_any_unit) {
    sprFix_t f = spr_install();
    gameClient_t *client = &game.clients[SPR_PLAYER];
    edict_t *altar;

    spr_unit(SPR_HALL, 1024, 1024);
    T_ASSERT(spr_script(&f, "test_set_produce_answers.ai"));
    T_ASSERT(spr_answers(&f, SPR_ASK_ONE, SPR_HERO, false));
    altar = spr_unit(SPR_ALTAR, 1024, 1536);
    G_SetPlayerTechMaxAllowed(client, SPR_HERO, 0);
    T_ASSERT(spr_answers(&f, SPR_ASK_ONE, SPR_HERO, true));
    T_NULL(altar->build);
    G_SetPlayerTechMaxAllowed(client, SPR_HERO, -1);
    T_ASSERT(spr_answers(&f, SPR_ASK_ONE, SPR_HERO, true));
    T_EQ(G_ProductionQueueCount(altar), 1);
    T_ASSERT(spr_answers(&f, SPR_ASK_ONE, SPR_HERO, false));
    T_EQ(G_ProductionQueueCount(altar), 1);
    spr_restore(f);
}

/* A building is accepted only when its worker is sent: none free or none at all refuses it. */
TEST(wc3_ai_setproduce, a_building_is_accepted_only_when_a_worker_takes_it) {
    sprFix_t f = spr_install();
    edict_t *worker;

    spr_unit(SPR_HALL, 1024, 1024);
    T_ASSERT(spr_script(&f, "test_set_produce_answers.ai"));
    T_ASSERT(spr_answers(&f, SPR_ASK_ONE, SPR_FARM, false));
    worker = spr_unit(SPR_PEASANT, 1024, 1024 - 200);
    T_ASSERT(spr_answers(&f, SPR_ASK_TWO, SPR_FARM, false)); /* the first of the two is ordered all the same */
    T_EQ(worker->orders->build_project, SPR_FARM);
    T_ASSERT(spr_answers(&f, SPR_ASK_ONE, SPR_FARM, false));
    spr_restore(f);
}

/* The orders a unit was given since event `from`, on a point, at a target or on neither, up to `count` of them. */
static uint32_t spr_orders(edict_t const *unit, uint32_t from, int32_t *orders, uint32_t count) {
    uint32_t found = 0;
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *event = G_QueuedEvent(i);
        if (event->edict != unit || event->type < EVENT_PLAYER_UNIT_ISSUED_ORDER ||
            event->type > EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER) continue;
        if (found < count) orders[found] = event->value;
        found++;
    }
    return found;
}

/* #2983. 1.29.2 does not ask for the price (produce-unpaid.j): its Peasant heard the Farm, 851974 and its work again, and
 * the answer was true at every ask. */
TEST(wc3_ai_setproduce, a_building_without_the_money_is_ordered_and_comes_to_nothing) {
    static UnitAbilities_t const store = { .abilList = "Argl" };
    sprFix_t f = spr_install();
    int32_t heard[4];

    spr_unit(SPR_HALL, 1024, 1024)->data.UnitAbilities = &store;
    edict_t *worker = spr_unit(SPR_PEASANT, 1024, 1024 - 200);
    T_ASSERT(spr_script(&f, "test_set_produce_answers.ai"));
    f.player->stats[PLAYERSTATE_RESOURCE_LUMBER] = 0;
    FOR_LOOP(ask, 2) {
        uint32_t const from = level.events.write;
        T_ASSERT(spr_answers(&f, SPR_ASK_ONE, SPR_FARM, true));
        T_EQ(spr_orders(worker, from, heard, 4), 2); /* the map has no Gold Mine to go back to */
        T_EQ(heard[0], SPR_FARM);
        T_EQ(heard[1], ORDER_ID_NAMELESS);
        T_EQ(worker->orders->build_project, 0);
        T_EQ(f.player->stats[PLAYERSTATE_RESOURCE_GOLD], 5000);
    }
    /* One with gold on its back brings that home. */
    S_SetCarriedResource(worker, RETURN_RESOURCE_GOLD, 10);
    uint32_t const from = level.events.write;
    T_ASSERT(spr_answers(&f, SPR_ASK_ONE, SPR_FARM, true));
    T_EQ(spr_orders(worker, from, heard, 4), 3);
    T_EQ(heard[0], SPR_FARM);
    T_EQ(heard[1], ORDER_ID_NAMELESS);
    T_EQ(heard[2], ORDER_ID_BRING_LUMBER);
    T_EQ(spr_count(SPR_FARM), 0);
    spr_restore(f);
}

/* 1.29.2 sent no Peasant that was walking on a move order, though it was the only one. */
TEST(wc3_ai_setproduce, a_worker_on_a_move_order_builds_nothing_until_it_arrives) {
    sprFix_t f = spr_install();
    edict_t *worker = spr_unit(SPR_PEASANT, 1024, 1024 - 200);

    spr_unit(SPR_HALL, 1024, 1024);
    T_ASSERT(spr_script(&f, "test_set_produce_answers.ai"));
    T_ASSERT(unit_issueorder(worker, "move", &MAKE(vec2_t, 2560, 1024 - 200)));
    T_ASSERT(spr_answers(&f, SPR_ASK_ONE, SPR_FARM, false));
    T_EQ(worker->orders->build_project, 0);
    T_ASSERT(unit_issueimmediateorder(worker, "stop"));
    T_ASSERT(spr_answers(&f, SPR_ASK_ONE, SPR_FARM, true));
    T_EQ(worker->orders->build_project, SPR_FARM);
    spr_restore(f);
}

/* Nor one its script released with RemoveGuardPosition (#2139, tools/parity/probes/ai-worker-released.j). */
TEST(wc3_ai_setproduce, a_released_worker_builds_nothing_until_it_is_recycled) {
    sprFix_t f = spr_install();
    edict_t *worker = spr_unit(SPR_PEASANT, 1024, 1024 - 200);

    game.clients[SPR_PLAYER].jass.controller = 1;
    spr_unit(SPR_HALL, 1024, 1024);
    T_ASSERT(spr_script(&f, "test_set_produce_answers.ai"));
    G_BotRemoveGuardPosition(worker);
    T_ASSERT(spr_answers(&f, SPR_ASK_ONE, SPR_FARM, false));
    T_EQ(worker->orders->build_project, 0);
    G_BotRecycleGuardPosition(worker);
    T_ASSERT(spr_answers(&f, SPR_ASK_ONE, SPR_FARM, true));
    T_EQ(worker->orders->build_project, SPR_FARM);
    game.clients[SPR_PLAYER].jass.controller = 0;
    spr_restore(f);
}

/* The engine's own callers learn how much started, not what the native answers: a guard post spends a replacement
 * only on a unit that entered a queue. */
TEST(wc3_ai_setproduce, the_engine_entry_point_still_reports_what_started) {
    sprFix_t f = spr_install();
    edict_t *hall = spr_unit(SPR_HALL, 1024, 1024), *altar = spr_unit(SPR_ALTAR, 1024, 1536);

    G_AddConstruction(altar);
    T_ASSERT(spr_script(&f, "test_idle.ai"));
    T_ASSERT(!G_BotProduce(f.player, 1, SPR_HERO, -1));
    T_ASSERT(G_BotProduce(f.player, 1, SPR_PEASANT, -1));
    T_EQ(G_ProductionQueueCount(hall), 1);
    spr_restore(f);
}

#endif

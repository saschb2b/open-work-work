/* #1191. Plunder Isle, Human computer, with and without the melee script: a new Peasant or Peon issued 851974,
 * harvest on the town's Gold Mine, stop, 851974, harvest; a Wisp the same with smart on a tree; an Acolyte (no
 * Haunted Mine) and a Peasant after the mine was removed 851974, stop, 851974; a Footman or Ghoul stop, 851974.
 * Recycling keeps its own sequence (t_ai_worker_recycle.c), which starts with a stop. */
#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void unit_stand(edict_t *self);
void SP_monster_tree(edict_t *self);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);

#define WC_PLAYER 2 // Computer slot

static edict_t *wc_mine, *wc_tree;

static void wc_begin(bool ai, bool mine) {
    static UnitAbilities_t const deposit = { .abilList = "Agld" };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[WC_PLAYER].playerType = kPlayerTypeComputer;
    game.clients[WC_PLAYER].jass.controller = 1;
    game.clients[WC_PLAYER].ps.number = WC_PLAYER;
    edict_t *hall = alloc_test_unit(MAKEFOURCC('h','t','o','w'), 0, 0);
    hall->s.player = WC_PLAYER;
    hall->svflags |= SVF_MONSTER;
    hall->stand = unit_stand;
    hall->script_unit_types |= 1u << WC3_UNIT_TYPE_TOWNHALL;
    wc_mine = mine ? alloc_test_unit(MAKEFOURCC('n','g','o','l'), 512, 576) : NULL;
    if (mine) {
        wc_mine->s.player = PLAYER_NEUTRAL_PASSIVE;
        wc_mine->svflags |= SVF_MONSTER;
        wc_mine->data.UnitAbilities = &deposit;
        wc_mine->resources = 10000;
    }
    wc_tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), -704, 448);
    SP_monster_tree(wc_tree);
    G_AddDestructable(wc_tree);
    G_GetDestructable(wc_tree)->item_table = (uint32_t)-1;
    wc_tree->targtype = TARG_TREE;
    wc_tree->health.value = wc_tree->health.max_value = 100;
    if (ai) T_ASSERT(G_BotStart(&game.clients[WC_PLAYER].ps, "test_idle.ai", BOT_MELEE));
}

static void wc_end(void) {
    G_BotStop(WC_PLAYER);
    game.clients[WC_PLAYER].jass.controller = 0;
    reset_entities();
}

/* Creates the unit and compares the order ids it published, in order; target orders must name want. */
static edict_t *wc_create(uint32_t class_id, cstring_t abilities, uint32_t const *ids, uint32_t count, edict_t *want) {
    static UnitAbilities_t list;
    uint32_t from = level.events.write, next = 0;
    list.abilList = abilities;
    edict_t *unit = unit_create(WC_PLAYER, class_id, &MAKE(vec2_t, -1500, 500), 270);
    unit->data.UnitAbilities = &list;
    unit->health.value = unit->health.max_value = 120; // the fixture's ewsp row has no hit points
    unit->script_unit_types |= abilities[0] ? 1u << WC3_UNIT_TYPE_PEON : 0;
    from = level.events.write;
    G_BotUnitReady(unit);
    for (uint32_t i = from; i < level.events.write; ++i) {
        gameEvent_t const *event = G_QueuedEvent(i);
        if (event->edict != unit || (event->type != EVENT_PLAYER_UNIT_ISSUED_ORDER &&
            event->type != EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER && event->type != EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER)) continue;
        T_ASSERT(next < count);
        if (next < count) T_EQ((uint32_t)event->value, ids[next]);
        if (event->type == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER) T_EQ(event->source, want);
        ++next;
    }
    T_EQ(next, count);
    return unit;
}

static uint32_t const wc_gold[] = {851974, 852018, 851972, 851974, 852018};
static uint32_t const wc_wood[] = {851974, 851971, 851972, 851974, 851971};
static uint32_t const wc_idle[] = {851974, 851972, 851974};
static uint32_t const wc_guard[] = {851972, 851974};

static void wc_kinds(bool ai) {
    wc_begin(ai, true);
    edict_t *peasant = wc_create(MAKEFOURCC('h','p','e','a'), "Ahar", wc_gold, 5, wc_mine);
    T_EQ(G_GetCurrentOrderId(peasant), G_OrderId("harvest"));
    T_EQ(G_GetIssuedOrderTarget(peasant), wc_mine);
    wc_create(MAKEFOURCC('o','p','e','o'), "Ahar", wc_gold, 5, wc_mine);
    /* The fixture has no Awha row; the Wisp's harvest needs its 1.29.2 range, capacity and duration. */
    slkTestData_t *rows = parse_slk_string("ID;PWXL;N;E\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Rng1\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"Dur1\"\n"
        "C;Y2;X1;K\"Awha\"\nC;Y2;X2;K\"Awha\"\nC;Y2;X3;K900\nC;Y2;X4;K5\nC;Y2;X5;K8\nE\n");
    slkTestData_t *saved = G_SetSLKRows("AbilityData", rows);
    wc_create(MAKEFOURCC('e','w','s','p'), "Awha", wc_wood, 5, wc_tree);
    G_SetSLKRows("AbilityData", saved);
    free_slk_rows(rows);
    wc_create(MAKEFOURCC('u','a','c','o'), "Aaha", wc_idle, 3, NULL);
    if (!ai) wc_create(MAKEFOURCC('h','f','o','o'), "", wc_guard, 2, NULL);
    wc_end();
}

TEST(wc3_ai_worker_create, workers_take_their_job_around_the_guard_orders_without_a_script) { wc_kinds(false); }
TEST(wc3_ai_worker_create, workers_take_their_job_around_the_guard_orders_with_a_script) { wc_kinds(true); }

TEST(wc3_ai_worker_create, without_a_mine_only_the_guard_orders_remain) {
    wc_begin(false, false);
    wc_create(MAKEFOURCC('h','p','e','a'), "Ahar", wc_idle, 3, NULL);
    wc_end();
}
#endif

#ifdef BZ_TESTS
/* #3431. A Wisp whose tree it cannot get to: 1.29.2 lets it walk as near as it comes and then gives it the order harvest
 * at the next tree on foot within its ability's 900, or none. Here it stood there for good. The scenes are those of
 * tools/parity/probes/wisp-behind-trees.j and wisp-tree-dies.j on a flat map. */
#include "t_utils.h"
#include "../skills/s_skills.h"
#include "../skills/s_wisp_trees.h"

extern float HARVEST_RANGE; /* s_harvest_lumber.c, how near a tree a worker comes */

#define WOR_CELLS 128 // path cells a side of 32 world units, a map of 4096
#define WOR_TREE_CELLS 4 // path cells a side of the Lordaeron tree wall (LTlt)
#define WOR_WAIT 80 // frames, 8 s: every Wisp of 1.29.2 has its new tree within 4 s

/* Awha as 1.29.2 authors it: range 900, 5 lumber every 8 s. */
static char const wor_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Rng1\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"Dur1\"\n"
    "C;Y2;X1;K\"Awha\"\nC;Y2;X2;K\"Awha\"\nC;Y2;X3;K900\nC;Y2;X4;K5\nC;Y2;X5;K8\n"
    "E\n";

static struct {
    slkTestData_t *rows, *old;
    pathTex_t *wood;
    uint8_t cells[WOR_CELLS * WOR_CELLS];
    float range;
} wor;

static void wor_ground(void) {
    CM_SetupTestPathmap(WOR_CELLS, WOR_CELLS, wor.cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-2048,-2048}, .max = {2048,2048}));
}

static void wor_begin(void) {
    uint32_t const size = WOR_TREE_CELLS * WOR_TREE_CELLS * sizeof(color32_t);
    reset_entities();
    setup_test_world();
    level.time = 1000, level.framenum = 10;
    wor.rows = parse_slk_string(wor_slk), wor.old = G_SetSLKRows("AbilityData", wor.rows);
    wor.range = HARVEST_RANGE, HARVEST_RANGE = 128;
    wor.wood = gi.MemAlloc(sizeof(*wor.wood) + size);
    wor.wood->width = wor.wood->height = WOR_TREE_CELLS;
    memset(wor.wood->map, 255, size);
    memset(wor.cells, 0, sizeof(wor.cells));
    wor_ground();
}

static void wor_end(void) {
    reset_entities();
    gi.MemFree(wor.wood);
    HARVEST_RANGE = wor.range;
    G_SetSLKRows("AbilityData", wor.old);
    free_slk_rows(wor.rows);
    setup_test_world();
}

static edict_t *wor_tree(float x, float y) {
    edict_t *tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), x, y);
    SP_monster_tree(tree);
    G_AddDestructable(tree);
    G_GetDestructable(tree)->item_table = (uint32_t)-1;
    tree->pathtex = wor.wood, tree->targtype = TARG_TREE;
    tree->health.value = tree->health.max_value = 100;
    return tree;
}

/* The eight trees round a place, in the probe's order. */
static void wor_ring(float x, float y) {
    for (int i = -1; i < 2; i++)
        for (int j = -1; j < 2; j++)
            if (i || j) wor_tree(x + 128.0f * i, y + 128.0f * j);
}

/* Closed ground between the two boxes round the origin, half sides in cells. */
static void wor_wall(int inner, int outer) {
    int const mid = WOR_CELLS / 2;
    for (int y = -outer; y < outer; y++)
        for (int x = -outer; x < outer; x++)
            if (x < -inner || x >= inner || y < -inner || y >= inner)
                wor.cells[(mid + y) * WOR_CELLS + mid + x] = CM_PATHING_UNWALKABLE;
    wor_ground();
}

static edict_t *wor_wisp(float x, float y) {
    static UnitAbilities_t const gather = { .abilList = "Awha" };
    edict_t *wisp = alloc_test_unit(MAKEFOURCC('e','w','s','p'), x, y);
    wisp->data.UnitAbilities = &gather, wisp->svflags |= SVF_MONSTER, wisp->movetype = MOVETYPE_STEP;
    wisp->collision = 16, wisp->unitinfo.MoveSpeed = 270, wisp->unitinfo.TurnSpeed = 0.6f;
    wisp->unitinfo.PropWindow = DEG2RAD(60), wisp->s.model = 1, wisp->stand = unit_stand, wisp->think = monster_think;
    wisp->health.value = wisp->health.max_value = 120;
    gi.LinkEntity(wisp);
    unit_stand(wisp);
    CM_BakeStaticObstacles();
    return wisp;
}

static void wor_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME, level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

static bool wor_gathers(edict_t const *wisp) {
    return wisp->currentmove && wisp->currentmove->proc == CAbilityWispHarvest && !wisp->currentmove->travel;
}

/* The target orders with this id a script hears from `from` on; `last` takes the tree of the last one. */
static uint32_t wor_orders(uint32_t from, uint32_t id, edict_t **last) {
    uint32_t count = 0;
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *event = G_QueuedEvent(i);
        if (event->type != EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER || (uint32_t)event->value != id) continue;
        *last = event->source, count++;
    }
    return count;
}

/* Scene A. 1.29.2's Wisp was at a tree of the wood's rim 3.3 s after the order. */
TEST(wc3_wisp_out_of_reach, the_middle_of_a_wood_gives_way_to_its_rim) {
    edict_t *middle, *wisp;
    wor_begin();
    wor_ring(0, 0), middle = wor_tree(0, 0), wisp = wor_wisp(-512, 0);
    T_ASSERT(unit_issuetargetorder(wisp, "harvest", middle));
    wor_run(WOR_WAIT);
    T_ASSERT(wor_gathers(wisp));
    T_NE(wisp->goalentity, middle);
    T_EQ(G_GetCurrentOrderId(wisp), G_OrderId("harvest"));
    wor_end();
}

/* Scene B. The order was smart, the one at the new tree is harvest, and a script hears it. */
TEST(wc3_wisp_out_of_reach, a_right_click_ends_as_harvest) {
    edict_t *middle, *wisp, *heard = NULL;
    uint32_t from;
    wor_begin();
    wor_ring(0, 0), middle = wor_tree(0, 0), wisp = wor_wisp(-512, 64);
    T_ASSERT(unit_issuetargetorder(wisp, "smart", middle));
    T_EQ(G_GetCurrentOrderId(wisp), G_OrderId("smart"));
    from = level.events.write;
    wor_run(WOR_WAIT);
    T_ASSERT(wor_gathers(wisp));
    T_EQ(G_GetCurrentOrderId(wisp), G_OrderId("harvest"));
    T_EQ(wor_orders(from, G_OrderId("harvest"), &heard), 1u);
    T_EQ(heard, wisp->goalentity);
    wor_end();
}

/* Scene C. No other tree within 900: the order is over. */
TEST(wc3_wisp_out_of_reach, nothing_else_in_reach_ends_the_order) {
    edict_t *walled, *wisp;
    wor_begin();
    wor_wall(2, 6);
    walled = wor_tree(0, 0), wisp = wor_wisp(-512, 0);
    wor_tree(0, -1408);
    T_ASSERT(unit_issuetargetorder(wisp, "harvest", walled));
    wor_run(WOR_WAIT);
    T_EQ(G_GetCurrentOrderId(wisp), 0u);
    T_ASSERT(!wisp->currentmove || wisp->currentmove->proc != CAbilityWispHarvest);
    wor_end();
}

/* Scene D. A free tree 704 from the walled one. */
TEST(wc3_wisp_out_of_reach, a_walled_tree_gives_way_to_a_free_one) {
    edict_t *walled, *free, *wisp;
    wor_begin();
    wor_wall(2, 6);
    walled = wor_tree(0, 0), free = wor_tree(0, -704), wisp = wor_wisp(-512, 0);
    T_ASSERT(unit_issuetargetorder(wisp, "harvest", walled));
    wor_run(WOR_WAIT);
    T_ASSERT(wor_gathers(wisp));
    T_EQ(wisp->goalentity, free);
    wor_end();
}

/* Scene E. A Wisp inside a closed ring, its tree outside. */
TEST(wc3_wisp_out_of_reach, a_wisp_in_a_ring_takes_a_tree_of_it) {
    edict_t *outside, *wisp;
    wor_begin();
    wor_ring(0, 0), outside = wor_tree(640, 0), wisp = wor_wisp(0, 0);
    T_ASSERT(unit_issuetargetorder(wisp, "harvest", outside));
    wor_run(20);
    T_ASSERT(wor_gathers(wisp));
    T_NE(wisp->goalentity, outside);
    T_ASSERT(Vector2_len(&wisp->s.origin2) < 182);
    wor_end();
}

/* Which tree of the wood it is, from where 1.29.2's Wisps of scenes B and E gave up. The wood stands as the probe's does on
 * the grid the way is looked for on, whose largest squares are 512 wide. */
TEST(wc3_wisp_out_of_reach, the_choice_from_the_places_of_1_29_2) {
    static struct {
        vec2_t wood, stand, want; /* the last two from the wood's middle */
        bool full; /* the tree given up stands in the middle, else the Wisp stood there */
    } const rows[] = {
        {{0,-64}, {-220,18}, {-128,0}, true},
        {{0,0}, {48,16}, {128,-128}, false},
    };
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        vec2_t const at = rows[i].wood, stand = Vector2_add(&at, &rows[i].stand);
        edict_t *wisp, *lost, *next;
        wor_begin();
        wor_ring(at.x, at.y);
        lost = wor_tree(at.x + (rows[i].full ? 0 : 640), at.y);
        wisp = wor_wisp(stand.x, stand.y), wisp->goalentity = lost;
        next = S_WispNextTree(wisp, 900, false);
        T_NOT_NULL(next);
        if (next) T_FEQ(next->s.origin2.x - at.x, rows[i].want.x, 0.01f);
        if (next) T_FEQ(next->s.origin2.y - at.y, rows[i].want.y, 0.01f);
        wor_end();
    }
}

/* A Wisp at work whose tree falls takes the next one on foot at once. The one behind the wall is nearer as the crow
 * flies, and got it (scene E of wisp-tree-dies.j). */
TEST(wc3_wisp_out_of_reach, the_next_tree_is_the_nearest_on_foot) {
    edict_t *felled, *across, *open, *wisp, *heard = NULL;
    uint32_t from;
    wor_begin();
    for (int x = 46; x < 82; x++)
        for (int y = 56; y < 60; y++) wor.cells[y * WOR_CELLS + x] = CM_PATHING_UNWALKABLE; /* nine blockers, 192 south */
    wor_ground();
    across = wor_tree(0, -384), open = wor_tree(0, 640), felled = wor_tree(0, 0), wisp = wor_wisp(192, 0);
    T_ASSERT(unit_issuetargetorder(wisp, "harvest", felled));
    wor_run(20);
    T_ASSERT(wor_gathers(wisp));
    T_ASSERT(G_KillDestructable(felled, NULL));
    from = level.events.write;
    wor_run(2);
    T_NE(wisp->goalentity, across);
    T_EQ(wisp->goalentity, open);
    T_EQ(wor_orders(from, G_OrderId("harvest"), &heard), 1u);
    T_EQ(heard, open);
    wor_run(WOR_WAIT);
    T_ASSERT(wor_gathers(wisp));
    wor_end();
}

/* One on its way walks on to where its tree stood and looks round from there: the tree behind it is out of reach by
 * then, and the order ends. Ours turned back at once (scene B of wisp-tree-dies.j). */
TEST(wc3_wisp_out_of_reach, a_tree_that_falls_on_the_way_is_walked_to) {
    edict_t *felled, *wisp;
    wor_begin();
    wor_tree(-448, 0), felled = wor_tree(832, 0), wisp = wor_wisp(0, 0);
    T_ASSERT(unit_issuetargetorder(wisp, "harvest", felled));
    wor_run(10);
    T_ASSERT(G_KillDestructable(felled, NULL));
    wor_run(10);
    T_EQ(wisp->goalentity, felled);
    T_EQ(G_GetCurrentOrderId(wisp), G_OrderId("harvest"));
    wor_run(20);
    T_EQ(G_GetCurrentOrderId(wisp), 0u);
    T_ASSERT(Vector2_distance(&wisp->s.origin2, &felled->s.origin2) <= 16);
    wor_end();
}
#endif

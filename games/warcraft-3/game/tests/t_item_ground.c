#ifdef BZ_TESTS
/*
 * An item that is put on the ground of a building or tree lies beside it (#3251). The places are 1.29.2's round a Guard
 * Tower, a Farm and a tree, which close four by four cells (item-ground.j), and what a Paladin drops, alive and dying
 * (item-ground2.j). Items stayed under the object here, where nobody can take them.
 */
#include "t_utils.h"

#define ITG_CELLS 64 // pathing cells per side; 2048 units, the map centred on the origin

static uint8_t itg_pathmap[ITG_CELLS * ITG_CELLS];

static cstring_t const itg_jass =
    "globals\n"
    " item it = null\n"
    " itempool pool = null\n"
    "endglobals\n"
    "function Lies takes string what, real x, real y returns nothing\n"
    " call BJassAssert(GetItemX(it) == x and GetItemY(it) == y, what + \" \" + R2S(GetItemX(it)) + \" \" + R2S(GetItemY(it)))\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    " set it = CreateItem('spro', 0, 0)\n"
    " call Lies(\"made in the middle\", 80, -48)\n"
    " set it = BlzCreateItemWithSkin('spro', -32, 0, 'spro')\n"
    " call Lies(\"made with a skin\", 48, 80)\n"
    " set pool = CreateItemPool()\n"
    " call ItemPoolAddItemType(pool, 'spro', 1)\n"
    " set it = PlaceRandomItem(pool, 16, 16)\n"
    " call Lies(\"from a pool\", 80, -48)\n"
    " call SetItemPosition(it, 32, 32)\n"
    " call Lies(\"moved\", 80, 16)\n"
    " call SetItemPosition(it, -32, -32)\n"
    " call Lies(\"moved to the south-west\", -48, -80)\n"
    " call SetItemPosition(it, 64, 0)\n"
    " call Lies(\"beside it\", 64, 0)\n"
    " call SetItemPosition(it, 300, 301)\n"
    " call Lies(\"on open ground\", 300, 301)\n"
    "endfunction\n";

static void itg_world(void) {
    reset_entities();
    setup_test_world();
    memset(itg_pathmap, 0, sizeof(itg_pathmap));
    setup_test_pathmap(ITG_CELLS, ITG_CELLS, itg_pathmap);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { -1024, -1024 }, .max = { 1024, 1024 }));
}

/* A building at the origin whose footprint closes four by four cells. */
static edict_t *itg_tower(void) {
    edict_t *tower = alloc_test_unit(MAKEFOURCC('h','h','o','u'), 0, 0);
    tower->s.flags |= EF_BUILDING, tower->runtime.flags |= UNIT_BALANCE_BUILDING, tower->aiflags |= AI_IMMOBILE;
    tower->movetype = MOVETYPE_NONE, tower->targtype = TARG_STRUCTURE, tower->s.model = 1;
    tower->health.value = tower->health.max_value = 500;
    tower->pathtex = gi.MemAlloc(sizeof(*tower->pathtex) + 16 * sizeof(color32_t));
    tower->pathtex->width = tower->pathtex->height = 4;
    FOR_LOOP(i, 16) tower->pathtex->map[i] = (color32_t){ .b = 255, .a = 255 };
    gi.LinkEntity(tower);
    CM_BakeStaticObstacles();
    return tower;
}

/* A script closes the same cells of the ground itself. */
static void itg_close(bool closed) {
    FOR_LOOP(i, 16) {
        vec2_t const cell = { -48.0f + 32.0f * (i % 4), -48.0f + 32.0f * (i / 4) };
        T_ASSERT(G_SetTerrainPathable(&cell, WC3_PATH_UNWALKABLE, closed));
    }
}

TEST(wc3_item_ground, an_item_put_on_a_building_lies_beside_it) {
    itg_world();
    itg_tower();
    T_ASSERT(run_test_jass(itg_jass));
}

/* Closed ground alone keeps the item: only an object pushes it away. What a dying Paladin leaves behind lies where the
 * Paladin would find room, three cells wide, from a building as from closed ground. */
TEST(wc3_item_ground, what_a_unit_drops_stays_on_closed_ground_until_it_dies) {
    FOR_LOOP(kind, 3) {
        bool const dies = kind > 0;
        vec2_t const origin = { 0, 0 };
        itg_world();
        if (kind == 2) itg_tower();
        else itg_close(true);
        edict_t *paladin = unit_create(0, MAKEFOURCC('H','p','a','l'), &MAKE(vec2_t, 500, 500), 0);
        edict_t *item = SP_SpawnAtLocation(MAKEFOURCC('s','p','r','o'), 0, &MAKE(vec2_t, 500, 500));
        T_ASSERT(paladin && item && G_PickupItem(paladin, item));
        paladin->collision = 32;
        paladin->s.origin2 = origin;
        gi.LinkEntity(paladin);
        G_GetItem(item)->drop_on_death_set = G_GetItem(item)->drop_on_death = true;
        if (dies) unit_die(paladin, NULL);
        else T_ASSERT(G_DropItem(paladin, 0));
        T_ASSERT(G_GetItem(item)->in_world);
        T_FEQ(item->s.origin2.x, dies ? 112 : 0, 0.01f);
        T_FEQ(item->s.origin2.y, dies ? -80 : 0, 0.01f);
        if (kind != 2) itg_close(false);
    }
}
#endif

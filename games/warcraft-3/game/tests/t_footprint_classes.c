#ifdef BZ_TESTS
/*
 * A mover's pathing footprint follows 1.29.2's collision size classes. In Pokemon Defense FINAL (epicwar 153487)
 * lane 3's creeps (h00F, collision 20) are ordered every 4 s into a leak rect whose centre a Forcewall covers; they
 * stopped one cell below the rect and the lane never lost a life, while every other lane leaks the first wave (#403).
 * Our footprint was a ring of ceil(collision / 32) cells round the mover's cell, 3x3 for collision 20; 1.29.2 stands
 * a collision 16..31 mover on 2x2 cells, its own and the ones below and left of it. The expected cells below are
 * where retail 1.29.2 stopped each mover (docs/games/warcraft-3/pathing-footprint.md).
 */
#include "../g_local.h"
#include "shared/test.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void CM_SetupTestPathmap(uint32_t width, uint32_t height, uint8_t const *cells);
void CM_SetupTestWorldBounds(box2_t const *bounds);

enum {
    FPC_CELLS = 96, // pathmap cells per side; 3072 world units of 32-unit cells
    FPC_MIN_X = -2048, // world units; the fixture's west edge, a multiple of the 32-unit cell
    FPC_MIN_Y = 0, // world units; the fixture's south edge
    FPC_FRAMES = 300, // 10 Hz server frames; 30 s, far more than the walk to the wall takes
};

/* A no-walk rectangle [x0,x1) x [y0,y1), world units. */
typedef struct { float x0, y0, x1, y1; } fpcBlock_t;

/* One retail stop: a mover of this collision ordered to (tx, ty) inside the wall stops on a cell whose centre lies at
 * `at` across the wall, x for the wall's ends and y for its long sides. Retail's own stop lies up to 16 units short of
 * that centre on the side it came from: it ends its walk there. Along the wall the targets sit on a cell boundary,
 * where 1.29.2 keeps the target's own cell and our search the lower-left one (pathing-footprint.md). */
typedef struct { float coll, tx, ty, at; bool across_x; } fpcStop_t;

/* Pokemon Defense's Forcewall (Dofw, PathTextures\ForceWall.tga at 90 degrees) over the leak rect Qr. */
static fpcBlock_t const fpc_wall = { -1024, 2560, -256, 2816 };
/* The rest of lane 3's width at the wall: the lane is a corridor, so nothing walks round the wall to its far side. */
static fpcBlock_t const fpc_lane[] = { { -2048, 2560, -1024, 2816 }, { -256, 2560, 1024, 2816 } };

/* Two retail runs on a test map whose Forcewall at (-640, 640) blocks [-1024, -256) x [512, 768), moved here 2048
 * units north. Movers came from the side the cell is on. */
static fpcStop_t const fpc_stops[] = {
    { 8, -640, 2578, 2544, false }, /* one cell: the cell under the wall */
    { 20, -640, 2578, 2544, false }, /* two cells, its own and the one below: still the cell under the wall */
    { 40, -640, 2578, 2512, false }, /* three cells, one below and one above: a cell further out */
    { 48, -640, 2578, 2512, false }, /* four cells, two below and one above */
    { 8, -640, 2798, 2832, false }, /* above the wall: the cell over it */
    { 20, -640, 2798, 2864, false }, /* the two-cell mover needs the cell below it free too */
    { 40, -640, 2798, 2864, false },
    { 48, -640, 2798, 2896, false },
    { 8, -1000, 2688, -1040, true }, /* left of the wall */
    { 20, -1000, 2688, -1040, true }, /* the two-cell square reaches left, away from the wall */
    { 40, -1000, 2688, -1072, true },
    { 8, -280, 2688, -240, true }, /* right of the wall */
    { 20, -280, 2688, -208, true }, /* the two-cell square reaches left, into the wall: a cell further out */
    { 48, -280, 2688, -176, true },
};

static void fpc_block(uint8_t *cells, fpcBlock_t const *b) {
    for (int y = (int)(b->y0 - FPC_MIN_Y) / 32; y < (int)(b->y1 - FPC_MIN_Y) / 32; y++)
        for (int x = (int)(b->x0 - FPC_MIN_X) / 32; x < (int)(b->x1 - FPC_MIN_X) / 32; x++)
            cells[x + y * FPC_CELLS] = 0x02;
}

static void fpc_pathmap(bool lane) {
    static uint8_t cells[FPC_CELLS * FPC_CELLS];
    memset(cells, 0, sizeof(cells));
    fpc_block(cells, &fpc_wall);
    FOR_LOOP(i, lane ? 2 : 0) fpc_block(cells, &fpc_lane[i]);
    CM_SetupTestPathmap(FPC_CELLS, FPC_CELLS, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { FPC_MIN_X, FPC_MIN_Y },
        .max = { FPC_MIN_X + FPC_CELLS * 32, FPC_MIN_Y + FPC_CELLS * 32 }));
}

/* An order into the wall resolves to the cell 1.29.2 stopped the mover on. */
TEST(wc3_footprint_classes, blocked_target_resolves_to_the_retail_cell) {
    reset_entities();
    setup_test_world();
    fpc_pathmap(false);
    FOR_LOOP(i, sizeof(fpc_stops) / sizeof(fpc_stops[0])) {
        fpcStop_t const *s = &fpc_stops[i];
        vec2_t at;
        T_ASSERT(CM_ClosestPathablePointForRadius(&MAKE(vec2_t, s->tx, s->ty), s->coll, &at));
        T_FEQ(s->across_x ? at.x : at.y, s->at, 0.01f);
    }
}

/* A mover stands where its footprint is free: a collision-20 mover fits flush under the wall, a collision-32 one
 * keeps a cell clear, a collision-15 one stands on any free cell. */
TEST(wc3_footprint_classes, a_mover_stands_where_its_size_class_fits) {
    reset_entities();
    setup_test_world();
    fpc_pathmap(false);
    T_ASSERT(CM_PointIsPathableForRadius(&MAKE(vec2_t, -624, 2550), 20.0f));
    T_ASSERT(!CM_PointIsPathableForRadius(&MAKE(vec2_t, -624, 2550), 32.0f));
    T_ASSERT(CM_PointIsPathableForRadius(&MAKE(vec2_t, -624, 2520), 32.0f));
    T_ASSERT(CM_PointIsPathableForRadius(&MAKE(vec2_t, -624, 2820), 15.0f));
    T_ASSERT(!CM_PointIsPathableForRadius(&MAKE(vec2_t, -624, 2820), 16.0f));
}

/* CreateUnit and SetUnitPosition into the wall's bottom row: 1.29.2 put collision 8, 16 and 20 on the first ring's
 * first cell under the wall, collision 32 and 48 on the second ring's (a third retail run, same test map). */
TEST(wc3_footprint_classes, free_spot_search_uses_the_size_classes) {
    static struct { float coll, x, y; } const spots[] = {
        { 8, -624, 2544 }, { 16, -624, 2544 }, { 20, -624, 2544 }, { 32, -656, 2512 }, { 48, -656, 2512 },
    };
    edict_t *unit;

    reset_entities();
    setup_test_world();
    fpc_pathmap(false);
    unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 1000);
    unit->s.model = 1;
    FOR_LOOP(i, sizeof(spots) / sizeof(spots[0])) {
        vec2_t at;
        unit->collision = spots[i].coll;
        T_ASSERT(G_FindUnitUnstuckPosition(unit, &MAKE(vec2_t, -640, 2578), &at));
        T_FEQ(at.x, spots[i].x, 0.01f);
        T_FEQ(at.y, spots[i].y, 0.01f);
    }
    reset_entities();
}

/* Lane 3: a collision-20 creep ordered to the leak rect's centre walks into the rect (y >= 2528), where its
 * enter-region trigger takes the player's life, instead of stopping at y 2512 below it. */
TEST(wc3_footprint_classes, collision_20_creep_enters_the_leak_rect_under_the_wall) {
    vec2_t const centre = { -640, 2688 }; /* Qr = Rect(-1216, 2528, -64, 2848) */
    edict_t *creep;

    reset_entities();
    setup_test_world();
    fpc_pathmap(true);
    creep = alloc_test_unit(MAKEFOURCC('h','f','o','o'), -640, 1800);
    creep->movetype = MOVETYPE_STEP;
    creep->stand = unit_stand;
    creep->collision = 20.0f; /* h00F's collision in the map's object data */
    creep->s.model = 1;
    creep->unitinfo.MoveSpeed = 270.0f;
    unit_stand(creep);
    gi.LinkEntity(creep);
    T_ASSERT(unit_issueorder(creep, "move", &centre));
    for (int frame = 0; frame < FPC_FRAMES && !strcmp(creep->currentmove->animation, "walk"); frame++) {
        CM_ProcessPathJobs(65536);
        creep->currentmove->think(creep);
    }
    T_ASSERT(creep->s.origin2.y >= 2528.0f);
    T_ASSERT(creep->s.origin2.y < fpc_wall.y0);
    reset_entities();
}

#endif

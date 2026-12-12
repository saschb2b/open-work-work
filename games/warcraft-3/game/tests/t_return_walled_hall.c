#ifdef BZ_TESTS
/*
 * A Town Hall whose near side is walled off still takes its workers' gold. On (2)PlunderIsle's south-west start a
 * computer's four Farms came to a row along the hall's south side; from then on every carrying Peasant walked in
 * place just south of the row and the player's gold income stopped for good. The row does not seal the hall: its
 * east and north faces stay open. Return Resources chose the hall's nearest inner-ring cell, which lay in the pocket
 * between the Farms that a Peasant's collision-sized route cannot enter, and walked at the end of a partial route.
 * The pathmap below is the one the game had at that moment (`pathdump`, 32-unit cells).
 */
#include "../g_local.h"
#include "../skills/s_skills.h"
#include "shared/test.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void CM_SetupTestPathmap(uint32_t width, uint32_t height, uint8_t const *cells);
void CM_SetupTestWorldBounds(box2_t const *bounds);

enum {
    RWH_CELLS = 128, // pathmap cells per side; 4096 world units of 32-unit cells around the start
    RWH_MIN_X = -5120, // world units; the fixture's west edge, a multiple of the 32-unit cell
    RWH_MIN_Y = -7168, // world units; the fixture's south edge
    RWH_HALL_TEX = 16, // pathing pixels; PathTextures\16x16Simple.tga, the Town Hall's footprint
    RWH_HALL_BORDER = 2, // pathing pixels; its unbuildable but walkable border, the rest is no-walk
    RWH_FRAMES = 600, // 10 Hz server frames; 60 s, far more than the walk around the hall takes
};

/* A no-walk rectangle of the game's pathmap at that moment, in world units: [x0,x1) x [y0,y1). */
typedef struct { float x0, y0, x1, y1; } rwhBlock_t;

static rwhBlock_t const rwh_blocks[] = {
    { -3712, -5824, -3328, -5440 }, /* Town Hall (-3520, -5632), its 12x12 no-walk centre */
    { -4288, -6208, -4032, -5952 }, /* Gold Mine (-4160, -6080), PathTextures\16x16Goldmine.tga */
    { -4032, -5760, -3776, -5504 }, /* Altar of Kings, 8x8 no-walk cells west of the hall */
    { -3840, -5952, -3712, -5824 }, /* Farm (-3776, -5888), PathTextures\4x4SimpleSolid.tga */
    { -3712, -5952, -3584, -5824 }, /* Farm (-3648, -5888) */
    { -3520, -6080, -3392, -5952 }, /* Farm (-3456, -6016) */
    { -3392, -5952, -3264, -5824 }, /* Farm (-3328, -5888), the fourth: the stall began as it started */
};

static UnitAbilities_t const rwh_hall_abilities = { .abilList = "Argl" };

static pathTex_t *rwh_hall_pathtex(void) {
    pathTex_t *tex = gi.MemAlloc(sizeof(*tex) + RWH_HALL_TEX * RWH_HALL_TEX * sizeof(color32_t));
    tex->width = tex->height = RWH_HALL_TEX;
    FOR_LOOP(y, RWH_HALL_TEX) FOR_LOOP(x, RWH_HALL_TEX) {
        bool const inner = x >= RWH_HALL_BORDER && x < RWH_HALL_TEX - RWH_HALL_BORDER &&
            y >= RWH_HALL_BORDER && y < RWH_HALL_TEX - RWH_HALL_BORDER;
        tex->map[x + y * RWH_HALL_TEX] = (color32_t){ 0, 0, inner ? 255 : 0, 255 };
    }
    return tex;
}

static void rwh_pathmap(void) {
    static uint8_t cells[RWH_CELLS * RWH_CELLS];
    memset(cells, 0, sizeof(cells));
    FOR_LOOP(i, sizeof(rwh_blocks) / sizeof(rwh_blocks[0])) {
        rwhBlock_t const *b = &rwh_blocks[i];
        for (int y = (int)(b->y0 - RWH_MIN_Y) / 32; y < (int)(b->y1 - RWH_MIN_Y) / 32; y++)
            for (int x = (int)(b->x0 - RWH_MIN_X) / 32; x < (int)(b->x1 - RWH_MIN_X) / 32; x++)
                cells[x + y * RWH_CELLS] = 0x02;
    }
    CM_SetupTestPathmap(RWH_CELLS, RWH_CELLS, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { RWH_MIN_X, RWH_MIN_Y },
        .max = { RWH_MIN_X + RWH_CELLS * 32, RWH_MIN_Y + RWH_CELLS * 32 }));
}

static edict_t *rwh_miner(float x, float y, edict_t *mine, edict_t *hall) {
    edict_t *worker = alloc_test_unit(MAKEFOURCC('h','p','e','a'), x, y);
    worker->movetype = MOVETYPE_STEP;
    worker->stand = unit_stand; worker->die = unit_die;
    worker->collision = 16.0f; /* hpea's collision in 1.29.2's UnitBalance.slk */
    worker->health.value = worker->health.max_value = 220.0f;
    worker->unitinfo.MoveSpeed = 190.0f;
    unit_stand(worker);
    S_SetCarriedResource(worker, RETURN_RESOURCE_GOLD, 10);
    worker->s.renderfx |= RF_HAS_GOLD;
    worker->orders->resource_goal = mine;
    gi.LinkEntity(worker);
    T_ASSERT(harvest_gold_return_to(worker, hall));
    return worker;
}

/* The two places the stalled Peasants walked in place: in the 64-unit lane between the Farms and in the corner
 * under the fourth Farm. Both reach the hall round its east side and hand the gold in. */
TEST(wc3_return_walled_hall, miners_south_of_a_farm_row_reach_the_hall_round_it) {
    edict_t *hall, *mine, *miners[2];
    pathTex_t *tex = rwh_hall_pathtex();
    uint32_t delivered = 0;

    reset_entities();
    setup_test_world();
    rwh_pathmap();
    mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), -4160, -6080);
    hall = alloc_test_unit(MAKEFOURCC('h','t','o','w'), -3520, -5632);
    hall->pathtex = tex; hall->collision = 64.0f; hall->s.model = 1;
    hall->data.UnitAbilities = &rwh_hall_abilities;
    hall->health.value = hall->health.max_value = 1500.0f;
    gi.LinkEntity(hall);
    miners[0] = rwh_miner(-3570, -6010, mine, hall);
    miners[1] = rwh_miner(-3330, -6000, mine, hall);
    hall->s.player = miners[0]->s.player;

    for (int frame = 0; frame < RWH_FRAMES && delivered != 3; frame++) {
        CM_ProcessPathJobs(65536);
        FOR_LOOP(i, 2) {
            if (miners[i]->harvest && miners[i]->harvest->gold) miners[i]->currentmove->think(miners[i]);
            else delivered |= 1u << i;
        }
    }
    T_EQ(delivered, 3);
    FOR_LOOP(i, 2) T_EQ(miners[i]->harvest ? miners[i]->harvest->gold : 0, 0);
    hall->pathtex = NULL;
    gi.MemFree(tex);
    reset_entities();
}

/* The inner-ring cell a worker is sent to is one its walkable region reaches: outside the row a cell on an open
 * face, inside the pocket by the hall the pocket's own cell, which is nearer. Since a 16-unit Peasant stands on 2x2
 * cells, as in 1.29.2 (#403), the two-cell lane lets it into the pocket; a 32-unit mover needs 3x3 and stays out. */
TEST(wc3_return_walled_hall, inner_approach_point_is_in_the_workers_region) {
    vec2_t const outside = { -3570, -6010 }, pocket = { -3470, -5900 };
    float const coll = 32.0f; /* the smallest collision whose 3x3 cells the lane is too narrow for */
    float const band = coll + 32.0f * 1.41421356f; /* gold_walk_to_footprint's band for this worker */
    pathTex_t *tex = rwh_hall_pathtex();
    edict_t *hall;
    vec2_t at, reached;

    reset_entities();
    setup_test_world();
    rwh_pathmap();
    hall = alloc_test_unit(MAKEFOURCC('h','t','o','w'), -3520, -5632);
    hall->pathtex = tex;
    T_ASSERT(CM_FindInnerApproachPointToFootprintForRadius(hall, &outside, band, coll, &at));
    T_ASSERT(CM_ClosestReachablePointForRadius(&outside, &at, coll, &reached));
    T_FEQ(Vector2_distance(&at, &reached), 0.0f, 0.01f);
    T_ASSERT(at.y > -5824.0f); /* beside the hall, not below its south face where the pocket is */
    T_ASSERT(CM_FindInnerApproachPointToFootprintForRadius(hall, &pocket, band, coll, &at));
    T_ASSERT(at.y < -5824.0f && at.x > -3584.0f && at.x < -3392.0f); /* the pocket, under the south face */
    hall->pathtex = NULL;
    gi.MemFree(tex);
    reset_entities();
}

#endif

#ifdef BZ_TESTS
/*
 * A Peasant ordered to gather enters the Gold Mine from whichever side it comes. A worker that reached the mine's
 * side stopped one pathing cell short of it, 36 to 41 units from its footprint where entry needed 35 (its collision
 * and one step), and walked up and down that cell for good: on (2)Booty Bay one of the five Peasants of the west base
 * never mined, and the same held on one start of (4)Adrenaline, (4)Dragon Mountain, (6)Drywater Gulch, (6)Gnoll Wood
 * and TFT's (4)Deathrose.
 */
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);
void unit_stand(edict_t *self);
void unit_die(edict_t *self, edict_t *attacker);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void CM_SetupTestPathmap(uint32_t width, uint32_t height, uint8_t const *cells);
void CM_SetupTestWorldBounds(box2_t const *bounds);

#define GMS_CELLS 64 // pathing cells per side of the test map, 2048 world units
#define GMS_MINE 320.0f // world x and y of the mine centre, on a cell corner as on Booty Bay (-7936,2432)

static char const gms_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\n"
    "C;Y1;X2;K\"code\"\n"
    "C;Y1;X3;K\"Data11\"\n"
    "C;Y1;X4;K\"Data12\"\n"
    "C;Y1;X5;K\"Data13\"\n"
    "C;Y2;X1;K\"Agld\"\n"
    "C;Y2;X2;K\"Agld\"\n"
    "C;Y2;X3;K12500\n"
    "C;Y2;X4;K1\n"
    "C;Y2;X5;K1\n"
    "E\n";

static uint8_t gms_pathmap[GMS_CELLS * GMS_CELLS];

/* The 16x16Goldmine.tga footprint: its middle 8x8 texels (256 units) are no-walk. */
static pathTex_t *gms_pathtex(void) {
    pathTex_t *tex = gi.MemAlloc(sizeof(*tex) + 16 * 16 * sizeof(color32_t));
    tex->width = tex->height = 16;
    FOR_LOOP(i, 16 * 16)
        tex->map[i] = (color32_t){ 0, 0, 0, 255 };
    for (int y = 4; y < 12; y++)
        for (int x = 4; x < 12; x++)
            tex->map[x + y * 16].b = 255;
    return tex;
}

static bool gms_corridor; /* the cliffs round the west mine of (2)Booty Bay, as the game's pathing has them */
static bool gms_room; /* a closed room east of the mine whose west wall stands on the mine's inner ring */

/* The mine's 8x8 no-walk cells at 38..45; with gms_corridor Booty Bay's pocket: blocked from 4 cells east of the
 * mine's lower half and 6 cells east of its upper half, from 4 cells east of the four rows above it, and everything
 * from 4 rows above the mine up. */
static void gms_world(void) {
    memset(gms_pathmap, 0, sizeof(gms_pathmap));
    for (int y = 38; y < 46; y++)
        for (int x = 38; x < 46; x++)
            gms_pathmap[x + y * GMS_CELLS] = 0x02;
    for (int y = 38; gms_corridor && y < GMS_CELLS; y++)
        for (int x = y >= 50 ? 0 : y >= 42 && y < 46 ? 52 : 50; x < GMS_CELLS; x++)
            gms_pathmap[x + y * GMS_CELLS] = 0x02;
    for (int y = 38; gms_room && y < 46; y++)
        for (int x = 47; x < 54; x++)
            if (x == 47 || x == 53 || y == 38 || y == 45)
                gms_pathmap[x + y * GMS_CELLS] = 0x02;
    CM_SetupTestPathmap(GMS_CELLS, GMS_CELLS, gms_pathmap);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-1024.0f, -1024.0f}, .max = {1024.0f, 1024.0f}));
}

/* Runs one worker from (dx,dy) off the mine centre; returns whether it entered within ten seconds. */
static bool gms_worker_enters(float dx, float dy) {
    static UnitAbilities_t const harvest = { .abilList = "Ahar" }, mine_abil = { .abilList = "Agld" };
    pathTex_t *tex = gms_pathtex();
    edict_t *worker, *mine;
    bool entered = false;

    reset_entities(); setup_test_world();
    gms_world();
    mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), GMS_MINE, GMS_MINE);
    mine->data.UnitAbilities = &mine_abil, mine->resources = 100, mine->health.value = mine->health.max_value = 1000;
    mine->collision = 128.0f, mine->s.model = 1, mine->movetype = MOVETYPE_NONE, mine->pathtex = tex;
    gi.LinkEntity(mine);
    worker = alloc_test_unit(MAKEFOURCC('h','p','e','a'), GMS_MINE + dx, GMS_MINE + dy);
    worker->data.UnitAbilities = &harvest, worker->movetype = MOVETYPE_STEP, worker->collision = 16.0f;
    worker->stand = unit_stand, worker->die = unit_die, worker->unitinfo.MoveSpeed = 190.0f;
    worker->health.value = worker->health.max_value = 220.0f;
    gi.LinkEntity(worker);
    unit_stand(worker);
    T_ASSERT(CM_PointIsPathableForRadius(&worker->s.origin2, worker->collision));
    /* the other workers of the base already had the mine's route built */
    for (int i = 0; i < 64 && !CM_RequestHeatmapForMoverFlags(worker, mine, 16.0f, M_UnitStaticPathingFlags(worker)); i++)
        CM_ProcessPathJobs(65536);
    harvest_gold_start(worker, mine);
    FOR_LOOP(frame, 100) {
        worker->currentmove->think(worker);
        CM_ProcessPathJobs(65536);
        if ((entered = worker->s.renderfx & RF_HIDDEN))
            break;
    }
    gi.MemFree(tex);
    return entered;
}

TEST(wc3_gold_mine_sides, a_worker_beside_the_mine_enters_from_every_side) {
    slkTestData_t *rows = parse_slk_string(gms_slk), *old = G_SetSLKRows("AbilityData", rows);
    /* Booty Bay's Peasant 3121 stopped at (165,-32) from the mine centre, 36.7 units from its footprint. */
    T_ASSERT(gms_worker_enters(165.0f, -32.0f));
    T_ASSERT(gms_worker_enters(-165.0f, -32.0f));
    T_ASSERT(gms_worker_enters(32.0f, 165.0f));
    T_ASSERT(gms_worker_enters(32.0f, -165.0f));
    /* farther out, round a corner */
    T_ASSERT(gms_worker_enters(400.0f, -400.0f));
    T_ASSERT(gms_worker_enters(52.0f, -640.0f));
    gms_corridor = true;
    /* Booty Bay's stall: the Peasant beside the route's last cell, at (-7771.5,2381) by the mine at (-7936,2432) */
    T_ASSERT(gms_worker_enters(164.5f, -51.0f));
    for (int a = 0; a < 360; a += 15)
        for (int r = 300; r <= 700; r += 200) {
            vec2_t const d = { r * cosf(DEG2RAD(a)), r * sinf(DEG2RAD(a)) };
            gms_world();
            if (CM_PointIsPathableForRadius(&MAKE(vec2_t, GMS_MINE + d.x, GMS_MINE + d.y), 16.0f))
                T_ASSERT(gms_worker_enters(d.x, d.y));
        }
    gms_corridor = false;
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* Entry at the ring is no way through static pathing: a worker shut in a room beside the mine, 144 units from its
 * footprint behind a wall on the ring, keeps its order and stays out. */
TEST(wc3_gold_mine_sides, a_walled_in_worker_beside_the_mine_stays_out) {
    slkTestData_t *rows = parse_slk_string(gms_slk), *old = G_SetSLKRows("AbilityData", rows);
    gms_room = true;
    T_ASSERT(!gms_worker_enters(272.0f, 0.0f));
    gms_room = false;
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* The (2)Booty Bay sweep: five Peasants 500 units out from the Town Hall at 0, 72, 144, 216 and 288 degrees, all
 * ordered to the one-worker mine, through the real frame loop. Each must get in at least once. */
TEST(wc3_gold_mine_sides, five_workers_from_booty_bays_west_start_all_mine) {
    static UnitAbilities_t const harvest = { .abilList = "Ahar" }, mine_abil = { .abilList = "Agld" };
    slkTestData_t *rows = parse_slk_string(gms_slk), *old = G_SetSLKRows("AbilityData", rows);
    pathTex_t *tex = gms_pathtex();
    edict_t *mine, *w[5];
    bool in[5] = { 0 };

    reset_entities(); setup_test_world();
    gms_corridor = true, gms_world(), gms_corridor = false;
    mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), GMS_MINE, GMS_MINE);
    mine->data.UnitAbilities = &mine_abil, mine->resources = 1000, mine->health.value = mine->health.max_value = 1000;
    mine->collision = 128.0f, mine->s.model = 1, mine->movetype = MOVETYPE_NONE, mine->pathtex = tex;
    gi.LinkEntity(mine);
    FOR_LOOP(i, 5) {
        float const a = DEG2RAD(i * 72.0f);
        w[i] = alloc_test_unit(MAKEFOURCC('h','p','e','a'), GMS_MINE - 448 + 500 * cosf(a), GMS_MINE - 640 + 500 * sinf(a));
        w[i]->data.UnitAbilities = &harvest, w[i]->movetype = MOVETYPE_STEP, w[i]->collision = 16.0f;
        w[i]->stand = unit_stand, w[i]->die = unit_die, w[i]->think = monster_think, w[i]->unitinfo.MoveSpeed = 190.0f;
        w[i]->health.value = w[i]->health.max_value = 220.0f, w[i]->s.player = 0;
        gi.LinkEntity(w[i]);
        unit_stand(w[i]);
    }
    FOR_LOOP(i, 5)
        harvest_gold_start(w[i], mine);
    FOR_LOOP(frame, 600) {
        level.time += FRAMETIME;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
        FOR_LOOP(i, 5)
            in[i] |= (w[i]->s.renderfx & RF_HIDDEN) != 0;
    }
    FOR_LOOP(i, 5)
        T_ASSERT(in[i]);
    gi.MemFree(tex);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif

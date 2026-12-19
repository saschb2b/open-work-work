#ifdef BZ_TESTS
#include "t_utils.h"

/* The ground 1.29.2 measures a flyer's height from, read off rows of vultures over the map of
 * tools/parity/probes/flyer-ground-map.py (#3118). Heights in shares of the 256 units that the map's bumps rise, the pool
 * half as much; vertices counted from the map's corner, as there. */
#define FG_RISE 256.0f
#define FG_SIZE 33
static war3mapVertex_t fg_vertices[FG_SIZE * FG_SIZE];
static war3map_t fg_map = { .width = FG_SIZE, .height = FG_SIZE, .center = { -2048, -2048 }, .vertices = fg_vertices };
static war3map_t *fg_saved;
static float fg_saved_water;

static war3mapVertex_t *FG_Vertex(int x, int y) { return fg_vertices + y * FG_SIZE + x; }

static void FG_Raise(int x, int y) { FG_Vertex(x, y)->accurate_height += (uint16_t)(FG_RISE * 4); }

static vec2_t FG_At(float x, float y) { return (vec2_t){ fg_map.center.x + x * TILE_SIZE, fg_map.center.y + y * TILE_SIZE }; }

static float FG_Share(float x, float y) {
    vec2_t const at = FG_At(x, y);
    return CM_W3FlyerHeight(&at) / FG_RISE;
}

/* Flat dry ground whose vertices keep a water level above it, as most maps' do. */
static void FG_Begin(void) {
    fg_saved = world.map, fg_saved_water = CM_W3WaterHeight();
    CM_W3SetWaterHeight(0);
    FOR_LOOP(i, FG_SIZE * FG_SIZE)
        fg_vertices[i] = (war3mapVertex_t){ .accurate_height = 0x2000, .level = 2, .waterlevel = 0x2000 + (uint16_t)(FG_RISE / 2 * 4) };
    world.map = &fg_map;
}

static void FG_End(void) {
    CM_W3SetWaterHeight(fg_saved_water);
    world.map = fg_saved;
}

TEST(wc3_flyer_ground, a_hill_lifts_flyers_by_a_coarse_grid) {
    static float const even[] = { 1, 1, 0.5f, 0, 0 }, odd[] = { 1, 0.75f, 0.5f, 0.25f, 0 };
    setup_test_world();
    FG_Begin();
    FG_Raise(8, 8);
    FG_Raise(21, 21);
    FOR_LOOP(i, 5) FOR_LOOP(j, 5) {
        T_FEQ(FG_Share(8 + (int)i, 8 + (int)j), even[i] * even[j], 0.001f);
        T_FEQ(FG_Share(8 - (int)i, 8 - (int)j), even[i] * even[j], 0.001f);
        T_FEQ(FG_Share(21 + (int)i, 21 - (int)j), odd[i] * odd[j], 0.001f);
    }
    T_FEQ(FG_Share(9.5f, 8), 0.75f, 0.001f); /* half a cell between two points of the grid */
    FG_End();
}

/* A pool from one vertex to another: at an even edge the next grid point sees it whole, at an odd one half of it. */
TEST(wc3_flyer_ground, water_lifts_flyers_like_ground_and_a_dry_level_does_not) {
    setup_test_world();
    FG_Begin();
    T_FEQ(FG_Share(8, 8), 0, 0.001f);
    for (int y = 2; y <= 14; y++) for (int x = 8; x <= 16; x++) FG_Vertex(x, y)->water = 1;
    for (int y = 18; y <= 30; y++) for (int x = 9; x <= 17; x++) FG_Vertex(x, y)->water = 1;
    struct { float x, even, odd; } const row[] = { { 5, 0, 0 }, { 6, 0.25f, 0.125f }, { 7, 0.5f, 0.25f }, { 8, 0.5f, 0.375f },
        { 9, 0.5f, 0.5f }, { 16, 0.5f, 0.5f }, { 17, 0.5f, 0.5f }, { 18, 0.25f, 0.375f } };
    FOR_LOOP(i, sizeof(row) / sizeof(*row)) {
        T_FEQ(FG_Share(row[i].x, 8), row[i].even, 0.001f);
        T_FEQ(FG_Share(row[i].x, 24), row[i].odd, 0.001f);
    }
    FG_End();
}

/* Beside a hill and half a cell off a shore: who clears the hill, who stands on the water and who on the ground. */
TEST(wc3_flyer_ground, only_flyers_clear_the_hills_near_them) {
    static UnitData_t row;
    static UnitUI_t ui;
    struct { cstring_t movetp; float ring, fly, hill, dry, shore; } const cases[] = {
        { "fly", 230, 240, 256, 128, 128 }, { "hover", 0, 50, 0, 0, 128 }, { "foot", 0, 240, 0, 0, 0 },
    };
    reset_entities();
    setup_test_world();
    FG_Begin();
    FG_Raise(8, 8);
    for (int y = 18; y <= 30; y++) for (int x = 8; x <= 16; x++) FG_Vertex(x, y)->water = 1;
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','g','r','y'), 0, 0);
    row = *unit->data.UnitData;
    unit->data.UnitData = &row, unit->data.UnitUI = &ui;
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        row.moveTypeName = cases[i].movetp, ui.selectionCircleHeight = cases[i].ring;
        unit->unitinfo.FlyHeight = cases[i].fly;
        vec2_t const at[] = { FG_At(9, 8), FG_At(7.4f, 24), FG_At(7.6f, 24) };
        float const ground[] = { cases[i].hill, cases[i].dry, cases[i].shore };
        FOR_LOOP(j, 3) {
            unit->s.origin2 = at[j];
            M_CheckGround(unit);
            T_FEQ(unit->s.origin.z, ground[j] + cases[i].fly, 0.01f);
            T_FEQ(unit->s.ground_offset, cases[i].fly, 0.01f);
        }
        entityState_t seen = unit->s;
        globals.CustomizeEntity(0, unit, &seen);
        T_EQ(!!(seen.flags & EF_RING_ALOFT), cases[i].ring > 0);
    }
    FG_End();
    reset_entities();
}
#endif

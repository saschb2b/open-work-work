#ifdef BZ_TESTS
/*
 * t_blight_ground.c — which terrain corners show Blight and which turn to dirt for good (#3092), as 1.29.2 does it
 * (docs/games/warcraft-3/blight.md): a corner shows it while all four tiles round it count, unless it is under water, at
 * a cliff or on ground that cannot be built on. With the next update it becomes the map's ground tile with the lowest
 * blightPri, and corners round it do by UI\MiscData.txt's Dirt Chance Table. Clearing the Blight leaves the dirt.
 * The corners painted showed it here, and the ground kept its old tile.
 */
#include "t_utils.h"

slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);

#define BGD_SIDE 17 // corners along a side of the test map: 16 tiles of 128, as the test world's bounds
#define BGD_MID 8 // corner; the middle one, at world 0, 0
#define BGD_ROWS 11 // corner rows of a picture, 6 down to -4
#define BGD_COLS 15 // corner columns of a picture, -7 to 7
#define BGD_GRASS MAKEFOURCC('L','g','r','s')
#define BGD_DIRT MAKEFOURCC('L','d','r','o')

/* Four of Lost Temple's ground tiles, with their rows of TerrainArt\Terrain.slk. */
static char const bgd_terrain[] =
    "ID;PWXL;N;E\nB;X3;Y5;D0\n"
    "C;X1;Y1;K\"tileID\"\nC;X2;K\"blightPri\"\nC;X3;K\"buildable\"\n"
    "C;X1;Y2;K\"Lgrs\"\nC;X2;K4\nC;X3;K1\n"
    "C;X1;Y3;K\"Ldrt\"\nC;X2;K2\nC;X3;K1\n"
    "C;X1;Y4;K\"Ldro\"\nC;X2;K1\nC;X3;K1\n"
    "C;X1;Y5;K\"Lrok\"\nC;X2;K6\nC;X3;K0\n"
    "E\n";
static char const bgd_misc[] = "[Blight]\nDCT_s1=5\nDCT_s2=10\nDCT_sd=15\nDCT_d1=5\nDCT_d2=20\n";
static uint32_t bgd_tiles[] = { BGD_GRASS, BGD_DIRT, MAKEFOURCC('L','d','r','t'), MAKEFOURCC('L','r','o','k') };
static war3mapVertex_t bgd_corners[BGD_SIDE * BGD_SIDE];
static war3map_t bgd_map = { .width = BGD_SIDE, .height = BGD_SIDE, .center = { -1024.0f, -1024.0f },
                             .vertices = bgd_corners, .grounds = bgd_tiles, .num_grounds = 4 };

typedef struct {
    war3map_t *map;
    slkTestData_t *rows, *old;
    stbIniCache_t misc;
    float water;
} bgdWorld_t;

/* A flat map all of grass in the test world, at a moment that is not the game's first. */
static bgdWorld_t bgd_begin(void) {
    bgdWorld_t w = { .rows = parse_slk_string(bgd_terrain) };
    reset_entities();
    setup_test_world();
    w.old = G_SetSLKRows("TerrainData", w.rows);
    w.misc = game.config.misc, game.config.misc = (stbIniCache_t){ 0 };
    T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.misc, bgd_misc));
    FOR_LOOP(i, BGD_SIDE * BGD_SIDE)
        bgd_corners[i] = (war3mapVertex_t){ .groundVariation = i % 18, .accurate_height = 0x2000, .level = 2 };
    w.map = world.map, world.map = &bgd_map;
    w.water = CM_W3WaterHeight(), CM_W3SetWaterHeight(-0.7f);
    level.time = 1000;
    G_SeedRandom(7);
    return w;
}

static void bgd_end(bgdWorld_t *w) {
    world.map = w->map;
    CM_W3SetWaterHeight(w->water);
    Stb_IniCacheFree(&game.config.misc), game.config.misc = w->misc;
    G_SetSLKRows("TerrainData", w->old);
    free_slk_rows(w->rows);
    reset_entities();
}

/* Corners are counted from the middle of the map, at world 0, 0. */
static vec2_t bgd_at(int32_t i, int32_t j) { return MAKE(vec2_t, (float)i * 128.0f, (float)j * 128.0f); }

static war3mapVertex_t *bgd_corner(int32_t i, int32_t j) { return &bgd_corners[(j + BGD_MID) * BGD_SIDE + i + BGD_MID]; }

static bool bgd_dirt(int32_t i, int32_t j) { return G_GroundTypeAtPoint(&MAKE(vec2_t, i * 128.0f, j * 128.0f)) == BGD_DIRT; }

/* Whether corner i, j shows Blight: the bit of its own cell that the clients get. */
static bool bgd_shown(int32_t i, int32_t j) {
    return level.blight.cells[(uint32_t)((j + BGD_MID) * 4) * level.blight.width + (uint32_t)(i + BGD_MID) * 4] & 1;
}

static uint32_t bgd_count(void) {
    uint32_t n = 0;
    for (int32_t j = -BGD_MID; j < BGD_MID; j++)
        for (int32_t i = -BGD_MID; i < BGD_MID; i++) n += bgd_dirt(i, j);
    return n;
}

/* One corner alone, as SetBlight with a radius under 192 lays it. */
static void bgd_lone(int32_t i, int32_t j, bool add) {
    vec2_t at = bgd_at(i, j);
    G_SetBlightRadius(&at, 0.0f, add);
}

/* SetBlightPoint, whose rounding moves a point west or south of world 0 one corner up (#932): asked 72 short there. */
static void bgd_point(int32_t i, int32_t j, bool add) {
    G_SetBlightPoint(&MAKE(vec2_t, i * 128.0f - (i < 0 ? 72.0f : 0.0f), j * 128.0f - (j < 0 ? 72.0f : 0.0f)), add);
}

static void bgd_circle(float radius, bool add) { G_SetBlightRadius(&MAKE(vec2_t, 0.0f, 0.0f), radius, add); }

static void bgd_rect(float x0, float y0, float x1, float y1, bool add) {
    G_SetBlightRect(&MAKE(box2_t, .min = { x0 * 128.0f, y0 * 128.0f }, .max = { x1 * 128.0f, y1 * 128.0f }), add);
}

/* The corners that show Blight against a picture of 1.29.2, its north row first. */
static void bgd_expect(cstring_t what, cstring_t const rows[BGD_ROWS]) {
    FOR_LOOP(r, BGD_ROWS) {
        char got[BGD_COLS + 1] = { 0 };
        FOR_LOOP(c, BGD_COLS) got[c] = bgd_shown((int32_t)c - 7, 6 - (int32_t)r) ? '#' : '.';
        if (strcmp(got, rows[r])) printf("  %s row %d: %s, 1.29.2 %s\n", what, 6 - (int)r, got, rows[r]);
        T_STREQ(got, rows[r]);
    }
}

/* SetBlightPoint reads blighted in four tiles and shows it on four corners, so two points a free corner apart show one
 * black block and eight round a free one leave no hole. */
TEST(wc3_blight_ground, a_point_shows_on_four_corners) {
    static cstring_t const rows[BGD_ROWS] = {
        "...............", "..........####.", "#..####...####.", "#..####...####.", "..........####.",
        "...............", "...##..........", "..###...#####..", "..##....#####..", "...............",
        "...............",
    };
    bgdWorld_t w = bgd_begin();
    bgd_point(-8, 3, true), bgd_point(-4, 3, true), bgd_point(-2, 3, true);
    FOR_LOOP(k, 9)
        if (k != 4) bgd_point(3 + (int32_t)(k % 3), 2 + (int32_t)(k / 3), true);
    bgd_point(-5, -2, true), bgd_point(-4, -1, true), bgd_point(1, -2, true), bgd_point(4, -2, true);
    bgd_expect("points", rows);
    bgd_end(&w);
}

/* A hole hides every corner that touches it: 4 by 4 of them for one point, and all but the northernmost row, which
 * clearing a circle leaves alone (#2726), for a smaller circle cleared in a larger one. */
TEST(wc3_blight_ground, a_hole_hides_the_corners_beside_it) {
    static cstring_t const points[BGD_ROWS] = {
        "...............", ".....#####.....", "....#######....", "...#########...", "..####.........",
        "..####.........", "..####.........", "..####.........", "..###########..", "...#########...",
        "....#######....",
    }, circle[BGD_ROWS] = {
        "...............", ".....#####.....", "....#######....", "...###...###...", "..###.....###..",
        "..##.......##..", "..##.......##..", "..##.......##..", "..###.....###..", "...###...###...",
        "....#######....",
    }, wide[BGD_ROWS] = {
        "...............", ".....#####.....", "...............", "...............", "...............",
        "...............", "...............", "...............", "...............", "...............",
        "...............",
    };
    bgdWorld_t w = bgd_begin();
    bgd_circle(700.0f, true), bgd_point(0, 0, false), bgd_point(4, 0, false);
    bgd_expect("two holes", points);
    bgd_circle(700.0f, true), bgd_circle(300.0f, false);
    bgd_expect("300 cleared", circle);
    bgd_circle(2000.0f, false), bgd_circle(700.0f, true), bgd_circle(450.0f, false);
    bgd_expect("450 cleared", wide);
    /* The whole circle cleared leaves nothing: its northernmost row stayed black here. */
    bgd_circle(2000.0f, false), bgd_circle(500.0f, true), bgd_circle(500.0f, false);
    FOR_LOOP(k, BGD_ROWS * BGD_COLS) T_ASSERT(!bgd_shown((int32_t)(k % BGD_COLS) - 7, 6 - (int32_t)(k / BGD_COLS)));
    bgd_end(&w);
}

/* A rectangle shows from the corner after its western and southern one to its eastern and northern. */
TEST(wc3_blight_ground, a_rectangle_shows_past_its_first_corner) {
    static cstring_t const laid[BGD_ROWS] = {
        "...............", "...............", ".###...........", ".###.....#.....", "...............",
        "...............", "..........####.", "..###.....####.", "..###.....####.", "...............",
        "...............",
    }, cleared[BGD_ROWS] = {
        "...............", ".....#####.....", "....#######....", "...##......#...", "..###......##..",
        "..###......##..", "..###......##..", "..###......##..", "..###......##..", "...#########...",
        "....#######....",
    };
    bgdWorld_t w = bgd_begin();
    bgd_rect(-7.0f, 2.0f, -4.0f, 4.0f, true), bgd_rect(1.0f, 2.0f, 2.0f, 3.0f, true), bgd_rect(5.0f, 3.0f, 5.1f, 3.1f, true);
    bgd_rect(-5.7f, -2.7f, -2.7f, -0.7f, true), bgd_rect(2.0f, -3.0f, 6.0f, 0.0f, true);
    bgd_expect("rectangles", laid);
    bgd_circle(2000.0f, false), bgd_circle(700.0f, true), bgd_rect(-2.0f, -2.0f, 2.0f, 2.0f, false);
    bgd_expect("rectangle cleared", cleared);
    bgd_end(&w);
}

/* The tiles a rectangle reads blighted in, or clear, as blight-rect.j measured them: those between the corners nearest
 * its sides, halves away from zero. This took every tile round a corner inside it. */
TEST(wc3_blight_ground, a_rectangle_turns_the_tiles_between_its_corners) {
    static struct {
        float x0, y0, x1, y1;
        int32_t west, south, east, north; /* tiles, none at east < west or north < south */
    } const rects[] = {
        { -256, -256, 256, 256, -2, -2, 1, 1 },
        { -320, -320, 320, 320, -3, -3, 2, 2 },
        { -319, -319, 319, 319, -2, -2, 1, 1 },
        { -192, -192, -64, -64, -2, -2, -2, -2 },
        { 10, 10, 50, 50, 0, 0, -1, -1 },
        { 10, 10, 100, 100, 0, 0, 0, 0 },
        { -100, -100, -10, -10, -1, -1, -1, -1 },
        { 64, 64, 192, 192, 1, 1, 1, 1 },
        { -64, -64, 64, 64, -1, -1, 0, 0 },
        { -400, 100, 300, 500, -3, 1, 1, 3 },
        { 0, 0, 256, 0, 0, 0, 1, -1 },
    };
    bgdWorld_t w = bgd_begin();
    FOR_LOOP(k, 2 * sizeof(rects) / sizeof(*rects)) {
        __typeof__(*rects) const *r = &rects[k / 2];
        bool const add = k % 2;
        uint32_t wrong = 0;
        bgd_circle(2000.0f, !add);
        G_SetBlightRect(&MAKE(box2_t, .min = { r->x0, r->y0 }, .max = { r->x1, r->y1 }), add);
        for (int32_t j = -BGD_MID; j < BGD_MID; j++)
            for (int32_t i = -BGD_MID; i < BGD_MID; i++) {
                bool const inside = i >= r->west && i <= r->east && j >= r->south && j <= r->north;
                wrong += G_IsPointBlighted(&MAKE(vec2_t, i * 128.0f + 64.0f, j * 128.0f + 64.0f)) != (inside == add);
            }
        if (wrong) printf("  rectangle %u %s: %u tiles wrong\n", (unsigned)(k / 2), add ? "laid" : "cleared", wrong);
        T_EQ(wrong, 0);
    }
    bgd_end(&w);
}

/* 1.29.2 leaves out a corner under water, at a cliff or a ramp's side, and on ground that cannot be built on, though a
 * point there reads blighted (blight-refused.j over all of Lost Temple). They keep their ground too. Here a cliff north
 * of row 2 with a ramp up its corners 0 to 2, water over -3, -2, a bank above it at 3, -2, and rock at 0, -3. */
TEST(wc3_blight_ground, water_cliffs_and_rock_take_no_blight) {
    static cstring_t const rows[BGD_ROWS] = {
        "...............", ".....#####.....", "....#######....", "........#......", "........#......",
        "..####..#..##..", "..###########..", "..###########..", "..##.########..", "...####.####...",
        "....#######....",
    };
    static int32_t const refused[][2] = { { -3, -2 }, { 0, -3 }, { -4, 2 }, { -1, 1 }, { 0, 2 }, { 2, 3 }, { 3, 1 } };
    bgdWorld_t w = bgd_begin();
    for (int32_t i = -BGD_MID; i <= BGD_MID; i++)
        for (int32_t j = 3; j <= BGD_MID; j++) bgd_corner(i, j)->level = 3;
    FOR_LOOP(k, 9) bgd_corner((int32_t)(k % 3), 1 + (int32_t)(k / 3))->ramp = 1;
    bgd_corner(-3, -2)->water = bgd_corner(3, -2)->water = 1;
    bgd_corner(-3, -2)->waterlevel = bgd_corner(3, -2)->waterlevel = 0x2000 + 4 * 200;
    bgd_corner(3, -2)->accurate_height = 0x2000 + 4 * 300;
    bgd_corner(0, -3)->ground = 3;
    FOR_LOOP(round, 4) {
        bgd_circle(700.0f, true), level.time += 20;
        bgd_expect("refused", rows);
        FOR_LOOP(k, sizeof(refused) / sizeof(*refused)) {
            vec2_t const at = bgd_at(refused[k][0], refused[k][1]);
            T_ASSERT(G_IsPointBlighted(&at));
            T_ASSERT(!bgd_dirt(refused[k][0], refused[k][1]));
        }
        T_ASSERT(bgd_dirt(1, 2) && bgd_dirt(3, -2));
        bgd_circle(2000.0f, false), level.time += 20;
    }
    bgd_end(&w);
}

/* The map's own Blight shows as World Editor painted it, whatever stands there, and lies on ground it turned already. A
 * corner between two of its corners shows Blight too and turns with the first update. The map's outermost corners keep
 * what the map gave them. */
TEST(wc3_blight_ground, the_maps_own_blight_stays_as_painted) {
    static int32_t const painted[][2] = { { 2, 2 }, { 4, 2 }, { -4, -4 }, { -8, 0 } };
    static uint8_t cells[64 * 64];
    bgdWorld_t w = bgd_begin();
    memset(cells, 0, sizeof(cells));
    FOR_LOOP(k, sizeof(painted) / sizeof(*painted)) FOR_LOOP(c, 16) {
        int32_t const x = (painted[k][0] + BGD_MID) * 4 - 2 + (int32_t)(c % 4);
        int32_t const y = (painted[k][1] + BGD_MID) * 4 - 2 + (int32_t)(c / 4);
        if (x >= 0 && y >= 0) cells[y * 64 + x] = WC3_PATH_BLIGHTED;
    }
    CM_SetupTestPathmap(64, 64, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { -1024.0f, -1024.0f }, .max = { 1024.0f, 1024.0f }));
    bgd_corner(-4, -4)->water = 1, bgd_corner(-4, -4)->waterlevel = 0x2000 + 4 * 200;
    G_BlightInit();
    FOR_LOOP(k, sizeof(painted) / sizeof(*painted)) T_ASSERT(bgd_shown(painted[k][0], painted[k][1]));
    T_ASSERT(bgd_shown(3, 2) && !bgd_shown(3, 3) && !bgd_shown(5, 2) && !bgd_shown(-3, -4));
    level.time += 20;
    T_ASSERT(bgd_dirt(3, 2) && !bgd_dirt(2, 2) && !bgd_dirt(4, 2) && !bgd_dirt(-4, -4));
    G_SetBlightRadius(&MAKE(vec2_t, -1024.0f, 0.0f), 300.0f, false);
    G_SetBlightRadius(&MAKE(vec2_t, -1024.0f, 640.0f), 64.0f, true);
    T_ASSERT(bgd_shown(-8, 0) && !G_IsPointBlighted(&MAKE(vec2_t, -1000.0f, 8.0f)));
    T_ASSERT(!bgd_shown(-8, 5) && G_IsPointBlighted(&MAKE(vec2_t, -1000.0f, 648.0f)));
    bgd_end(&w);
}

/* In SetBlight's own moment a script still reads the old tile, 0.02 s later the dirt. The variance stays. */
TEST(wc3_blight_ground, a_blighted_corner_is_dirt_from_the_next_moment_on) {
    bgdWorld_t w = bgd_begin();
    bgd_lone(2, -3, true);
    T_ASSERT(!bgd_dirt(2, -3));
    level.time += 20;
    T_ASSERT(bgd_dirt(2, -3));
    T_EQ(G_GroundTypeAtPoint(&MAKE(vec2_t, 2 * 128.0f + 63.0f, -3 * 128.0f - 63.0f)), BGD_DIRT); /* the nearest corner */
    T_EQ(CM_W3GroundVariationAtPoint(&MAKE(vec2_t, 256.0f, -384.0f)), ((BGD_MID - 3) * BGD_SIDE + BGD_MID + 2) % 18);
    bgd_end(&w);
}

/* The chance depends on the steps along each axis, up to two. Round 39 lone corners of Lost Temple 1.29.2 turned 5, 5,
 * 12, 13 and 15 in a hundred of the corners at a squared distance of 1, 2, 4, 5 and 8, some of them beside rock. */
TEST(wc3_blight_ground, corners_round_it_turn_by_the_dirt_chance_table) {
    static uint32_t const percent[9] = { [1] = 5, [2] = 5, [4] = 10, [5] = 15, [8] = 20 };
    static uint32_t const corners[9] = { [1] = 4, [2] = 4, [4] = 4, [5] = 8, [8] = 4 };
    uint32_t turned[9] = { 0 }, sites = 0;
    bgdWorld_t w = bgd_begin();
    FOR_LOOP(round, 40)
        for (int32_t j = -5; j <= 5; j += 5)
            for (int32_t i = -5; i <= 5; i += 5) {
                memset(level.blight.cells, 0, level.blight.width * level.blight.height);
                bgd_lone(i, j, true), level.time += 20, sites++;
                T_ASSERT(bgd_dirt(i, j));
                for (int32_t y = -BGD_MID; y < BGD_MID; y++)
                    for (int32_t x = -BGD_MID; x < BGD_MID; x++) {
                        if (!bgd_dirt(x, y)) continue;
                        T_ASSERT(abs(x - i) <= 2 && abs(y - j) <= 2);
                        if (abs(x - i) <= 2 && abs(y - j) <= 2) turned[(x - i) * (x - i) + (y - j) * (y - j)]++;
                        T_EQ(bgd_shown(x, y), x == i && y == j);
                    }
            }
    FOR_LOOP(k, 9) {
        float const want = (float)(sites * corners[k] * percent[k]) / 100.0f;
        if (k) T_ASSERT(fabsf((float)turned[k] - want) <= 4.0f * sqrtf(want)); /* four standard deviations */
    }
    bgd_end(&w);
}

/* Clearing the Blight gives nothing back, and a corner that was clear for a moment turns others when it is laid anew;
 * laying Blight on Blight, or clearing and laying it in one moment, does nothing (blight-ground.j's again and gone). */
TEST(wc3_blight_ground, the_dirt_stays_and_only_new_blight_turns_more) {
    bgdWorld_t w = bgd_begin();
    uint32_t dirt, grew = 0;
    bgd_lone(0, 0, true), level.time += 20;
    dirt = bgd_count();
    FOR_LOOP(k, 50) {
        bgd_lone(0, 0, true), level.time += 20;
        bgd_lone(0, 0, false), bgd_lone(0, 0, true), level.time += 20;
        T_EQ(bgd_count(), dirt);
    }
    bgd_lone(0, 0, false), level.time += 20;
    T_ASSERT(!G_IsPointBlighted(&MAKE(vec2_t, 0.0f, 0.0f)));
    T_EQ(bgd_count(), dirt);
    FOR_LOOP(k, 5) {
        bgd_lone(0, 0, true), level.time += 20;
        grew += bgd_count() > dirt, dirt = bgd_count();
        bgd_lone(0, 0, false), level.time += 20;
        T_EQ(bgd_count(), dirt);
    }
    T_ASSERT(grew > 0);
    /* Blight laid and cleared in one moment was never there. */
    bgd_lone(6, 6, true), bgd_lone(6, 6, false), level.time += 20;
    T_ASSERT(!bgd_dirt(6, 6));
    bgd_end(&w);
}

/* The dirt of a tile's south-west corner lies in the tile's north-east cell; a point there still asks the tile. */
TEST(wc3_blight_ground, dirt_is_no_blight) {
    bgdWorld_t w = bgd_begin();
    vec2_t const cell = { 3 * 32.0f + 16.0f, 3 * 32.0f + 16.0f };
    bgd_lone(0, 0, true);
    T_ASSERT(G_IsPointBlighted(&cell));
    level.time += 20;
    T_ASSERT(bgd_dirt(0, 0) && G_IsPointBlighted(&cell));
    bgd_lone(0, 0, false);
    T_ASSERT(!G_IsPointBlighted(&cell));
    level.time += 20;
    T_ASSERT(bgd_dirt(0, 0) && !G_IsPointBlighted(&cell));
    bgd_end(&w);
}

/* A map with one ground tile without a row in the table, as a custom tileset's, shows Blight and keeps its ground. */
TEST(wc3_blight_ground, an_unknown_tile_is_never_the_dirt) {
    bgdWorld_t w = bgd_begin();
    uint32_t tiles[] = { MAKEFOURCC('X','x','x','x'), BGD_GRASS };
    bgd_map.grounds = tiles, bgd_map.num_grounds = 1;
    bgd_lone(0, 0, true), level.time += 20;
    T_ASSERT(bgd_shown(0, 0));
    T_EQ(G_GroundTypeAtPoint(&MAKE(vec2_t, 0.0f, 0.0f)), tiles[0]);
    bgd_map.num_grounds = 2;
    T_EQ(G_GroundTypeAtPoint(&MAKE(vec2_t, 0.0f, 0.0f)), BGD_GRASS);
    bgd_map.grounds = bgd_tiles, bgd_map.num_grounds = 4;
    bgd_end(&w);
}

/* A save keeps the dirt, also of Blight laid in the very moment of the save, whose ground turns after the load, and the
 * tiles a later hole asks for the corners beside it. */
TEST(wc3_blight_ground, a_save_keeps_the_dirt) {
    cstring_t const file = Test_TempPath("wc3-save-blight-ground.bin");
    bgdWorld_t w = bgd_begin();
    uint32_t dirt;
    bgd_lone(-4, -4, true), level.time += 20;
    bgd_lone(-4, -4, false), level.time += 20;
    dirt = bgd_count();
    bgd_rect(3.0f, 3.0f, 7.0f, 7.0f, true);
    T_ASSERT(WriteGame(file));
    memset(level.blight.cells, 0, level.blight.width * level.blight.height);
    T_ASSERT(ReadGame(file));
    level.time += 20;
    T_ASSERT(bgd_dirt(-4, -4) && bgd_dirt(5, 5) && bgd_shown(5, 5) && !bgd_shown(3, 3));
    T_ASSERT(bgd_count() > dirt);
    T_ASSERT(!G_IsPointBlighted(&MAKE(vec2_t, -512.0f, -512.0f)) && G_IsPointBlighted(&MAKE(vec2_t, 640.0f, 640.0f)));
    bgd_point(5, 5, false);
    T_ASSERT(!bgd_shown(4, 4) && !bgd_shown(5, 5) && !bgd_shown(7, 7));
    bgd_end(&w);
}

static void bgd_run(uint32_t index, uint8_t value, uint32_t count, void *ctx) { memset((uint8_t *)ctx + index, value, count); }

/* The clients get the dirt with the mask: the rows it lies in go out again, though no Blight changed there. What the
 * game notes in a corner's cell for itself stays with it. */
TEST(wc3_blight_ground, the_dirt_goes_to_the_clients) {
    bgdWorld_t w = bgd_begin();
    static uint8_t mirror[64 * 64];
    uint8_t data[8192];
    terrainMaskChunk_t chunk;
    edict_t *ent = &g_edicts[0];
    uint32_t const row = (BGD_MID - 1) * 4 + 3;
    ent->client = &game.clients[0];
    game.clients[0].connected = true, game.clients[0].ps.number = 0;
    memset(mirror, 0, sizeof(mirror));
    bgd_lone(0, -1, true);
    while (G_BlightDatagramPending(ent)) T_ASSERT(G_BlightWriteDatagram(ent, data, sizeof(data)));
    T_EQ(level.blight.cells[row * level.blight.width + BGD_MID * 4 + 3], 0);
    level.time += 20;
    T_ASSERT(G_BlightDatagramPending(ent));
    T_ASSERT(level.blight.dirty_rows[row] & 1u);
    T_EQ(level.blight.cells[row * level.blight.width + BGD_MID * 4 + 3], 1);
    G_BlightMarkClientFull(ent);
    T_EQ(level.blight.width * level.blight.height, sizeof(mirror));
    while (G_BlightWriteDatagram(ent, data, sizeof(data))) {
        memcpy(&chunk, data, sizeof(chunk));
        T_EQ(MSG_DecodeRLE(data + sizeof(chunk), chunk.payload_bytes, (uint32_t)chunk.width * chunk.row_count, bgd_run,
                           mirror + chunk.first_row * chunk.width), (uint32_t)chunk.width * chunk.row_count);
    }
    FOR_LOOP(i, sizeof(mirror)) T_EQ(mirror[i], level.blight.cells[i] & 1);
    ent->client = NULL, game.clients[0].connected = false;
    bgd_end(&w);
}

/* GetTerrainType answers with the dirt, as a script sees it after its timer. */
TEST(wc3_blight_ground, a_script_reads_the_dirt) {
    bgdWorld_t w = bgd_begin();
    T_ASSERT(run_test_jass(
        "native GetTerrainType takes real x, real y returns integer\n"
        "function look takes nothing returns nothing\n"
        "  call BJassAssert(GetTerrainType(0.0, 0.0) == 'Ldro', \"the dirt a moment later\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call SetBlight(Player(0), 0.0, 0.0, 64.0, true)\n"
        "  call BJassAssert(GetTerrainType(0.0, 0.0) == 'Lgrs', \"the old tile in SetBlight's own moment\")\n"
        "endfunction\n"));
    level.time += 20;
    jass_callbyname(level.vm, "look", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    bgd_end(&w);
}
#endif

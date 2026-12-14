#ifdef BZ_TESTS
#include "t_utils.h"

/* #1189: 1.29.2's tree shadows, measured on Lost Temple with grove-pair.j and grove-grid.j. Each test translates the
 * probe by whole tiles and compares every sampled point with retail's row ('X' visible, '.' hidden). */

static pathTex_t *tts_tex;

static edict_t *tts_tree(float x, float y) {
    edict_t *tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), x, y);
    tree->s.flags |= EF_FOW_BLOCKER;
    tree->s.scale = 1;
    tree->targtype = TARG_TREE;
    tree->pathtex = tts_tex;
    tree->health.value = tree->health.max_value = 50;
    return tree;
}

static edict_t *tts_setup(float x, float y) {
    reset_entities();
    setup_test_world();
    G_FowInit();
    G_FowConnectPlayer(0);
    tts_tex = gi.MemAlloc(sizeof(*tts_tex) + 16 * sizeof(color32_t));
    tts_tex->width = tts_tex->height = 4;
    FOR_LOOP(i, 16) tts_tex->map[i] = COLOR32_WHITE;
    edict_t *scout = alloc_test_unit(MAKEFOURCC('h','p','e','a'), x, y);
    scout->s.player = 0;
    scout->health.value = scout->health.max_value = 220;
    return scout;
}

static void tts_teardown(void) {
    FOR_LOOP(i, globals.num_edicts) if (g_edicts[i].pathtex == tts_tex) g_edicts[i].pathtex = NULL;
    gi.MemFree(tts_tex);
    tts_tex = NULL;
    G_FowShutdown();
}

/* Count the points whose visibility differs from retail's rows; the top row is y0, each row steps down by step. */
static int tts_mismatches(char const *const *rows, int count, float x0, float y0, float step) {
    int bad = 0;
    FOR_LOOP(r, count) {
        for (int c = 0; rows[r][c]; c++) {
            vec2_t const p = { x0 + c * step, y0 - r * step };
            if (G_FowPointIsVisible(0, &p) != (rows[r][c] == 'X')) {
                fprintf(stderr, "tts: (%g,%g) retail %c\n", p.x, p.y, rows[r][c]);
                bad++;
            }
        }
    }
    return bad;
}

/* grove-pair.j pair E: two trees half a tile off the tile corners, so each sits inside the tile at (+256,+256) from
 * the grid origin. Retail shadows the whole quadrant behind that tile, exactly as for the unshifted pair B. */
TEST(wc3_tree_tile_sight, shifted_pair_shadows_the_quadrant_behind_its_tile) {
    static char const *const night[] = {
        "...................", "...................", "...................", "...................",
        "...................", "XXXXXX.............", "XXXXXX.............", "XXXXXX.............",
        "XXXXXX.............", "XXXXXX.............", "XXXXXX.............", "XXXXXXXX...........",
        "XXXXXXXX...........", "XXXXXXXXXXXXXX.....", "XXXXXXXXXXXXXX.....", "XXXXXXXXXXXXXX.....",
        "XXXXXXXXXXXXXX.....", "XXXXXXXXXXXXXX.....", "XXXXXXXXXXXXXX.....",
    };
    static char const *const noon[] = {
        "...................", "...................", "...................", "XXXXXX.............",
        "XXXXXX.............", "XXXXXX.............", "XXXXXX.............", "XXXXXX.............",
        "XXXXXX.............", "XXXXXX.............", "XXXXXX.............", "XXXXXXXX...........",
        "XXXXXXXX...........", "XXXXXXXXXXXXXXXX...", "XXXXXXXXXXXXXXXX...", "XXXXXXXXXXXXXXXX...",
        "XXXXXXXXXXXXXXXX...", "XXXXXXXXXXXXXXXX...", "XXXXXXXXXXXXXXXX...",
    };
    /* Lost Temple translated by (-1536,6400): the grid origin (1536,-6400) is (0,0). */
    edict_t *scout = tts_setup(64, 0);
    tts_tree(320, 320);
    tts_tree(448, 448);
    FOR_LOOP(day, 2) {
        scout->runtime.sight_radius.day = scout->runtime.sight_radius.night = day ? 800 : 600;
        G_FowUpdate();
        T_EQ(tts_mismatches(day ? noon : night, 19, -128, 1024, 64), 0);
    }
    tts_teardown();
}

/* grove-grid.j with the whole grove and the Peasant at (1728,-6400). Off-diagonal tiles need both the neighbour
 * along the major axis and the diagonal one; the gaps of the grove decide which tiles beyond stay lit. */
TEST(wc3_tree_tile_sight, grove_matches_retail_tile_for_tile) {
    static char const *const night[] = {
        "..............", ".....XXX......", "....XXXX......", "....XXXX......", "...XXXXX......",
        "..XXXXXXX.....", "..XXXXXXXXX...", "..XXXXXXXXX...", "..XXXXXXXXXX..", "...XXXXXXXX...",
        ".....XXXXX....", "......XXXX....", "..............",
    };
    static char const *const noon[] = {
        ".....XXX......", "....XXXX......", "...XXXXX......", "...XXXXX......", "..XXXXXX......",
        ".XXXXXXXX.....", ".XXXXXXXXXX...", ".XXXXXXXXXX...", ".XXXXXXXXXXX..", "..XXXXXXXXX...",
        "...XXXXXXX....", ".....XXXXX....", "......XXXX....",
    };
    /* Lost Temple translated by (-1664,6400); trees past the sampled tiles cannot shade them and are left out. */
    static vec2_t const grove[] = {
        {128,320}, {192,192}, {256,320}, {320,192}, {320,448}, {384,64}, {384,320}, {384,576}, {448,-576},
        {448,-320}, {448,192}, {448,448}, {512,-448}, {512,-192}, {512,64}, {512,320}, {512,576}, {576,-576},
        {576,-320}, {576,-64}, {576,192}, {576,448}, {576,704}, {640,-704}, {640,-448}, {640,-192}, {640,64},
        {640,320}, {704,-832}, {704,-576}, {704,-320}, {704,-64}, {704,192}, {704,448}, {768,-704}, {768,-448},
        {768,-192}, {768,64}, {832,-832}, {832,-576}, {832,-320}, {832,-64}, {832,192}, {832,832},
    };
    edict_t *scout = tts_setup(64, 0);
    FOR_LOOP(i, sizeof(grove) / sizeof(grove[0])) tts_tree(grove[i].x, grove[i].y);
    FOR_LOOP(day, 2) {
        scout->runtime.sight_radius.day = scout->runtime.sight_radius.night = day ? 800 : 600;
        G_FowUpdate();
        T_EQ(tts_mismatches(day ? noon : night, 13, -896, 768, 128), 0);
    }
    tts_teardown();
}
#endif

#ifdef BZ_TESTS

/* How far something is on foot from where a computer stands (#2139), by which GetCreepCamp and GetEnemyBase choose.
 * 1.29.2 begins at the computer's end and asks for the room of a mover two cells of 64 units wide
 * (tools/parity/probes/ai-ways.j, and ai-creep-camps-map.j on Twisted Meadows). Ours began at the other end and let the
 * way through any gap. */
#include "t_captain_fixture.h"
#include "../ai/bot_route.h"

enum {
    BWAY_SIDE = 8, // cells of 64 units a side of a drawing
    BWAY_ODD = 4, // ways to mirror a drawing
};

/* The way in half cells from S to G in a drawing of 8 by 8 cells, its first row the northern one, mirrored west to east
 * with bit 0 of `mirror` and south to north with bit 1. In lower case that end is on ground nobody walks on, as is all
 * round the drawing. */
static int32_t bway_walk(cstring_t drawing, uint32_t mirror) {
    static uint8_t cells[CAPT_CELLS * CAPT_CELLS];
    botWalk_t walk = { .limit = BOT_WALK_POPS };
    vec2_t goal = {0, 0};
    reset_entities();
    setup_test_world();
    memset(cells, CM_PATHING_UNWALKABLE, sizeof(cells));
    FOR_LOOP(i, BWAY_SIDE * BWAY_SIDE) {
        int32_t const u = i % BWAY_SIDE, v = BWAY_SIDE - 1 - i / BWAY_SIDE;
        int32_t const x = mirror & 1 ? BWAY_SIDE - 1 - u : u, y = mirror & 2 ? BWAY_SIDE - 1 - v : v;
        char const c = drawing[i];
        if (c == 'S' || c == 's') walk.from = MAKE(vec2_t, 64 * x + 32, 64 * y + 32);
        if (c == 'G' || c == 'g') goal = MAKE(vec2_t, 64 * x + 32, 64 * y + 32);
        if (c == '#' || c == 's' || c == 'g') continue;
        FOR_LOOP(j, 4) cells[(CAPT_CELLS / 2 + 2 * y + j / 2) * CAPT_CELLS + CAPT_CELLS / 2 + 2 * x + j % 2] = 0;
    }
    capt_world(cells);
    walk.to = alloc_test_unit(CAPT_FOOT, goal.x, goal.y);
    int32_t const length = G_BotWalk(&walk);
    reset_entities();
    return length;
}

TEST(wc3_bot_way, an_open_one_is_as_long_as_it_is_straight) {
    FOR_LOOP(mirror, BWAY_ODD) T_EQ(bway_walk("........"
                                              "........"
                                              ".S......"
                                              "........"
                                              "........"
                                              ".....G.."
                                              "........"
                                              "........", mirror), 10);
}

TEST(wc3_bot_way, a_gap_of_one_cell_is_none) {
    FOR_LOOP(mirror, BWAY_ODD) {
        T_EQ(bway_walk("........"
                       "..S....."
                       "........"
                       "........"
                       "####.###"
                       "........"
                       "........"
                       ".....G..", mirror), -1);
        T_ASSERT(bway_walk("........"
                           "..S....."
                           "........"
                           "........"
                           "####..##"
                           "........"
                           "........"
                           ".....G..", mirror) >= 0);
        T_EQ(bway_walk("...#...."
                       ".S.#...."
                       "...#...."
                       "...#...."
                       "........"
                       "...#...."
                       "...#..G."
                       "...#....", mirror), -1);
        T_ASSERT(bway_walk("...#...."
                           ".S.#...."
                           "...#...."
                           "...#...."
                           "........"
                           "........"
                           "...#..G."
                           "...#....", mirror) >= 0);
    }
}

/* Two rooms that share one cell. The mover has room in both and none between them, as long as it can go neither down
 * and then across nor across and then down. 1.29.2 looks less closely westward than eastward (0x8a4e00): with the
 * shared cell in the upper right of a clear square of two cells a side, the way back passes. */
TEST(wc3_bot_way, a_corner_it_cannot_turn_is_none) {
    FOR_LOOP(mirror, BWAY_ODD) {
        T_EQ(bway_walk(".S..####"
                       "....####"
                       "....####"
                       "....####"
                       "....####"
                       "........"
                       "###....."
                       "###...G.", mirror), -1);
        T_EQ(bway_walk(".G..####"
                       "....####"
                       "....####"
                       "....####"
                       "....####"
                       "........"
                       "###....."
                       "###...S.", mirror), mirror == 2 ? 16 : -1);
        T_ASSERT(bway_walk(".S..####"
                           "....####"
                           "....####"
                           "....####"
                           "....####"
                           "........"
                           "##......"
                           "###...G.", mirror) >= 0);
        T_ASSERT(bway_walk(".S..####"
                           "....####"
                           "....####"
                           "....####"
                           ".....###"
                           "........"
                           "###....."
                           "###...G.", mirror) >= 0);
        T_ASSERT(bway_walk(".G..####"
                           "....####"
                           "....####"
                           "....####"
                           ".....###"
                           "........"
                           "###....."
                           "###...S.", mirror) >= 0);
    }
}

/* What lies under either end bars nobody, and the way is still one on foot. Round that end it does: a flyer over trees
 * is not reached. Ours took a unit on such ground to be as far as the crow flies. */
TEST(wc3_bot_way, the_ground_under_both_ends_is_no_bar) {
    cstring_t const open = "........"
                           ".S......"
                           "........"
                           "........"
                           "........"
                           "........"
                           ".....G.."
                           "........";
    FOR_LOOP(mirror, BWAY_ODD) {
        T_EQ(bway_walk("........"
                       ".s......"
                       "........"
                       "........"
                       "........"
                       "........"
                       ".....g.."
                       "........", mirror), bway_walk(open, mirror));
        T_EQ(bway_walk("...#...."
                       ".s.#...."
                       "...#...."
                       "...#...."
                       "...#...."
                       "...#...."
                       "...#...."
                       "...#.G..", mirror), -1);
        T_EQ(bway_walk(".S......"
                       "........"
                       "..#####."
                       "..#####."
                       "..##g##."
                       "..#####."
                       "..#####."
                       "........", mirror), -1);
    }
}

#endif

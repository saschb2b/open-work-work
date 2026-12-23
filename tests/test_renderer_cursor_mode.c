/* The pointer over a mine and over an item (#3091): 1.29.2 shows the yellow hand over every mine, whoever owns it, and
 * keeps an aimed order's plain crosshair over both (tools/parity/probes/input-hover-label.j, input-hover-mines.txt).
 * Ours took the ring's colour over a mine and gave the crosshair a ring. The other modes: test_renderer_game.c. */
#include "test.h"
#include "games/warcraft-3/renderer/r_cursor_mode.h"

TEST(renderer_cursor_mode, every_mine_is_yellow_whoever_owns_it) {
    drawCursor_t cursor = { .hover = true, .source = true };
    T_EQ(R_ResolveCursorMode(&cursor), WC3_CURSOR_SELECT_YELLOW); /* Neutral Passive's */
    cursor.friendly = true;
    T_EQ(R_ResolveCursorMode(&cursor), WC3_CURSOR_SELECT_YELLOW); /* the own Haunted or Entangled one */
    cursor.friendly = false, cursor.hostile = true;
    T_EQ(R_ResolveCursorMode(&cursor), WC3_CURSOR_SELECT_YELLOW); /* an enemy's, Neutral Hostile's */
    cursor.source = false;
    T_EQ(R_ResolveCursorMode(&cursor), WC3_CURSOR_SELECT_RED);
}

TEST(renderer_cursor_mode, an_aimed_order_passes_over_mines_and_items) {
    drawCursor_t cursor = { .hover = true, .source = true, .friendly = true, .interaction = WC3_POINTER_TARGETING };
    T_EQ(R_ResolveCursorMode(&cursor), WC3_CURSOR_TARGET);
    cursor.scenery = true; /* Gather takes the mine */
    T_EQ(R_ResolveCursorMode(&cursor), WC3_CURSOR_TARGET_SELECT_YELLOW);
    cursor = (drawCursor_t){ .hover = true, .loose = true, .interaction = WC3_POINTER_TARGETING };
    T_EQ(R_ResolveCursorMode(&cursor), WC3_CURSOR_TARGET);
    cursor.scenery = true;
    T_EQ(R_ResolveCursorMode(&cursor), WC3_CURSOR_TARGET);
    cursor.interaction = WC3_POINTER_IDLE;
    T_EQ(R_ResolveCursorMode(&cursor), WC3_CURSOR_SELECT_YELLOW);
    cursor.loose = false, cursor.interaction = WC3_POINTER_TARGETING; /* a passive ally's unit */
    T_EQ(R_ResolveCursorMode(&cursor), WC3_CURSOR_TARGET_SELECT_YELLOW);
}

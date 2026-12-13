#ifdef BZ_TESTS
/* A folded 1.29.2 multiboard is as wide as its title: probe mb.w3m (a 4x3 board of 0.06 cells, folded at 21 s, then
 * titled "AB" and a long sentence) drew "Duel Time : 331" and "AB" in strips fitted to the text, and the long title
 * wider than the cells. Opened again the strip spans the cells. Poke War's folded "Duel Time" board showed it first;
 * ours kept the cells' width while folded. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);

static float mbf_strip;
static bool mbf_seen;

static void mbf_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type != PF_UIFRAME || !frame || frame->flags.type != FT_FRAME || !(frame->flagsvalue & UIFLAG_SIZE_TO_CONTENT) ||
        frame->buffer.size < sizeof(uiNameTag_t)) return;
    mbf_strip = ((uiNameTag_t const *)frame->buffer.data)->min_width;
    mbf_seen = true;
}

static void mbf_unicast(edict_t *ent) { (void)ent; }

/* The strip's least width as player 0's HUD writes a 4x3 board of 0.06 cells, open or folded. */
static float mbf_layout(bool folded) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    multiboard_t *board;

    setup_test_world();
    G_ClearMultiboardRegistry();
    G_SetClientConnected(&g_edicts[0], true);
    UI_ResetHud();
    UI_LoadHudCorner();
    UI_LoadHudMultiboard();
    board = G_AllocMultiboard();
    strlcpy(board->title, "AB", sizeof(board->title));
    G_MultiboardSetRowCount(board, 4);
    G_MultiboardSetColumnCount(board, 3);
    FOR_LOOP(r, 4u) FOR_LOOP(c, 3u) G_MultiboardCell(board, (int32_t)r, (int32_t)c)->width = 0.06f;
    G_SetMultiboardDisplayed(board, NULL, true);
    G_SetMultiboardMinimized(board, NULL, folded);
    G_LayOutDisplayedBoards(); /* G_RunFrame's layout pass (#485) */
    mbf_strip = -1.0f, mbf_seen = false;
    gi.Write = mbf_write, gi.unicast = mbf_unicast;
    UI_WriteMultiboard(&g_edicts[0]);
    gi.Write = old_write, gi.unicast = old_unicast;
    G_ClearMultiboardRegistry();
    T_ASSERT(mbf_seen);
    return mbf_strip;
}

TEST(wc3_multiboard_folded_title, a_folded_board_is_as_wide_as_its_title) {
    T_ASSERT(mbf_layout(false) > 0.15f); /* open: the strip spans three 0.06 cells, less the button beside it */
    T_FEQ(mbf_layout(true), 0.0f, 0.0001f); /* folded: no least width, the client fits the strip to "AB" */
}

#endif

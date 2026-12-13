#ifdef BZ_TESTS
/* #531. At 800x600 the 160 px row of mb1 spans 178 px with its gold border, 184 with the outside art. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);

static float strip, text_x, icon_x;

/* Capture both kinds of first cell, relative to MultiboardListContainer. Prefixed: the test library is one unity
 * build, where t_dialog_choices.c's capture and discard share the scope. */
static void mbi_capture(pfWriteType_t type, void const *data) {
    uiFrame_t const *f = data;
    if (type != PF_UIFRAME || !f) return;
    if (f->flags.type == FT_FRAME && (f->flagsvalue & UIFLAG_SIZE_TO_CONTENT))
        strip = ((uiNameTag_t const *)f->buffer.data)->min_width;
    if (f->flags.type == FT_STRING && f->text && !strcmp(f->text, "Free Time"))
        text_x = f->points.x[FPP_MIN].offset / (float)UI_FRAMEPOINT_SCALE;
    if (f->flags.type == FT_TEXTURE && (f->flagsvalue & UIFLAG_TEXTURE_OVERLAY))
        icon_x = f->points.x[FPP_MIN].offset / (float)UI_FRAMEPOINT_SCALE;
}

static void mbi_discard(edict_t *ent) { (void)ent; }

TEST(wc3_multiboard_insets, first_icon_and_plain_text_share_the_body_margin) {
    void (*write)(pfWriteType_t, void const *) = gi.Write;
    void (*send)(edict_t *) = gi.unicast;
    multiboard_t *board;
    struct gmultiboardcell_s *cell;
    setup_test_world();
    G_ClearMultiboardRegistry();
    G_SetClientConnected(&g_edicts[0], true);
    UI_ResetHud();
    UI_LoadHudCorner();
    UI_LoadHudMultiboard();
    board = G_AllocMultiboard();
    G_MultiboardSetRowCount(board, 2);
    G_MultiboardSetColumnCount(board, 3);
    FOR_LOOP(i, 6u) board->cells[i].show_icon = i == 3;
    cell = G_MultiboardCell(board, 0, 0);
    cell->width = 0.10f;
    strlcpy(cell->value, "Free Time", sizeof(cell->value));
    G_SetMultiboardDisplayed(board, NULL, true);
    G_LayOutDisplayedBoards();
    strip = text_x = icon_x = 0;
    gi.Write = mbi_capture, gi.unicast = mbi_discard;
    UI_WriteMultiboard(&g_edicts[0]);
    gi.Write = write, gi.unicast = send;
    G_ClearMultiboardRegistry();
    /* Fixture list starts 0.0015 inside the body. Button is 0.026 wide and overlaps the strip by 0.0061. */
    T_FEQ(text_x + 0.0015f, 0.012f, 0.0001f);
    T_FEQ(icon_x + 0.0015f, 0.012f, 0.0001f);
    T_FEQ(strip + 0.026f - 0.0061f, 0.184f, 0.0001f);
}
#endif

#ifdef BZ_TESTS
/* Where a script dialog (DialogCreate, DialogDisplay) sits on the screen. 1.29.2 centres every one 0.055 above the
 * screen's middle: probe maps with a title or none and two or five buttons all had their box centred at 235.5 of
 * 576 rows (0.3547 of 0.6 from the bottom), as did Element TD's host dialog. We centred it on the screen, 0.055 low.
 * See docs/games/warcraft-3/jass-dialogs.md#layout. */
#include "shared/test.h"
#include "../g_local.h"

void setup_test_world(void);

static uiFrame_t dc_root;
static uint32_t dc_count;
static void dc_capture(pfWriteType_t type, void const *data) {
    if (type == PF_UIWINDOWFRAME && !dc_count++) dc_root = *(uiFrame_t const *)data;
}
static void dc_unicast(edict_t *ent) { (void)ent; }
static int dc_font(cstring_t name, uint32_t size) { (void)name; (void)size; return 1; }
static int dc_image(cstring_t path) { return path && *path ? 1 : 0; }

TEST(wc3_dialog_centre, script_dialogs_centre_above_the_screen_middle) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    int (*old_font)(cstring_t, uint32_t) = game_test_media.FontIndex;
    int (*old_image)(cstring_t) = game_test_media.ImageIndex;
    cstring_t const titles[] = { "", "Choose Difficulty" };

    setup_test_world();
    game.clients[0].ps.number = 0;
    game.clients[0].connected = true;
    g_edicts[0].client = game.clients;
    gi.Write = dc_capture;
    gi.unicast = dc_unicast;
    game_test_media.FontIndex = dc_font;
    game_test_media.ImageIndex = dc_image;
    FOR_LOOP(t, 2) FOR_LOOP(rows, 2) {
        jassDialog_t *dialog = G_JassDialogCreate();
        T_NOT_NULL(dialog);
        FOR_LOOP(b, rows ? 5 : 2) T_NOT_NULL(G_JassDialogAddButton(dialog, "Button", NULL));
        snprintf(dialog->message, sizeof(dialog->message), "%s", titles[t]);
        dc_count = 0;
        UI_JassDialogShow(g_edicts, dialog);
        G_JassDialogDestroy(dialog);
        T_ASSERT(dc_count > 0);
        /* Centred on the screen's centre in x, 0.055 above it in y (the wire keeps FDF's sign: up is positive). */
        T_ASSERT(dc_root.points.x[FPP_MID].used && dc_root.points.y[FPP_MID].used);
        T_EQ(dc_root.points.x[FPP_MID].offset, 0);
        T_FEQ(dc_root.points.y[FPP_MID].offset / (float)UI_FRAMEPOINT_SCALE, 0.055f, 0.001f);
    }
    gi.Write = old_write;
    gi.unicast = old_unicast;
    game_test_media.FontIndex = old_font;
    game_test_media.ImageIndex = old_image;
    UI_ClearTemplates();
}
#endif

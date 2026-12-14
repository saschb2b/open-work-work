#ifdef BZ_TESTS
/* #537: a script dialog's box height. 1.29.2 sizes the box in whole 0.048 tiles (ScriptDialog.fdf's BackdropCornerSize)
 * around 0.03 of margin above and below its content, centres a title and its choices, and starts untitled choices
 * 0.025 below the top; rows are 0.003 apart and a title line is 0.010 above the first row. Measured with
 * tools/parity/probes/dialog-heights.j at 1024x576 (960 px per UI unit): gold border rows at x = 420. We kept the FDF's
 * 0.112 as a minimum and grew the box by the content alone, 0.004 between rows and 0.016 under the title. */
#include "shared/test.h"
#include "../g_local.h"

void setup_test_world(void);

static uiFrame_t dh_wire[64];
static uint32_t dh_count;
static void dh_capture(pfWriteType_t type, void const *data) {
    if (type == PF_UIWINDOWFRAME && dh_count < 64) dh_wire[dh_count++] = *(uiFrame_t const *)data;
}
static void dh_unicast(edict_t *ent) { (void)ent; }
static int dh_font(cstring_t name, uint32_t size) { (void)name; (void)size; return 1; }
static int dh_image(cstring_t path) { return path && *path ? 1 : 0; }

static uiFrame_t const *dh_child(FRAMETYPE type, uint32_t nth) {
    FOR_LOOP(i, dh_count) if (dh_wire[i].parent == 1 && dh_wire[i].flags.type == type && !nth--) return dh_wire + i;
    return NULL;
}

static float dh_offset(uiFrame_t const *f) { return f->points.y[FPP_MIN].offset / (float)UI_FRAMEPOINT_SCALE; }

/* Retail's inner gold heights in pixels: the box less its 0.015 border inset on each side (14.4 px). */
TEST(wc3_dialog_heights, whole_tiles_around_the_content_as_measured) {
    static float const titled[8] = { 109, 155, 201, 201, 247, 293, 339, 385 };
    static float const untitled[8] = { 63, 109, 155, 201, 247, 247, 293, 339 };
    float const rows[9] = { 0, 0.035f, 0.073f, 0.111f, 0.149f, 0.187f, 0.225f, 0.263f, 0.301f };

    FOR_LOOP(n, 8) {
        T_FEQ(G_DialogBoxHeight(0.015f + 0.010f + rows[n + 1]) * 960.0f - 28.8f, titled[n], 1.0f);
        T_FEQ(G_DialogBoxHeight(rows[n + 1]) * 960.0f - 28.8f, untitled[n], 1.0f);
    }
    T_FEQ(G_DialogBoxHeight(2 * 0.015f + 0.010f + rows[3]) * 960.0f - 28.8f, 201.0f, 1.0f); /* a |n title */
}

/* The written frames follow the rule with the fixture's own sizes (a 0.013 title, 0.031 rows), not stock literals. */
TEST(wc3_dialog_heights, titled_centred_untitled_from_the_top) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    int (*old_font)(cstring_t, uint32_t) = game_test_media.FontIndex;
    int (*old_image)(cstring_t) = game_test_media.ImageIndex;
    cstring_t const titles[] = { "", "Choose", "Line one|nLine two" };

    setup_test_world();
    game.clients[0].ps.number = 0;
    game.clients[0].connected = true;
    g_edicts[0].client = game.clients;
    gi.Write = dh_capture, gi.unicast = dh_unicast;
    game_test_media.FontIndex = dh_font, game_test_media.ImageIndex = dh_image;
    FOR_LOOP(t, 3) FOR_LOOP(n, 3) {
        jassDialog_t *dialog = G_JassDialogCreate();
        uiFrame_t const *root, *title, *first, *last;
        float line, row, block, height;
        T_NOT_NULL(dialog);
        FOR_LOOP(b, n * 2 + 1) T_NOT_NULL(G_JassDialogAddButton(dialog, "Button", NULL));
        snprintf(dialog->message, sizeof(dialog->message), "%s", titles[t]);
        dh_count = 0;
        UI_JassDialogShow(g_edicts, dialog);
        G_JassDialogDestroy(dialog);
        root = dh_wire, title = dh_child(FT_TEXT, 0);
        first = dh_child(FT_GLUETEXTBUTTON, 0), last = dh_child(FT_GLUETEXTBUTTON, n * 2);
        T_ASSERT(dh_count && (title || !t) && first && last);
        if (!dh_count || (!title && t) || !first || !last) break;
        line = title ? title->size.height : 0.0f, row = first->size.height;
        block = (n * 2 + 1) * row + n * 2 * 0.003f + (t ? t * line + 0.010f : 0.0f);
        height = G_DialogBoxHeight(block);
        T_FEQ(root->size.height, height, 0.0005f);
        T_FEQ(root->value, 0.03f, 0.0001f); /* the client grows it only for lines it measures beyond these */
        if (n) T_EQ(last->points.y[FPP_MIN].relativeTo, dh_child(FT_GLUETEXTBUTTON, n * 2 - 1)->number);
        if (n) T_FEQ(dh_offset(last), -0.003f, 0.0002f);
        if (!t) {
            T_EQ(first->points.y[FPP_MIN].relativeTo, 1u);
            T_FEQ(dh_offset(first), -0.025f, 0.0002f);
            continue;
        }
        T_FEQ(line, 0.013f, 0.0002f); /* one line: the client adds the |n line the height already counts */
        T_EQ(title->points.y[FPP_MIN].relativeTo, 1u);
        T_FEQ(dh_offset(title), -(height - block) / 2.0f, 0.0002f);
        T_EQ(first->points.y[FPP_MIN].relativeTo, title->number);
        T_FEQ(dh_offset(first), -0.010f, 0.0002f);
    }
    gi.Write = old_write, gi.unicast = old_unicast;
    game_test_media.FontIndex = old_font, game_test_media.ImageIndex = old_image;
    UI_ClearTemplates();
}
#endif

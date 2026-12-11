#ifdef BZ_TESTS
#include "shared/test.h"
#include "../g_local.h"

void setup_test_world(void);

static uiFrame_t bt_wire[64];
static uiLabel_t bt_labels[64];
static uint32_t bt_count;
static cstring_t bt_expansion;

static void bt_capture_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if ((type != PF_UIWINDOWFRAME && type != PF_UIFRAME) || bt_count >= 64) return;
    if ((frame->flags.type == FT_TEXT || frame->flags.type == FT_STRING) &&
        frame->buffer.size >= sizeof(uiLabel_t))
        memcpy(bt_labels + bt_count, frame->buffer.data, sizeof(uiLabel_t));
    bt_wire[bt_count++] = *frame;
}

static void bt_unicast(edict_t *ent) { (void)ent; }
static int bt_font(cstring_t name, uint32_t size) { (void)name; (void)size; return 1; }
static int bt_image(cstring_t path) { return path && *path ? 1 : 0; }
static cstring_t bt_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "fs_expansion") ? bt_expansion : fallback;
}

/* Retail FDF text steps one authored FrameFont size per line (as glue menu_render.c does). Previously MakeLabel
 * wrote lineheight=0 unless Font.LineHeight was set, so the client stepped 1.33x the TrueType line box (~1.62x
 * FrameFont size) and pushed two-line dialog button labels out over the top border. */
TEST(wc3_button_text, fdf_button_text_uses_authored_font_size_line_advance) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    cstring_t (*old_cvar)(cstring_t, cstring_t) = gi.CvarString;
    int (*old_font)(cstring_t, uint32_t) = game_test_media.FontIndex;
    int (*old_image)(cstring_t) = game_test_media.ImageIndex;
    stbIniCache_t old_theme = game.config.theme, theme = { 0 };
    cstring_t theme_text = "[Default]\nEscMenuBackground=DialogBackground.blp\nEscMenuBorder=DialogBorder.blp\n";

    setup_test_world();
    game.clients[0].ps.number = 0;
    game.clients[0].connected = true;
    g_edicts[0].client = game.clients;
    T_ASSERT(Stb_IniCacheLoadBuffer(&theme, theme_text));
    game.config.theme = theme;
    gi.Write = bt_capture_write;
    gi.unicast = bt_unicast;
    gi.CvarString = bt_cvar;
    game_test_media.FontIndex = bt_font;
    game_test_media.ImageIndex = bt_image;

    FOR_LOOP(variant, 2) {
        jassDialog_t *dialog;
        uiLabel_t const *btn_label = NULL;
        bt_expansion = variant ? "1" : "0";
        UI_ClearTemplates();
        dialog = G_JassDialogCreate();
        T_NOT_NULL(dialog);
        T_NOT_NULL(G_JassDialogAddButton(dialog, "NORMAL|n100% HP", NULL));
        bt_count = 0;
        UI_JassDialogShow(g_edicts, dialog);
        G_JassDialogDestroy(dialog);
        FOR_LOOP(i, bt_count) {
            if (bt_wire[i].flags.type != FT_TEXT) continue;
            uint32_t const p = bt_wire[i].parent;
            if (p > 0 && p <= bt_count && bt_wire[p - 1].flags.type == FT_GLUETEXTBUTTON) {
                btn_label = bt_labels + i;
                break;
            }
        }
        T_NOT_NULL(btn_label);
        /* Fixture EscMenuButtonTextTemplate declares FrameFont 0.013. */
        T_EQ(btn_label->lineheight, (uint16_t)(0.013f * UI_FRAMEPOINT_SCALE));
    }

    /* An explicit Font.LineHeight still overrides Font.Size, and a zero-size native frame stays 0. */
    {
        frameDef_t explicit_lh = { .Type = FT_TEXT, .Font = { .Size = 0.013f, .LineHeight = 0.019f } };
        frameDef_t zero_size = { .Type = FT_TEXT };
        uiFrame_t out;
        uint8_t payload[256];
        char textbuf[256];
        uiLabel_t const *lbl;

        T_ASSERT(UI_BuildFrameForWrite(&explicit_lh, &out, payload, sizeof(payload), textbuf, sizeof(textbuf)));
        lbl = (uiLabel_t const *)out.buffer.data;
        T_EQ(lbl->lineheight, (uint16_t)(0.019f * UI_FRAMEPOINT_SCALE));

        T_ASSERT(UI_BuildFrameForWrite(&zero_size, &out, payload, sizeof(payload), textbuf, sizeof(textbuf)));
        lbl = (uiLabel_t const *)out.buffer.data;
        T_EQ(lbl->lineheight, 0u);
    }

    gi.Write = old_write;
    gi.unicast = old_unicast;
    gi.CvarString = old_cvar;
    game_test_media.FontIndex = old_font;
    game_test_media.ImageIndex = old_image;
    UI_ClearTemplates();
    Stb_IniCacheFree(&game.config.theme);
    game.config.theme = old_theme;
}
#endif

#ifdef BZ_TESTS
#include "t_utils.h"

static uiLabel_t hfh_error, hfh_tip;
static int16_t hfh_top, hfh_tip_y;

/* Use the registered font size as its handle so we can inspect the labels sent to the client. */
static int hfh_font(cstring_t name, uint32_t size) { return size; }
static int hfh_image(cstring_t name) { return 1; }
static void hfh_send(edict_t *ent) {}

static void hfh_write(pfWriteType_t type, void const *data) {
    if (type != PF_UIFRAME || !data) return;
    uiFrame_t const *frame = data;
    if (frame->flags.type == FT_STRING && frame->color.r) {
        hfh_error = *(uiLabel_t const *)frame->buffer.data;
        hfh_top = frame->points.y[FPP_MIN].offset;
    }
    if (frame->flags.type == FT_TOOLTIPTEXT) {
        hfh_tip = ((uiTooltip_t const *)frame->buffer.data)->text;
        hfh_tip_y = frame->points.y[FPP_MIN].offset;
    }
}

TEST(wc3_hud, error_and_tooltip_match_lost_temple) {
    setup_test_world();
    gameTestMedia_t const media = game_test_media;
    void (*write)(pfWriteType_t, void const *) = gi.Write;
    void (*send)(edict_t *) = gi.unicast;
    gi.Write = hfh_write;
    gi.unicast = hfh_send;
    game_test_media.FontIndex = hfh_font;
    game_test_media.ImageIndex = hfh_image;
    g_edicts[0].client = game.clients;
    UI_WriteCommandError(g_edicts, "Not enough mana.");
    UI_WriteStart(LAYER_CONSOLE);
    UI_WriteTooltipFrame();
    UI_WriteEnd(g_edicts);
    game_test_media = media;
    gi.Write = write;
    gi.unicast = send;
    T_EQ(hfh_error.font, 13);
    T_EQ(hfh_top, (int16_t)(-0.3985f * UI_FRAMEPOINT_SCALE));
    T_EQ(hfh_tip_y, (int16_t)(-0.337f * UI_FRAMEPOINT_SCALE));
    T_EQ(hfh_tip.font, 11);
    T_EQ(hfh_tip.lineheight, (uint16_t)(0.011f * UI_FRAMEPOINT_SCALE));
}
#endif

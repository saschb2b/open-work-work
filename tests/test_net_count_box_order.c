/* test_net_count_box_order.c — a button's count box paints over the button and its digit over the box: the Hero and
 * idle-worker buttons' gold CommandButtonNumberOverlay box was painted in the background pass, under the icon
 * (docs/games/warcraft-3/unit-shortcuts.md#count-box). */
#include "test.h"
#include "../client/client.h"
#include "../client/ui_layout.h"

void CL_ParseLayout(sizeBuf_t *msg);
void SCR_LayoutDrawOverlay(handle_t layout);
void test_client_stubs_init(void);

static char cbo_order[8]; /* 'B' button, 'T' texture, 'S' string, in paint order */
static uint32_t cbo_count;

static void cbo_mark(char what) { if (cbo_count + 1 < sizeof(cbo_order)) cbo_order[cbo_count++] = what, cbo_order[cbo_count] = 0; }
static void cbo_image_ex(drawImage_t const *draw) { (void)draw, cbo_mark('B'); }
static void cbo_image(texture_t const *tex, rect_t const *screen, rect_t const *uv, color32_t color) {
    (void)tex, (void)screen, (void)uv, (void)color, cbo_mark('T');
}
static void cbo_text(drawText_t const *text) { (void)text, cbo_mark('S'); }

/* A button, then its count box and digit as the game writes them (texture flags, digit frame type and flags). */
static void cbo_paint(uint32_t box_flags, FRAMETYPE digit_type, uint32_t digit_flags) {
    uint8_t buf[512];
    sizeBuf_t sb;
    uiFrame_t empty = { 0 }, frames[] = {
        { .number = 1, .flags.type = FT_COMMANDBUTTON, .tex.index = 1 },
        { .number = 2, .flags.type = FT_TEXTURE, .tex.index = 2 },
        { .number = 3, .flags.type = digit_type, .text = "3" },
    };
    frames[1].flagsvalue |= box_flags, frames[2].flagsvalue |= digit_flags; /* flagsvalue shares flags' low bits */
    SZ_Init(&sb, buf, sizeof(buf));
    MSG_WriteByte(&sb, LAYER_COMMANDBAR);
    FOR_LOOP(i, sizeof(frames) / sizeof(*frames)) {
        frames[i].size.width = frames[i].size.height = 0.04f;
        frames[i].tex.coord[1] = frames[i].tex.coord[3] = 0xff;
        frames[i].color = COLOR32_WHITE;
        frames[i].points.x[FPP_MIN] = MAKE(uiFramePoint_t, .used = 1, .targetPos = FPP_MIN);
        frames[i].points.y[FPP_MIN] = MAKE(uiFramePoint_t, .used = 1, .targetPos = FPP_MIN);
        MSG_WriteDeltaUIFrame(&sb, &empty, &frames[i], true);
        MSG_WriteByte(&sb, 0);
    }
    MSG_WriteLong(&sb, 0);
    MSG_WriteShort(&sb, 0);
    sb.readcount = 0;
    CL_ParseLayout(&sb);
    cbo_count = 0, cbo_order[0] = 0;
    SCR_ClearLayer(cl.layout[LAYER_COMMANDBAR], LAYER_COMMANDBAR); /* lays the layer out, as a frame's draw does */
    SCR_LayoutDrawOverlay(cl.layout[LAYER_COMMANDBAR]);
}

TEST(client_screen, count_box_paints_over_its_button_and_the_digit_over_the_box) {
    test_client_stubs_init();
    cl.pics[1] = (texture_t *)(uintptr_t)1, cl.pics[2] = (texture_t *)(uintptr_t)2;
    re.DrawImageEx = cbo_image_ex, re.DrawImage = cbo_image, re.DrawText = cbo_text;
    /* As the game writes it now: an overlay texture and an overlay caption. */
    cbo_paint(UIFLAG_TEXTURE_OVERLAY, FT_TEXT, UIFLAG_TEXT_OVERLAY);
    T_STREQ(cbo_order, "BTS");
    /* As it was written: a plain texture goes in the background pass, under the button's icon. */
    cbo_paint(0, FT_STRING, 0);
    T_STREQ(cbo_order, "TBS");
}

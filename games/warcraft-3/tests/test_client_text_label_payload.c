/*
 * test_client_text_label_payload.c — a STRING frame whose svc_layout payload is shorter than a uiLabel_t draws with
 * the zero label. The client read the label in place, so a payload-less frame took the next frame's wire bytes (or
 * the bytes past the layout's end) as its offsets, font and flags (#1979).
 */
#include "test.h"
#include "../../client/client.h"
#include "../../client/ui_layout.h"

void test_client_stubs_init(void);
void CL_ParseLayout(sizeBuf_t *msg);

#define TLP_NEXT_FRAME 200 // frame number; the next frame's number lands in an in-place label's offsety bytes

static drawText_t tlp_drawn;

static vec2_t tlp_size(drawText_t const *text) { (void)text; return MAKE(vec2_t, 0.01f, 0.01f); }
static void tlp_draw(drawText_t const *text) { tlp_drawn = *text; }

/* Draws one STRING frame with `size` bytes of zero label, followed by a plain frame; returns where its text went. */
static rect_t tlp_draw_label(uint8_t size) {
    uint8_t buf[512];
    sizeBuf_t sb = { .data = buf, .maxsize = sizeof(buf) };
    uiFrame_t empty = { 0 };
    uiFrame_t text = { .number = 1, .flags = { .type = FT_STRING }, .color = COLOR32_WHITE, .text = "3" };
    uiFrame_t next = { .number = TLP_NEXT_FRAME, .flags = { .type = FT_FRAME } };
    uiLabel_t const label = { 0 };

    test_client_stubs_init(); CL_WindowClear();
    FOR_LOOP(layer, MAX_LAYOUT_LAYERS) SCR_ClearLayoutLayer(layer);
    re.GetTextSize = tlp_size; re.DrawText = tlp_draw;
    text.size.width = 0.05f, text.size.height = 0.012f;
    MSG_WriteByte(&sb, LAYER_GAME_3);
    MSG_WriteDeltaUIFrame(&sb, &empty, &text, true);
    MSG_WriteByte(&sb, size); MSG_Write(&sb, &label, size);
    MSG_WriteDeltaUIFrame(&sb, &empty, &next, true);
    MSG_WriteByte(&sb, 0);
    MSG_WriteLong(&sb, 0); MSG_WriteShort(&sb, 0);
    sb.readcount = 0;
    CL_ParseLayout(&sb);
    tlp_drawn = MAKE(drawText_t, 0);
    SCR_DrawLayout();
    SCR_ClearLayoutLayer(LAYER_GAME_3);
    return tlp_drawn.rect;
}

TEST(client_layout, a_label_payload_too_short_for_a_label_draws_as_the_zero_label) {
    rect_t const full = tlp_draw_label(sizeof(uiLabel_t));
    rect_t const none = tlp_draw_label(0);
    T_FEQ(none.x, full.x, 0.00001f);
    T_FEQ(none.y, full.y, 0.00001f); /* was TLP_NEXT_FRAME wire units up: the next frame's number as offsety */
    T_EQ(tlp_drawn.flags & (DRAW_CLIP | DRAW_CUT_AT_WRAP), 0u);
    rect_t const part = tlp_draw_label(sizeof(uiLabel_t) - 1);
    T_FEQ(part.y, full.y, 0.00001f);
}

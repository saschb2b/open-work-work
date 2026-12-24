/* The last line of a message advances by 0.015, but its glyphs and shadow reach below that (#1045). */
#include "test.h"
#include "../../client/client.h"
#include "../../client/ui_layout.h"

void test_client_stubs_init(void);
void CL_ParseLayout(sizeBuf_t *msg);
void SCR_LayoutDrawString(uiFrame_t const *frame, rect_t const *screen);

#define DESC_FONT_H 0.018f // UI units; FRIZQT at size 15 measures 18 high with the font's own advance

static drawText_t drawn;

/* R_GetTextSize counts the final line at the authored advance too, even when the ink is taller. */
static vec2_t desc_size(drawText_t const *text) {
    float const line = text->lineAdvance > 0 ? text->lineAdvance : DESC_FONT_H;
    return MAKE(vec2_t, 0.2f, strchr(text->text, '\n') ? 2 * line : line);
}

static void desc_draw(drawText_t const *text) { drawn = *text; }

/* Anchor a message to the box bottom and inspect the scissor sent to the renderer. */
static void check_bottom(cstring_t text, float advance, bool shadow) {
    uint8_t buf[1024];
    sizeBuf_t sb = { .data = buf, .maxsize = sizeof(buf) };
    int const lines = strchr(text, '\n') ? 2 : 1;
    uiLabel_t const label = { .textaligny = FONT_JUSTIFYTOP, .lineheight = (uint16_t)(advance * UI_FRAMEPOINT_SCALE),
                              .shadowy = -32, .shadow.a = shadow ? 255 : 0 };
    uiFrame_t empty = { 0 }, box = { .number = 1, .flags.type = FT_FRAME, .size = { 0.5f, 0.24f } };
    uiFrame_t msg = { .number = 2, .parent = 1, .flags.type = FT_TEXT, .size = { 0.5f, advance }, .text = text };
    box.flagsvalue |= UIFLAG_CLIP_CHILDREN;
    msg.flagsvalue |= UIFLAG_SIZE_TO_CONTENT;
    msg.points.y[FPP_MAX] = (uiFramePoint_t){ .used = 1, .relativeTo = 1, .targetPos = FPP_MAX };
    MSG_WriteByte(&sb, LAYER_MESSAGE);
    MSG_WriteDeltaUIFrame(&sb, &empty, &box, true);
    MSG_WriteByte(&sb, 0);
    MSG_WriteDeltaUIFrame(&sb, &empty, &msg, true);
    MSG_WriteByte(&sb, sizeof(label));
    MSG_Write(&sb, &label, sizeof(label));
    MSG_WriteLong(&sb, 0);
    MSG_WriteShort(&sb, 0);
    CL_ParseLayout(&sb);
    SCR_Clear(cl.layout[LAYER_MESSAGE]);
    rect_t const bounds = *SCR_LayoutRect(SCR_Frame(1));
    drawn = (drawText_t){ 0 };
    SCR_LayoutDrawString(SCR_Frame(2), SCR_LayoutRect(SCR_Frame(2)));
    T_ASSERT(drawn.flags & DRAW_CLIP);
    T_FEQ(drawn.rect.h, lines * advance, 0.0001f);
    T_FEQ(drawn.rect.y + drawn.rect.h, bounds.y + bounds.h, 0.0001f);
    T_FEQ(drawn.clip.y, bounds.y, 0.0001f);
    T_FEQ(drawn.clip.w, bounds.w, 0.0001f);
    float const ink = drawn.rect.y + (lines - 1) * advance + DESC_FONT_H + (shadow ? 0.001f * UI_BASE_HEIGHT : 0);
    T_FEQ(drawn.clip.y + drawn.clip.h, MAX(bounds.y + bounds.h, ink), 0.0001f);
    SCR_Clear(NULL);
    SCR_ClearLayoutLayer(LAYER_MESSAGE);
    SAFE_DELETE(cl.layout[LAYER_MESSAGE], MemFree);
}

TEST(client_layout, message_clip_keeps_the_last_lines_descenders) {
    T_EQ(SCR_NumFrames(), 0u);
    test_client_stubs_init();
    re.GetTextSize = desc_size;
    re.DrawText = desc_draw;
    check_bottom("Guest1 paused the game.", 0.015f, true);
    check_bottom("First line\nPlayer was victorious.", 0.015f, false);
    check_bottom("Already fits", 0.022f, true);
}

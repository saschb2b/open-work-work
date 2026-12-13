/*
 * test_client_text_hide_overflow.c — a UILABEL_HIDE_OVERFLOW string wider than its frame is not drawn at all, as
 * 1.29.2 drops a portrait's "150000 / 150000" (issue #732); one that fits, or a string without the flag, is drawn. It
 * used to be drawn centred and cut at both ends.
 */
#include "test.h"
#include "../../client/client.h"
#include "../../client/ui_layout.h"

void test_client_stubs_init(void);
void SCR_LayoutDrawString(uiFrame_t const *frame, rect_t const *screen);

#define HIDE_CHAR_W 0.0055f // UI units per byte; the stub measure: 13 bytes fit the 0.0765625 bar, 15 do not

static uint32_t hide_draws;
static vec2_t hide_text_size(drawText_t const *text) {
    return MAKE(vec2_t, (float)strlen(text->text ? text->text : "") * HIDE_CHAR_W, 0.013f);
}
static void hide_draw_text(drawText_t const *text) { (void)text; ++hide_draws; }

/* Draws the frame's text once in the portrait's 0.0765625-wide bar and says whether it reached the renderer. */
static bool hide_drawn(uint16_t flags, cstring_t text) {
    uiLabel_t label = { .textalignx = FONT_JUSTIFYCENTER, .textaligny = FONT_JUSTIFYBOTTOM, .flags = flags };
    uiFrame_t frame = { .parent = UI_PARENT, .flags = { .type = FT_STRING }, .text = text, .size.width = 0.0765625f };
    rect_t const box = { 0.21f, 0.55f, 0.0765625f, 0.0164f };
    frame.buffer.data = &label;
    frame.buffer.size = sizeof(label);
    hide_draws = 0;
    SCR_LayoutDrawString(&frame, &box);
    return hide_draws == 1;
}

TEST(client_layout, hide_overflow_drops_a_text_wider_than_its_frame) {
    test_client_stubs_init();
    re.GetTextSize = hide_text_size;
    re.DrawText = hide_draw_text;
    T_ASSERT(hide_drawn(UILABEL_HIDE_OVERFLOW, "20000 / 20000"));
    T_ASSERT(!hide_drawn(UILABEL_HIDE_OVERFLOW, "150000 / 150000"));
    T_ASSERT(hide_drawn(0, "150000 / 150000"));
}

/*
 * test_client_textarea_line_height.c — a TEXTAREA draws and scrolls its lines the payload's lineheight apart, 1.29.2's
 * TextAreaLineHeight + TextAreaLineGap (the Game Menu's Help and Tips: 15 px at 800x600, #965). The client used the
 * font's own advance, so those lines were 21 px apart and Tip1 needed a scrollbar.
 */
#include "test.h"
#include "../../client/client.h"
#include "../../client/ui_layout.h"

void test_client_stubs_init(void);
void SCR_LayoutDrawTextArea(uiFrame_t const *frame, rect_t const *screen);

static float talh_drawn, talh_measured;

static void talh_draw_text(drawText_t const *text) { talh_drawn = text->lineAdvance; }
static vec2_t talh_text_size(drawText_t const *text) { return (talh_measured = text->lineAdvance, (vec2_t){ 0 }); }

TEST(client_layout, textarea_lines_are_the_payload_line_height_apart) {
    uiTextArea_t area = { .font = 1, .lineheight = (uint16_t)(0.015f * UI_FRAMEPOINT_SCALE) };
    uiFrame_t frame = { .flags = { .type = FT_TEXTAREA }, .text = "tip", .buffer = { &area, sizeof(area) } };
    rect_t const screen = { 0.1f, 0.2f, 0.3f, 0.4f };

    test_client_stubs_init();
    re.DrawText = talh_draw_text, re.GetTextSize = talh_text_size;
    talh_drawn = talh_measured = -1.0f;
    SCR_LayoutDrawTextArea(&frame, &screen);
    T_FEQ(talh_drawn, 0.015f, 0.0001f);
    T_FEQ(talh_measured, 0.015f, 0.0001f); /* its scroll range, measured as SCR_LayoutTextAreaMaxScroll does */

    /* lineheight 0 keeps the renderer's own advance for the font. */
    area.lineheight = 0;
    SCR_LayoutDrawTextArea(&frame, &screen);
    T_FEQ(talh_drawn, 0.0f, 0.0001f);
}

#ifdef BZ_TESTS
/*
 * t_textarea_line_height.c — a TEXTAREA's payload carries its line pitch, TextAreaLineHeight + TextAreaLineGap, as
 * 1.29.2 draws the Game Menu's Help and Tips lines 15 px apart at 800x600 (EscMenuTextAreaTemplate's 0.015, probes
 * ht1/ht2, #965). The payload sent only a font, an inset and a backdrop, so the client used the font's own advance
 * (21 px there).
 */
#include "shared/test.h"
#include "../g_local.h"

TEST(wc3_textarea_line_height, textarea_payload_carries_line_height_plus_gap) {
    frameDef_t help = { .Type = FT_TEXTAREA, .TextArea = { .LineHeight = 0.015f } };
    frameDef_t log = { .Type = FT_TEXTAREA, .TextArea = { .LineHeight = 0.01f, .LineGap = 0.0015f } };
    frameDef_t none = { .Type = FT_TEXTAREA };
    uiFrame_t out;
    uint8_t payload[512];
    char textbuf[256];

    T_ASSERT(UI_BuildFrameForWrite(&help, &out, payload, sizeof(payload), textbuf, sizeof(textbuf)));
    T_EQ(((uiTextArea_t const *)out.buffer.data)->lineheight, (uint16_t)(0.015f * UI_FRAMEPOINT_SCALE));
    T_ASSERT(UI_BuildFrameForWrite(&log, &out, payload, sizeof(payload), textbuf, sizeof(textbuf)));
    T_EQ(((uiTextArea_t const *)out.buffer.data)->lineheight, (uint16_t)(0.0115f * UI_FRAMEPOINT_SCALE));
    /* No TextAreaLineHeight: 0, the renderer's own advance for the font. */
    T_ASSERT(UI_BuildFrameForWrite(&none, &out, payload, sizeof(payload), textbuf, sizeof(textbuf)));
    T_EQ(((uiTextArea_t const *)out.buffer.data)->lineheight, 0u);
}
#endif

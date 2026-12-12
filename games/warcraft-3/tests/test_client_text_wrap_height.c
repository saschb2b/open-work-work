/*
 * test_client_text_wrap_height.c — a TEXT frame with an authored Width and no Height is as high as its text wrapped
 * at that width, as retail sizes it and as layout_text() draws it. Loading.fdf hangs LoadingText (0.36 wide,
 * JUSTIFYMIDDLE) under LoadingSubtitleText: measured without the wrap, a custom map's long loading text got the height
 * of its |n lines only, and the wrapped lines it drew centred in that box spilled up over the subtitle (Cube Defense
 * 5.2, Sheep Tag 8.0; docs/games/warcraft-3/loading-screen.md).
 */
#include "test.h"
#include "../../client/client.h"
#include "../../client/ui_layout.h"

void test_client_stubs_init(void);
void CL_ParseLayout(sizeBuf_t *msg);

#define WRAP_CHAR_W 0.01f // UI units per byte; the stub measure below, so a 0.36-wide frame holds 36 bytes a line
#define WRAP_LINE_H 0.013f // UI units; one line, StandardValueTextTemplate's 0.013 font
#define WRAP_EPS 0.0005f   // UI units; tolerance for anchors summed through two frames

/* The headless binary has no renderer: each \n line is WRAP_CHAR_W per byte and, under DRAW_WORD_WRAP, takes as many
 * lines as its bytes need at the wrap width (no word boundaries; enough to tell wrapped from unwrapped). */
static vec2_t wrap_text_size(drawText_t const *text) {
    cstring_t s = text->text ? text->text : "";
    bool const wrap = (text->flags & DRAW_WORD_WRAP) && text->textWidth > 0.0f;
    uint32_t const per = wrap ? MAX(1u, (uint32_t)(text->textWidth / WRAP_CHAR_W + 0.001f)) : UINT32_MAX;
    uint32_t lines = 0, widest = 0;
    for (;;) {
        cstring_t end = strchr(s, '\n');
        uint32_t const len = end ? (uint32_t)(end - s) : (uint32_t)strlen(s);
        lines += len > per ? (len + per - 1) / per : 1;
        widest = MAX(widest, MIN(len, per));
        if (!end) break;
        s = end + 1;
    }
    return MAKE(vec2_t, (float)widest * WRAP_CHAR_W, (float)lines * WRAP_LINE_H);
}

static uiFramePoint_t wrap_point(uint32_t to, uint32_t pos, float offset) {
    return (uiFramePoint_t){ .used = 1, .relativeTo = to, .targetPos = pos, .offset = (int32_t)(offset * UI_FRAMEPOINT_SCALE) };
}

/* Loading.fdf's custom panel: the subtitle, LoadingText TOP to its BOTTOM 0.01 down, and a frame hung under the text. */
TEST(client_layout, text_with_a_width_is_as_high_as_its_wrapped_lines) {
    uint8_t buf[2048];
    sizeBuf_t sb = { .data = buf, .maxsize = sizeof(buf) };
    uiLabel_t const label = { .textalignx = FONT_JUSTIFYLEFT, .textaligny = FONT_JUSTIFYMIDDLE };
    uiFrame_t empty = { 0 }, frames[3] = { 0 };
    rect_t const root = { 0.0f, 0.0f, 0.8f, 0.6f };
    rect_t sub, body, below;
    /* Two \n lines: the first fits in 36 bytes, the second is 80 bytes and wraps into three. */
    static char const text[] = "Keep monsters from getting to center\n"
        "I made this map from v5.1 which is by FearDaCube and give credit to CordialSpam.";

    FOR_LOOP(i, 3) {
        frames[i] = (uiFrame_t){ .number = i + 1, .parent = 0, .flags = { .type = FT_TEXT }, .size.width = 0.36f };
        frames[i].points.x[FPP_MID] = wrap_point(i ? i : 0, FPP_MID, 0.0f);
    }
    frames[0].text = "Cube Defense v5.2";
    frames[0].points.y[FPP_MIN] = wrap_point(0, FPP_MIN, -0.3f);
    frames[1].text = text;
    frames[1].points.y[FPP_MIN] = wrap_point(1, FPP_MAX, -0.01f);
    frames[2].text = "next";
    frames[2].points.y[FPP_MIN] = wrap_point(2, FPP_MAX, 0.0f);

    test_client_stubs_init();
    re.GetTextSize = wrap_text_size;
    MSG_WriteByte(&sb, LAYER_LOADING);
    FOR_LOOP(i, 3) {
        MSG_WriteDeltaUIFrame(&sb, &empty, &frames[i], true);
        MSG_WriteByte(&sb, sizeof(label));
        MSG_Write(&sb, &label, sizeof(label));
    }
    MSG_WriteLong(&sb, 0);
    MSG_WriteShort(&sb, 0);
    sb.readcount = 0;
    CL_ParseLayout(&sb);
    SCR_ClearLayer(cl.layout[LAYER_LOADING], LAYER_LOADING);
    SCR_SetLayoutRoot(&root);
    sub = *SCR_LayoutRect(SCR_Frame(1));
    body = *SCR_LayoutRect(SCR_Frame(2));
    below = *SCR_LayoutRect(SCR_Frame(3));

    T_FEQ(sub.h, WRAP_LINE_H, WRAP_EPS);
    T_FEQ(body.y, sub.y + sub.h + 0.01f, WRAP_EPS);
    T_FEQ(body.h, 4 * WRAP_LINE_H, WRAP_EPS); /* 1 + 3 wrapped lines, not the 2 \n lines */
    T_FEQ(below.y, body.y + body.h, WRAP_EPS);
    SCR_ClearLayoutLayer(LAYER_LOADING);
    SAFE_DELETE(cl.layout[LAYER_LOADING], MemFree);
}

/* The game caps LoadingText at twelve lines in its label's high byte (UILABEL_MAX_LINES); the renderer gets it. */
TEST(client_layout, label_line_cap_reaches_the_renderer) {
    uiLabel_t label = { .flags = UILABEL_CUT_AT_WRAP | UILABEL_MAX_LINES(12) };
    uiFrame_t frame = { .parent = UI_PARENT, .flags = { .type = FT_TEXT } };
    test_client_stubs_init();
    T_EQ(SCR_GetDrawText(&frame, 0.36f, "text", &label).maxLines, 12);
    T_ASSERT(SCR_GetDrawText(&frame, 0.36f, "text", &label).flags & DRAW_CUT_AT_WRAP);
    label.flags = 0;
    T_EQ(SCR_GetDrawText(&frame, 0.36f, "text", &label).maxLines, 0);
}

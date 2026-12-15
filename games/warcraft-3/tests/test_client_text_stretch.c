#include "test.h"
#include "../../client/client.h"
#include "../../client/ui_layout.h"

void test_client_stubs_init(void);
void CL_ParseLayout(sizeBuf_t *msg);

/* A line fits the wide root but wraps once on the narrower root. */
static vec2_t stretch_measure(drawText_t const *text) {
    bool const wrap = *text->text && (text->flags & DRAW_WORD_WRAP) && text->textWidth < 0.9f;
    return MAKE(vec2_t, 0.9f, wrap ? 0.04f : 0.02f);
}

TEST(client_layout, stretched_text_grows_at_its_resolved_width) {
    test_client_stubs_init();
    re.GetTextSize = stretch_measure;
    uint8_t buf[1024];
    sizeBuf_t sb = { .data = buf, .maxsize = sizeof(buf) };
    uiFrame_t empty = { 0 }, row = { .number = 1, .flags.type = FT_TEXT, .size.height = 0.02f, .text = "wide" };
    row.flagsvalue |= UIFLAG_SIZE_TO_CONTENT;
    row.points.x[FPP_MIN] = (uiFramePoint_t){ .used = 1, .targetPos = FPP_MIN, .offset = UI_FRAMEPOINT_SCALE / 8 };
    row.points.x[FPP_MAX] = (uiFramePoint_t){ .used = 1, .targetPos = FPP_MAX };
    row.points.y[FPP_MAX] = (uiFramePoint_t){ .used = 1, .targetPos = FPP_MAX };
    MSG_WriteByte(&sb, LAYER_MESSAGE);
    MSG_WriteDeltaUIFrame(&sb, &empty, &row, true);
    MSG_WriteByte(&sb, 0);
    MSG_WriteLong(&sb, 0);
    MSG_WriteShort(&sb, 0);
    CL_ParseLayout(&sb);
    FOR_LOOP(i, 2) {
        rect_t const root = { 0, 0, i ? 1.125f : 1.0f, 0.6f };
        SCR_Clear(cl.layout[LAYER_MESSAGE]);
        SCR_SetLayoutRoot(&root);
        rect_t const rect = *SCR_LayoutRect(SCR_Frame(1));
        T_FEQ(rect.w, root.w - 0.125f, 0.0001f);
        T_FEQ(rect.h, i ? 0.02f : 0.04f, 0.0001f);
        T_FEQ(rect.y + rect.h, root.h, 0.0001f);
    }
    SCR_Clear(NULL);
    SCR_ClearLayoutLayer(LAYER_MESSAGE);
    SAFE_DELETE(cl.layout[LAYER_MESSAGE], MemFree);
}

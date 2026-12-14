/*
 * test_client_text_clip.c — a UILABEL_CLIP text is clipped at its frame's left and right edges, so the renderer cuts
 * it pixel by pixel there: 1.29.2 cuts a multiboard cell's text at the cell's right edge, a letter across it drawn in
 * part (#1345, docs/games/warcraft-3/multiboard-and-texttag.md). A text without the flag is not clipped.
 */
#include "test.h"
#include "../../client/client.h"
#include "../../client/ui_layout.h"

void test_client_stubs_init(void);
void CL_ParseLayout(sizeBuf_t *msg);

static drawText_t tcl_drawn;
static uint32_t tcl_count;

static vec2_t tcl_size(drawText_t const *text) { (void)text; return MAKE(vec2_t, 0.1f, 0.01f); }
static void tcl_draw(drawText_t const *text) { tcl_drawn = *text, tcl_count++; }

/* Draws one FT_STRING frame 0.05 wide at the layer root with these label flags; returns its rect. */
static rect_t tcl_draw_label(uint16_t flags) {
    uint8_t buf[512];
    sizeBuf_t sb = { .data = buf, .maxsize = sizeof(buf) };
    uiFrame_t empty = {0};
    uiFrame_t frame = { .number = 1, .flags = { .type = FT_STRING }, .color = COLOR32_WHITE, .text = "Inactive" };
    uiLabel_t label = { .flags = flags };

    test_client_stubs_init(); CL_WindowClear();
    FOR_LOOP(layer, MAX_LAYOUT_LAYERS) SCR_ClearLayoutLayer(layer);
    re.GetTextSize = tcl_size; re.DrawText = tcl_draw;
    frame.size.width = 0.05f, frame.size.height = 0.012f;
    MSG_WriteByte(&sb, LAYER_GAME_3);
    MSG_WriteDeltaUIFrame(&sb, &empty, &frame, true);
    MSG_WriteByte(&sb, sizeof(label)); MSG_Write(&sb, &label, sizeof(label));
    MSG_WriteLong(&sb, 0); MSG_WriteShort(&sb, 0);
    sb.readcount = 0;
    CL_ParseLayout(&sb);
    tcl_count = 0;
    SCR_DrawLayout();
    SCR_ClearLayoutLayer(LAYER_GAME_3);
    return tcl_drawn.rect;
}

TEST(client_layout, a_clipped_label_is_cut_at_its_frames_edges) {
    rect_t const rect = tcl_draw_label(UILABEL_CUT_AT_WRAP | UILABEL_CLIP);
    T_EQ(tcl_count, 1u);
    T_ASSERT(tcl_drawn.flags & DRAW_CLIP);
    T_ASSERT(tcl_drawn.flags & DRAW_CUT_AT_WRAP);
    T_FEQ(tcl_drawn.clip.x, rect.x, 0.0001f);
    T_FEQ(tcl_drawn.clip.x + tcl_drawn.clip.w, rect.x + rect.w, 0.0001f); /* the cell's right edge */
    T_ASSERT(tcl_drawn.clip.y <= rect.y && tcl_drawn.clip.y + tcl_drawn.clip.h >= rect.y + rect.h);
    tcl_draw_label(UILABEL_CUT_AT_WRAP);
    T_EQ(tcl_count, 1u);
    T_ASSERT(!(tcl_drawn.flags & DRAW_CLIP)); /* the leaderboard's labels: whole letters, no clip */
}

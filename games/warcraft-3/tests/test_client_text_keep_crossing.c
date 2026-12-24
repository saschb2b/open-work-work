/*
 * test_client_text_keep_crossing.c — a label with UILABEL_KEEP_CROSSING is cut after the letter that crosses its
 * frame's right edge, which is drawn whole and not clipped, as 1.29.2 ends a multiboard cell's text (#2987,
 * docs/games/warcraft-3/multiboard-and-texttag.md). The bit used to clip the text at the frame's edges.
 */
#include "test.h"
#include "../../client/client.h"
#include "../../client/ui_layout.h"

void test_client_stubs_init(void);
void CL_ParseLayout(sizeBuf_t *msg);

static drawText_t tck_drawn;
static uint32_t tck_count;

static vec2_t tck_size(drawText_t const *text) { (void)text; return MAKE(vec2_t, 0.1f, 0.01f); }
static void tck_draw(drawText_t const *text) { tck_drawn = *text, tck_count++; }

/* Draws one FT_STRING frame 0.05 wide at the layer root with these label flags. */
static void tck_draw_label(uint16_t flags) {
    uint8_t buf[512];
    sizeBuf_t sb = { .data = buf, .maxsize = sizeof(buf) };
    uiFrame_t empty = {0};
    uiFrame_t frame = { .number = 1, .flags = { .type = FT_STRING }, .color = COLOR32_WHITE, .text = "Inactive" };
    uiLabel_t label = { .flags = flags };

    test_client_stubs_init(); CL_WindowClear();
    FOR_LOOP(layer, MAX_LAYOUT_LAYERS) SCR_ClearLayoutLayer(layer);
    re.GetTextSize = tck_size; re.DrawText = tck_draw;
    frame.size.width = 0.05f, frame.size.height = 0.012f;
    MSG_WriteByte(&sb, LAYER_GAME_3);
    MSG_WriteDeltaUIFrame(&sb, &empty, &frame, true);
    MSG_WriteByte(&sb, sizeof(label)); MSG_Write(&sb, &label, sizeof(label));
    MSG_WriteLong(&sb, 0); MSG_WriteShort(&sb, 0);
    sb.readcount = 0;
    CL_ParseLayout(&sb);
    tck_count = 0;
    SCR_DrawLayout();
    SCR_ClearLayoutLayer(LAYER_GAME_3);
}

TEST(client_layout, a_label_may_keep_the_letter_across_its_frames_edge) {
    tck_draw_label(UILABEL_CUT_AT_WRAP | UILABEL_KEEP_CROSSING);
    T_EQ(tck_count, 1u);
    T_EQ((uint32_t)tck_drawn.flags, (uint32_t)(DRAW_WORD_WRAP | DRAW_CUT_AT_WRAP | DRAW_KEEP_CROSSING)); /* no DRAW_CLIP */
    T_FEQ(tck_drawn.textWidth, 0.05f, 0.0001f); /* the room the line is cut to */
    tck_draw_label(UILABEL_CUT_AT_WRAP);
    T_EQ(tck_count, 1u);
    T_EQ((uint32_t)tck_drawn.flags, (uint32_t)(DRAW_WORD_WRAP | DRAW_CUT_AT_WRAP)); /* the leaderboard's labels */
}

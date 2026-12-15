#ifdef BZ_TESTS
#include "t_utils.h"
#include "../hud/hud_local.h"
#include "../hud/chat_lines.h"

static uiFrame_t cw_box, cw_row;

/* Capture the clipping box and the message whose wrapping width it controls. */
static void cw_write(pfWriteType_t type, void const *value) {
    if (type != PF_UIFRAME || !value) return;
    uiFrame_t const *frame = value;
    if (frame->flagsvalue & UIFLAG_CLIP_CHILDREN) cw_box = *frame;
    if (frame->flags.type == FT_TEXT) cw_row = *frame;
}

TEST(wc3_chat_wrap, row_runs_from_viewport_left_to_the_hud_right_margin) {
    reset_entities();
    setup_test_world();
    edict_t *ent = G_GetPlayerEntityByNumber(0);
    UI_ClearChatLines(ent->client);
    UI_ShowChatLine(ent, "A message that can wrap", false);
    __typeof__(gi.Write) const saved = gi.Write;
    cw_box = cw_row = (uiFrame_t){ 0 };
    gi.Write = cw_write;
    UI_WriteChatLines(ent->client);
    gi.Write = saved;
    UI_ClearChatLines(ent->client);
    T_NE(cw_box.number, 0u);
    T_EQ(cw_row.parent, cw_box.number);
    T_EQ(cw_box.size.width, 0);
    T_EQ(cw_row.size.width, 0);
    T_ASSERT(cw_box.points.x[FPP_MAX].used && cw_row.points.x[FPP_MAX].used);
    T_EQ(cw_box.points.x[FPP_MAX].targetPos, FPP_MID);
    T_EQ(cw_box.points.x[FPP_MAX].offset, (int16_t)(0.375f * UI_FRAMEPOINT_SCALE));
    T_EQ(cw_row.points.x[FPP_MAX].targetPos, FPP_MAX);
    T_EQ(cw_row.points.x[FPP_MAX].offset, 0);
}
#endif

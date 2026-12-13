/*
 * test_client_message_clip.c — a box with UIFLAG_CLIP_CHILDREN draws only the children that fit in it whole, as
 * retail 1.29.2's game message box drops a message once newer ones push any of its lines above the box's 16 lines:
 * 12 + 4 lines show both messages, 13 + 4 and 15 + 3 only the newer one. The clip cut the older message's top lines
 * and kept the rest, so Burbenog TD's 14-line welcome stayed on screen, trimmed, under its vote messages for a minute
 * after retail had dropped it (docs/games/warcraft-3/quest-and-message-log-ui.md#game-messages).
 */
#include "test.h"
#include "../../client/client.h"
#include "../../client/ui_layout.h"

void test_client_stubs_init(void);
void CL_ParseLayout(sizeBuf_t *msg);
void SCR_LayoutDrawString(uiFrame_t const *frame, rect_t const *screen);

#define CLIP_LINE_H 0.015f // UI units; one message line, MiscUI.txt's WorldFrameUnitMessage height
#define CLIP_BOX_LINES 16  // lines; retail's message box holds trunc(0.25 / 0.015) of them

static uint32_t clip_drawn; /* bit n: frame n's text reached the renderer */

/* The headless binary has no renderer: every \n line is one CLIP_LINE_H high, 0.01 wide per byte. */
static vec2_t clip_text_size(drawText_t const *text) {
    cstring_t s = text->text ? text->text : "";
    uint32_t lines = 1;
    for (; *s; s++) lines += *s == '\n';
    return MAKE(vec2_t, 0.3f, (float)lines * CLIP_LINE_H);
}

static void clip_draw(drawText_t const *text) {
    FOR_LOOP(n, 4) if (text->text && text->text == SCR_GetStringValue(SCR_Frame(n))) clip_drawn |= 1u << n;
}

static uiFramePoint_t clip_point(uint32_t to, uint32_t pos, float offset) {
    return (uiFramePoint_t){ .used = 1, .relativeTo = to, .targetPos = pos, .offset = (int32_t)(offset * UI_FRAMEPOINT_SCALE) };
}

/* Writes the game's message layer: the clipping box (frame 1), the newer message on its BOTTOM (frame 2) and the older
 * one on the newer's TOP (frame 3), each one line high and grown to its lines, then draws both texts. Returns which
 * reached the renderer. */
static uint32_t clip_draw_messages(cstring_t older, cstring_t newer) {
    uint8_t buf[2048];
    sizeBuf_t sb = { .data = buf, .maxsize = sizeof(buf) };
    uiLabel_t const label = { .textalignx = FONT_JUSTIFYLEFT, .textaligny = FONT_JUSTIFYTOP };
    uiFrame_t empty = { 0 }, frames[3] = { 0 };
    rect_t const root = { 0.0f, 0.0f, 0.8f, 0.6f };

    /* flags.type shares its word with flagsvalue: set the type first, then OR the flag bits in. */
    frames[0] = (uiFrame_t){ .number = 1, .flags = { .type = FT_FRAME }, .size = { 0.5f, CLIP_BOX_LINES * CLIP_LINE_H } };
    frames[0].flagsvalue |= UIFLAG_CLIP_CHILDREN;
    frames[0].points.x[FPP_MIN] = clip_point(0, FPP_MIN, 0.1f);
    frames[0].points.y[FPP_MAX] = clip_point(0, FPP_MAX, 0.1f);
    FOR_LOOP(i, 2) {
        frames[1 + i] = (uiFrame_t){ .number = 2 + i, .parent = 1, .flags = { .type = FT_TEXT },
                                     .size = { 0.5f, CLIP_LINE_H }, .text = i ? older : newer };
        frames[1 + i].flagsvalue |= UIFLAG_SIZE_TO_CONTENT;
        frames[1 + i].points.x[FPP_MIN] = clip_point(1, FPP_MIN, 0.0f);
        frames[1 + i].points.y[FPP_MAX] = clip_point(1 + i, i ? FPP_MIN : FPP_MAX, 0.0f);
    }
    test_client_stubs_init();
    re.GetTextSize = clip_text_size;
    re.DrawText = clip_draw;
    MSG_WriteByte(&sb, LAYER_LOADING);
    FOR_LOOP(i, 3) {
        MSG_WriteDeltaUIFrame(&sb, &empty, &frames[i], true);
        MSG_WriteByte(&sb, i ? sizeof(label) : 0);
        if (i) MSG_Write(&sb, &label, sizeof(label));
    }
    MSG_WriteLong(&sb, 0);
    MSG_WriteShort(&sb, 0);
    sb.readcount = 0;
    CL_ParseLayout(&sb);
    SCR_ClearLayer(cl.layout[LAYER_LOADING], LAYER_LOADING);
    SCR_SetLayoutRoot(&root);
    clip_drawn = 0;
    for (uint32_t n = 2; n <= 3; n++) SCR_LayoutDrawString(SCR_Frame(n), SCR_LayoutRect(SCR_Frame(n)));
    SCR_ClearLayoutLayer(LAYER_LOADING);
    SAFE_DELETE(cl.layout[LAYER_LOADING], MemFree);
    return clip_drawn;
}

/* "1\n2\n...\nN": a message of n lines. */
static cstring_t clip_lines(char *buf, size_t size, uint32_t n) {
    size_t len = 0;
    buf[0] = '\0';
    for (uint32_t i = 1; i <= n && len < size; i++) len += (size_t)snprintf(buf + len, size - len, i > 1 ? "\n%u" : "%u", i);
    return buf;
}

TEST(client_layout, clipped_box_drops_an_older_message_that_no_longer_fits_whole) {
    char older[128], newer[128];

    /* 12 + 4 lines fill the 16 exactly: both stay. */
    T_EQ(clip_draw_messages(clip_lines(older, sizeof(older), 12), clip_lines(newer, sizeof(newer), 4)), 0xCu);
    /* 13 + 4 and 15 + 3 push the older one's top line out: retail drops the whole message, not that line. */
    T_EQ(clip_draw_messages(clip_lines(older, sizeof(older), 13), clip_lines(newer, sizeof(newer), 4)), 0x4u);
    T_EQ(clip_draw_messages(clip_lines(older, sizeof(older), 15), clip_lines(newer, sizeof(newer), 3)), 0x4u);
    /* A newer message taller than the box alone still shows, cut to the box (retail top-aligns it instead). */
    T_EQ(clip_draw_messages(clip_lines(older, sizeof(older), 1), clip_lines(newer, sizeof(newer), 20)), 0x4u);
}

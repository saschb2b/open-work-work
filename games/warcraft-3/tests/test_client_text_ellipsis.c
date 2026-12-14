/*
 * test_client_text_ellipsis.c — a UILABEL_ELLIPSIS text wider than its frame ends with "..." after the most characters
 * that fit, as retail 1.29.2 draws a timer dialog's long title beside its time: "Next Payload Spawning:" became
 * "Next Payload ..." and "A much longer title than the dialog has room for:" "A much longer ti..." (probe
 * tools/parity/probes/timer-dialog-title.j, docs/games/warcraft-3/timer-dialogs.md#title-and-time). We drew the whole
 * title over the time (Footmen Frenzy FFA's "Next Payload Spawning:00:04:59").
 */
#include "test.h"
#include "../../client/client.h"
#include "../../client/ui_layout.h"

void test_client_stubs_init(void);
void CL_ParseLayout(sizeBuf_t *msg);
void SCR_LayoutDrawString(uiFrame_t const *frame, rect_t const *screen);

#define TEL_CHAR_W 0.005f // UI units; the fake renderer's width of every character, colour codes taking none
#define TEL_FRAME_W 0.08f // UI units; room for 16 characters: "Next Payload " and "..."

static char tel_drawn[256]; /* the text the last draw sent to the renderer */

/* The headless binary has no renderer: each UTF-8 character is TEL_CHAR_W wide, a |cAARRGGBB or |r code nothing. */
static vec2_t tel_text_size(drawText_t const *text) {
    uint32_t chars = 0;
    for (cstring_t s = text->text ? text->text : ""; *s; s++, chars++) {
        if ((*s & 0xC0) == 0x80) chars--;
        else if (s[0] == '|' && (s[1] == 'c' || s[1] == 'C')) s += 9, chars--;
        else if (s[0] == '|' && (s[1] == 'r' || s[1] == 'R')) s += 1, chars--;
    }
    return MAKE(vec2_t, (float)chars * TEL_CHAR_W, 0.015f);
}

static void tel_draw(drawText_t const *text) { snprintf(tel_drawn, sizeof(tel_drawn), "%s", text->text ? text->text : ""); }

/* Writes one TEL_FRAME_W wide string frame showing `text` with label `flags` and draws it; returns what was drawn. */
static cstring_t tel_draw_label(cstring_t text, uint16_t flags) {
    uint8_t buf[1024];
    sizeBuf_t sb = { .data = buf, .maxsize = sizeof(buf) };
    uiLabel_t const label = { .textalignx = FONT_JUSTIFYLEFT, .textaligny = FONT_JUSTIFYMIDDLE, .flags = flags };
    uiFrame_t empty = { 0 }, frame = { .number = 1, .flags = { .type = FT_STRING }, .size = { TEL_FRAME_W, 0.02f },
                                       .text = text };
    rect_t const root = { 0.0f, 0.0f, 0.8f, 0.6f };

    frame.points.x[FPP_MIN] = (uiFramePoint_t){ .used = 1, .relativeTo = 0, .targetPos = FPP_MIN };
    frame.points.y[FPP_MIN] = (uiFramePoint_t){ .used = 1, .relativeTo = 0, .targetPos = FPP_MIN };
    test_client_stubs_init();
    re.GetTextSize = tel_text_size;
    re.DrawText = tel_draw;
    MSG_WriteByte(&sb, LAYER_LOADING);
    MSG_WriteDeltaUIFrame(&sb, &empty, &frame, true);
    MSG_WriteByte(&sb, sizeof(label));
    MSG_Write(&sb, &label, sizeof(label));
    MSG_WriteLong(&sb, 0);
    MSG_WriteShort(&sb, 0);
    sb.readcount = 0;
    CL_ParseLayout(&sb);
    SCR_ClearLayer(cl.layout[LAYER_LOADING], LAYER_LOADING);
    SCR_SetLayoutRoot(&root);
    tel_drawn[0] = '\0';
    SCR_LayoutDrawString(SCR_Frame(1), SCR_LayoutRect(SCR_Frame(1)));
    SCR_ClearLayoutLayer(LAYER_LOADING);
    SAFE_DELETE(cl.layout[LAYER_LOADING], MemFree);
    return tel_drawn;
}

TEST(client_layout, an_ellipsis_label_too_wide_for_its_frame_ends_in_three_dots) {
    /* 22 characters in room for 16: retail's own cut, the space before the dots kept. */
    T_STREQ(tel_draw_label("Next Payload Spawning:", UILABEL_ELLIPSIS), "Next Payload ...");
    /* A text that fits is drawn as it is. */
    T_STREQ(tel_draw_label("Next Payload", UILABEL_ELLIPSIS), "Next Payload");
    T_STREQ(tel_draw_label("Sixteen chars ok", UILABEL_ELLIPSIS), "Sixteen chars ok");
    /* A colour code takes no room and is never cut in half. */
    T_STREQ(tel_draw_label("|cffffcc00Next Payload Spawning:|r", UILABEL_ELLIPSIS), "|cffffcc00Next Payload ...");
    /* A multi-byte character is kept whole: "Nächste Ladung:" is 15 characters in 16 bytes, so it fits. */
    T_STREQ(tel_draw_label("N\xc3\xa4" "chste Ladung:", UILABEL_ELLIPSIS), "N\xc3\xa4" "chste Ladung:");
    T_STREQ(tel_draw_label("\xc3\xa4\xc3\xa4\xc3\xa4\xc3\xa4\xc3\xa4\xc3\xa4\xc3\xa4\xc3\xa4\xc3\xa4\xc3\xa4"
                           "\xc3\xa4\xc3\xa4\xc3\xa4\xc3\xa4\xc3\xa4\xc3\xa4\xc3\xa4", UILABEL_ELLIPSIS),
            "\xc3\xa4\xc3\xa4\xc3\xa4\xc3\xa4\xc3\xa4\xc3\xa4\xc3\xa4\xc3\xa4\xc3\xa4\xc3\xa4\xc3\xa4\xc3\xa4\xc3\xa4...");
    /* Without the flag the text is drawn whole, as every other label is. */
    T_STREQ(tel_draw_label("Next Payload Spawning:", 0), "Next Payload Spawning:");
}

/* menu_text_size.c — how large a text of the menu is: its font's file and pixels, its line's height, its frame.
 *
 * The layout (menu_render.c) asks it for a text whose FDF leaves the width or the height open, the message box
 * (menu_dialog.c) for the height of what it says. */
#include "menu_local.h"

static bool UI_TextHasLineBreak(cstring_t text) {
    for (cstring_t p = text ? text : ""; *p; p++) {
        if (*p == '\n' || *p == '\r') {
            return true;
        }
        if (*p == '|' && (p[1] == 'n' || p[1] == 'N')) {
            return true;
        }
    }
    return false;
}

cstring_t UI_FontFile(cstring_t name) {
    return Theme_String(name && *name ? name : "MasterFont", "Default");
}

uint32_t UI_FontPixelSize(float size) {
    return size > 0 ? (uint32_t)(size * 1000.0f + 0.5f) : 13;
}

/* Retail steps a wrapped FDF text one font height (its FrameFont size) per line: the German map description's 0.010
 * font steps 0.010, 24 px at 1440. The renderer's line box is the TrueType ascent + descent, 1.215 font heights for
 * FRIZQT__, so this scales the line advance down to the authored size. */
float UI_FontLineScale(refExport_t *renderer, font_t const *font, float size) {
    float const box = renderer->GetTextSize(&MAKE(drawText_t, .font = font, .text = "")).y;
    return size > 0.0f && box > 0.0f ? size / box : 1.0f;
}

/* The width and height of a TEXT or STRING frame: the FDF's own, and what the text takes where the FDF leaves one
 * open. */
vec2_t UI_TextFrameSize(frameDef_t const *frame) {
    vec2_t size = { frame->Width, frame->Height };
    bool const auto_width = size.x == 0, auto_height = size.y == 0;
    refExport_t *renderer = mi.GetRenderer();

    if (!frame->Text || !frame->Font.Index) return size;
    drawText_t dt = {
        .font = renderer ? renderer->LoadFont(UI_FontFile(frame->Font.Name),
                                              UI_FontPixelSize(frame->Font.Size)) : NULL,
        .text = frame->Text,
        .textWidth = size.x > 0 ? size.x : 0.0f,
        .lineHeight = 1.0f,
        .flags = (size.x > 0) ? DRAW_WORD_WRAP : 0,
    };
    if (dt.font)
        dt.lineHeight = UI_FontLineScale(renderer, dt.font, frame->Font.Size);
    vec2_t const text_size = renderer ? renderer->GetTextSize(&dt) : MAKE(vec2_t, 0, 0);
    if (auto_width) size.x = text_size.x;
    if (auto_height) {
        /*
         * FDF single-line labels are spaced from the declared
         * font size, not from the TrueType line box. FRIZQT's
         * metrics are taller than the requested size, and using
         * that height here makes chained labels drift away from
         * sibling controls. A label with a Width is single-line
         * too when its text fits: retail 1.29.2 stacks
         * SinglePlayerMenu's "PROFILE_NEW"/"PROFILE_LIST" (Width
         * 0.275, no Height) one font size tall, and the line box
         * put the profile list 0.007 lower than retail.
         */
        bool single = frame->Font.Size > 0.0f && !UI_TextHasLineBreak(frame->Text);
        if (single && !auto_width && renderer) {
            dt.flags = 0;
            single = renderer->GetTextSize(&dt).x <= size.x;
        }
        size.y = single ? frame->Font.Size : text_size.y;
    }
    return size;
}

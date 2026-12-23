#ifndef UI_CONTROL_EDITBOX_H
#define UI_CONTROL_EDITBOX_H

static float edit_scroll; /* how far left of its box the focused box's text stands (M_TextInput_Scroll) */

static frameDef_t *UI_CreateEditTextFrame(frameDef_t *frame) {
    frameDef_t *text_frame;
    frameDef_t const *template;

    if (!frame) {
        return NULL;
    }

    text_frame = UI_Spawn(FT_TEXT, frame);
    if (!text_frame) {
        return NULL;
    }

    snprintf(text_frame->Name,
             sizeof(text_frame->Name),
             "%.75sText",
             frame->Name[0] ? frame->Name : "EditBox");
    template = UI_FindFrame("StandardEditBoxTextTemplate");
    if (template) {
        text_frame->DecorateFileNames = template->DecorateFileNames;
        text_frame->Width = template->Width;
        text_frame->Height = template->Height;
        text_frame->Font = template->Font;
    }
    if (!text_frame->Font.Name[0]) {
        snprintf(text_frame->Font.Name, sizeof(text_frame->Font.Name), "MasterFont");
    }
    if (text_frame->Font.Size <= 0.0f) {
        text_frame->Font.Size = 0.015f;
    }
    if (!text_frame->Font.Color.a) {
        text_frame->Font.Color = COLOR32_WHITE;
    }
    text_frame->Font.Justification.Horizontal = FONT_JUSTIFYLEFT;
    text_frame->Font.Justification.Vertical = FONT_JUSTIFYMIDDLE;
    UI_SetAllPoints(text_frame);
    snprintf(frame->Edit.TextFrame, sizeof(frame->Edit.TextFrame), "%s", text_frame->Name);
    return text_frame;
}

static frameDef_t *UI_EditTextFrame(frameDef_t const *frame) {
    frameDef_t *text_frame;

    if (!frame) {
        return NULL;
    }
    text_frame = UI_FindChildFrame((frameDef_t *)frame, frame->Edit.TextFrame);
    if (!text_frame && frame->Edit.TextFrame[0]) {
        text_frame = UI_FindFrameNear(frame, frame->Edit.TextFrame);
    }
    if (!text_frame) {
        text_frame = UI_CreateEditTextFrame((frameDef_t *)frame);
    }
    return text_frame;
}

static cstring_t UI_EditText(frameDef_t const *frame) {
    frameDef_t *text_frame = UI_EditTextFrame(frame);
    return text_frame && text_frame->Text ? text_frame->Text : "";
}

static void UI_SetEditText(frameDef_t const *frame, cstring_t text) {
    frameDef_t *text_frame = UI_EditTextFrame(frame);

    if (!text_frame) {
        return;
    }
    UI_SetText(text_frame, "%s", text ? text : "");
    /* Previously only UI_FocusEdit initialized active_ti.cursor/anchor, so clearing a focused editbox (lobby chat
     * submit) left a stale caret past the new string end. Keep the live text-input cursor in sync. */
    if (active_edit == frame) {
        uint32_t const len = (uint32_t)strlen(UI_EditText(frame));
        active_ti.cursor = active_ti.anchor = len;
    }
}

static uint32_t UI_EditMaxChars(frameDef_t const *frame) {
    uint32_t max_chars = frame && frame->Edit.MaxChars ? frame->Edit.MaxChars : 255;
    return MIN(max_chars, sizeof(((frameDef_t *)frame)->TextStorage) - 1);
}

/* Map an edit box's FDF rect into window pixels so SDL/SteamOS docks the on-screen keyboard clear of it. */
static bool UI_EditPixelRect(frameDef_t const *frame, rect_t *out) {
    refExport_t *renderer = mi.GetRenderer();
    size2_t const win = renderer && renderer->GetWindowSize ? renderer->GetWindowSize() : MAKE(size2_t, 0, 0);
    rect_t const scene = UI_GetSceneRect();
    rect_t const *r = UI_LayoutRect(frame);
    if (!r || !win.width || !win.height || scene.w <= 0.0f || scene.h <= 0.0f) return false;
    *out = MAKE(rect_t,
                (r->x - scene.x) * (float)win.width / scene.w,
                (r->y - scene.y) * (float)win.height / scene.h,
                r->w * (float)win.width / scene.w,
                r->h * (float)win.height / scene.h);
    return true;
}

static void UI_FocusEdit(frameDef_t *frame) {
    if (!frame) {
        bool const was = active_edit != NULL;
        active_edit = NULL;
        drag_edit = NULL;
        active_ti.text = NULL;
        active_ti.size = 0;
        active_ti.max_chars = 0;
        active_ti.cursor = 0;
        active_ti.anchor = 0;
        if (was) mi.SetTextInput(false, NULL);
        return;
    }
    if (active_edit != frame) {
        frameDef_t *text_frame = UI_EditTextFrame(frame);
        active_edit = frame;
        edit_scroll = 0.0f;
        active_ti.text = text_frame ? text_frame->TextStorage : NULL;
        active_ti.size = text_frame ? sizeof(text_frame->TextStorage) : 0;
        active_ti.max_chars = UI_EditMaxChars(frame);
        active_ti.cursor = (uint32_t)strlen(UI_EditText(frame));
        active_ti.anchor = active_ti.cursor;
    }
    rect_t px;
    mi.SetTextInput(true, UI_EditPixelRect(frame, &px) ? &px : NULL);
}

bool M_EditKey(int key, uint32_t mods) {
    int result;

    if (!active_edit) {
        return false;
    }

    result = M_TextInput_KeyModified(&active_ti, key,
                                    (mods & KEY_MOD_SHIFT) != 0,
                                    (mods & KEY_MOD_CTRL) != 0);
    switch (result) {
        case MENU_TEXTINPUT_CONSUMED:
            return true;
        case MENU_TEXTINPUT_ENTER:
            return false;
        case MENU_TEXTINPUT_ESCAPE:
            UI_FocusEdit(NULL);
            return false;
        default:
            return false;
    }
}

void UI_EditTextInput(cstring_t text) {
    char filtered[256];

    if (!active_edit || !text) {
        return;
    }
    M_TextInput_Filter(text, filtered, sizeof(filtered));
    if (filtered[0]) {
        M_TextInput_Insert(&active_ti, filtered);
    }
}

/* The part of an edit box its text may fill. */
static rect_t UI_EditInner(frameDef_t const *frame, rect_t const *rect) {
    float const border = MAX(0.0f, frame->Edit.BorderSize);
    return MAKE(rect_t, rect->x + border + frame->Edit.TextOffset.x, rect->y + border + frame->Edit.TextOffset.y,
                MAX(0.0f, rect->w - border * 2.0f), MAX(0.0f, rect->h - border * 2.0f));
}

/* How the box's text is measured and its caret drawn: from the left of the box, or as far left of it as edit_scroll
 * says, and nothing outside the box. */
static drawText_t UI_EditStyle(frameDef_t const *frame, frameDef_t const *text_frame, rect_t const *inner) {
    float const left = active_edit == frame ? edit_scroll : 0.0f;
    return MAKE(drawText_t, .font = mi.GetRenderer()->LoadFont(UI_FontFile(text_frame->Font.Name),
                                                              UI_FontPixelSize(text_frame->Font.Size)),
                .rect = { inner->x - left, inner->y, inner->w + left, inner->h }, .textWidth = inner->w + left,
                .lineHeight = 1.33f, .halign = FONT_JUSTIFYLEFT, .valign = text_frame->Font.Justification.Vertical,
                .flags = DRAW_CLIP, .clip = *inner);
}

/* Resolve the nearest character boundary in the current edit text. */
static uint32_t UI_EditCursorAt(frameDef_t const *frame, float x) {
    refExport_t *renderer = mi.GetRenderer();
    frameDef_t *text_frame = UI_EditTextFrame(frame);
    rect_t const *rect = UI_LayoutRect(frame);
    cstring_t text = UI_EditText(frame);
    uint32_t const len = (uint32_t)strlen(text);
    float previous = 0.0f;
    if (!renderer || !text_frame || !rect) return len;
    rect_t const inner = UI_EditInner(frame, rect);
    drawText_t const style = UI_EditStyle(frame, text_frame, &inner);
    if (!style.font) return len;
    for (uint32_t n = 1; n <= len; ++n) {
        float const width = M_TextInput_Width(renderer, &style, text, n);
        if (x - style.rect.x < (previous + width) * 0.5f) return n - 1;
        previous = width;
    }
    return len;
}

static void UI_EditPointer(frameDef_t *frame, float x, bool extend) {
    uint32_t cursor;
    if (!frame) return;
    UI_FocusEdit(frame);
    cursor = UI_EditCursorAt(frame, x);
    active_ti.cursor = cursor;
    if (!extend) active_ti.anchor = cursor;
}

static void UI_DrawEditBox(frameDef_t const *frame, rect_t const *rect) {
    refExport_t *renderer = mi.GetRenderer();
    frameDef_t *text_frame = UI_EditTextFrame(frame);
    frameDef_t const *backdrop = UI_FindFrameNear(frame, frame->Control.Backdrop.Normal);
    rect_t const inner = UI_EditInner(frame, rect);
    cstring_t const text = UI_EditText(frame);
    bool const focused = active_edit == frame;
    drawText_t style, words;

    UI_DrawBackdropWithColor(backdrop, rect, frame->Color);
    if (!text_frame) {
        return;
    }
    style = UI_EditStyle(frame, text_frame, &inner);
    if (!style.font) return;
    /* The text is cut at the box and follows the caret. A long one ran on out of the box, over the map list (#2938). */
    if (focused) {
        edit_scroll = M_TextInput_Scroll(edit_scroll, M_TextInput_Width(renderer, &style, text, active_ti.cursor),
                                         inner.w - M_TextInput_Width(renderer, &style, "|", 1));
        style = UI_EditStyle(frame, text_frame, &inner);
    }

    /* Paint selected text before glyphs and the caret; the default is grey. */
    if (focused && M_TextInput_HasSelection(&active_ti)) {
        float const at[2] = {
            M_TextInput_Width(renderer, &style, text, MIN(active_ti.anchor, active_ti.cursor)),
            M_TextInput_Width(renderer, &style, text, MAX(active_ti.anchor, active_ti.cursor)),
        };
        renderer->DrawImageEx(&MAKE(drawImage_t,
            .texture = NULL, .shader = SHADER_UI, .alphamode = BLEND_MODE_BLEND,
            .screen = { style.rect.x + at[0], style.rect.y, at[1] - at[0], style.rect.h }, .uv = MAKE(rect_t, 0, 0, 1, 1),
            .color = frame->Edit.HighlightColor.a ? frame->Edit.HighlightColor : MAKE(color32_t, 120, 120, 120, 255),
            .flags = DRAW_CLIP, .clip = inner));
    }
    /* Retail edit boxes always write from the left: their FDF text frames (NewProfileEditBoxText, the Battle.net
     * account boxes) set no FontJustificationH, which parses as centre, yet 1.29.2 draws "ref" at the box's left. The
     * selection and caret here measure from the left too. */
    words = UI_FrameText(text_frame, &style.rect);
    words.halign = FONT_JUSTIFYLEFT, words.flags = DRAW_CLIP, words.clip = inner;
    if (text[0]) renderer->DrawText(&words);
    /* A box without a label says what it is for while it is empty (the map lists' search box, map_filter.c). */
    if (frame->Edit.Placeholder[0] && !focused && !text[0]) {
        words = style, words.text = frame->Edit.Placeholder, words.color = Theme_HintTextColor();
        renderer->DrawText(&words);
    }
    if (focused)
        M_DrawTextInputCursor(renderer, &style, text, active_ti.cursor,
                              frame->Edit.CursorColor.a ? frame->Edit.CursorColor : COLOR32_WHITE);
}

#endif

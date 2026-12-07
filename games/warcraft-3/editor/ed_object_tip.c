/*
 * ed_object_tip.c - the preview of a text with the game's codes (ed_object_tip.h,
 * docs/editor/object-tooltip-preview.md). World Editor 1.29.2 shows a tooltip as its source, "|cffffcc00Level 2|r",
 * in the dialog and in the field list; what the game draws is seen by starting the map. The preview draws the text
 * of the value dialog as the game's font code does (renderer/r_font.c): |c and eight hex digits set the colour, the
 * alpha ignored, |r takes it back, |n begins a line, a word that does not fit begins one. It has no text of its own.
 */
#include "ed_object_tip.h"
#include <ctype.h>
#include <stdio.h>

#define ED_TIP_WINDOW "objtip"
#define ED_TIP_DIALOG "objvalue" /* the value dialog's window (ed_object_ui.c), which the preview hangs under */
#define ED_TIP_BACK nk_rgb(12, 12, 12)    /* the game's tooltip is light text on near black: codes are picked for it */
#define ED_TIP_TEXT nk_rgb(255, 255, 255) /* the game's text colour without a code */

/* The text laid into box, a word (with the space after it) at a time, and drawn into out (NULL: only measured).
 * Returns the height the lines take. A code that is not whole, as while it is typed, is drawn as text. */
static float Ed_ObjTipLay(cstring_t text, struct nk_rect box, struct nk_command_buffer *out) {
    struct nk_user_font const *font = ed.nk->style.font;
    float const line = font->height + ed.nk->style.window.spacing.y;
    float x = box.x, y = box.y;
    struct nk_color col = ED_TIP_TEXT;
    for (cstring_t p = text; *p;) {
        char const code = p[0] == '|' ? (char)tolower((unsigned char)p[1]) : '\0';
        unsigned argb = 0;
        int hex = 0;
        if (code == 'n') {
            x = box.x, y += line, p += 2;
            continue;
        }
        if (code == 'r') {
            col = ED_TIP_TEXT, p += 2;
            continue;
        }
        if (code == 'c' && sscanf(p + 2, "%8x%n", &argb, &hex) == 1 && hex == 8) {
            col = nk_rgb((int)(argb >> 16 & 255), (int)(argb >> 8 & 255), (int)(argb & 255)), p += 10;
            continue;
        }
        int n = 1;
        while (p[n] && p[n] != '|' && p[n - 1] != ' ') n++;
        float const w = font->width(font->userdata, font->height, p, n);
        if (x > box.x && x + w > box.x + box.w) x = box.x, y += line;
        if (out) nk_draw_text(out, nk_rect(x, y, w, font->height), p, n, font, ED_TIP_BACK, col);
        x += w, p += n;
    }
    return y + font->height - box.y;
}

void Ed_ObjTipFrame(void) {
    struct nk_context *nk = ed.nk;
    struct nk_window const *dlg = nk_window_find(nk, ED_TIP_DIALOG);
    if (edoe.dialog != OD_FIELD || edoe.sel < 0 || edoe.field < 0 || !dlg) return;
    if (edoe.data[edoe.tab].fields[edoe.field].store != OBJ_STRING || !strchr(edoe.value, '|')) return;
    struct nk_style_window const *s = &nk->style.window;
    struct nk_vec2 const in = nk_vec2(s->padding.x + s->border, s->padding.y + s->border); /* window edge to content */
    struct nk_rect r = nk_rect(dlg->bounds.x, dlg->bounds.y + dlg->bounds.h, dlg->bounds.w, 0), box = r;
    box.w = r.w - 2 * in.x;
    float const h = Ed_ObjTipLay(edoe.value, box, NULL);
    r.h = h + 2 * in.y + s->spacing.y;
    nk_style_push_style_item(nk, &nk->style.window.fixed_background, nk_style_item_color(ED_TIP_BACK));
    if (nk_begin(nk, ED_TIP_WINDOW, r, NK_WINDOW_BORDER | NK_WINDOW_NO_SCROLLBAR | NK_WINDOW_NO_INPUT)) {
        nk_window_set_bounds(nk, ED_TIP_WINDOW, r); /* Nuklear keeps a window's first rectangle: the text grows */
        nk_layout_row_dynamic(nk, h, 1);
        if (nk_widget(&box, nk)) Ed_ObjTipLay(edoe.value, box, nk_window_get_canvas(nk));
    }
    nk_end(nk);
    nk_style_pop_style_item(nk);
    /* Nuklear makes a window the active one in the frame it is first begun, and when the pointer rests on it; the
     * dialog's text field would lose the keyboard to a window that takes no input. */
    nk_window_set_focus(nk, ED_TIP_DIALOG);
}

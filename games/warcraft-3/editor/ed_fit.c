/*
 * ed_fit.c - texts that fit where they are drawn (ed_fit.h, docs/editor/fit.md). World Editor's windows are laid out
 * for its own font and Windows keeps a tooltip on the screen; the editor draws with a wider font and Nuklear puts a
 * tooltip right of the pointer wherever that is, so the tooltip of a button at the window's right edge showed its
 * first letter.
 */
#include "ed_fit.h"

/* Nuklear's own tooltip (nk_tooltip_offset: the text's width and the popup's padding and border, the style's offset
 * from the pointer), with its right corner at the pointer instead of its left when it would not fit. */
void Ed_Tooltip(cstring_t text) {
    struct nk_window const *cur = ed.nk->current;
    /* only in the window Nuklear gives the pointer to (nk_widget_is_hovered's own test): a caller's rectangle test
     * passed under a window lying over its own, and the Trigger Editor's toolbar tooltips opened over a module
     * window docked on top (#1643, as the Outliner's badge did, #1497) */
    if (cur != ed.nk->active && !(cur->layout->type & NK_PANEL_SET_POPUP)) return;
    struct nk_style_window const *s = &ed.nk->style.window;
    float const w = Ed_TextWidth(text) + 2 * (s->popup_padding.x + s->popup_border);
    bool const left = ed.nk->input.mouse.pos.x + s->tooltip_offset.x + w > (float)ed.window.width;
    nk_tooltip_offset(ed.nk, text, left ? NK_TOP_RIGHT : NK_TOP_LEFT, nk_vec2(left ? -s->tooltip_offset.x : s->tooltip_offset.x, s->tooltip_offset.y));
}

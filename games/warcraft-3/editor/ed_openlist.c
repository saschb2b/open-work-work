/*
 * ed_openlist.c - the Open dialog's list by keyboard (docs/editor/open-list.md). World Editor 1.29.2 opens a map
 * with Windows' file dialog, where a typed name completes to a file and the arrow keys walk the list. The editor's
 * Open is a filter field over the game's map paths, and Return opened the filter's text itself: "UXAud" with one map
 * left in the list was "cannot open the file". Now one row of the list is always the chosen one, drawn selected:
 * the first match (the row the filter names exactly, when there is one) after the filter changed, moved by Up and
 * Down, and Return or OK opens it. The list is the editor's own, so this is no copy of a World Editor window.
 */
#include "ed_openlist.h"

static struct {
    PATHSTR filter;   /* the filter the choice was made for */
    PATHSTR pick;     /* the chosen row's path as last drawn; empty when the list is */
    int32_t row;      /* the chosen row, counted among the rows drawn; -1: the first match, set while drawing */
    int32_t step;     /* rows the arrow keys moved this frame */
    uint32_t rows;    /* rows drawn so far this frame */
    bool moved;       /* the keys moved the choice: the list scrolls to it */
} ed_ol;

void Ed_OpenListKeys(cstring_t filter) {
    struct nk_input *in = &ed.nk->input;
    ed_ol.step = nk_input_is_key_pressed(in, NK_KEY_DOWN) - nk_input_is_key_pressed(in, NK_KEY_UP);
    /* The field would move its caret to the text's start or end on these keys; they are the list's. */
    in->keyboard.keys[NK_KEY_UP].clicked = in->keyboard.keys[NK_KEY_DOWN].clicked = 0;
    /* ed.focus: the dialog has just opened, with whatever the last one left here */
    if (ed.focus || strcmp(ed_ol.filter, filter)) {
        snprintf(ed_ol.filter, sizeof(ed_ol.filter), "%s", filter);
        ed_ol.row = -1, ed_ol.moved = false;
    }
    ed_ol.rows = 0, ed_ol.pick[0] = '\0';
}

/* The first row drawn after the filter changed is the choice, unless a later one is the filter's exact path; a step
 * past the list's end is stopped in Ed_OpenListEnd, where the row count is known. */
bool Ed_OpenListRow(cstring_t path, bool exact) {
    int32_t const n = (int32_t)ed_ol.rows++;
    if (ed_ol.row < 0 || (exact && !ed_ol.step && !ed_ol.moved)) ed_ol.row = n;
    if (n == ed_ol.row) snprintf(ed_ol.pick, sizeof(ed_ol.pick), "%s", path);
    return n == ed_ol.row;
}

/* The keys' step takes effect here, for the next frame's rows, and the group scrolls so that row is inside it. As
 * Nuklear lays a group out (nk_panel_begin): the rows begin the group's padding below its top, a label's height and
 * the row spacing apart, and the group shows its height less the horizontal scroll bar's at its foot. */
void Ed_OpenListEnd(cstring_t id, float high) {
    struct nk_style_window const *s = &ed.nk->style.window;
    float const pitch = (float)ed.lay[LAY_LABEL].height + s->spacing.y, view = high - s->scrollbar_size.y;
    nk_uint x = 0, y = 0;
    if (!ed_ol.rows) ed_ol.row = -1;
    if (!ed_ol.rows || !ed_ol.step) return;
    ed_ol.row = MAX(0, MIN(ed_ol.row + ed_ol.step, (int32_t)ed_ol.rows - 1)), ed_ol.moved = true;
    nk_group_get_scroll(ed.nk, id, &x, &y);
    float const top = (float)ed_ol.row * pitch;
    if (top < (float)y) y = (nk_uint)top;
    else if (top + s->group_padding.y + pitch > (float)y + view) y = (nk_uint)(top + s->group_padding.y + pitch - view);
    nk_group_set_scroll(ed.nk, id, x, y);
}

cstring_t Ed_OpenListPick(cstring_t typed) { return ed_ol.pick[0] ? ed_ol.pick : typed; }

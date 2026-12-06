/*
 * ed_dialogkeys.c - Return and Tab in the dialogs (docs/editor/dialog-keys.md). World Editor's dialogs are Windows
 * dialogs: Return presses the default button wherever the keyboard is, Tab takes the keyboard to the next control
 * and selects a field's text, Shift+Tab goes back. Nuklear has neither, so the rule is here once, for every dialog:
 * Ed_Buttons (ed_ui.c) draws each dialog's buttons after its fields and asks Ed_DialogKeys.
 *
 * Nuklear numbers a window's fields in the order the frame makes them (win->edit.seq) and keeps the number of the one
 * with the keyboard (win->edit.name), so Tab is that number moved on. TODO: Windows' Tab also stops at buttons,
 * checkboxes and drop-downs, which Nuklear cannot give the keyboard; here it walks the fields only, and not those
 * inside a list (a group is a window of its own to Nuklear).
 */
#include "ed_dialogkeys.h"

#define ED_TAB_FIELDS 64 // fields of one dialog Tab walks: a bit each in the marks; Player Properties has 24, the most

static struct {
    nk_hash dialog;                /* the dialog Ed_DialogKeys last saw; 0: none was up */
    bool seen;                     /* it was asked this frame */
    uint64_t marks[FIELD_MARKS];   /* this frame's fields of each mark, a bit per field number */
    bool select, selecting;        /* Tab moved the keyboard: the next frame selects the field's text; it is doing so */
} ed_dk;

void Ed_FieldMark(edFieldMark_t mark) {
    uint32_t const seq = ed.nk->current->edit.seq; /* the field just made is seq - 1 */
    if (seq && seq <= ED_TAB_FIELDS) ed_dk.marks[mark] |= 1ull << (seq - 1);
}

/* Tab: the keyboard to the next field that can be edited, the one before with Shift, round the dialog's end; from
 * nowhere to the first (the last with Shift). A dialog with none keeps the keyboard where it is. */
static void Ed_TabField(struct nk_window *win, uint32_t count, uint64_t fixed) {
    bool const back = ed.nk->input.keyboard.keys[NK_KEY_SHIFT].down;
    uint32_t at = win->edit.active && win->edit.name < count ? win->edit.name : back ? 0 : count - 1;
    FOR_LOOP(k, count) {
        at = (at + (back ? count - 1 : 1)) % count;
        if (fixed >> at & 1) continue;
        win->edit.active = nk_true, win->edit.name = at, ed_dk.select = true;
        return;
    }
}

/* A dialog's first frame takes no key: the Return that opened it (the Object Editor's value dialog) would press its
 * OK. Nor does a dialog under an open drop-down, which Nuklear makes read-only. Return is not the button's while the
 * keyboard is in a field of several lines. */
bool Ed_DialogKeys(void) {
    struct nk_window *win = ed.nk->current;
    struct nk_input const *in = &ed.nk->input;
    uint64_t const fixed = ed_dk.marks[FIELD_READONLY], lines = ed_dk.marks[FIELD_LINES];
    uint32_t const count = MIN(win->edit.seq, ED_TAB_FIELDS);
    bool const fresh = ed_dk.dialog != win->name;
    bool const typing = win->edit.active && win->edit.name < count && (lines >> win->edit.name & 1);
    ed_dk.dialog = win->name, ed_dk.seen = true;
    memset(ed_dk.marks, 0, sizeof(ed_dk.marks));
    if (fresh || (win->layout->flags & NK_WINDOW_ROM)) return false;
    if (count && nk_input_is_key_pressed(in, NK_KEY_TAB)) Ed_TabField(win, count, fixed);
    return !typing && nk_input_is_key_pressed(in, NK_KEY_ENTER);
}

/* After Tab the field's text is selected, as Windows selects it: the frame after, the field that now has the keyboard
 * gets Nuklear's select-all key, pressed here after the frame's input was read and let go a frame later. The field
 * knows its own length; the dialog does not. A frame without a dialog forgets the last one, so it is new again. */
void Ed_DialogKeysFrame(void) {
    struct nk_key *all = &ed.nk->input.keyboard.keys[NK_KEY_TEXT_SELECT_ALL];
    if (ed_dk.selecting) all->down = nk_false, ed_dk.selecting = false;
    if (ed_dk.select) all->down = nk_true, all->clicked = 1, ed_dk.select = false, ed_dk.selecting = true;
    if (!ed_dk.seen) ed_dk.dialog = 0;
    ed_dk.seen = false;
}

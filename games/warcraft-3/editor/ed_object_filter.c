/*
 * ed_object_filter.c - the Object Editor's field filter and its "modified" views (ed_object_filter.h,
 * docs/editor/object-filter.md). A unit has about 270 fields in 1.29.2's UnitMetaData.slk, listed by label: Gold
 * Cost is about the 130th row, a dozen wheel flicks down. Unreal Engine 5's Details panel and Unity's Inspector put
 * a search field over their property lists, and UE5 a switch that shows only the changed properties; World Editor
 * 1.29.2 has neither (its one Find chooses objects in the tree, docs/editor/object-find.md). The texts are the
 * editor's own, from UI\OpenWorkWorkEditStrings.txt; the labels and ids filtered are World Editor's.
 */
/* strcasestr is a GNU extension that glibc declares only under _GNU_SOURCE (ed_object_find.c says why). */
#define _GNU_SOURCE
#include "ed_object_filter.h"
#include "ed_object_find.h"
#include "ed_own.h"
#include "editor/edp_theme.h"
#include <stdlib.h>
#include <string.h>

#define ED_OBJ_FILTER 64     // bytes; the filter's text: a label is "Category - Name", rarely past 40 bytes
#define ED_OBJ_HINT_PAD 4.0f // pixels; the hint's inset in the empty field, as the palettes' search field has it

static cstring_t const ed_obj_filter_keys[OF_COUNT] = {
    [OF_HINT] = "OWWSTRING_OE_FILTER",
    [OF_MENU] = "OWWSTRING_OE_FILTERMENU",
    [OF_MODIFIED] = "OWWSTRING_OE_MODIFIEDONLY",
    [OF_TREE] = "OWWSTRING_OE_TREEMODIFIED",
    [OF_NONE] = "OWWSTRING_OE_NOMATCH",
    [OF_UNDO_FIELD] = "OWWSTRING_OE_UNDO_FIELD",
    [OF_UNDO_OBJECT] = "OWWSTRING_OE_UNDO_OBJECT",
};

/* The filter's state: its text, the list's and the tree's switches, Ctrl+F's request for the keyboard and whether the
 * field had it in the last frame (the keys between two frames go to the text then). One for every tab and object, as
 * UE5's Details panel keeps its search while the selection changes. */
typedef struct {
    char query[ED_OBJ_FILTER];
    bool modified, tree, focus, typing;
    char text[OF_COUNT][ED_MAX_STRING];
} edObjFilter_t;

static edObjFilter_t edof;

/* Move each available common field once. The rest keep their localized order, and navigation, selection and
 * filtering still walk one list. Editions and custom metadata can legitimately have different sets of fields. */
static void Ed_ObjPinFields(stbIniCache_t const *ini, w3ObjKind_t tab) {
    cstring_t file = w3_obj_kinds[tab].file, ids = Stb_IniCacheFind(ini, "Common", file);
    uint32_t *order = edoe.order[tab], next = 0;
    if (!ids) fprintf(stderr, "editor: no common fields listed for %s\n", file);
    while (order && ids && *ids) {
        size_t const len = strcspn(ids, ",");
        uint32_t id;
        if (len != sizeof(id)) {
            fprintf(stderr, "editor: invalid common field in %s: %.*s\n", file, (int)len, ids);
        } else {
            memcpy(&id, ids, sizeof(id));
            for (uint32_t i = next; i < ARRAY_COUNT(edoe.data[tab].fields); i++) {
                uint32_t const at = order[i];
                if (edoe.data[tab].fields[at].id != id) continue;
                memmove(order + next + 1, order + next, (i - next) * sizeof(*order));
                order[next++] = at;
                break;
            }
        }
        ids += len + (ids[len] == ',');
    }
}

void Ed_ObjFilterLoad(void) {
    char *text = Ed_ReadText("UI\\OpenWorkWorkCommonFields.txt");
    stbIniCache_t ini = { 0 };
    if (text && Stb_IniCacheLoadBuffer(&ini, text)) {
        FOR_LOOP(k, W3O_KINDS) Ed_ObjPinFields(&ini, (w3ObjKind_t)k);
    } else fprintf(stderr, "editor: cannot load common fields, keeping alphabetical order\n");
    Stb_IniCacheFree(&ini), free(text);
    edof = (edObjFilter_t){ 0 };
    Ed_OwnTexts(ed_obj_filter_keys, edof.text, OF_COUNT);
}

/* A palette jump must reveal its target even after a previous search for a different object or field. */
void Ed_ObjFilterClear(void) {
    edof.query[0] = '\0';
    edof.tree = edof.modified = edof.focus = edof.typing = false;
}

cstring_t Ed_ObjFilterText(edObjFilterText_t t) { return edof.text[t]; }
cstring_t Ed_ObjFilterMenuText(void) { return edof.text[OF_MENU]; }
cstring_t Ed_ObjFilterQuery(void) { return edof.query; }
bool Ed_ObjFilterTyping(void) { return edoe.open && edof.typing; }

bool Ed_ObjChangedObj(edObj_t const *o) {
    objFile_t const *file = Ed_ObjFile(edoe.tab);
    objRecord_t const *r = file ? W3_ObjRecord(file, o->id) : NULL;
    return o->custom || (r && !IS_ARRAY_EMPTY(r->sets) && ARRAY_COUNT(r->sets[0].mods));
}

bool Ed_ObjFilterObj(edObj_t const *o) { return !edof.tree || Ed_ObjChangedObj(o); }

/* Each word of the filter's text is in the row's label as the list shows it (in raw data with the id before it) or in
 * its field id, whatever the case: "gold" finds "Stats - Gold Cost", "stats gold" too, "ugol" its id. TODO: only
 * ASCII letters lose their case, as Find's (ed_object_find.c). */
bool Ed_ObjFilterKeeps(edObj_t const *o, uint32_t field, uint32_t level) {
    w3ObjField_t const *f = &edoe.data[edoe.tab].fields[field];
    char label[3 * ED_MAX_STRING + 8], id[5], word[ED_OBJ_FILTER];
    if (edof.modified && !Ed_ObjModified(o, f, level)) return false;
    if (!edof.query[0]) return true;
    Ed_ObjFieldText(field, level, label, sizeof(label));
    snprintf(id, sizeof(id), "%.4s", (char const *)&f->id);
    for (cstring_t q = edof.query + strspn(edof.query, " "); *q; q += strspn(q, " ")) {
        size_t const len = strcspn(q, " ");
        snprintf(word, sizeof(word), "%.*s", (int)len, q), q += len;
        if (!strcasestr(label, word) && !strcasestr(id, word)) return false;
    }
    return true;
}

void Ed_ObjFilterNone(uint32_t rows) {
    if (rows || edoe.sel < 0 || (!edof.query[0] && !edof.modified)) return;
    nk_layout_row_dynamic(ed.nk, (float)ed.lay[LAY_LABEL].height, 1);
    nk_label_colored(ed.nk, edof.text[OF_NONE], NK_TEXT_LEFT, Edp_Theme()->text_muted);
}

void Ed_ObjFilterFocus(void) { edof.focus = edoe.front = true; }

/* Nuklear makes the window under a resting pointer the active one and gives input only to the topmost window (any
 * other is read only), so the filter lost the keyboard to the Outliner or the toolbar under the pointer the frame
 * after Ctrl+F. While it has the keyboard the window stays in front, as a dialog does (ed_ui.c's Ed_DialogBegin); a
 * click elsewhere takes the caret out of the field and ends this. */
void Ed_ObjFilterHold(void) {
    if ((edof.typing || edof.focus) && nk_window_find(ed.nk, "objects")) nk_window_set_focus(ed.nk, "objects");
}

/* The keys a text takes: every key without Ctrl or Alt but the window's Up, Down and Enter, and with Ctrl those that
 * edit or choose text (as Nuklear's SDL backend maps them); any other with Ctrl is the editor's (Ctrl+S, Ctrl+Q). */
bool Ed_ObjFilterKey(SDL_Event const *e) {
    static SDL_Keycode const text[] = { SDLK_a, SDLK_c, SDLK_v, SDLK_x, SDLK_z, SDLK_y, SDLK_BACKSPACE, SDLK_DELETE,
                                        SDLK_LEFT, SDLK_RIGHT, SDLK_HOME, SDLK_END };
    SDL_Keycode const sym = e->key.keysym.sym;
    if (!Ed_ObjFilterTyping()) return false;
    if (!(e->key.keysym.mod & (KMOD_CTRL | KMOD_ALT))) return sym != SDLK_UP && sym != SDLK_DOWN && sym != SDLK_RETURN;
    FOR_LOOP(i, sizeof(text) / sizeof(*text)) if (text[i] == sym) return true;
    return false;
}

bool Ed_ObjFilterCtrlF(SDL_Event const *e) {
    uint16_t const mod = e->key.keysym.mod;
    if (!edoe.open || e->key.keysym.sym != SDLK_f || !(mod & KMOD_CTRL) || (mod & KMOD_SHIFT)) return false;
    Ed_ObjFilterFocus();
    return true;
}

/* The filter's field in the row's next cell: Ctrl+F's focus with the whole text chosen (typing replaces it, as in a
 * Windows dialog's first field), the hint while it is empty and has no caret, and whether it has the keyboard. */
static void Ed_ObjFilterField(void) {
    struct nk_context *nk = ed.nk;
    struct nk_window *win = nk->current;
    struct nk_rect const r = nk_widget_bounds(nk);
    nk_hash const seq = win->edit.seq;
    if (edof.focus) {
        nk_edit_focus(nk, NK_EDIT_FIELD), edof.focus = false;
        win->edit.sel_start = 0, win->edit.sel_end = win->edit.cursor = nk_utf_len(edof.query, (int)strlen(edof.query));
    }
    nk_flags const fl = nk_edit_string_zero_terminated(nk, NK_EDIT_FIELD, edof.query, sizeof(edof.query), NULL);
    /* Not whether the window is the active one: Nuklear makes the window under a resting pointer active, and the text
     * still goes to the field (a click anywhere else takes the caret out of it). */
    edof.typing = win->edit.active && win->edit.name == seq;
    if (edof.query[0] || (fl & NK_EDIT_ACTIVE)) return;
    /* nk_draw_text draws from the rectangle's top: the line centred in the field, where the edit draws its text */
    float const fh = nk->style.font->height;
    struct nk_rect const in = nk_rect(r.x + 2 * ED_OBJ_HINT_PAD, r.y + (r.h - fh) / 2, r.w - 3 * ED_OBJ_HINT_PAD, fh);
    cstring_t const hint = edof.text[OF_HINT];
    nk_draw_text(nk_window_get_canvas(nk), in, hint, (int)strlen(hint), nk->style.font, nk_rgba(0, 0, 0, 0),
                 Edp_Theme()->text_muted);
}

/* The row's cells: over the tree its switch, as wide as the tree pane; over the list the filter, a button that empties
 * it while it holds a text, and the list's switch as wide as its text and box. */
float Ed_ObjFilterRow(void) {
    struct nk_context *nk = ed.nk;
    float const h = (float)ed.lay[LAY_LABEL].height, sp = nk->style.window.spacing.x;
    float const w = nk_window_get_content_region(nk).w, tree = (w - sp) * ED_OBJ_TREE;
    float const box = Ed_TextWidth(edof.text[OF_MODIFIED]) + h + 4 * nk->style.checkbox.padding.x;
    bool const has = edof.query[0] != '\0';
    float const field = w - tree - box - 2 * sp - (has ? h + sp : 0);
    nk_bool on[2] = { edof.tree, edof.modified };
    nk_layout_row_begin(nk, NK_STATIC, h, has ? 4 : 3);
    nk_layout_row_push(nk, tree);
    nk_checkbox_label(nk, edof.text[OF_TREE], &on[0]);
    nk_layout_row_push(nk, MAX(field, h));
    Ed_ObjFilterField();
    if (has) nk_layout_row_push(nk, h);
    if (has && nk_button_label(nk, "\xc3\x97")) edof.query[0] = '\0'; /* U+00D7, as the tabs' and panels' close */
    nk_layout_row_push(nk, box);
    nk_checkbox_label(nk, edof.text[OF_MODIFIED], &on[1]);
    nk_layout_row_end(nk);
    edof.tree = on[0], edof.modified = on[1];
    return h + nk->style.window.spacing.y;
}

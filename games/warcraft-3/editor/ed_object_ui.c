/*
 * ed_object_ui.c - World Editor's Object Editor window (ed_object.h, docs/editor/object-editor.md): a window of
 * WorldEditLayout.txt's [ObjectEditor] Dlg_Size that can be moved, sized and closed, with its Edit menu, a tab per kind
 * (Tabs_Pos, the panes from Pane_Pos down), the tab's objects as a tree on the left and the chosen object's fields on
 * the right; the value dialog ([StringDialog], a check box, a drop-down or a check box per flag) and the new object
 * dialog ([NewObjectDialog]). ed_object.c holds the data and makes the edits.
 */
#include "ed_object_find.h"
#include "ed_workspace.h"
#include "ed_object_limits.h"
#include "ed_escape.h"
#include "ed_object_tip.h"
#include <limits.h>
#include "ed_object_newid.h"
#include "ed_object_filter.h"
#include "ed_object_mark.h"
#include "ed_object_names.h"
#include "ed_object_pick.h"
#include "ed_assetcheck.h"

/* TODO: World Editor 1.29.2's Object Editor is a window of its own code: its tree's indent, the share of the tree and
 * the field list (ED_OBJ_TREE), the colour of a changed value and its keys are not in its data, and these are not
 * compared. A tree level's indent is its mark's cell, a row high, and the gap after it: a child's mark and an
 * object's name stand under their node's name. */
#define ED_OBJ_TAB_PAD 8.0f    // pixels; room each side of a tab's text
#define ED_OBJ_MENU_PAD 24.0f  // pixels; room in the Edit menu beside its longest item and keys
#define ED_OBJ_MAX_ROWS 4096   // field list rows: 1.29.2's UnitMetaData.slk has 267 rows, DoodadMetaData.slk's 35
                               // repeat at most 10 times, 8 of UpgradeMetaData.slk's 37 for at most 100 levels; an
                               // ability of 100 levels has 14 leveled fields of every ability and up to 9 of its own
#define ED_OBJ_MAX_CHOICES 256 // choices a value dialog offers: 1.29.2's longest type, upgradeEffect, has 33

/* An item of the Object Editor's menus: its string (a tab's when kind, else shared), its key and the modifiers held
 * with it (KMOD_CTRL, KMOD_SHIFT), what it does and when it can; on: a toggle's state, which the menu shows as a
 * check box (NULL for a command); own: one of the editor's own strings in place of text (NULL: text). */
typedef struct {
    uint32_t text;
    bool kind;
    SDL_Keycode key;
    uint16_t mods;
    void (*run)(void);
    bool (*can)(void);
    bool (*on)(void);
    cstring_t (*own)(void);
} edObjItem_t;

/* A menu of the window's menu bar: its title, a string of the shell, and its items. */
typedef struct {
    edString_t title;
    edObjItem_t const *items;
    uint32_t count;
} edObjMenu_t;

static void Ed_ObjCmdNew(void);
static void Ed_ObjCmdDelete(void) { Ed_ObjDelete(); }
static void Ed_ObjCmdCopy(void) { edoe.copied = edoe.objs[edoe.sel].id, edoe.copy_kind = edoe.tab; }
static void Ed_ObjCmdPaste(void) { Ed_ObjPaste(); }
static void Ed_ObjCmdResetSel(void) { Ed_ObjResetObject(); }
static void Ed_ObjCmdModify(void);
static void Ed_ObjCmdModifyFree(void);
static cstring_t Ed_ObjFreeText(void) { return Ed_ObjLimitText(OL_MODIFY); }
static void Ed_ObjCmdReset(void);
static bool Ed_ObjHasSel(void) { return edoe.sel >= 0; }
static bool Ed_ObjHasCustom(void) { return edoe.sel >= 0 && edoe.objs[edoe.sel].custom; }
static bool Ed_ObjCanNew(void) { return ARRAY_COUNT(edoe.objs) && !edoe.objs[0].custom; }
static bool Ed_ObjCanPaste(void) { return edoe.copied && edoe.copy_kind == edoe.tab; }
static bool Ed_ObjHasField(void) { return edoe.sel >= 0 && edoe.field >= 0; }
static bool Ed_ObjHasWindow(void) { return edoe.open; }
static bool Ed_ObjFieldChanged(void);
static bool Ed_ObjHasLimits(void);
static bool Ed_ObjHasChanges(void);

/* TODO: World Editor 1.29.2's accelerators are in its code, not its data, and its Object Editor's menus could not be
 * read from it running (docs/editor/object-find.md): Enter, Delete, Ctrl+C, Ctrl+V, Ctrl+Shift+F, Ctrl+G,
 * Ctrl+Shift+G and Ctrl+D are the editor's. Ctrl+F goes into the field filter (docs/editor/object-filter.md), as it
 * does into UE5's Details panel's search; Find, which chooses objects, has Shift with it. F3 is not Find Next: World
 * Editor's Module menu gives it to the Terrain Editor. The Find items stand between Paste and Modify Field, where
 * World Editor's menu has them, the filter's item before them. */
static edObjItem_t const ed_obj_edit[] = {
    { OK_NEW, true, 0, 0, Ed_ObjCmdNew, Ed_ObjCanNew },
    { OK_DELETE, true, SDLK_DELETE, 0, Ed_ObjCmdDelete, Ed_ObjHasCustom },
    { OK_RESETSEL, true, 0, 0, Ed_ObjCmdResetSel, Ed_ObjHasChanges },
    { OK_COPY, true, SDLK_c, KMOD_CTRL, Ed_ObjCmdCopy, Ed_ObjHasSel },
    { OK_PASTE, true, SDLK_v, KMOD_CTRL, Ed_ObjCmdPaste, Ed_ObjCanPaste },
    { OT_FIND, false, SDLK_f, KMOD_CTRL, Ed_ObjFilterFocus, Ed_ObjHasWindow, NULL, Ed_ObjFilterMenuText },
    { OT_FIND, false, SDLK_f, KMOD_CTRL | KMOD_SHIFT, Ed_ObjFindOpen, Ed_ObjCanFind },
    { OT_FINDNEXT, false, SDLK_g, KMOD_CTRL, Ed_ObjFindNext, Ed_ObjCanFindAgain },
    { OT_FINDPREV, false, SDLK_g, KMOD_CTRL | KMOD_SHIFT, Ed_ObjFindPrev, Ed_ObjCanFindAgain },
    { OT_MODIFY, false, SDLK_RETURN, 0, Ed_ObjCmdModify, Ed_ObjHasField },
    { OT_MODIFY, false, SDLK_RETURN, KMOD_SHIFT, Ed_ObjCmdModifyFree, Ed_ObjHasLimits, NULL, Ed_ObjFreeText },
    { OT_RESET, false, 0, 0, Ed_ObjCmdReset, Ed_ObjFieldChanged },
};

static edObjItem_t const ed_obj_view[] = {
    { OT_RAW, false, SDLK_d, KMOD_CTRL, Ed_ObjToggleRaw, Ed_ObjHasWindow, Ed_ObjIsRaw },
};

static edObjMenu_t const ed_obj_menus[] = {
    { S_MENU_EDIT, ed_obj_edit, sizeof(ed_obj_edit) / sizeof(*ed_obj_edit) },
    { S_MENU_VIEW, ed_obj_view, sizeof(ed_obj_view) / sizeof(*ed_obj_view) },
};

/* The suffixes of the UnitEditorData.txt types whose fields hold several choices, a check box each. TODO: World
 * Editor 1.29.2 tells them apart in its code; these are the 1.29.2 types' names (targetList, morphFlags ...). */
static cstring_t const ed_obj_multi[] = { "List", "Flags" };

static uint32_t ed_obj_rows[ED_OBJ_MAX_ROWS][2]; /* the field list: field and level */
static uint32_t ed_obj_leveled[ED_OBJ_MAX_ROWS]; /* the chosen object's fields that have a value per level */
static bool ed_obj_reveal; /* Up or Down chose a row: the next frame scrolls the list so that it shows */
static bool ed_obj_show;   /* Find chose an object: the next frame scrolls the tree so that it shows */

static cstring_t Ed_ObjItemText(edObjItem_t const *it) {
    return it->own ? it->own() : it->kind ? edoe.text[edoe.tab][it->text] : edoe.shared[it->text];
}
static edObj_t const *Ed_ObjSel(void) { return edoe.sel >= 0 ? &edoe.objs[edoe.sel] : NULL; }
static w3ObjField_t const *Ed_ObjSelField(void) { return &edoe.data[edoe.tab].fields[edoe.field]; }

static bool Ed_ObjFieldChanged(void) {
    return Ed_ObjHasField() && Ed_ObjModified(Ed_ObjSel(), Ed_ObjSelField(), edoe.level);
}

static bool Ed_ObjHasChanges(void) {
    objFile_t const *file = Ed_ObjFile(edoe.tab);
    objRecord_t const *r = edoe.sel >= 0 && file ? W3_ObjRecord(file, edoe.objs[edoe.sel].id) : NULL;
    return r && !IS_ARRAY_EMPTY(r->sets) && ARRAY_COUNT(r->sets[0].mods);
}

/* The chosen object's field list: each field it shows by label, a doodad's repeated one once per variation, then an
 * upgrade's leveled fields, by label, once for each of its levels (as the labels sort, their level first), each row
 * the filter keeps (ed_object_filter.c); logged past the rows kept. TODO: World Editor 1.29.2's order of the leveled
 * rows is its code's, not compared. */
static uint32_t Ed_ObjRows(void) {
    edObj_t const *o = Ed_ObjSel();
    w3ObjData_t const *d = &edoe.data[edoe.tab];
    uint32_t n = 0, leveled = 0;
    FOR_LOOP(i, o && edoe.order[edoe.tab] ? ARRAY_COUNT(d->fields) : 0) {
        uint32_t const f = edoe.order[edoe.tab][i], columns = W3_ObjColumns(d, &d->fields[f]);
        if (!Ed_ObjFieldShown(o, &d->fields[f])) continue;
        if (W3_ObjLeveled(d, &d->fields[f])) {
            if (leveled < ED_OBJ_MAX_ROWS) ed_obj_leveled[leveled++] = f;
            continue;
        }
        for (uint32_t l = columns > 1 ? 1 : 0; l <= (columns > 1 ? columns : 0); l++) {
            if (!Ed_ObjFilterKeeps(o, f, l)) continue;
            if (n == ED_OBJ_MAX_ROWS) return fprintf(stderr, "editor: the list keeps %d rows\n", ED_OBJ_MAX_ROWS), n;
            ed_obj_rows[n][0] = f, ed_obj_rows[n][1] = l, n++;
        }
    }
    for (uint32_t l = 1; leveled && l <= Ed_ObjLevels(o); l++) {
        FOR_LOOP(i, leveled) {
            if (!Ed_ObjFilterKeeps(o, ed_obj_leveled[i], l)) continue;
            if (n == ED_OBJ_MAX_ROWS) return fprintf(stderr, "editor: the list keeps %d rows\n", ED_OBJ_MAX_ROWS), n;
            ed_obj_rows[n][0] = ed_obj_leveled[i], ed_obj_rows[n][1] = l, n++;
        }
    }
    return n;
}

static void Ed_ObjCmdNew(void) {
    edObj_t const *o = Ed_ObjSel();
    edoe.choice = o && !o->custom ? edoe.sel : 0;
    snprintf(edoe.value, sizeof(edoe.value), "%s", edoe.objs[edoe.choice].name);
    edoe.dialog = OD_NEW, ed.dialog = DLG_OBJECT, edoe.focus = true;
    Ed_ObjNewIdOpen();
}

/* A field's value as its dialog edits it: a text as the list shows it (a war3map.wts reference's text, a WESTRING_
 * key's string), a choice's data, a number. */
static void Ed_ObjEdited(char *out, size_t size) {
    w3ObjField_t const *f = Ed_ObjSelField();
    char value[W3O_MAX_VALUE];
    if (!Ed_ObjValue(Ed_ObjSel(), f, edoe.level, value, sizeof(value))) value[0] = '\0';
    if (f->store == OBJ_STRING && !strncmp(value, "WESTRING_", 9)) Ed_ObjShown(f, value, out, size);
    else snprintf(out, size, "%s", value);
}

static void Ed_ObjCmdModify(void) {
    Ed_ObjEdited(edoe.value, sizeof(edoe.value));
    edoe.dialog = OD_FIELD, ed.dialog = DLG_OBJECT, edoe.focus = true, edoe.free = false;
    if (Ed_PickTakes(Ed_ObjSelField()->type)) Ed_PickOpen(); /* an icon or a model: the asset picker */
}

/* The chosen field is a number with a limit: the edit without limits has something to lift. */
static bool Ed_ObjHasLimits(void) {
    cstring_t lim[2];
    return Ed_ObjHasField() && Ed_ObjLimits(Ed_ObjSel(), Ed_ObjSelField(), lim);
}

/* World Editor's Shift: the value dialog for a number that keeps to no limits. */
static void Ed_ObjCmdModifyFree(void) { Ed_ObjCmdModify(), edoe.free = true; }

static void Ed_ObjCmdReset(void) { Ed_ObjResetField(Ed_ObjSel(), Ed_ObjSelField(), edoe.level); }

void Ed_ObjReveal(void) { ed_obj_show = true; }

bool Ed_ObjEditField(uint32_t id, uint32_t level) {
    w3ObjData_t const *d = &edoe.data[edoe.tab];
    w3ObjField_t const *f = W3_ObjField(d, id);
    edObj_t const *o = Ed_ObjSel();
    if (!o || !f || !Ed_ObjFieldShown(o, f)) return false;
    /* a row the list has (Ed_ObjRows): a level or a column counts from 1, a plain field's row is 0 */
    uint32_t const cols = W3_ObjColumns(d, f), top = W3_ObjLeveled(d, f) ? Ed_ObjLevels(o) : cols > 1 ? cols : 0;
    if (top ? level < 1 || level > top : level) return false;
    edoe.field = (int32_t)(f - d->fields), edoe.level = level, ed_obj_reveal = true;
    Ed_ObjCmdModify();
    return true;
}

/* The keys of the menus' items and Up and Down along the field list, while the window is the active one. */
bool Ed_ObjShortcut(SDL_Event const *e) {
    SDL_Keycode const sym = e->key.keysym.sym;
    bool const ctrl = e->key.keysym.mod & KMOD_CTRL, shift = e->key.keysym.mod & KMOD_SHIFT;
    if (Ed_ObjFilterKey(e)) return true; /* the filter's text: Delete deletes a letter, not the object */
    if (!edoe.open || (!nk_window_is_active(ed.nk, "objects") && !Ed_ObjFilterTyping())) return false;
    FOR_LOOP(m, sizeof(ed_obj_menus) / sizeof(*ed_obj_menus)) FOR_LOOP(i, ed_obj_menus[m].count) {
        edObjItem_t const *it = &ed_obj_menus[m].items[i];
        if (it->key != sym || !(it->mods & KMOD_CTRL) != !ctrl || !(it->mods & KMOD_SHIFT) != !shift || !it->can())
            continue;
        it->run();
        return true;
    }
    if ((sym != SDLK_UP && sym != SDLK_DOWN) || ctrl || edoe.sel < 0) return false;
    uint32_t const n = Ed_ObjRows();
    int32_t at = -1;
    FOR_LOOP(i, n) if ((int32_t)ed_obj_rows[i][0] == edoe.field && ed_obj_rows[i][1] == edoe.level) at = (int32_t)i;
    at = sym == SDLK_UP ? MAX(at - 1, 0) : MIN(at + 1, (int32_t)n - 1);
    if (at >= 0) edoe.field = (int32_t)ed_obj_rows[at][0], edoe.level = ed_obj_rows[at][1], ed_obj_reveal = true;
    return true;
}

/* The field list scrolled so far that the chosen row shows in its view pixels of height: an upgrade of ten levels has
 * about a hundred rows, and Up and Down walk past the pane's end. Called in the window, before the list's group. */
static void Ed_ObjFieldReveal(float view) {
    struct nk_context *nk = ed.nk;
    float const pitch = (float)ed.lay[LAY_LABEL].height + nk->style.window.spacing.y;
    uint32_t const n = Ed_ObjRows();
    nk_uint x = 0, y = 0;
    ed_obj_reveal = false;
    FOR_LOOP(i, n) {
        if ((int32_t)ed_obj_rows[i][0] != edoe.field || ed_obj_rows[i][1] != edoe.level) continue;
        /* The column heads are the first row; the row's end counts the group's padding above and below. */
        float const top = (float)(i + 1) * pitch, end = top + pitch + 2 * nk->style.window.group_padding.y;
        nk_group_get_scroll(nk, "objfields", &x, &y);
        if (top < (float)y) y = (nk_uint)top;
        else if (end > (float)y + view) y = (nk_uint)(end - view);
        nk_group_set_scroll(nk, "objfields", x, y);
        return;
    }
}

/* One item of an open menu: its text, a toggle as a check box, and its keys as World Editor writes them. */
static void Ed_ObjMenuItem(edObjItem_t const *it) {
    struct nk_context *nk = ed.nk;
    char keys[3 * ED_MAX_STRING] = "";
    bool const can = it->can();
    cstring_t const key = it->key == SDLK_DELETE ? Ed_Text(S_HOTKEY_DELETE) : SDL_GetKeyName(it->key);
    cstring_t const ctrl = it->mods & KMOD_CTRL ? Ed_Text(S_HOTKEY_CTRL) : "";
    if (it->key) snprintf(keys, sizeof(keys), "%s%s%s", ctrl, it->mods & KMOD_SHIFT ? edoe.shared[OT_SHIFT] : "", key);
    nk_bool on = it->on && it->on();
    nk_layout_row(nk, NK_DYNAMIC, (float)ed.lay[LAY_LABEL].height, 2, (float[]){ 0.7f, 0.3f });
    if (!can) Ed_Grey(true);
    bool const hit = it->on ? nk_checkbox_label(nk, Ed_ObjItemText(it), &on)
                            : nk_menu_item_label(nk, Ed_ObjItemText(it), NK_TEXT_LEFT);
    nk_label(nk, keys, NK_TEXT_RIGHT);
    if (!can) Ed_Grey(false);
    if (hit && can) it->run();
}

/* The window's menu bar: the Edit menu, World Editor's Object Editor's items for the tab, and the View menu. */
static void Ed_ObjMenu(void) {
    struct nk_context *nk = ed.nk;
    uint32_t const menus = sizeof(ed_obj_menus) / sizeof(*ed_obj_menus);
    float const row = (float)ed.lay[LAY_LABEL].height + nk->style.window.spacing.y;
    nk_menubar_begin(nk);
    nk_layout_row_begin(nk, NK_STATIC, ED_MENU_H - 2 * nk->style.window.padding.y, (int)menus);
    FOR_LOOP(m, menus) {
        edObjMenu_t const *menu = &ed_obj_menus[m];
        float wide = 0;
        FOR_LOOP(i, menu->count) wide = MAX(wide, Ed_TextWidth(Ed_ObjItemText(&menu->items[i])));
        nk_layout_row_push(nk, Ed_TextWidth(Ed_Text(menu->title)) + 2 * ED_OBJ_TAB_PAD);
        if (!nk_menu_begin_label(nk, Ed_Text(menu->title), NK_TEXT_CENTERED,
                                 nk_vec2(2 * wide + ED_OBJ_MENU_PAD, menu->count * row + 2 * ED_OBJ_MENU_PAD)))
            continue;
        Ed_EscapePopup();
        FOR_LOOP(i, menu->count) Ed_ObjMenuItem(&menu->items[i]);
        nk_menu_end(nk);
    }
    nk_layout_row_end(nk);
    nk_menubar_end(nk);
}

/* The tabs along Tabs_Pos, as high as the panes start below them, each its text's width and a pad each side. */
static void Ed_ObjTabs(void) {
    struct nk_context *nk = ed.nk;
    float const h = (float)(ed.parts[PART_OE_PANE].y - ed.parts[PART_OE_TABS].y);
    nk_layout_row_begin(nk, NK_STATIC, h, W3O_KINDS);
    FOR_LOOP(k, W3O_KINDS) {
        nk_layout_row_push(nk, Ed_TextWidth(edoe.text[k][OK_TAB]) + 2 * ED_OBJ_TAB_PAD);
        if (nk_select_label(nk, edoe.text[k][OK_TAB], NK_TEXT_CENTERED, edoe.tab == k)) Ed_ObjTab(k);
    }
    nk_layout_row_end(nk);
}

/* The tree scrolled so far that the row about to be drawn shows whole in the pane: Find chooses objects anywhere in
 * the tree. The pane's scroll is the group's own, which the next frame draws with. */
static void Ed_ObjTreeShow(void) {
    struct nk_panel const *pane = ed.nk->current->layout;
    struct nk_rect const row = nk_widget_bounds(ed.nk), view = pane->clip;
    float const over = row.y + row.h - (view.y + view.h);
    ed_obj_show = false;
    if (row.y < view.y) *pane->offset_y -= (nk_uint)MIN(view.y - row.y, (float)*pane->offset_y);
    else if (over > 0) *pane->offset_y += (nk_uint)over;
}

/* One tree row, indented by its depth: a node, its open or closed mark (symbol) in a flat button a row square before
 * its text, or an object (o, symbol -1), with the changed bar when the map changes a standard one. True when clicked,
 * on the mark or the text. The mark was the selectable's own, with the text right-aligned in a cell Ed_TextWidth
 * wide, and Nuklear drew the mark over the first letter ("tandard Units"). */
static bool Ed_ObjTreeRow(uint32_t depth, cstring_t text, int symbol, edObj_t const *o) {
    struct nk_context *nk = ed.nk;
    struct nk_style_button flat = nk->style.button;
    float const pad = nk->style.selectable.padding.x, h = (float)ed.lay[LAY_LABEL].height;
    float const sp = nk->style.window.spacing.x, indent = depth * (h + sp);
    bool const chosen = o && edoe.sel == (int32_t)(o - edoe.objs);
    bool hit = false;
    flat.border = 0, flat.padding = nk_vec2(h / 4, h / 4);
    flat.normal = flat.hover = flat.active = nk_style_item_color(nk->style.window.background);
    nk_layout_row_begin(nk, NK_STATIC, h, 3);
    nk_layout_row_push(nk, indent), nk_spacing(nk, 1);
    if (symbol >= 0) nk_layout_row_push(nk, h), hit = nk_button_symbol_styled(nk, &flat, (enum nk_symbol_type)symbol);
    /* an object's name to the pane's edge: the indent's cell and its gap before it (a gap more made a scroll bar) */
    nk_layout_row_push(nk, o ? MAX(nk_window_get_content_region(nk).w - indent - sp, h) : Ed_TextWidth(text) + 4 * pad);
    struct nk_rect const row = nk_widget_bounds(nk);
    if (chosen && ed_obj_show) Ed_ObjTreeShow();
    hit |= nk_select_label(nk, text, NK_TEXT_LEFT, chosen) != chosen;
    if (o && !o->custom && Ed_ObjChangedObj(o)) Ed_ObjMarkBar(row);
    nk_layout_row_end(nk);
    return hit;
}

/* The tree: each root, the nodes under it whose objects the tab has, the objects under the open ones. A click on a
 * node opens or closes it, on an object chooses it. */
static void Ed_ObjTree(void) {
    char text[2 * ED_MAX_STRING + 16]; /* a name and, in raw data, its ids before it */
    FOR_LOOP(root, 2) {
        edObj_t const top = { .custom = root };
        uint32_t const key = Ed_ObjKey(&top, 0);
        bool const open = Ed_ObjIsOpen(key);
        Ed_ObjNode(&top, 0, text, sizeof(text));
        if (Ed_ObjTreeRow(0, text, open ? NK_SYMBOL_TRIANGLE_DOWN : NK_SYMBOL_TRIANGLE_RIGHT, NULL))
            Ed_ObjToggle(key, !open);
        edObj_t const *prev = NULL;
        FOR_LOOP(i, open ? ARRAY_COUNT(edoe.objs) : 0) {
            edObj_t const *o = &edoe.objs[i];
            bool shown = true;
            if (o->custom != (bool)root || !Ed_ObjFilterObj(o)) continue;
            for (uint32_t d = 1; d <= o->depth && shown; d++) {
                uint32_t const k = Ed_ObjKey(o, d);
                bool const node_open = Ed_ObjIsOpen(k);
                if (!prev || d > prev->depth || Ed_ObjKey(prev, d) != k) {
                    Ed_ObjNode(o, d, text, sizeof(text));
                    if (Ed_ObjTreeRow(d, text, node_open ? NK_SYMBOL_TRIANGLE_DOWN : NK_SYMBOL_TRIANGLE_RIGHT, NULL))
                        Ed_ObjToggle(k, !node_open);
                }
                shown = node_open;
            }
            prev = o;
            if (shown) Ed_ObjRowText(o, text, sizeof(text));
            if (shown && Ed_ObjTreeRow(o->depth + 1, text, -1, o))
                edoe.sel = (int32_t)i, edoe.field = -1;
        }
    }
}

/* A row of the field list: the label in half the width, as Nuklear's two dynamic columns had it (a long label such as
 * "Level 5 - Data - Hit Points Healed" was cut when the reset cell took from it too), then the value, then a cell a row
 * high for the reset button of a changed field (ed_object_mark.c), so that the values of changed and unchanged rows
 * line up. The row begun with the label's cell; the value's width. */
static float Ed_ObjFieldCells(float h) {
    struct nk_context *nk = ed.nk;
    float const sp = nk->style.window.spacing.x, col = (nk_window_get_content_region(nk).w - sp) / 2;
    nk_layout_row_begin(nk, NK_STATIC, h, 3);
    nk_layout_row_push(nk, col);
    return MAX(col - h - sp, h);
}

/* The chosen object's fields: World Editor's column heads, then each field's name and value, a changed one with the
 * changed bar, its value in the changed colour and the reset button after it. A click chooses a field, a double click
 * (or Enter) modifies it, the reset button resets it, after the list is drawn: the reset can list the objects again. */
static void Ed_ObjFields(void) {
    struct nk_context *nk = ed.nk;
    float const h = (float)ed.lay[LAY_LABEL].height;
    edObj_t const *o = Ed_ObjSel();
    w3ObjData_t const *d = &edoe.data[edoe.tab];
    struct nk_color const changed = nk_rgb(ED_OBJ_CHANGED_R, 0, ED_OBJ_CHANGED_B);
    uint32_t const n = Ed_ObjRows();
    int32_t reset = -1; /* the row whose reset button was clicked */
    float const val = Ed_ObjFieldCells(h);
    nk_label(nk, edoe.text[edoe.tab][OK_FIELDNAME], NK_TEXT_LEFT);
    nk_layout_row_push(nk, val);
    nk_label(nk, edoe.text[edoe.tab][OK_FIELDVALUE], NK_TEXT_LEFT);
    nk_layout_row_end(nk);
    FOR_LOOP(r, n) {
        w3ObjField_t const *f = &d->fields[ed_obj_rows[r][0]];
        uint32_t const level = ed_obj_rows[r][1];
        char label[3 * ED_MAX_STRING + 8], value[W3O_MAX_VALUE];
        bool const chosen = edoe.field == (int32_t)ed_obj_rows[r][0] && edoe.level == level;
        bool const mod = Ed_ObjModified(o, f, level);
        Ed_ObjFieldCells(h);
        struct nk_rect const at = nk_widget_bounds(nk);
        bool const twice = nk_input_is_mouse_click_in_rect(&nk->input, NK_BUTTON_DOUBLE, at);
        Ed_ObjFieldText(ed_obj_rows[r][0], level, label, sizeof(label));
        if (!Ed_ObjValue(o, f, level, value, sizeof(value))) value[0] = '\0';
        if (nk_select_label(nk, label, NK_TEXT_LEFT, chosen) != chosen || twice)
            edoe.field = (int32_t)ed_obj_rows[r][0], edoe.level = level;
        nk_layout_row_push(nk, val);
        char shown[W3O_MAX_VALUE + ED_MAX_STRING]; /* a broken path red with its mark (ed_assetcheck.c) */
        struct nk_color const tint = Ed_AssetTint(f->type, value, mod ? changed : nk->style.text.color, shown, sizeof(shown));
        Ed_ObjDrawValue(f, shown, tint);
        /* An unchanged row leaves the cell undrawn: nk_spacing in a row's last cell begins a row of its own, and every
         * unchanged field took two rows. */
        if (mod) nk_layout_row_push(nk, h);
        if (mod && Ed_ObjMarkReset()) reset = (int32_t)r;
        nk_layout_row_end(nk);
        if (mod) Ed_ObjMarkBar(at);
        if (!twice || ed.dialog != DLG_NONE) continue;
        if ((SDL_GetModState() & KMOD_SHIFT) && Ed_ObjHasLimits()) Ed_ObjCmdModifyFree(); /* World Editor's Shift */
        else Ed_ObjCmdModify();
    }
    Ed_ObjFilterNone(n);
    if (reset >= 0 && ed.dialog == DLG_NONE)
        Ed_ObjResetField(o, &d->fields[ed_obj_rows[reset][0]], ed_obj_rows[reset][1]);
}

/* The window, while it is open: closed with its title bar's button, it stays closed until the Module menu opens it.
 * While a dialog is up it takes no input. */
void Ed_ObjFrame(void) {
    struct nk_context *nk = ed.nk;
    struct nk_style_window const *s = &nk->style.window;
    edRect_t const *dlg = &ed.parts[PART_OE_DLG];
    if (!edoe.open) return;
    /* [ObjectEditor]'s Dlg is narrower than the seven tabs in a row: the window opens as wide as they need, so the
     * last tab is not cut off. TODO: World Editor's window is a frame whose size its code keeps; not compared. */
    float tabs = 2 * s->padding.x + (W3O_KINDS - 1) * s->spacing.x;
    FOR_LOOP(k, W3O_KINDS) tabs += Ed_TextWidth(edoe.text[k][OK_TAB]) + 2 * ED_OBJ_TAB_PAD;
    struct nk_rect const cr = Ed_WorkspaceCenterRect();
    float const w = MAX(MAX((float)dlg->w, tabs) + 2 * s->border, cr.w);
    float const h = MAX((float)dlg->h + Ed_TitleH() + 2 * s->border, cr.h);
    struct nk_rect const r = nk_rect(cr.x, cr.y, MIN(w, (float)ed.window.width - cr.x), MIN(h, (float)ed.window.height - cr.y - ED_STATUS_H));
    /* Read only while a dialog is up: Nuklear's window movement reads the input Ed_BarFlags' NO_INPUT takes away. */
    nk_flags const flags = NK_WINDOW_BORDER | NK_WINDOW_TITLE | NK_WINDOW_MOVABLE | NK_WINDOW_SCALABLE |
                           NK_WINDOW_CLOSABLE | Ed_BarFlags() | (ed.dialog != DLG_NONE ? NK_WINDOW_ROM : 0);
    if (ed.dialog == DLG_NONE) Ed_ObjFilterHold();
    if (nk_begin_titled(nk, "objects", edoe.shared[OT_TITLE], r, flags)) {
        /* Opened by the Module menu or its key, the window is the active one, so its keys (Ctrl+F) work at once. */
        if (edoe.front) nk_window_set_focus(nk, "objects"), edoe.front = false;
        Ed_ObjMenu();
        Ed_ObjTabs();
        float const filter = Ed_ObjFilterRow(); /* the filter and the "modified" switches over the panes */
        struct nk_rect const area = nk_window_get_content_region(nk);
        float const used = ED_MENU_H + (float)(ed.parts[PART_OE_PANE].y - ed.parts[PART_OE_TABS].y) + 3 * s->spacing.y +
                           filter;
        nk_layout_row(nk, NK_DYNAMIC, MAX(area.h - used, ED_MENU_H), 2, (float[]){ ED_OBJ_TREE, 1 - ED_OBJ_TREE });
        if (nk_group_begin(nk, "objtree", NK_WINDOW_BORDER)) Ed_ObjTree(), nk_group_end(nk);
        if (ed_obj_reveal) Ed_ObjFieldReveal(MAX(area.h - used, ED_MENU_H));
        if (nk_group_begin(nk, "objfields", NK_WINDOW_BORDER)) Ed_ObjFields(), nk_group_end(nk);
    }
    if (nk_window_is_hidden(nk, "objects")) edoe.open = false;
    nk_end(nk);
}

/* ------------------------------------------------------------------------------------------------ the dialogs */

void Ed_ObjClose(void) { edoe.dialog = OD_NONE, ed.dialog = DLG_NONE; }

/* A dialog's text field at x, y, focused when the dialog opens (not in a frame with a mouse press: Nuklear would give
 * the focus to the press; nor with Enter pressed: the Enter that opened the dialog would close it); true when Enter
 * was pressed in it. The focus comes with the whole text selected, as a Windows dialog's first field has it, so
 * typing replaces the old value: the caret stood before it, and a typed 300 made 300270 of 270. */
bool Ed_ObjTextField(float x, float y, float w, float h) {
    struct nk_mouse_button const *left = &ed.nk->input.mouse.buttons[NK_BUTTON_LEFT];
    struct nk_window *win = ed.nk->current;
    bool const enter = nk_input_is_key_pressed(&ed.nk->input, NK_KEY_ENTER);
    if (edoe.focus && !(left->clicked && left->down) && !enter) {
        nk_edit_focus(ed.nk, NK_EDIT_FIELD), edoe.focus = false;
        win->edit.sel_start = 0, win->edit.sel_end = win->edit.cursor = nk_utf_len(edoe.value, (int)strlen(edoe.value));
    }
    nk_flags const sig = NK_EDIT_FIELD | NK_EDIT_SIG_ENTER;
    Ed_Put(x, y, w, h);
    return nk_edit_string_zero_terminated(ed.nk, sig, edoe.value, sizeof(edoe.value), NULL) & NK_EDIT_COMMITED;
}

/* Whether a field's type holds several choices. */
static bool Ed_ObjMulti(cstring_t type) {
    size_t const n = type ? strlen(type) : 0;
    FOR_LOOP(i, sizeof(ed_obj_multi) / sizeof(*ed_obj_multi)) {
        size_t const k = strlen(ed_obj_multi[i]);
        if (n > k && !strcmp(type + n - k, ed_obj_multi[i])) return true;
    }
    return false;
}

/* Whether a comma list holds an element. */
static bool Ed_ObjHas(cstring_t list, cstring_t data) {
    size_t const n = strlen(data);
    for (cstring_t v = list; *v;) {
        size_t const len = strcspn(v, ",");
        if (len == n && !strncmp(v, data, n)) return true;
        v += len + (v[len] == ',');
    }
    return false;
}

/* The value dialog, [StringDialog] sized: for a bool a check box, for a type of choices a drop-down, for a type of
 * several choices a check box each, else World Editor's message to enter a number or a text and the field. OK (or
 * Enter in the field) sets the value when it changed. A drop-down of a field that can be empty (canBeEmpty: an
 * upgrade's effect or class) begins with WESTRING_NONE, which sets the empty text, as 1.29.2's maps hold it. Every
 * choice shows, a version 1 one too, as every field does (Ed_ObjFieldShown). TODO: whether World Editor 1.29.2 hides
 * some in a Reign of Chaos map is not compared. */
static void Ed_ObjFieldDialog(void) {
    struct nk_context *nk = ed.nk;
    edLayout_t const *s = &ed.lay[LAY_STRING];
    w3ObjField_t const *f = Ed_ObjSelField();
    uint32_t first = 0, n = 0;
    w3ObjEnum_t const *t = W3_ObjEnum(&edoe.enums, f->type ? f->type : "");
    cstring_t names[ED_OBJ_MAX_CHOICES + 1];
    uint32_t rows[ED_OBJ_MAX_CHOICES];
    bool const flag = f->type && !strcmp(f->type, "bool"), multi = t && Ed_ObjMulti(f->type);
    uint32_t const none = t && !multi && f->empty; /* a drop-down's first choice of nothing, for a field that may be */
    char title[3 * ED_MAX_STRING], label[3 * ED_MAX_STRING], was[W3O_MAX_VALUE];
    FOR_EACH_ARRAY(w3ObjEnum_t, e, edoe.enums.types) {
        if (e == t) break;
        first += ARRAY_COUNT(e->choices);
    }
    names[0] = edoe.shared[OT_NONE];
    FOR_LOOP(i, t ? ARRAY_COUNT(t->choices) : 0)
        if (n < ED_OBJ_MAX_CHOICES && first + i < edoe.num_choices)
            rows[n] = i, names[none + n++] = edoe.choices[first + i];
    float const w = (float)s->dlg[0], line = (float)ed.lay[LAY_LABEL].height;
    /* A number or a text has World Editor's message over its field: the field moves down by MsgIncrement and the
     * dialog grows by it, as [StringDialog] says. The field at Edit_Pos covered the message before. */
    float const inc = flag || t ? 0 : (float)s->msg_inc;
    float const h = (float)s->dlg[1] + inc + (multi ? n * line : 0);
    Ed_ObjLabel((uint32_t)edoe.field, edoe.level, label, sizeof(label));
    Ed_ObjFill(title, sizeof(title), edoe.text[edoe.tab][OK_EDITVALUE], label);
    bool const shown = Ed_DialogBegin("objvalue", title, w, h);
    bool enter = false, number = false; /* Enter in the text field; the field is a typed number */
    char cut[ED_OBJ_NUM];
    if (shown) {
        float const x = (float)s->edit_pos[0], y = (float)s->edit_pos[1] + inc, fw = (float)s->edit_size[0];
        if (flag) {
            nk_bool on = atoi(edoe.value) != 0;
            Ed_Put(x, y, fw, (float)s->edit_size[1]);
            nk_checkbox_label(nk, label, &on);
            snprintf(edoe.value, sizeof(edoe.value), "%d", on ? 1 : 0);
        } else if (multi) {
            char list[W3O_MAX_VALUE] = "";
            size_t at = 0;
            FOR_LOOP(i, n) {
                cstring_t const data = t->choices[rows[i]].data;
                nk_bool on = Ed_ObjHas(edoe.value, data);
                Ed_Put(x, (float)s->msg_pos[1] + i * line, fw, line);
                nk_checkbox_label(nk, names[i], &on);
                if (on) at += (size_t)snprintf(list + at, sizeof(list) - at, "%s%s", at ? "," : "", data);
                at = MIN(at, sizeof(list) - 1);
            }
            snprintf(edoe.value, sizeof(edoe.value), "%s", list);
        } else if (t) {
            uint32_t chosen = 0;
            FOR_LOOP(i, n) if (!strcmp(t->choices[rows[i]].data, edoe.value)) chosen = none + i;
            int32_t const hit = Ed_Combo(nk_rect(x, y, fw, (float)s->edit_size[1]), names, none + n, chosen);
            if (hit >= (int32_t)none) snprintf(edoe.value, sizeof(edoe.value), "%s", t->choices[rows[hit - none]].data);
            else if (hit >= 0) edoe.value[0] = '\0';
        } else {
            Ed_Put((float)s->msg_pos[0], (float)s->msg_pos[1], (float)s->msg_size[0], (float)s->msg_size[1]);
            cstring_t const msg = f->store == OBJ_STRING ? edoe.text[edoe.tab][OK_ENTERSTRING] : edoe.shared[OT_ENTERNUMBER];
            nk_label(nk, msg, NK_TEXT_LEFT);
            Ed_ObjLimitLabel(Ed_ObjSel(), f, edoe.free, label, sizeof(label));
            Ed_Put((float)s->msg_pos[0], (float)s->msg_pos[1], (float)s->msg_size[0], (float)s->msg_size[1]);
            nk_label(nk, label, NK_TEXT_RIGHT); /* the limits, at the right end of the message's own line */
            enter = Ed_ObjTextField(x, y, fw, (float)s->edit_size[1]);
            number = f->store != OBJ_STRING;
        }
        int const hit = Ed_Buttons(w, h, (edString_t[]){ S_OK, S_CANCEL }, 2);
        Ed_ObjEdited(was, sizeof(was));
        /* A typed number past a limit is not taken at once: the limit goes into the field, selected, and the dialog
         * stays, so the correction is seen and OK again takes it. It was cut after the dialog had closed. The edit
         * without limits (edoe.free) takes the number as typed. */
        if ((hit == 0 || enter) && number && Ed_ObjWithin(Ed_ObjSel(), f, edoe.value, edoe.free, cut) == FIT_CUT)
            snprintf(edoe.value, sizeof(edoe.value), "%s", cut), edoe.focus = true;
        else if (hit == 0 || enter) {
            if (strcmp(was, edoe.value)) Ed_ObjSet(Ed_ObjSel(), f, edoe.level, edoe.value, edoe.free);
            Ed_ObjClose();
        } else if (hit == 1) Ed_ObjClose();
    }
    Ed_DialogEnd(shown);
}

static struct nk_rect Ed_ObjPart(edPart_t p) {
    edRect_t const *r = &ed.parts[p];
    return nk_rect((float)r->x, (float)r->y, (float)r->w, (float)r->h);
}

/* The new object dialog ([NewObjectDialog]): the name, the tab's standard objects to base it on (the chosen one
 * first chosen) as the tree shows them, in raw data with their ids, OK and Cancel. TODO: World Editor 1.29.2 shows
 * the bases as its palettes do; a list here. */
static void Ed_ObjNewDialog(void) {
    struct nk_context *nk = ed.nk;
    edRect_t const *dlg = &ed.parts[PART_NO_DLG];
    float const w = (float)dlg->w, h = (float)dlg->h;
    struct nk_rect const name = Ed_ObjPart(PART_NO_NAME), pal = Ed_ObjPart(PART_NO_PAL);
    struct nk_rect const nl = Ed_ObjPart(PART_NO_NAME_LABEL), pl = Ed_ObjPart(PART_NO_PAL_LABEL);
    bool const shown = Ed_DialogBegin("objnew", edoe.text[edoe.tab][OK_CREATE], w, h);
    if (shown) {
        Ed_Put(nl.x, nl.y, nl.w, nl.h), nk_label(nk, edoe.shared[OT_NAME], NK_TEXT_LEFT);
        bool const enter = Ed_ObjTextField(name.x, name.y, name.w, name.h);
        Ed_Put(pl.x, pl.y, pl.w, pl.h), nk_label(nk, edoe.text[edoe.tab][OK_BASE], NK_TEXT_LEFT);
        Ed_Put(pal.x, pal.y, pal.w, pal.h);
        if (nk_group_begin(nk, "objbases", NK_WINDOW_BORDER)) {
            nk_layout_row_dynamic(nk, (float)ed.lay[LAY_LABEL].height, 1);
            FOR_LOOP(i, ARRAY_COUNT(edoe.objs)) {
                if (edoe.objs[i].custom) continue;
                bool const chosen = edoe.choice == (int32_t)i;
                char text[2 * ED_MAX_STRING + 16];
                Ed_ObjRowText(&edoe.objs[i], text, sizeof(text));
                if (nk_select_label(nk, text, NK_TEXT_LEFT, chosen) != chosen) edoe.choice = (int32_t)i;
            }
            nk_group_end(nk);
        }
        uint32_t const base = edoe.choice >= 0 ? edoe.objs[edoe.choice].base : 0;
        bool enter_id = false;
        uint32_t const id = base ? Ed_ObjNewIdField(base, &enter_id) : 0;
        int const hit = Ed_Buttons(w, h, (edString_t[]){ S_OK, S_CANCEL }, 2);
        if ((hit == 0 || enter || enter_id) && base && id) {
            Ed_ObjClose();
            Ed_ObjNew(base, edoe.value, id);
        } else if (hit == 1) Ed_ObjClose(); /* OK on an id that cannot be used: the dialog stays and says why */
    }
    Ed_DialogEnd(shown);
}

void Ed_ObjDialogFrame(void) {
    if (edoe.dialog == OD_FIELD && Ed_ObjHasField() && Ed_PickTakes(Ed_ObjSelField()->type)) Ed_PickDialog(Ed_ObjSelField());
    else if (edoe.dialog == OD_FIELD && Ed_ObjHasField()) Ed_ObjFieldDialog();
    else if (edoe.dialog == OD_NEW && ARRAY_COUNT(edoe.objs)) Ed_ObjNewDialog();
    else if (edoe.dialog == OD_FIND) Ed_ObjFindDialog();
    else Ed_ObjClose();
    Ed_ObjTipFrame();
}

/*
 * ed_tables_set.c - the dialogs over Random Groups and Item Tables (ed_tables.h): a random group's set
 * ([RandomSetDialog]: its chance and an object a position), the group's position types (the same section's TypesDlg
 * and Types parts) and the object chooser ([UnitItemDialog]) that a set's Edit and an item table's New Item and Edit
 * Item open. Each works on its own values, which OK puts into the dialog's copy of war3map.w3i and Cancel drops.
 */
#include "ed_tables.h"
#include <limits.h>

static w3iUnitTable_t *Ed_TbGroup(void) { return &edtb.work.w3i->unitTables[edtb.sel]; }
static uint32_t Ed_TbPercent(cstring_t text) { return (uint32_t)MIN(strtoul(text, NULL, 10), 100); }

/* ------------------------------------------------------------------------------------------------ a set */

/* The set dialog on a set of the chosen group, or on a new one (-1) with the chance the group's sets leave of 100
 * (TODO: World Editor's own starting chance is not compared) and no objects. */
void Ed_TbSetOpen(int32_t row) {
    w3iUnitTable_t const *g = Ed_TbGroup();
    uint32_t left = 100;
    memset(edtb.ids, 0, sizeof(edtb.ids));
    FOR_EACH_ARRAY(w3iUnitRow_t, r, g->rows) left -= MIN(left, r->chance);
    if (row >= 0) memcpy(edtb.ids, g->rows[row].ids, MIN(ARRAY_COUNT(g->rows[row].ids), ED_TB_POSITIONS) * sizeof(uint32_t));
    snprintf(edtb.chance, sizeof(edtb.chance), "%u", row >= 0 ? g->rows[row].chance : left);
    edtb.editing = row, edtb.sub = TBS_SET;
}

/* OK: the set takes the dialog's chance (100 at most) and objects; a new one joins the group's sets and is chosen. */
static void Ed_TbSetOK(void) {
    w3iUnitTable_t *g = Ed_TbGroup();
    uint32_t const n = ARRAY_COUNT(g->rows);
    if (edtb.editing < 0) {
        w3iUnitRow_t *rows = Ed_TbGrow(g->rows, n, 1, sizeof(*rows));
        uint32_t *ids = rows ? Ed_TbGrow(NULL, 0, MAX(g->columns, 1), sizeof(*ids)) : NULL;
        if (rows) g->rows = rows;
        if (!ids) return;
        rows[n].ids = ids, ARRAY_COUNT(rows[n].ids) = g->columns, ARRAY_COUNT(g->rows)++;
        edtb.row = edtb.editing = (int32_t)n;
    }
    w3iUnitRow_t *row = &g->rows[edtb.editing];
    row->chance = Ed_TbPercent(edtb.chance);
    memcpy(row->ids, edtb.ids, MIN(ARRAY_COUNT(row->ids), ED_TB_POSITIONS) * sizeof(uint32_t));
    edtb.sub = TBS_NONE;
}

/* The set dialog: the chance field, then a row a position ChanceEditYOffset under RowBase and RowH apart: its label,
 * Edit (the chooser on the position's type), the object's icon and name. */
static void Ed_TbSetFrame(void) {
    w3iUnitTable_t const *g = Ed_TbGroup();
    struct nk_rect const dlg = Ed_Tb(TB_RS_DLG), base = Ed_Tb(TB_RS_BASE), lb = Ed_Tb(TB_RS_LABEL), eb = Ed_Tb(TB_RS_EDIT);
    struct nk_rect const img = Ed_Tb(TB_RS_IMAGE), nm = Ed_Tb(TB_RS_NAME);
    struct nk_rect field = Ed_Tb(TB_RS_CHANCE);
    char text[ED_MAX_STRING + ED_TB_NUM];
    bool const shown = Ed_DialogBegin("tableset", edtd.text[T_RS_TITLE], dlg.w, dlg.h);
    if (shown) {
        field.w = Ed_TbV(TBV_RS_CHANCE_W);
        Ed_SCLabel(Ed_Tb(TB_RS_CHANCE_LABEL), edtd.text[T_CHANCE]);
        Ed_TbField(field, edtb.chance, sizeof(edtb.chance), nk_filter_decimal);
        FOR_LOOP(k, MIN(g->columns, ED_TB_POSITIONS)) {
            float const y = base.y + Ed_TbV(TBV_RS_CHANCE_Y) + (float)k * Ed_TbV(TBV_RS_ROW_H);
            edButton_t *b = Ed_TbObject(edtb.ids[k]);
            snprintf(text, sizeof(text), "%s %u", edtd.text[T_RS_POSITION], k + 1);
            Ed_SCLabel(nk_rect(base.x + lb.x, y + lb.y, lb.w, lb.h), text);
            if (Ed_SCButton(nk_rect(base.x + eb.x, y + eb.y, eb.w, eb.h), edtd.text[T_RS_EDIT], true))
                edtb.pos = k, Ed_TbPickOpen(g->kinds[k], edtb.ids[k], 0);
            if (b) Ed_SCIcon(b, nk_rect(base.x + img.x, y + img.y, img.w, img.h));
            Ed_SCLabel(nk_rect(base.x + nm.x, y + nm.y, nm.w, nm.h), Ed_TbObjectName(edtb.ids[k], text, sizeof(text)));
        }
        int const ok = Ed_Buttons(dlg.w, dlg.h, (edString_t[]){ S_OK, S_CANCEL }, 2);
        if (ok == 0) Ed_TbSetOK();
        else if (ok == 1) edtb.sub = TBS_NONE;
    }
    Ed_DialogEnd(shown);
}

/* ------------------------------------------------------------------------------------------------ the types */

void Ed_TbTypesOpen(void) {
    w3iUnitTable_t const *g = Ed_TbGroup();
    FOR_LOOP(k, MIN(g->columns, ED_TB_POSITIONS)) edtb.kinds[k] = MIN(g->kinds[k], ED_TB_KINDS - 1);
    edtb.sub = TBS_TYPES;
}

/* OK: each position takes its type; where it changed, every set's object of the position goes (it was of the other
 * type). */
static void Ed_TbTypesOK(void) {
    w3iUnitTable_t *g = Ed_TbGroup();
    FOR_LOOP(k, MIN(g->columns, ED_TB_POSITIONS)) {
        if (g->kinds[k] == edtb.kinds[k]) continue;
        g->kinds[k] = edtb.kinds[k];
        FOR_EACH_ARRAY(w3iUnitRow_t, r, g->rows) if (k < ARRAY_COUNT(r->ids)) r->ids[k] = 0;
    }
    edtb.sub = TBS_NONE;
}

/* The types dialog, TypesDlg_Size: a row a position RowH apart from RowBase with its short label and type menu. */
static void Ed_TbTypesFrame(void) {
    w3iUnitTable_t const *g = Ed_TbGroup();
    struct nk_rect const dlg = Ed_Tb(TB_RS_TYPES_DLG), base = Ed_Tb(TB_RS_BASE), lb = Ed_Tb(TB_RS_TYPES_LABEL);
    struct nk_rect const menu = Ed_Tb(TB_RS_TYPES_MENU);
    cstring_t const kinds[ED_TB_KINDS] = { edtd.text[T_TYPE_UNIT], edtd.text[T_TYPE_BUILDING], edtd.text[T_TYPE_ITEM] };
    char text[ED_MAX_STRING + ED_TB_NUM];
    bool const shown = Ed_DialogBegin("tabletypes", edtd.text[T_RS_TYPES], dlg.w, dlg.h);
    if (shown) {
        FOR_LOOP(k, MIN(g->columns, ED_TB_POSITIONS)) {
            float const y = base.y + (float)k * Ed_TbV(TBV_RS_ROW_H);
            snprintf(text, sizeof(text), "%s %u", edtd.text[T_RS_POS_SHORT], k + 1);
            Ed_SCLabel(nk_rect(base.x + lb.x, y + lb.y, lb.w, lb.h), text);
            int32_t const hit = Ed_SCMenu(nk_rect(base.x + menu.x, y + menu.y, menu.w, menu.h), kinds, ED_TB_KINDS, edtb.kinds[k], true);
            if (hit >= 0) edtb.kinds[k] = (uint32_t)hit;
        }
        int const ok = Ed_Buttons(dlg.w, dlg.h, (edString_t[]){ S_OK, S_CANCEL }, 2);
        if (ok == 0) Ed_TbTypesOK();
        else if (ok == 1) edtb.sub = TBS_NONE;
    }
    Ed_DialogEnd(shown);
}

/* ------------------------------------------------------------------------------------------------ the chooser */

/* The chooser over the dialog that is up (a set's, or Item Tables itself, which also asks a chance). */
void Ed_TbPickOpen(uint32_t kind, uint32_t id, uint32_t chance) {
    edtb.kind = MIN(kind, ED_TB_KINDS - 1), edtb.pick = id, edtb.under = edtb.sub, edtb.sub = TBS_PICK;
    snprintf(edtb.odds, sizeof(edtb.odds), "%u", chance);
}

/* Whether the chooser lists an object for a type: units and heroes, buildings, or items. */
static bool Ed_TbFits(edUnitObj_t const *o, uint32_t kind) {
    if (kind == 2) return o->kind == W3_UK_ITEM;
    return kind == 1 ? o->kind == W3_UK_BUILDING : o->kind == W3_UK_UNIT || o->kind == W3_UK_HERO;
}

/* The chooser's rows: nothing first for a set's position (which may stay empty), then the Unit palette's objects of
 * the type and the map's edition, each with its icon; a click chooses. */
static void Ed_TbPickRows(struct nk_rect list, uint32_t none) {
    static edButton_t *rows[ED_TB_ROWS];
    struct nk_rect const img = Ed_Tb(TB_RS_IMAGE);
    float const lh = Ed_TbV(TBV_RS_ROW_H), nx = Ed_Tb(TB_RS_NAME).x - img.x;
    uint32_t n = 0;
    FOR_EACH_ARRAY(uint32_t, i, edu.listed)
        if (n < ED_TB_ROWS && Ed_TbFits(&edu.objects[*i], edtb.kind)) rows[n++] = &edu.objects[*i].b;
    Ed_Put(list.x, list.y, list.w, list.h);
    if (!nk_group_begin(ed.nk, "tablepicks", NK_WINDOW_BORDER)) return;
    nk_layout_space_begin(ed.nk, NK_STATIC, (float)(n + none) * lh, INT_MAX);
    Ed_Put(0, 0, list.w, none ? lh : 0);
    if (none && nk_select_label(ed.nk, edtd.text[T_NONE], NK_TEXT_LEFT, !edtb.pick)) edtb.pick = 0;
    FOR_LOOP(i, n) {
        float const y = (float)(i + none) * lh;
        Ed_SCIcon(rows[i], nk_rect(0, y + img.y, img.w, img.h));
        Ed_Put(nx, y, list.w - nx, lh);
        if (nk_select_label(ed.nk, Ed_SCRow(rows[i]->text), NK_TEXT_LEFT, edtb.pick == rows[i]->value)) edtb.pick = rows[i]->value;
    }
    nk_layout_space_end(ed.nk);
    nk_group_end(ed.nk);
}

/* The chooser, [UnitItemDialog]'s Dlg_Size: the list from Pal_Pos to PalRight and PalBottom before the dialog's
 * edges, for an item table under a chance field that moves it ChanceYInc down. OK gives the object to the set
 * dialog's position or the item table; an item table takes none without an object.
 * TODO: World Editor's chooser is its Unit palette with the race, level and class menus and, for a position, the
 * "any level" random types (YYU1, YiI1 and such); a set that holds one keeps it and names it by its id. */
static void Ed_TbPickFrame(void) {
    struct nk_rect const dlg = Ed_Tb(TB_UI_DLG), pal = Ed_Tb(TB_UI_PAL);
    bool const odds = edtb.under == TBS_NONE;
    float const top = pal.y + (odds ? Ed_TbV(TBV_UI_CHANCE_Y) : 0);
    struct nk_rect const list = nk_rect(pal.x, top, dlg.w - Ed_TbV(TBV_UI_PAL_RIGHT) - pal.x, dlg.h - Ed_TbV(TBV_UI_PAL_BOTTOM) - top);
    bool const shown = Ed_DialogBegin("tablepick", edtd.text[edtb.kind == 2 ? T_CHOOSEITEM : T_CHOOSEUNIT], dlg.w, dlg.h);
    if (shown) {
        if (odds) {
            Ed_SCLabel(Ed_Tb(TB_UI_CHANCE_LABEL), edtd.text[T_CHANCE]);
            Ed_TbField(Ed_Tb(TB_UI_CHANCE), edtb.odds, sizeof(edtb.odds), nk_filter_decimal);
            Ed_SCLabel(Ed_Tb(TB_UI_PCT), "%");
        }
        Ed_TbPickRows(list, odds ? 0 : 1);
        int const ok = Ed_Buttons(dlg.w, dlg.h, (edString_t[]){ S_OK, S_CANCEL }, 2);
        if (ok == 1 || (ok == 0 && !odds)) edtb.sub = edtb.under;
        if (ok == 0 && !odds) edtb.ids[edtb.pos] = edtb.pick;
        else if (ok == 0 && edtb.pick) edtb.sub = TBS_NONE, Ed_TbItemPicked(edtb.pick, Ed_TbPercent(edtb.odds));
    }
    Ed_DialogEnd(shown);
}

void Ed_TbSubFrame(void) {
    if (edtb.sub == TBS_SET) Ed_TbSetFrame();
    else if (edtb.sub == TBS_TYPES) Ed_TbTypesFrame();
    else Ed_TbPickFrame();
}

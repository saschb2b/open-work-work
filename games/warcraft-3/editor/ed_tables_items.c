/*
 * ed_tables_items.c - Advanced > Item Tables (ed_tables.h): the map's item tables of war3map.w3i, which placed units
 * and destructibles name by number to drop items when they die ("Use Item Table From Map"). A table holds sets, and
 * a set items with a chance each: the map's script makes one function a table (ItemTable000000_DropItems) that, for
 * every set, drops one of its items or none by those chances. [ItemTablesDialog] places the tables' list, the name
 * and the table; [ItemTable] the table's list and buttons.
 */
#include "ed_tables.h"
#include <limits.h>

/* The item table's buttons' parts in [ItemTable]'s order (edItemButton_t). */
static edTablePart_t const ed_tw_buttons[TBL_COUNT] = { TB_TW_NEWSET, TB_TW_DELSET, TB_TW_NEWITEM, TB_TW_DELITEM, TB_TW_EDITITEM };

static edItemList_t ed_tb_target; /* the list the item chooser was opened from, which its OK writes */

/* Whether a placed unit or destructible drops from table number: such a table is not deleted.
 * TODO: World Editor asks (WESTRING_ITEMTABLES_CONFIRM_DELETETABLE) and takes the table from them. */
static bool Ed_TbTableUsed(uint32_t number) {
    dooFile_t const *doo = ed.doc.place[LAYER_DOODADS];
    if (edtb.work.units) FOR_EACH_ARRAY(dooUnit_t, u, edtb.work.units->units) if (u->dropTable == number) return true;
    if (doo) FOR_EACH_ARRAY(dooDoodad_t, d, doo->doodads) if (d->dropTable == number) return true;
    return false;
}

/* A table without sets, named WESTRING_ITEMTABLES_UNTITLEDTABLE, with the number after the map's highest; chosen.
 * war3map.w3i's tables before the item tables are written then too, as the file's order asks. */
static void Ed_TbAddTable(w3iFile_t *w) {
    w3iItemTable_t *list = Ed_TbGrow(w->itemTables, ARRAY_COUNT(w->itemTables), 1, sizeof(*list));
    w3iItemTable_t t = { .name = strdup(edtd.text[T_UNTITLEDTABLE]) };
    if (list) w->itemTables = list;
    if (!list || !t.name) return free(t.name);
    FOR_EACH_ARRAY(w3iItemTable_t, o, w->itemTables) t.number = MAX(t.number, o->number + 1);
    edtb.sel = (int32_t)ARRAY_COUNT(w->itemTables), edtb.row = edtb.item = -1;
    list[ARRAY_COUNT(w->itemTables)++] = t;
    w->hasUpg = w->hasTech = w->hasUnits = w->hasItems = true;
}

static void Ed_TbDeleteTable(w3iFile_t *w, uint32_t index) {
    uint32_t const n = ARRAY_COUNT(w->itemTables);
    w3iItemTable_t *t = &w->itemTables[index];
    Ed_TbFreeSets(t), free(t->name);
    memmove(t, t + 1, (n - index - 1) * sizeof(*t));
    ARRAY_COUNT(w->itemTables)--, edtb.sel = edtb.row = edtb.item = edtb.named = -1;
}

static void Ed_TbNewSet(edItemList_t const *l) {
    w3iItemTable_t *t = l->table;
    w3iItemSet_t *sets = Ed_TbGrow(t->sets, ARRAY_COUNT(t->sets), 1, sizeof(*sets));
    if (!sets) return;
    t->sets = sets, *l->row = (int32_t)ARRAY_COUNT(t->sets)++, *l->item = -1;
}

static void Ed_TbDelSet(edItemList_t const *l) {
    w3iItemTable_t *t = l->table;
    uint32_t const n = ARRAY_COUNT(t->sets), set = (uint32_t)*l->row;
    free(t->sets[set].items);
    memmove(&t->sets[set], &t->sets[set + 1], (n - set - 1) * sizeof(w3iItemSet_t));
    ARRAY_COUNT(t->sets)--, *l->row = *l->item = -1;
}

static void Ed_TbDelItem(edItemList_t const *l) {
    w3iItemSet_t *s = &l->table->sets[*l->row];
    uint32_t const n = ARRAY_COUNT(s->items), item = (uint32_t)*l->item;
    memmove(&s->items[item], &s->items[item + 1], (n - item - 1) * sizeof(w3iItem_t));
    ARRAY_COUNT(s->items)--, *l->item = -1;
}

void Ed_TbFreeSets(w3iItemTable_t *t) {
    FOR_EACH_ARRAY(w3iItemSet_t, s, t->sets) free(s->items);
    free(t->sets), t->sets = NULL, ARRAY_COUNT(t->sets) = 0;
}

/* The chooser's answer: the chosen set's item being edited takes it, or a new item joins the set and is chosen. */
void Ed_TbItemPicked(uint32_t id, uint32_t chance) {
    edItemList_t const *l = &ed_tb_target;
    w3iItemSet_t *s = &l->table->sets[*l->row];
    if (edtb.editing < 0) {
        w3iItem_t *items = Ed_TbGrow(s->items, ARRAY_COUNT(s->items), 1, sizeof(*items));
        if (!items) return;
        s->items = items, *l->item = edtb.editing = (int32_t)ARRAY_COUNT(s->items)++;
    }
    s->items[edtb.editing] = (w3iItem_t){ chance, id };
}

/* The chooser on the chosen set's item, or on a new one (-1) with the chance the set's items leave of 100. */
static void Ed_TbItemOpen(edItemList_t const *l, int32_t item) {
    w3iItemSet_t const *s = &l->table->sets[*l->row];
    uint32_t left = 100;
    FOR_EACH_ARRAY(w3iItem_t, it, s->items) left -= MIN(left, it->chance);
    ed_tb_target = *l, edtb.editing = item;
    Ed_TbPickOpen(2, item >= 0 ? s->items[item].id : 0, item >= 0 ? s->items[item].chance : left);
}

/* The table in a list at r: a line a set, then its items by name (a random item's in the Unit palette's words) and
 * their chances in a column at the right, which a long name does not push out of the list (a name cut at the
 * column shows whole as a tooltip); a click on either chooses the set or the item. */
static void Ed_TbItems(struct nk_rect r, edItemList_t const *l) {
    float const lh = (float)ed.lay[LAY_LABEL].height;
    char text[2 * ED_MAX_STRING], name[ED_MAX_STRING];
    w3iItemTable_t const *t = l->table;
    uint32_t lines = 0, line = 0;
    if (t) FOR_EACH_ARRAY(w3iItemSet_t, s, t->sets) lines += 1 + ARRAY_COUNT(s->items);
    Ed_Put(r.x, r.y, r.w, r.h);
    if (!nk_group_begin(ed.nk, "tableitems", NK_WINDOW_BORDER)) return;
    /* the lines inside the list's border and scroll bar; the chance column at their right */
    float const w = nk_window_get_content_region(ed.nk).w, cw = Ed_TextWidth("100%") + ED_BUTTON_TEXT_PAD;
    float const nw = w - ED_CHECK_W - cw;
    nk_layout_space_begin(ed.nk, NK_STATIC, (float)MAX(lines, 1) * lh, INT_MAX);
    FOR_LOOP(s, t ? ARRAY_COUNT(t->sets) : 0) {
        w3iItemSet_t const *set = &t->sets[s];
        snprintf(text, sizeof(text), "%s %u", l->set, s + 1);
        Ed_Put(0, (float)line++ * lh, w, lh);
        if (nk_select_label(ed.nk, text, NK_TEXT_LEFT, *l->row == (int32_t)s && *l->item < 0)) *l->row = (int32_t)s, *l->item = -1;
        FOR_LOOP(i, ARRAY_COUNT(set->items)) {
            bool const on = *l->row == (int32_t)s && *l->item == (int32_t)i;
            snprintf(text, sizeof(text), "%u%%", set->items[i].chance);
            Ed_TbObjectName(set->items[i].id, name, sizeof(name));
            Ed_Put(ED_CHECK_W, (float)line * lh, nw, lh);
            if (Ed_TextWidth(name) > nw && nk_widget_is_hovered(ed.nk)) nk_tooltip(ed.nk, name); /* a name the list cuts */
            bool hit = nk_select_label(ed.nk, name, NK_TEXT_LEFT, on);
            Ed_Put(ED_CHECK_W + nw, (float)line++ * lh, cw, lh);
            if (nk_select_label(ed.nk, text, NK_TEXT_RIGHT, on) || hit) *l->row = (int32_t)s, *l->item = (int32_t)i;
        }
    }
    nk_layout_space_end(ed.nk);
    nk_group_end(ed.nk);
}

/* The list takes the room [ItemTable]'s buttons leave at r's right, the gap between them as in the section's default
 * size; each button acts once the list is drawn, on what is chosen. */
void Ed_TbItemList(struct nk_rect r, edItemList_t const *l) {
    w3iItemTable_t *t = l->table;
    w3iItemSet_t *set = t && *l->row >= 0 && (uint32_t)*l->row < ARRAY_COUNT(t->sets) ? &t->sets[*l->row] : NULL;
    bool const item = set && *l->item >= 0 && (uint32_t)*l->item < ARRAY_COUNT(set->items);
    bool const can[TBL_COUNT] = { [TBL_NEWSET] = t, [TBL_DELSET] = set, [TBL_NEWITEM] = set, [TBL_DELITEM] = item, [TBL_EDITITEM] = item };
    struct nk_rect const bl = Ed_Tb(TB_TW_LIST), nb = Ed_Tb(TB_TW_NEWSET);
    float bw = nb.w; /* the buttons' column, as wide as their widest text needs in the editor's font */
    int32_t act = -1;
    FOR_LOOP(i, TBL_COUNT) bw = MAX(bw, Ed_TextWidth(l->texts[i]) + ED_BUTTON_TEXT_PAD);
    Ed_TbItems(nk_rect(r.x + bl.x, r.y + bl.y, r.w - bw - (nb.x - bl.w), r.h), l);
    FOR_LOOP(i, TBL_COUNT) {
        struct nk_rect const b = Ed_Tb(ed_tw_buttons[i]);
        if (Ed_SCButton(nk_rect(r.x + r.w - bw, r.y + b.y, bw, b.h), l->texts[i], can[i])) act = (int32_t)i;
    }
    if (act == TBL_NEWSET) Ed_TbNewSet(l);
    else if (act == TBL_DELSET) Ed_TbDelSet(l);
    else if (act == TBL_NEWITEM) Ed_TbItemOpen(l, -1);
    else if (act == TBL_DELITEM) Ed_TbDelItem(l);
    else if (act == TBL_EDITITEM) Ed_TbItemOpen(l, *l->item);
}

/* The Item Tables dialog: the tables by name with Add and Delete under them, the chosen table's name, and the table
 * at ItemTable_Pos in ItemTable_Size. */
void Ed_PageItemTables(w3iFile_t *w) {
    /* the list first: a click in it chooses the table the rest of the frame shows */
    Ed_SCLabel(Ed_Tb(TB_IT_LABEL), edtd.text[T_TABLES]);
    Ed_TbTableNames(Ed_Tb(TB_IT_LIST));
    w3iItemTable_t *t = edtb.sel >= 0 && (uint32_t)edtb.sel < ARRAY_COUNT(w->itemTables) ? &w->itemTables[edtb.sel] : NULL;
    edItemList_t const list = { t, &edtb.row, &edtb.item,
                                { edtd.text[T_NEWSET], edtd.text[T_DELITEMSET], edtd.text[T_NEWITEM], edtd.text[T_DELITEM], edtd.text[T_EDITITEM] },
                                edtd.text[T_SET] };
    bool const add = Ed_SCButton(Ed_Tb(TB_IT_ADD), edtd.text[T_ADDTABLE], true);
    bool const del = Ed_SCButton(Ed_Tb(TB_IT_DELETE), edtd.text[T_DELTABLE], t && !Ed_TbTableUsed(t->number));
    Ed_SCLabel(Ed_Tb(TB_IT_NAME_LABEL), edtd.text[T_TABLENAME]);
    if (t) Ed_TbNameField(Ed_Tb(TB_IT_NAME), &t->name);
    Ed_TbItemList(Ed_Tb(TB_IT_TABLE), &list);
    if (add) Ed_TbAddTable(w);
    else if (del) Ed_TbDeleteTable(w, (uint32_t)edtb.sel);
}

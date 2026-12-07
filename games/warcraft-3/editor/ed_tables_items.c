/*
 * ed_tables_items.c - Advanced > Item Tables (ed_tables.h): the map's item tables of war3map.w3i, which placed units
 * and destructibles name by number to drop items when they die ("Use Item Table From Map"). A table holds sets, and
 * a set items with a chance each: the map's script makes one function a table (ItemTable000000_DropItems) that, for
 * every set, drops one of its items or none by those chances. [ItemTablesDialog] places the tables' list, the name
 * and the table; [ItemTable] the table's list and buttons.
 */
#include "ed_tables.h"
#include <limits.h>

/* What a button under the table does, once the frame's widgets are drawn. */
typedef enum {
    TBA_NONE, TBA_ADD, TBA_DELETE, TBA_NEWSET, TBA_DELSET, TBA_NEWITEM, TBA_DELITEM, TBA_EDITITEM
} edTableAct_t;

/* The item table's buttons in [ItemTable]'s order: its part, text and what it does. */
static struct { edTablePart_t part; edTableString_t text; edTableAct_t act; } const ed_tw_buttons[] = {
    { TB_TW_NEWSET, T_NEWSET, TBA_NEWSET },
    { TB_TW_DELSET, T_DELITEMSET, TBA_DELSET },
    { TB_TW_NEWITEM, T_NEWITEM, TBA_NEWITEM },
    { TB_TW_DELITEM, T_DELITEM, TBA_DELITEM },
    { TB_TW_EDITITEM, T_EDITITEM, TBA_EDITITEM },
};

static w3iItemSet_t *Ed_TbItemSet(void) { return &edtb.work.w3i->itemTables[edtb.sel].sets[edtb.row]; }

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
    FOR_EACH_ARRAY(w3iItemSet_t, s, t->sets) free(s->items);
    free(t->sets), free(t->name);
    memmove(t, t + 1, (n - index - 1) * sizeof(*t));
    ARRAY_COUNT(w->itemTables)--, edtb.sel = edtb.row = edtb.item = edtb.named = -1;
}

static void Ed_TbNewSet(w3iItemTable_t *t) {
    w3iItemSet_t *sets = Ed_TbGrow(t->sets, ARRAY_COUNT(t->sets), 1, sizeof(*sets));
    if (!sets) return;
    t->sets = sets, edtb.row = (int32_t)ARRAY_COUNT(t->sets)++, edtb.item = -1;
}

static void Ed_TbDelSet(w3iItemTable_t *t, uint32_t set) {
    uint32_t const n = ARRAY_COUNT(t->sets);
    free(t->sets[set].items);
    memmove(&t->sets[set], &t->sets[set + 1], (n - set - 1) * sizeof(w3iItemSet_t));
    ARRAY_COUNT(t->sets)--, edtb.row = edtb.item = -1;
}

static void Ed_TbDelItem(w3iItemSet_t *s, uint32_t item) {
    uint32_t const n = ARRAY_COUNT(s->items);
    memmove(&s->items[item], &s->items[item + 1], (n - item - 1) * sizeof(w3iItem_t));
    ARRAY_COUNT(s->items)--, edtb.item = -1;
}

/* The chooser's answer: the chosen set's item being edited takes it, or a new item joins the set and is chosen. */
void Ed_TbItemPicked(uint32_t id, uint32_t chance) {
    w3iItemSet_t *s = Ed_TbItemSet();
    if (edtb.editing < 0) {
        w3iItem_t *items = Ed_TbGrow(s->items, ARRAY_COUNT(s->items), 1, sizeof(*items));
        if (!items) return;
        s->items = items, edtb.item = edtb.editing = (int32_t)ARRAY_COUNT(s->items)++;
    }
    s->items[edtb.editing] = (w3iItem_t){ chance, id };
}

/* The chooser on the chosen set's item, or on a new one (-1) with the chance the set's items leave of 100. */
static void Ed_TbItemOpen(int32_t item) {
    w3iItemSet_t const *s = Ed_TbItemSet();
    uint32_t left = 100;
    FOR_EACH_ARRAY(w3iItem_t, it, s->items) left -= MIN(left, it->chance);
    edtb.editing = item;
    Ed_TbPickOpen(2, item >= 0 ? s->items[item].id : 0, item >= 0 ? s->items[item].chance : left);
}

/* The chosen table in a list at r, as the properties dialogs list a custom table (ed_objprops.c): a line a set, then
 * its items by name with their chances; a click chooses the set or the item. */
static void Ed_TbItems(struct nk_rect r, w3iItemTable_t const *t) {
    float const lh = (float)ed.lay[LAY_LABEL].height;
    char text[2 * ED_MAX_STRING], name[ED_MAX_STRING];
    uint32_t lines = 0, line = 0;
    if (t) FOR_EACH_ARRAY(w3iItemSet_t, s, t->sets) lines += 1 + ARRAY_COUNT(s->items);
    Ed_Put(r.x, r.y, r.w, r.h);
    if (!nk_group_begin(ed.nk, "tableitems", NK_WINDOW_BORDER)) return;
    nk_layout_space_begin(ed.nk, NK_STATIC, (float)MAX(lines, 1) * lh, INT_MAX);
    FOR_LOOP(s, t ? ARRAY_COUNT(t->sets) : 0) {
        w3iItemSet_t const *set = &t->sets[s];
        snprintf(text, sizeof(text), "%s %u", edtd.text[T_SET], s + 1);
        Ed_Put(0, (float)line++ * lh, r.w, lh);
        if (nk_select_label(ed.nk, text, NK_TEXT_LEFT, edtb.row == (int32_t)s && edtb.item < 0)) edtb.row = (int32_t)s, edtb.item = -1;
        FOR_LOOP(i, ARRAY_COUNT(set->items)) {
            snprintf(text, sizeof(text), "%s %u%%", Ed_TbObjectName(set->items[i].id, name, sizeof(name)), set->items[i].chance);
            Ed_Put(ED_CHECK_W, (float)line++ * lh, r.w - ED_CHECK_W, lh);
            if (nk_select_label(ed.nk, text, NK_TEXT_LEFT, edtb.row == (int32_t)s && edtb.item == (int32_t)i))
                edtb.row = (int32_t)s, edtb.item = (int32_t)i;
        }
    }
    nk_layout_space_end(ed.nk);
    nk_group_end(ed.nk);
}

/* The Item Tables dialog: the tables by name with Add and Delete under them, the chosen table's name, and the table
 * at ItemTable_Pos in ItemTable_Size: its list takes the room [ItemTable]'s buttons leave at the right, the gap
 * between them as in the section's default size. */
void Ed_PageItemTables(w3iFile_t *w) {
    /* the list first: a click in it chooses the table the rest of the frame shows */
    Ed_SCLabel(Ed_Tb(TB_IT_LABEL), edtd.text[T_TABLES]);
    Ed_TbTableNames(Ed_Tb(TB_IT_LIST));
    w3iItemTable_t *t = edtb.sel >= 0 && (uint32_t)edtb.sel < ARRAY_COUNT(w->itemTables) ? &w->itemTables[edtb.sel] : NULL;
    w3iItemSet_t *set = t && edtb.row >= 0 && (uint32_t)edtb.row < ARRAY_COUNT(t->sets) ? &t->sets[edtb.row] : NULL;
    bool const item = set && edtb.item >= 0 && (uint32_t)edtb.item < ARRAY_COUNT(set->items);
    bool const can[] = { [TBA_NEWSET] = t, [TBA_DELSET] = set, [TBA_NEWITEM] = set, [TBA_DELITEM] = item, [TBA_EDITITEM] = item };
    struct nk_rect const tb = Ed_Tb(TB_IT_TABLE), bl = Ed_Tb(TB_TW_LIST), nb = Ed_Tb(TB_TW_NEWSET);
    edTableAct_t act = TBA_NONE;
    if (Ed_SCButton(Ed_Tb(TB_IT_ADD), edtd.text[T_ADDTABLE], true)) act = TBA_ADD;
    if (Ed_SCButton(Ed_Tb(TB_IT_DELETE), edtd.text[T_DELTABLE], t && !Ed_TbTableUsed(t->number))) act = TBA_DELETE;
    Ed_SCLabel(Ed_Tb(TB_IT_NAME_LABEL), edtd.text[T_TABLENAME]);
    if (t) Ed_TbNameField(Ed_Tb(TB_IT_NAME), &t->name);
    Ed_TbItems(nk_rect(tb.x + bl.x, tb.y + bl.y, tb.w - nb.w - (nb.x - bl.w), tb.h), t);
    FOR_LOOP(i, sizeof(ed_tw_buttons) / sizeof(*ed_tw_buttons)) {
        struct nk_rect const b = Ed_Tb(ed_tw_buttons[i].part);
        if (Ed_SCButton(nk_rect(tb.x + tb.w - b.w, tb.y + b.y, b.w, b.h), edtd.text[ed_tw_buttons[i].text], can[ed_tw_buttons[i].act]))
            act = ed_tw_buttons[i].act;
    }
    if (act == TBA_ADD) Ed_TbAddTable(w);
    else if (act == TBA_DELETE) Ed_TbDeleteTable(w, (uint32_t)edtb.sel);
    else if (act == TBA_NEWSET) Ed_TbNewSet(t);
    else if (act == TBA_DELSET) Ed_TbDelSet(t, (uint32_t)edtb.row);
    else if (act == TBA_NEWITEM) Ed_TbItemOpen(-1);
    else if (act == TBA_DELITEM) Ed_TbDelItem(set, (uint32_t)edtb.item);
    else if (act == TBA_EDITITEM) Ed_TbItemOpen(edtb.item);
}

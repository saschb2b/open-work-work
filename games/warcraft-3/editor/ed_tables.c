/*
 * ed_tables.c - Advanced > Random Groups and Item Tables (ed_tables.h, docs/editor/random-groups.md): the dialogs'
 * data from World Editor's files, the Random Groups dialog and the frame both share. A random group is a table of
 * war3map.w3i: positions (columns, each of units, buildings or items) and sets (rows, each with a chance and an object
 * a position); the map's script picks one set a group at its start (InitRandomGroups) and a placed unit "from a
 * random group" becomes the set's object of its position. The set dialog, the position types and the object chooser
 * are in ed_tables_set.c, the Item Tables dialog in ed_tables_items.c.
 */
#include "ed_tables.h"
#include "ed_drops.h"
#include <limits.h>

/* A part's section and key of UI\WorldEditLayout.txt. */
static struct { cstring_t section, key; } const ed_tb_parts[TB_COUNT] = {
    [TB_RG_DLG] = { "RandomGroupsDialog", "Dlg" },
    [TB_RG_GROUPS_LABEL] = { "RandomGroupsDialog", "GroupsLabel" },
    [TB_RG_GROUPS] = { "RandomGroupsDialog", "GroupList" },
    [TB_RG_ADD] = { "RandomGroupsDialog", "AddGroup" },
    [TB_RG_DELETE] = { "RandomGroupsDialog", "DeleteGroup" },
    [TB_RG_NAME_LABEL] = { "RandomGroupsDialog", "GroupNameLabel" },
    [TB_RG_NAME] = { "RandomGroupsDialog", "GroupNameEdit" },
    [TB_RG_POS_LABEL] = { "RandomGroupsDialog", "PosLabel" },
    [TB_RG_POS] = { "RandomGroupsDialog", "PosMenu" },
    [TB_RG_SETS] = { "RandomGroupsDialog", "SetList" },
    [TB_RG_ADDSET] = { "RandomGroupsDialog", "AddSet" },
    [TB_RG_EDITSET] = { "RandomGroupsDialog", "EditSet" },
    [TB_RG_DELSET] = { "RandomGroupsDialog", "DeleteSet" },
    [TB_RG_COPYSET] = { "RandomGroupsDialog", "CopySet" },
    [TB_RS_DLG] = { "RandomSetDialog", "Dlg" },
    [TB_RS_TYPES_DLG] = { "RandomSetDialog", "TypesDlg" },
    [TB_RS_CHANCE_LABEL] = { "RandomSetDialog", "ChanceLabel" },
    [TB_RS_CHANCE] = { "RandomSetDialog", "ChanceEdit" },
    [TB_RS_BASE] = { "RandomSetDialog", "RowBase" },
    [TB_RS_LABEL] = { "RandomSetDialog", "Label" },
    [TB_RS_TYPES_LABEL] = { "RandomSetDialog", "TypesLabel" },
    [TB_RS_TYPES_MENU] = { "RandomSetDialog", "TypesMenu" },
    [TB_RS_EDIT] = { "RandomSetDialog", "EditButton" },
    [TB_RS_IMAGE] = { "RandomSetDialog", "Image" },
    [TB_RS_NAME] = { "RandomSetDialog", "Name" },
    [TB_IT_DLG] = { "ItemTablesDialog", "Dlg" },
    [TB_IT_LABEL] = { "ItemTablesDialog", "TableLabel" },
    [TB_IT_LIST] = { "ItemTablesDialog", "TableList" },
    [TB_IT_ADD] = { "ItemTablesDialog", "AddTable" },
    [TB_IT_DELETE] = { "ItemTablesDialog", "DeleteTable" },
    [TB_IT_NAME_LABEL] = { "ItemTablesDialog", "TableNameLabel" },
    [TB_IT_NAME] = { "ItemTablesDialog", "TableNameEdit" },
    [TB_IT_TABLE] = { "ItemTablesDialog", "ItemTable" },
    [TB_TW_LIST] = { "ItemTable", "ItemList" },
    [TB_TW_NEWSET] = { "ItemTable", "ButtonNewSet" },
    [TB_TW_DELSET] = { "ItemTable", "ButtonDelSet" },
    [TB_TW_NEWITEM] = { "ItemTable", "ButtonNewItem" },
    [TB_TW_DELITEM] = { "ItemTable", "ButtonDelItem" },
    [TB_TW_EDITITEM] = { "ItemTable", "ButtonEditItem" },
    [TB_UI_DLG] = { "UnitItemDialog", "Dlg" },
    [TB_UI_PAL] = { "UnitItemDialog", "Pal" },
    [TB_UI_CHANCE_LABEL] = { "UnitItemDialog", "ChanceLabel" },
    [TB_UI_CHANCE] = { "UnitItemDialog", "ChanceEdit" },
    [TB_UI_PCT] = { "UnitItemDialog", "ChancePctLabel" },
    [TB_UI_ANY] = { "UnitItemDialog", "AnyRadio" },
    [TB_UI_LEVEL] = { "UnitItemDialog", "LevelMenu" },
    [TB_UI_CLASS] = { "UnitItemDialog", "ClassMenu" },
    [TB_UI_ITEM] = { "UnitItemDialog", "ItemRadio" },
    [TB_UI_PAL_ANY] = { "UnitItemDialog", "PalWithAny" },
};

/* A number's section and key of UI\WorldEditLayout.txt. */
static struct { cstring_t section, key; } const ed_tb_values[TBV_COUNT] = {
    [TBV_RG_LIST_BOTTOM] = { "RandomGroupsDialog", "ListBottom" },
    [TBV_RG_LIST_RIGHT] = { "RandomGroupsDialog", "ListRight" },
    [TBV_RG_BUTTONS_Y] = { "RandomGroupsDialog", "BottomButtonsY" },
    [TBV_RG_POS_LABEL_X] = { "RandomGroupsDialog", "PosLabelX" },
    [TBV_RG_POS_MENU_X] = { "RandomGroupsDialog", "PosMenuX" },
    [TBV_RG_NUM_W] = { "RandomGroupsDialog", "NumColWidth" },
    [TBV_RG_CHANCE_W] = { "RandomGroupsDialog", "ChanceColWidth" },
    [TBV_RS_CHANCE_W] = { "RandomSetDialog", "ChanceEditWidth" },
    [TBV_RS_CHANCE_Y] = { "RandomSetDialog", "ChanceEditYOffset" },
    [TBV_RS_ROW_H] = { "RandomSetDialog", "RowH" },
    [TBV_UI_PAL_RIGHT] = { "UnitItemDialog", "PalRight" },
    [TBV_UI_PAL_BOTTOM] = { "UnitItemDialog", "PalBottom" },
    [TBV_UI_CHANCE_Y] = { "UnitItemDialog", "ChanceYInc" },
    [TBV_UI_ANY_Y] = { "UnitItemDialog", "AnyYInc" },
    [TBV_EDIT_H] = { "StandardEditBox", "Height" },
};

static cstring_t const ed_tb_keys[T_COUNT] = {
    [T_GROUPS] = "WESTRING_RG_GROUPS",
    [T_ADDGROUP] = "WESTRING_RG_ADDGROUP",
    [T_DELGROUP] = "WESTRING_RG_DELGROUP",
    [T_ADDSET] = "WESTRING_RG_ADDSET",
    [T_EDITSET] = "WESTRING_RG_EDITSET",
    [T_DELSET] = "WESTRING_RG_DELSET",
    [T_COPYSET] = "WESTRING_RG_COPYSET",
    [T_TYPE_UNIT] = "WESTRING_RGTYPE_UNIT",
    [T_TYPE_BUILDING] = "WESTRING_RGTYPE_BUILDING",
    [T_TYPE_ITEM] = "WESTRING_RGTYPE_ITEM",
    [T_GROUPNAME] = "WESTRING_RG_GROUPNAME",
    [T_UNTITLEDGROUP] = "WESTRING_RG_UNTITLEDGROUP",
    [T_SET] = "WESTRING_RG_SET",
    [T_CHANCE] = "WESTRING_RG_CHANCE",
    [T_POSITIONS] = "WESTRING_RG_POSITIONS",
    [T_EDITTYPES] = "WESTRING_RG_EDITTYPES",
    [T_RS_TITLE] = "WESTRING_RS_TITLE",
    [T_RS_TYPES] = "WESTRING_RS_TITLE_TYPES",
    [T_RS_POSITION] = "WESTRING_RS_OBJECTLABEL",
    [T_RS_POS_SHORT] = "WESTRING_RS_OBJECTLABEL_SHORT",
    [T_RS_EDIT] = "WESTRING_RS_EDITOBJ",
    [T_TABLES] = "WESTRING_ITEMTABLES_TABLES",
    [T_ADDTABLE] = "WESTRING_ITEMTABLES_ADDTABLE",
    [T_DELTABLE] = "WESTRING_ITEMTABLES_DELTABLE",
    [T_TABLENAME] = "WESTRING_ITEMTABLES_TABLENAME",
    [T_UNTITLEDTABLE] = "WESTRING_ITEMTABLES_UNTITLEDTABLE",
    [T_NEWSET] = "WESTRING_ITEMTABLE_CM_SETADD",
    [T_DELITEMSET] = "WESTRING_ITEMTABLE_CM_SETDEL",
    [T_NEWITEM] = "WESTRING_ITEMTABLE_CM_ITEMADD",
    [T_EDITITEM] = "WESTRING_ITEMTABLE_CM_ITEMEDIT",
    [T_DELITEM] = "WESTRING_ITEMTABLE_CM_ITEMDEL",
    [T_NONE] = "WESTRING_NONE",
    [T_CHOOSEUNIT] = "WESTRING_UE_CHOOSEUNIT",
    [T_CHOOSEITEM] = "WESTRING_CHOOSEITEM",
    [T_ANY] = "WESTRING_ANY",
    [T_ITEM] = "WESTRING_ITEM",
};

edTablesData_t edtd;
edTables_t edtb;

/* ------------------------------------------------------------------------------------------------ the data */

/* The dialogs' strings, parts and numbers; one UI\WorldEditLayout.txt lacks is logged and stays 0. Called with the
 * strings open (ed_we.c's Ed_LoadStrings). */
void Ed_LoadTables(stbIniCache_t const *strings) {
    char *text = Ed_ReadText("UI\\WorldEditLayout.txt");
    stbIniCache_t ini = { 0 };
    memset(&edtd, 0, sizeof(edtd));
    FOR_LOOP(s, T_COUNT) Ed_Resolve(strings, ed_tb_keys[s], edtd.text[s]);
    if (!text || !Stb_IniCacheLoadBuffer(&ini, text)) return free(text);
    FOR_LOOP(p, TB_COUNT) Ed_ReadPart(&ini, ed_tb_parts[p].section, ed_tb_parts[p].key, &edtd.parts[p]);
    FOR_LOOP(v, TBV_COUNT) {
        cstring_t const value = Stb_IniCacheFind(&ini, ed_tb_values[v].section, ed_tb_values[v].key);
        edtd.values[v] = value ? atoi(value) : 0;
        if (!value)
            fprintf(stderr, "editor: UI\\WorldEditLayout.txt has no %s in [%s]\n", ed_tb_values[v].key,
                    ed_tb_values[v].section);
    }
    Stb_IniCacheFree(&ini);
    free(text);
}

struct nk_rect Ed_Tb(edTablePart_t p) {
    edRect_t const r = edtd.parts[p];
    return nk_rect((float)r.x, (float)r.y, (float)r.w, (float)r.h);
}

void *Ed_TbGrow(void *list, uint32_t count, uint32_t more, size_t size) {
    uint8_t *grown = realloc(list, (count + more) * size);
    if (!grown) return Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for a table"), NULL;
    memset(grown + count * size, 0, more * size);
    return grown;
}

edButton_t *Ed_TbObject(uint32_t id) {
    FOR_EACH_ARRAY(edUnitObj_t, o, edu.objects) if (o->b.value == id) return &o->b;
    return NULL;
}

cstring_t Ed_TbObjectName(uint32_t id, char *out, size_t size) {
    char name[ED_MAX_STRING];
    if (id) Ed_DropName(id, name);
    snprintf(out, size, "%s", id ? name : edtd.text[T_NONE]);
    return out;
}

void Ed_TbField(struct nk_rect r, char *text, int size, nk_plugin_filter filter) {
    Ed_Put(r.x, r.y, r.w, r.h ? r.h : Ed_TbV(TBV_EDIT_H));
    nk_edit_string_zero_terminated(ed.nk, NK_EDIT_FIELD, text, size, filter);
}

/* ------------------------------------------------------------------------------------------------ the groups */

static void Ed_TbFreeGroup(w3iUnitTable_t *g) {
    FOR_EACH_ARRAY(w3iUnitRow_t, r, g->rows) free(r->ids);
    free(g->rows), free(g->kinds), free(g->name);
}

/* The positions of group number the map's placed units take ("from a random group", war3mapUnits.doo's random 1):
 * the highest and one; 0 when none takes one. Such a group is not deleted and keeps those positions and their types.
 * TODO: World Editor asks (WESTRING_RG_CONFIRM_DELETEGROUP, _DELETEPOS, _CHANGETYPE1) and sets those units to none. */
static uint32_t Ed_TbUsed(uint32_t number) {
    uint32_t used = 0;
    if (!edtb.work.units) return 0;
    FOR_EACH_ARRAY(dooUnit_t, u, edtb.work.units->units)
        if (u->random == 1 && u->randGroup == number) used = MAX(used, u->randPos + 1);
    return used;
}

/* A group of one position of units and no set, named WESTRING_RG_UNTITLEDGROUP, with the number after the map's
 * highest; chosen. war3map.w3i's tables before the random groups are written then too, as the file's order asks. */
static void Ed_TbAddGroup(w3iFile_t *w) {
    w3iUnitTable_t *list = Ed_TbGrow(w->unitTables, ARRAY_COUNT(w->unitTables), 1, sizeof(*list));
    w3iUnitTable_t g = { .columns = 1, .name = strdup(edtd.text[T_UNTITLEDGROUP]), .kinds = calloc(1, sizeof(uint32_t)) };
    if (!list || !g.name || !g.kinds) {
        if (list) w->unitTables = list, Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for a random group");
        return free(g.name), free(g.kinds);
    }
    w->unitTables = list, ARRAY_COUNT(g.kinds) = 1;
    FOR_EACH_ARRAY(w3iUnitTable_t, o, w->unitTables) g.number = MAX(g.number, o->number + 1);
    edtb.sel = (int32_t)ARRAY_COUNT(w->unitTables), edtb.row = -1;
    list[ARRAY_COUNT(w->unitTables)++] = g;
    w->hasUpg = w->hasTech = w->hasUnits = true;
}

static void Ed_TbDeleteGroup(w3iFile_t *w, uint32_t index) {
    uint32_t const n = ARRAY_COUNT(w->unitTables);
    Ed_TbFreeGroup(&w->unitTables[index]);
    memmove(&w->unitTables[index], &w->unitTables[index + 1], (n - index - 1) * sizeof(w3iUnitTable_t));
    ARRAY_COUNT(w->unitTables)--, edtb.sel = edtb.row = edtb.named = -1;
}

/* A group's positions: its types and each set's objects grow (units, none) or lose their last. */
static void Ed_TbPositions(w3iUnitTable_t *g, uint32_t count) {
    uint32_t const old = g->columns;
    if (count > old) {
        uint32_t *kinds = Ed_TbGrow(g->kinds, old, count - old, sizeof(*kinds));
        if (!kinds) return;
        g->kinds = kinds;
        FOR_EACH_ARRAY(w3iUnitRow_t, r, g->rows) {
            uint32_t *ids = Ed_TbGrow(r->ids, ARRAY_COUNT(r->ids), count - ARRAY_COUNT(r->ids), sizeof(*ids));
            if (!ids) return;
            r->ids = ids, ARRAY_COUNT(r->ids) = count;
        }
    }
    g->columns = ARRAY_COUNT(g->kinds) = count;
    FOR_EACH_ARRAY(w3iUnitRow_t, r, g->rows) ARRAY_COUNT(r->ids) = count;
}

static void Ed_TbDeleteSet(w3iUnitTable_t *g, uint32_t row) {
    uint32_t const n = ARRAY_COUNT(g->rows);
    free(g->rows[row].ids);
    memmove(&g->rows[row], &g->rows[row + 1], (n - row - 1) * sizeof(w3iUnitRow_t));
    ARRAY_COUNT(g->rows)--, edtb.row = -1;
}

/* A copy of a set after the group's last; chosen. */
static void Ed_TbCopySet(w3iUnitTable_t *g, uint32_t row) {
    uint32_t const n = ARRAY_COUNT(g->rows), cols = ARRAY_COUNT(g->rows[row].ids);
    w3iUnitRow_t *rows = Ed_TbGrow(g->rows, n, 1, sizeof(*rows));
    uint32_t *ids = rows ? Ed_TbGrow(NULL, 0, MAX(cols, 1), sizeof(*ids)) : NULL;
    if (rows) g->rows = rows;
    if (!ids) return;
    memcpy(ids, rows[row].ids, cols * sizeof(*ids));
    rows[n] = (w3iUnitRow_t){ .chance = rows[row].chance, .ids = ids };
    ARRAY_COUNT(rows[n].ids) = cols, ARRAY_COUNT(g->rows)++, edtb.row = (int32_t)n;
}

/* The name field of the chosen group or table at r: the field holds the name while the choice stays, and what is
 * typed becomes the name. */
void Ed_TbNameField(struct nk_rect r, char **name) {
    if (edtb.named != edtb.sel) snprintf(edtb.name, sizeof(edtb.name), "%s", *name ? *name : ""), edtb.named = edtb.sel;
    Ed_TbField(r, edtb.name, sizeof(edtb.name), NULL);
    if (!strcmp(edtb.name, *name ? *name : "")) return;
    char *typed = strdup(edtb.name);
    if (typed) free(*name), *name = typed;
    else Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for a name");
}

/* The groups or tables by name in a list at r, the chosen one selected; a click chooses. */
static void Ed_TbNames(struct nk_rect r, uint32_t count, cstring_t (*name)(w3iFile_t const *w, uint32_t i)) {
    Ed_Put(r.x, r.y, r.w, r.h);
    if (!nk_group_begin(ed.nk, "tablenames", NK_WINDOW_BORDER)) return;
    nk_layout_row_dynamic(ed.nk, (float)ed.lay[LAY_LABEL].height, 1);
    FOR_LOOP(i, count)
        if (nk_select_label(ed.nk, Ed_SCRow(name(edtb.work.w3i, i)), NK_TEXT_LEFT, edtb.sel == (int32_t)i) && edtb.sel != (int32_t)i)
            edtb.sel = (int32_t)i, edtb.row = edtb.item = -1;
    nk_group_end(ed.nk);
}

static cstring_t Ed_TbGroupName(w3iFile_t const *w, uint32_t i) { return w->unitTables[i].name ? w->unitTables[i].name : ""; }
static cstring_t Ed_TbTableName(w3iFile_t const *w, uint32_t i) { return w->itemTables[i].name ? w->itemTables[i].name : ""; }

void Ed_TbTableNames(struct nk_rect r) { Ed_TbNames(r, ARRAY_COUNT(edtb.work.w3i->itemTables), Ed_TbTableName); }

/* The chosen group's sets in a list at r: a heading (set, chance, each position's type), then a line a set with its
 * number, chance and each position's object; a click chooses the set. TODO: World Editor's columns can be dragged
 * wider and its list scrolls sideways; here the positions share the width left of the first two columns. */
static void Ed_TbSets(struct nk_rect r, w3iUnitTable_t const *g) {
    float const lh = (float)ed.lay[LAY_LABEL].height, nw = Ed_TbV(TBV_RG_NUM_W), cw = Ed_TbV(TBV_RG_CHANCE_W);
    uint32_t const cols = g ? g->columns : 0, rows = g ? ARRAY_COUNT(g->rows) : 0;
    struct nk_style_window const *st = &ed.nk->style.window;
    float const pw = cols ? (r.w - nw - cw - st->scrollbar_size.x - 2 * st->group_padding.x) / (float)cols : 0;
    char text[ED_MAX_STRING];
    Ed_Put(r.x, r.y, r.w, r.h);
    if (!nk_group_begin(ed.nk, "tablesets", NK_WINDOW_BORDER)) return;
    nk_layout_space_begin(ed.nk, NK_STATIC, (float)(rows + 1) * lh, INT_MAX);
    Ed_SCLabel(nk_rect(0, 0, nw, lh), edtd.text[T_SET]);
    Ed_SCLabel(nk_rect(nw, 0, cw, lh), edtd.text[T_CHANCE]);
    FOR_LOOP(k, cols) Ed_SCLabel(nk_rect(nw + cw + (float)k * pw, 0, pw, lh), edtd.text[T_TYPE_UNIT + MIN(g->kinds[k], ED_TB_KINDS - 1)]);
    FOR_LOOP(i, rows) {
        float const y = (float)(i + 1) * lh;
        w3iUnitRow_t const *row = &g->rows[i];
        snprintf(text, sizeof(text), "%u", i + 1);
        Ed_Put(0, y, nw + cw + (float)cols * pw, lh);
        if (nk_select_label(ed.nk, text, NK_TEXT_LEFT, edtb.row == (int32_t)i)) edtb.row = (int32_t)i;
        snprintf(text, sizeof(text), "%u%%", row->chance);
        Ed_Put(nw, y, cw, lh), nk_label(ed.nk, text, NK_TEXT_LEFT);
        FOR_LOOP(k, MIN(cols, ARRAY_COUNT(row->ids)))
            Ed_Put(nw + cw + (float)k * pw, y, pw, lh), nk_label(ed.nk, Ed_TbObjectName(row->ids[k], text, sizeof(text)), NK_TEXT_LEFT);
    }
    nk_layout_space_end(ed.nk);
    nk_group_end(ed.nk);
}

/* The Random Groups dialog's parts as [RandomGroupsDialog] places them: the lists reach to ListBottom above the
 * dialog's lower edge and the sets to ListRight before its right one, the buttons under them sit BottomButtonsY above
 * the lower edge, the positions' label and menu count from the right edge. TODO: World Editor's Edit Types button
 * (WESTRING_RG_EDITTYPES) has no part in the file; it is put after the name field, sized as the buttons under the
 * lists. */
static void Ed_PageGroups(w3iFile_t *w) {
    struct nk_rect const dlg = Ed_Tb(TB_RG_DLG);
    float const by = dlg.h - Ed_TbV(TBV_RG_BUTTONS_Y), bottom = dlg.h - Ed_TbV(TBV_RG_LIST_BOTTOM);
    struct nk_rect groups = Ed_Tb(TB_RG_GROUPS), sets = Ed_Tb(TB_RG_SETS), pl = Ed_Tb(TB_RG_POS_LABEL), pm = Ed_Tb(TB_RG_POS);
    struct nk_rect nm = Ed_Tb(TB_RG_NAME), types = Ed_Tb(TB_RG_COPYSET);
    static edTablePart_t const under[] = { TB_RG_ADD, TB_RG_DELETE, TB_RG_ADDSET, TB_RG_EDITSET, TB_RG_DELSET, TB_RG_COPYSET };
    static edTableString_t const names[] = { T_ADDGROUP, T_DELGROUP, T_ADDSET, T_EDITSET, T_DELSET, T_COPYSET };
    /* the list first: a click in it chooses the group the rest of the frame shows */
    groups.h = bottom - groups.y;
    Ed_SCLabel(Ed_Tb(TB_RG_GROUPS_LABEL), edtd.text[T_GROUPS]);
    Ed_TbNames(groups, ARRAY_COUNT(w->unitTables), Ed_TbGroupName);
    w3iUnitTable_t *g = edtb.sel >= 0 && (uint32_t)edtb.sel < ARRAY_COUNT(w->unitTables) ? &w->unitTables[edtb.sel] : NULL;
    uint32_t const used = g ? Ed_TbUsed(g->number) : 0, least = MAX(used, 1);
    bool const row = g && edtb.row >= 0 && (uint32_t)edtb.row < ARRAY_COUNT(g->rows);
    bool const can[] = { true, g && !used, g != NULL, row, row, row };
    char numbers[ED_TB_POSITIONS][ED_TB_NUM];
    cstring_t menu[ED_TB_POSITIONS];
    int32_t hit = -1;
    sets.h = bottom - sets.y, sets.w = dlg.w - Ed_TbV(TBV_RG_LIST_RIGHT) - sets.x;
    pl.x = dlg.w - Ed_TbV(TBV_RG_POS_LABEL_X), pm.x = dlg.w - Ed_TbV(TBV_RG_POS_MENU_X);
    types.x = nm.x + nm.w + ED_CHECK_W, types.y = pm.y, types.w = Ed_TextWidth(edtd.text[T_EDITTYPES]) + ED_CHECK_W;
    Ed_SCLabel(Ed_Tb(TB_RG_NAME_LABEL), edtd.text[T_GROUPNAME]);
    if (g) Ed_TbNameField(nm, &g->name);
    FOR_LOOP(i, ED_TB_POSITIONS - least + 1) snprintf(numbers[i], ED_TB_NUM, "%u", least + i), menu[i] = numbers[i];
    Ed_SCLabel(pl, edtd.text[T_POSITIONS]);
    if (g) hit = Ed_SCMenu(pm, menu, ED_TB_POSITIONS - least + 1, MIN(MAX(g->columns, least), ED_TB_POSITIONS) - least, true);
    if (hit >= 0 && least + (uint32_t)hit != g->columns) Ed_TbPositions(g, least + (uint32_t)hit);
    if (Ed_SCButton(types, edtd.text[T_EDITTYPES], g && !used)) Ed_TbTypesOpen();
    Ed_TbSets(sets, g);
    FOR_LOOP(i, sizeof(under) / sizeof(*under)) {
        struct nk_rect r = Ed_Tb(under[i]);
        r.y = by;
        if (!Ed_SCButton(r, edtd.text[names[i]], can[i])) continue;
        if (under[i] == TB_RG_ADD) Ed_TbAddGroup(w);
        else if (under[i] == TB_RG_DELETE) Ed_TbDeleteGroup(w, (uint32_t)edtb.sel);
        else if (under[i] == TB_RG_ADDSET) Ed_TbSetOpen(-1);
        else if (under[i] == TB_RG_EDITSET) Ed_TbSetOpen(edtb.row);
        else if (under[i] == TB_RG_DELSET) Ed_TbDeleteSet(g, (uint32_t)edtb.row);
        else Ed_TbCopySet(g, (uint32_t)edtb.row);
        break; /* the lists changed under the buttons after this one */
    }
}

/* ------------------------------------------------------------------------------------------------ the dialog */

/* The dialog goes, back to the one it was opened over (a properties dialog's Edit Map Item Tables), else to none. */
static void Ed_TablesClose(void) {
    Ed_WorkClose(&edtb.work);
    ed.dialog = edtb.back;
}

static void Ed_TablesOpen(bool items, edDialog_t back) {
    memset(&edtb, 0, sizeof(edtb));
    edtb.items = items, edtb.back = back, edtb.sel = edtb.row = edtb.item = edtb.named = -1;
    if (!Ed_WorkOpen(&edtb.work) || !edtb.work.w3i) return Ed_TablesClose();
    if (items ? ARRAY_COUNT(edtb.work.w3i->itemTables) : ARRAY_COUNT(edtb.work.w3i->unitTables)) edtb.sel = 0;
    ed.dialog = DLG_TABLES;
}

/* Item tables are war3map.w3i's since format 25, The Frozen Throne's. */
bool Ed_CanItemTables(void) { return Ed_HasProps() && ed.doc.w3i->format >= 25; }
void Ed_CmdRandomGroups(void) { Ed_TablesOpen(false, DLG_NONE); }
void Ed_CmdItemTables(void) { Ed_TablesOpen(true, DLG_NONE); }
void Ed_ItemTablesOver(void) { Ed_TablesOpen(true, ed.dialog); }

/* A frame of the dialog over the main one when one is up, else of Random Groups or Item Tables with OK and Cancel. */
void Ed_TablesFrame(void) {
    struct nk_rect const dlg = Ed_Tb(edtb.items ? TB_IT_DLG : TB_RG_DLG);
    edString_t const title = edtb.items ? S_ITEMTABLES : S_RANDOMGROUPS;
    if (edtb.sub != TBS_NONE) return Ed_TbSubFrame();
    bool const shown = Ed_DialogBegin("tables", Ed_Text(title), dlg.w, dlg.h);
    if (shown) {
        if (edtb.items) Ed_PageItemTables(edtb.work.w3i);
        else Ed_PageGroups(edtb.work.w3i);
        int const ok = Ed_Buttons(dlg.w, dlg.h, (edString_t[]){ S_OK, S_CANCEL }, 2);
        if (ok == 1 || (ok == 0 && Ed_WorkOK(&edtb.work, title))) Ed_TablesClose();
    }
    Ed_DialogEnd(shown);
}

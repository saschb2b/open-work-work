/*
 * test_editor_tables.c - the Advanced menu's Random Groups and Item Tables (games/warcraft-3/editor/ed_tables.c,
 * ed_tables_set.c, ed_tables_items.c, docs/editor/random-groups.md) with test_editor.h's hand. The pathing maps
 * (tools/wc3fixturegen.py's codec_w3i) hold one group "Random group" of two positions (units, items) with the sets
 * 60% hfoo ratc and 40% hkni none, and The Frozen Throne's an item table "Item table" with the sets ratc 50% rde1 50%
 * and an empty one; none of those ids is in the fixture tables, so they show as their ids. The fixture data
 * (resources-src/EditorData) names its own objects per edition (hXft Fußvolk, hXbl Kaserne, iXpm Ring) and sizes the
 * dialogs unlike retail: [RandomGroupsDialog] 660 by 258 (TFT 670 by 268, retail 650 by 248), the set dialog's rows 23
 * apart (TFT 24, retail 22). Launch-scenario.w3m has a war3map.j in World Editor's form, which OK rewrites.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_tables.h"

#define TT_TEXTS 8 // edition texts TT_T keeps at once: a step names at most this many
#define TT_SCENARIO "Maps\\Launch-scenario.w3m" /* the map with a World Editor war3map.j (wc3fixturegen.py scenario) */
#define TT_FOOT MAKEFOURCC('h', 'X', 'f', 't') /* the fixture tables' unit Fußvolk */
#define TT_RING MAKEFOURCC('i', 'X', 'p', 'm') /* their item Ring */

/* The edition a test runs in: its fs_expansion, the letter its strings end in, its map and where the test saves, and
 * the Random Groups dialog's width and the set dialog's row height in its layout. */
static struct {
    cstring_t expansion;
    char tag;
    cstring_t map, saved, edited;
    int32_t width, row_h;
} const tt_editions[] = {
    { "0", 'R', TE_PATHING, "Maps\\Doc\\Tables.w3m", "Maps\\Doc\\TablesEdited.w3m", 660, 23 },
    { "1", 'X', TE_PATHING_TFT, "Maps\\Doc\\Tables.w3x", "Maps\\Doc\\TablesEdited.w3x", 670, 24 },
};

static uint32_t tt_ed; /* the edition of the running test */

static cstring_t TT_T(cstring_t text) {
    static char out[TT_TEXTS][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tt_editions[tt_ed].tag, out[next++ % TT_TEXTS], ED_MAX_STRING);
}

/* A click dx right of a drawn text's left edge, at its height: the widget a row places beside its label. */
static bool TT_ClickBeside(cstring_t label, float dx) {
    teText_t const *t = TE_Find(label);
    if (!t) return false;
    TE_Press(t->rect.x + dx, t->rect.y + t->rect.h / 2, SDL_BUTTON_LEFT, 1), te.release = true;
    return true;
}

/* Whether a text containing part is drawn inside the window id: the chooser's own list, not the Outliner behind the
 * dialog, which names the map's placed units (a start location, a barracks) by their palette names. */
static bool TT_DrawnIn(cstring_t id, cstring_t part) {
    struct nk_window const *win = nk_window_find(&te_nk, id);
    FOR_LOOP(i, win ? te.num_texts : 0) {
        struct nk_rect const r = te.texts[i].rect, b = win->bounds;
        if (strstr(te.texts[i].text, part) && r.x >= b.x && r.y >= b.y && r.x < b.x + b.w && r.y < b.y + b.h) return true;
    }
    return false;
}

/* Whether an item table's row shows name with chance in the chance column beside it (both drawn at one height). */
static bool TT_Row(cstring_t name, cstring_t chance) {
    FOR_LOOP(i, te.num_texts) FOR_LOOP(j, strcmp(te.texts[i].text, name) ? 0 : te.num_texts)
        if (!strcmp(te.texts[j].text, chance) && fabsf(te.texts[i].rect.y - te.texts[j].rect.y) < 1) return true;
    return false;
}

static w3iFile_t const *TT_Info(w3MapDoc_t *doc) {
    w3MapFile_t const *f = W3Map_Find(doc, "war3map.w3i");
    return f ? f->data : NULL;
}

/* A copy of the document's war3map.j, NUL-terminated for strstr; NULL without one. The caller frees it. */
static char *TT_Script(void) {
    w3MapFile_t const *f = W3Map_Find(&ed.doc.map, "war3map.j");
    blobFile_t const *j = f ? f->data : NULL;
    char *s = j ? calloc(1, ARRAY_COUNT(j->bytes) + 1) : NULL;
    if (s) memcpy(s, j->bytes, ARRAY_COUNT(j->bytes));
    return s;
}

/* Whether a group is the one the steps build: "Wachen", number 1, a position of units and one of items, one set of
 * 100% with Fußvolk and Ring. */
static bool TT_IsBuilt(w3iUnitTable_t const *g) {
    return g->name && !strcmp(g->name, "Wachen") && g->number == 1 && g->columns == 2 && ARRAY_COUNT(g->kinds) == 2 &&
           g->kinds[0] == 0 && g->kinds[1] == 2 && ARRAY_COUNT(g->rows) == 1 && g->rows[0].chance == 100 &&
           ARRAY_COUNT(g->rows[0].ids) == 2 && g->rows[0].ids[0] == TT_FOOT && g->rows[0].ids[1] == TT_RING;
}

static void TT_StepGroupsDoc(void);

/* By mouse and keyboard in each edition: Advanced > Random Groups opens the dialog [RandomGroupsDialog] sizes with
 * the map's group and its sets. Add Group makes one of a position; Add Set opens the set dialog with the chance left
 * of 100, whose Edit lists the units and heroes of the tables (no building, no item) in the chooser. Positions 2
 * adds an empty position, Edit Types makes it items, whose chooser lists the items; Copy Set and Delete Set; the name
 * field renames the group. From OK on, TT_StepGroupsDoc. */
static void TT_StepGroups(void) {
    if (te.stage >= 27) return TT_StepGroupsDoc();
    w3iFile_t const *w = edtb.work.w3i;
    w3iUnitTable_t const *g = ed.dialog == DLG_TABLES && w && ARRAY_COUNT(w->unitTables) > 1 ? &w->unitTables[1] : NULL;
    cstring_t const ok = TT_T("OK-#"), foot = TT_T("Fußvolk-#"), ring = TT_T("Ring-#");
    switch (te.stage) {
    case 0: if (ed.doc.open && TE_Click(TT_T("Erweitert-#"))) te.stage++; break;
    case 1: if (TE_Click(TT_T("Zufallsgruppen-# ..."))) te.stage++; break;
    case 2:
        if (ed.dialog != DLG_TABLES || !TE_Find(TT_T("Gruppen-#"))) break;
        T_EQ(edtd.parts[TB_RG_DLG].w, tt_editions[tt_ed].width);
        T_EQ(edtd.values[TBV_RS_ROW_H], tt_editions[tt_ed].row_h);
        T_ASSERT(TE_Find(TT_T("Zufallsgruppen-#")) && TE_Find("Random group") && edtb.sel == 0 && !TE_Drawn("WESTRING_"));
        T_ASSERT(TE_Find(TT_T("Set-#")) && TE_Find(TT_T("Chance-#")) && TE_Find(TT_T("Einheiten-#")));
        T_ASSERT(TE_Find(TT_T("Gegenstände-#")) && TE_Find("60%") && TE_Find("ratc"));
        T_ASSERT(TE_Find("40%") && TE_Find("hkni") && TE_Find(TT_T("Nichts-#"))); /* the second set's empty position */
        T_ASSERT(TE_Grey(TT_T("Set ändern-#")) && !TE_Grey(TT_T("Set neu-#"))); /* no set chosen yet */
        /* the map's nfod is "from a random group": this one's position 2, so the group and its types stay */
        T_ASSERT(TE_Grey(TT_T("G. weg-#")) && TE_Grey(TT_T("Typen bearbeiten-#")) && TE_Find("2") && !TE_Find("1 "));
        if (TE_Click(TT_T("G. neu-#"))) te.stage++;
        break;
    case 3:
        if (!g || !TE_Find(TT_T("Unbezeichnete Gruppe-#"))) break;
        T_ASSERT(edtb.sel == 1 && g->number == 1 && g->columns == 1 && !ARRAY_COUNT(g->rows) && w->hasUnits);
        if (TE_Click(TT_T("Set neu-#"))) te.stage++;
        break;
    case 4:
        if (edtb.sub != TBS_SET || !TE_Find(TT_T("Zufallsgruppen-Set-#"))) break;
        T_STREQ(edtb.chance, "100");
        T_ASSERT(TE_Find(TT_T("Position-# 1")) && !TE_Find(TT_T("Position-# 2")) && TE_Find(TT_T("Nichts-#")));
        if (TE_Click(TT_T("Wahl-#"))) te.stage++;
        break;
    case 5:
        if (edtb.sub != TBS_PICK || !TE_Find(TT_T("Einheit wählen-#"))) break;
        T_ASSERT(TE_Find(foot) && TE_Find(TT_T("Ritter-#")) && TE_Find(TT_T("Held-#")) && TE_Find(TT_T("Nichts-#")));
        T_ASSERT(nk_window_find(&te_nk, "tablepick"));
        T_ASSERT(!TT_DrawnIn("tablepick", "Kaserne") && !TT_DrawnIn("tablepick", "Ring"));
        T_ASSERT(!TT_DrawnIn("tablepick", "Startposition"));
        if (TE_Click(foot)) te.stage++;
        break;
    case 6: if (edtb.pick == TT_FOOT && TE_Click(ok)) te.stage++; break;
    case 7: if (edtb.sub == TBS_SET && edtb.ids[0] == TT_FOOT && TE_Find(foot) && TE_Click(ok)) te.stage++; break;
    case 8:
        if (edtb.sub != TBS_NONE || !g || !TE_Find(TT_T("Positionen-#"))) break;
        T_ASSERT(ARRAY_COUNT(g->rows) == 1 && g->rows[0].chance == 100 && g->rows[0].ids[0] == TT_FOOT && edtb.row == 0);
        T_ASSERT(TE_Find("100%") && TE_Find(foot));
        /* the positions' menu, PosLabelX - PosMenuX right of its label */
        if (TT_ClickBeside(TT_T("Positionen-#"), (float)(edtd.values[TBV_RG_POS_LABEL_X] - edtd.values[TBV_RG_POS_MENU_X]) + 5)) te.stage++;
        break;
    case 9: if (TE_Find("10") && TE_Click("2")) te.stage++; break;
    case 10:
        if (!g || g->columns != 2) break;
        T_ASSERT(ARRAY_COUNT(g->kinds) == 2 && !g->kinds[1] && ARRAY_COUNT(g->rows[0].ids) == 2 && !g->rows[0].ids[1]);
        if (TE_Click(TT_T("Typen bearbeiten-#"))) te.stage++;
        break;
    case 11:
        if (edtb.sub != TBS_TYPES || !TE_Find(TT_T("Zufallsgruppentyp-#"))) break;
        if (TT_ClickBeside(TT_T("Pos.-# 2"), (float)(edtd.parts[TB_RS_TYPES_MENU].x - edtd.parts[TB_RS_TYPES_LABEL].x) + 5)) te.stage++;
        break;
    case 12: if (TE_Find(TT_T("Gebäude-#")) && TE_Click(TT_T("Gegenstände-#"))) te.stage++; break;
    case 13: if (edtb.kinds[1] == 2 && TE_Click(ok)) te.stage++; break;
    case 14:
        if (edtb.sub != TBS_NONE || !g || g->kinds[1] != 2) break;
        if (TE_Click(TT_T("Set ändern-#"))) te.stage++; /* the new set is still the chosen one */
        break;
    case 15:
        if (edtb.sub != TBS_SET || !TE_Find(TT_T("Position-# 2"))) break;
        T_EQ((int32_t)(TE_Find(TT_T("Position-# 2"))->rect.y - TE_Find(TT_T("Position-# 1"))->rect.y), tt_editions[tt_ed].row_h);
        if (TT_ClickBeside(TT_T("Position-# 2"), (float)(edtd.parts[TB_RS_EDIT].x - edtd.parts[TB_RS_LABEL].x) + 5)) te.stage++;
        break;
    case 16:
        if (edtb.sub != TBS_PICK || !TE_Find(TT_T("Gegenstand wählen-#"))) break;
        T_ASSERT(edtb.pos == 1 && TE_Find(ring) && TE_Find(TT_T("Trank-#")) && !TE_Drawn("Fußvolk"));
        if (TE_Click(ring)) te.stage++;
        break;
    case 17: if (edtb.pick == TT_RING && TE_Click(ok)) te.stage++; break;
    case 18: if (edtb.sub == TBS_SET && edtb.ids[1] == TT_RING && TE_Click(ok)) te.stage++; break;
    case 19:
        if (edtb.sub != TBS_NONE || !g || g->rows[0].ids[1] != TT_RING || !TE_Find(ring)) break;
        if (TE_Click(TT_T("Set Kopie-#"))) te.stage++;
        break;
    case 20:
        if (!g || ARRAY_COUNT(g->rows) != 2) break;
        T_ASSERT(edtb.row == 1 && g->rows[1].chance == 100 && g->rows[1].ids[0] == TT_FOOT && g->rows[1].ids[1] == TT_RING);
        if (TE_Click(TT_T("Set weg-#"))) te.stage++;
        break;
    case 21:
        if (!g || ARRAY_COUNT(g->rows) != 1) break;
        T_ASSERT(edtb.row == -1 && TE_Grey(TT_T("Set Kopie-#")));
        /* the name field, GroupNameEdit right of GroupNameLabel */
        if (TT_ClickBeside(TT_T("Gruppen-Name-#"), (float)(edtd.parts[TB_RG_NAME].x - edtd.parts[TB_RG_NAME_LABEL].x) + 5)) te.stage++;
        break;
    case 22: TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 23: TE_Type("Wachen"), te.stage++; break;
    case 24:
        if (!g || !g->name || strcmp(g->name, "Wachen")) break;
        T_ASSERT(TT_IsBuilt(g));
        if (TE_Click("Random group")) te.stage++; /* the map's own group: the field holds its name now */
        break;
    case 25:
        if (edtb.sel != 0) break;
        T_STREQ(edtb.name, "Random group");
        T_STREQ(w->unitTables[1].name, "Wachen");
        te.stage++;
        break;
    case 26: if (TE_Click(ok)) te.stage++; break;
    }
}

/* After the dialog's OK: one edit named Random Groups, war3map.w3i with the group after the map's own. Undo puts
 * the file back and a save is the map as read; redone and saved, the map reads back with the group. The group is in
 * no placed unit's use, so Delete Group takes it out again. */
static void TT_StepGroupsDoc(void) {
    switch (te.stage) {
    case 27: {
        if (ed.dialog != DLG_NONE) break;
        edCmd_t const *cmd = Ed_UndoCmd();
        T_ASSERT(ed.doc.count == 1 && cmd && cmd->kind == CMD_PROPS && Ed_Dirty());
        T_ASSERT(ARRAY_COUNT(ed.doc.w3i->unitTables) == 2 && TT_IsBuilt(&ed.doc.w3i->unitTables[1]));
        if (TE_Click(TT_T("Bearbeiten-#"))) te.stage++;
        break;
    }
    case 28: if (TE_Click(TT_T("Rückgängig-#: Zufallsgruppen-#"))) te.stage++; break;
    case 29: {
        if (ed.doc.done) break;
        T_EQ(ARRAY_COUNT(ed.doc.w3i->unitTables), 1u);
        TE_RemoveSaved(tt_editions[tt_ed].saved);
        T_ASSERT(Ed_SaveAs(tt_editions[tt_ed].saved));
        T_ASSERT(TE_SameAs(tt_editions[tt_ed].saved, tt_editions[tt_ed].map));
        TE_Key(SDLK_y, KMOD_LCTRL), te.stage++;
        break;
    }
    case 30: {
        if (!ed.doc.done) break;
        uint32_t size = 0;
        w3MapDoc_t doc;
        char err[160] = "";
        TE_RemoveSaved(tt_editions[tt_ed].edited);
        T_ASSERT(Ed_SaveAs(tt_editions[tt_ed].edited));
        uint8_t *saved = TE_ReadSaved(tt_editions[tt_ed].edited, &size);
        T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
        if (saved) {
            W3Map_Decode(&doc);
            w3iFile_t const *got = TT_Info(&doc);
            T_ASSERT(got && ARRAY_COUNT(got->unitTables) == 2 && TT_IsBuilt(&got->unitTables[1]));
            T_ASSERT(got && !strcmp(got->unitTables[0].name, "Random group") && got->unitTables[0].rows[0].chance == 60);
            W3Map_Free(&doc);
        }
        free(saved);
        if (TE_Click(TT_T("Erweitert-#"))) te.stage++;
        break;
    }
    case 31: if (TE_Click(TT_T("Zufallsgruppen-# ..."))) te.stage++; break;
    case 32: if (ed.dialog == DLG_TABLES && TE_Click("Wachen")) te.stage++; break;
    case 33: if (edtb.sel == 1 && TE_Find("100%") && TE_Click(TT_T("G. weg-#"))) te.stage++; break;
    case 34:
        if (ARRAY_COUNT(edtb.work.w3i->unitTables) != 1) break;
        T_ASSERT(edtb.sel == -1 && !TE_Drawn("Wachen") && !TE_Drawn("100%") && TE_Grey(TT_T("Set neu-#")));
        if (TE_Click(TT_T("Abbrechen-#"))) te.stage++;
        break;
    case 35:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(ed.doc.count == 1 && ARRAY_COUNT(ed.doc.w3i->unitTables) == 2); /* Cancel: the document keeps it */
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++; /* as saved, the editor closes without asking */
        break;
    }
}

TEST(editor, random_groups_edit_war3mapw3i_groups_sets_and_positions) {
    FOR_LOOP(e, 2) {
        TE_Begin(TT_StepGroups);
        Cvar_Set("fs_expansion", tt_editions[e].expansion);
        tt_ed = e;
        TE_Run(tt_editions[e].map);
        T_EQ(te.stage, 36u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* Advanced > Item Tables in The Frozen Throne's map: the map's table with its sets and items, [ItemTablesDialog]'s
 * size. Add Table, New Set, New Item (the chooser lists the items and asks a chance, 100 for a set's first), Edit
 * Item changes the chance, a second item starts with what the first leaves, Delete Item and Delete Set. OK is one
 * edit named Item Tables that undo takes back; the saved map reads back with the table. */
static void TT_StepItems(void) {
    w3iFile_t const *w = edtb.work.w3i;
    w3iItemTable_t const *t = ed.dialog == DLG_TABLES && w && ARRAY_COUNT(w->itemTables) > 1 ? &w->itemTables[1] : NULL;
    cstring_t const ok = TT_T("OK-#"), ring = TT_T("Ring-#");
    switch (te.stage) {
    case 0: if (ed.doc.open && TE_Click(TT_T("Erweitert-#"))) te.stage++; break;
    case 1: if (TE_Click(TT_T("Gegenstand-Tabellen-# ..."))) te.stage++; break;
    case 2:
        if (ed.dialog != DLG_TABLES || !TE_Find(TT_T("Tabellen-#"))) break;
        T_EQ(edtd.parts[TB_IT_DLG].w, 510);
        T_ASSERT(TE_Find(TT_T("Gegenstand-Tabellen-#")) && TE_Find("Item table") && edtb.sel == 0);
        T_ASSERT(TE_Find(TT_T("Set-# 1")) && TT_Row("ratc", "50%") && TT_Row("rde1", "50%") && TE_Find(TT_T("Set-# 2")));
        T_ASSERT(TE_Grey(TT_T("Ding ändern-#")) && TE_Grey(TT_T("Ding neu-#")) && !TE_Drawn("WESTRING_"));
        if (TE_Click(TT_T("Tab. neu-#"))) te.stage++;
        break;
    case 3:
        if (!t || !TE_Find(TT_T("Unbezeichnete Gegenstand-Tabelle-#"))) break;
        T_ASSERT(edtb.sel == 1 && t->number == 1 && !ARRAY_COUNT(t->sets) && w->hasItems && !TE_Drawn("ratc"));
        if (TE_Click(TT_T("Satz neu-#"))) te.stage++;
        break;
    case 4: if (t && ARRAY_COUNT(t->sets) == 1 && edtb.row == 0 && TE_Click(TT_T("Ding neu-#"))) te.stage++; break;
    case 5:
        if (edtb.sub != TBS_PICK || !TE_Find(TT_T("Gegenstand wählen-#"))) break;
        T_STREQ(edtb.odds, "100");
        T_ASSERT(TE_Find(TT_T("Chance-#")) && TE_Find("%") && !TE_Find(TT_T("Nichts-#")) && !TE_Drawn("Fußvolk"));
        if (TE_Click(ok)) te.stage++; /* no item chosen: OK does nothing */
        break;
    case 6: if (edtb.sub == TBS_PICK && TE_Click(ring)) te.stage++; break;
    case 7: if (edtb.pick == TT_RING && TE_Click(ok)) te.stage++; break;
    case 8:
        if (edtb.sub != TBS_NONE || !t || ARRAY_COUNT(t->sets[0].items) != 1) break;
        T_ASSERT(t->sets[0].items[0].id == TT_RING && t->sets[0].items[0].chance == 100 && edtb.item == 0);
        if (TT_Row(ring, "100%") && TE_Click(TT_T("Ding ändern-#"))) te.stage++;
        break;
    case 9:
        if (edtb.sub != TBS_PICK || edtb.pick != TT_RING) break;
        /* the chance field, ChanceEdit right of ChanceLabel */
        if (TT_ClickBeside(TT_T("Chance-#"), (float)(edtd.parts[TB_UI_CHANCE].x - edtd.parts[TB_UI_CHANCE_LABEL].x) + 5)) te.stage++;
        break;
    case 10: TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 11: TE_Type("30"), te.stage++; break;
    case 12: if (!strcmp(edtb.odds, "30") && TE_Click(ok)) te.stage++; break;
    case 13:
        if (edtb.sub != TBS_NONE || !t || t->sets[0].items[0].chance != 30) break;
        T_ASSERT(ARRAY_COUNT(t->sets[0].items) == 1 && TT_Row(ring, "30%"));
        if (TE_Click(TT_T("Ding neu-#"))) te.stage++;
        break;
    case 14:
        if (edtb.sub != TBS_PICK) break;
        T_STREQ(edtb.odds, "70"); /* what the set's items leave of 100 */
        if (TE_Click(TT_T("Trank-#"))) te.stage++;
        break;
    case 15: if (edtb.pick && edtb.pick != TT_RING && TE_Click(ok)) te.stage++; break;
    case 16:
        if (edtb.sub != TBS_NONE || !t || ARRAY_COUNT(t->sets[0].items) != 2) break;
        T_ASSERT(t->sets[0].items[1].chance == 70 && edtb.item == 1);
        if (TE_Click(TT_T("Ding weg-#"))) te.stage++;
        break;
    case 17: if (t && ARRAY_COUNT(t->sets[0].items) == 1 && TE_Click(TT_T("Satz neu-#"))) te.stage++; break;
    case 18: if (t && ARRAY_COUNT(t->sets) == 2 && edtb.row == 1 && TE_Click(TT_T("Satz weg-#"))) te.stage++; break;
    case 19: if (t && ARRAY_COUNT(t->sets) == 1 && edtb.row == -1 && TE_Click(ok)) te.stage++; break;
    case 20:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(ed.doc.count == 1 && Ed_UndoCmd()->kind == CMD_PROPS && ARRAY_COUNT(ed.doc.w3i->itemTables) == 2);
        if (TE_Click(TT_T("Bearbeiten-#"))) te.stage++;
        break;
    case 21: if (TE_Click(TT_T("Rückgängig-#: Gegenstand-Tabellen-#"))) te.stage++; break;
    case 22: {
        if (ed.doc.done) break;
        uint32_t size = 0;
        w3MapDoc_t doc;
        char err[160] = "";
        T_EQ(ARRAY_COUNT(ed.doc.w3i->itemTables), 1u);
        TE_RemoveSaved(tt_editions[1].saved);
        T_ASSERT(Ed_SaveAs(tt_editions[1].saved));
        T_ASSERT(TE_SameAs(tt_editions[1].saved, tt_editions[1].map));
        Ed_Redo();
        TE_RemoveSaved(tt_editions[1].edited);
        T_ASSERT(Ed_SaveAs(tt_editions[1].edited));
        uint8_t *saved = TE_ReadSaved(tt_editions[1].edited, &size);
        T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
        if (saved) {
            W3Map_Decode(&doc);
            w3iFile_t const *got = TT_Info(&doc);
            T_ASSERT(got && ARRAY_COUNT(got->itemTables) == 2 && ARRAY_COUNT(got->itemTables[0].sets) == 2);
            w3iItemTable_t const *made = got && ARRAY_COUNT(got->itemTables) == 2 ? &got->itemTables[1] : NULL;
            T_ASSERT(made && !strcmp(made->name, TT_T("Unbezeichnete Gegenstand-Tabelle-#")) && made->number == 1);
            T_ASSERT(made && ARRAY_COUNT(made->sets) == 1 && ARRAY_COUNT(made->sets[0].items) == 1);
            T_ASSERT(made && made->sets[0].items[0].id == TT_RING && made->sets[0].items[0].chance == 30);
            W3Map_Free(&doc);
        }
        free(saved);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++; /* as saved, the editor closes without asking */
        break;
    }
    }
}

TEST(editor, item_tables_edit_war3mapw3i_tables_sets_and_items) {
    TE_Begin(TT_StepItems);
    Cvar_Set("fs_expansion", "1");
    tt_ed = 1;
    TE_Run(TE_PATHING_TFT);
    T_EQ(te.stage, 23u);
    Cvar_Set("fs_expansion", "0");
}

/* A Reign of Chaos map's war3map.w3i (format 18) has no item tables: the menu item is grey. On a map whose war3map.j
 * World Editor wrote, Random Groups' OK rewrites the script in the same edit: the group's array among the globals,
 * InitRandomGroups with the set's chance and objects, and main calling it; undo puts the script back. */
static void TT_StepScript(void) {
    char *s = NULL;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !(s = TT_Script())) break;
        T_ASSERT(!strstr(s, "InitRandomGroups") && !ARRAY_COUNT(ed.doc.w3i->unitTables));
        if (TE_Click(TT_T("Erweitert-#"))) te.stage++;
        break;
    case 1:
        if (!TE_Find(TT_T("Gegenstand-Tabellen-# ..."))) break;
        T_ASSERT(TE_Grey(TT_T("Gegenstand-Tabellen-# ...")) && !TE_Grey(TT_T("Zufallsgruppen-# ...")));
        if (TE_Click(TT_T("Zufallsgruppen-# ..."))) te.stage++;
        break;
    case 2:
        if (ed.dialog != DLG_TABLES || !TE_Find(TT_T("Gruppen-#"))) break;
        T_ASSERT(edtb.sel == -1 && TE_Grey(TT_T("G. weg-#")) && TE_Grey(TT_T("Typen bearbeiten-#")));
        if (TE_Click(TT_T("G. neu-#"))) te.stage++;
        break;
    case 3: if (edtb.sel == 0 && TE_Click(TT_T("Set neu-#"))) te.stage++; break;
    case 4: if (edtb.sub == TBS_SET && TE_Click(TT_T("Wahl-#"))) te.stage++; break;
    case 5: if (edtb.sub == TBS_PICK && TE_Click(TT_T("Fußvolk-#"))) te.stage++; break;
    case 6: if (edtb.pick == TT_FOOT && TE_Click(TT_T("OK-#"))) te.stage++; break;
    case 7: if (edtb.sub == TBS_SET && edtb.ids[0] == TT_FOOT && TE_Click(TT_T("OK-#"))) te.stage++; break;
    case 8: if (edtb.sub == TBS_NONE && ARRAY_COUNT(edtb.work.w3i->unitTables[0].rows) == 1 && TE_Click(TT_T("OK-#"))) te.stage++; break;
    case 9:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(ed.doc.count == 1 && ARRAY_COUNT(ed.doc.w3i->unitTables) == 1 && (s = TT_Script()));
        if (s) {
            T_ASSERT(strstr(s, "integer array gg_rg_000") && strstr(s, "function InitRandomGroups takes nothing returns nothing"));
            T_ASSERT(strstr(s, TT_T("// Group 0 - Unbezeichnete Gruppe-#")) && strstr(s, "call RandomDistAddItem( 0, 100 )"));
            T_ASSERT(strstr(s, "set gg_rg_000[0] = 'hXft'") && strstr(s, "call InitRandomGroups(  )"));
        }
        Ed_Undo();
        free(s), s = TT_Script();
        T_ASSERT(s && !strstr(s, "InitRandomGroups") && !ARRAY_COUNT(ed.doc.w3i->unitTables));
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
    free(s);
}

TEST(editor, random_groups_rewrite_the_map_script_and_roc_maps_have_no_item_tables) {
    TE_Begin(TT_StepScript);
    tt_ed = 0;
    TE_Run(TT_SCENARIO);
    T_EQ(te.stage, 10u);
}

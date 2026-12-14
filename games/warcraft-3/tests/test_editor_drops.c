/*
 * test_editor_drops.c - a placed unit's own item sets edited in its properties dialog (games/warcraft-3/editor/
 * ed_objprops.c, ed_tables_items.c, ed_tables_set.c, docs/editor/creep-drops.md) with test_editor.h's hand, on The
 * Frozen Throne's pathing map (tools/wc3fixturegen.py pathing-tft): its footman hfoo drops from two sets of its own,
 * ratc 100% and rde1 40% rde2 60% (none of them an item of the fixture tables, so they show as their ids), and
 * war3map.w3i has the item table "Item table". The fixture data (resources-src/EditorData) tags each string with its
 * edition and gives the items Ring (iXpm, level 2, Permanent), Trank (0), Kuriosum (1) and Rune (iXtf, level 3).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_drops.h"
#include "games/warcraft-3/editor/ed_tables.h"

#define TD_FOOTMAN 1 // hfoo's index in the pathing map's war3mapUnits.doo
#define TD_SAVED "Maps\\Doc\\Drops.w3x"
#define TD_RUNE MAKEFOURCC('i', 'X', 't', 'f')
#define TD_RAND2 MAKEFOURCC('Y', 'i', 'I', '2') /* a random Permanent item of level 2, as war3map.j reads it */
#define TD_RATC MAKEFOURCC('r', 'a', 't', 'c')
#define TD_RDE1 MAKEFOURCC('r', 'd', 'e', '1')

static dooUnit_t const *TD_Unit(void) { return &((dooUnit_t const *)Ed_List(LAYER_UNITS)->recs)[TD_FOOTMAN]; }

/* Whether an item table's row shows a name beginning with name (the list cuts a long one) with chance in the chance
 * column beside it (both drawn at one height). */
static bool TD_Row(cstring_t name, cstring_t chance) {
    FOR_LOOP(i, te.num_texts) FOR_LOOP(j, strncmp(te.texts[i].text, name, strlen(name)) ? 0 : te.num_texts)
        if (!strcmp(te.texts[j].text, chance) && fabsf(te.texts[i].rect.y - te.texts[j].rect.y) < 1) return true;
    return false;
}

/* A double-click on the footman, which opens its properties dialog. */
static bool TD_OpenFootman(void) {
    float const *pos = Ed_Pos(LAYER_UNITS, TD_FOOTMAN);
    struct nk_vec2 p;
    if (!Ed_Project(pos[0], pos[1], pos[2], &p)) return false;
    TE_DoubleClick(p.x, p.y), te.release = true;
    return true;
}

/* Whether u's drops are the sets the edit leaves: rde1 40% rde2 60%, then the random item 100% and Rune 25%. */
static bool TD_Edited(dooUnit_t const *u) {
    if (ARRAY_COUNT(u->drops) != 2 || ARRAY_COUNT(u->drops[0].items) != 2 || ARRAY_COUNT(u->drops[1].items) != 2) return false;
    dooDrop_t const *a = u->drops[0].items, *b = u->drops[1].items;
    return a[0].id == TD_RDE1 && a[0].chance == 40 && b[0].id == TD_RAND2 && b[0].chance == 100 && b[1].id == TD_RUNE && b[1].chance == 25;
}

/* Items Dropped of the footman: New Set, New Item opens the item chooser with what the set leaves of 100, Any with
 * level 2 and Permanent is the random item, a second New Item is Rune at a typed 25%, Delete Set takes the first set.
 * The buttons are the properties dialog's own texts (WESTRING_UPROPS_DROPTABLE_*), the items named, not ids. OK is
 * one edit that undo takes back; the saved map reads back with the sets. */
static void TD_StepSets(void) {
    switch (te.stage) {
    case 0: if (ed.doc.open && TD_OpenFootman()) te.stage++; break;
    case 1: if (ed.dialog == DLG_OBJPROPS && TE_Click("Abgelegte Gegenstände-X")) te.stage++; break;
    case 2:
        if (!TE_Find("Gegenstände-Set-X 1")) break;
        T_ASSERT(TD_Row("ratc", "100%") && TD_Row("rde2", "60%") && TE_Find("Gegenstände-Set-X 2"));
        T_ASSERT(!TE_Grey("Neuer Satz-X") && TE_Grey("Neues Ding-X") && TE_Grey("Satz löschen-X") && !TE_Drawn("WESTRING_"));
        if (TE_Click("Neuer Satz-X")) te.stage++;
        break;
    case 3: if (TE_Find("Gegenstände-Set-X 3") && !TE_Grey("Neues Ding-X") && TE_Click("Neues Ding-X")) te.stage++; break;
    case 4:
        if (edtb.sub != TBS_PICK || !TE_Find("Gegenstand wählen-X")) break;
        T_STREQ(edtb.odds, "100");
        T_ASSERT(TE_Find("Beliebig-X") && TE_Find("Gegenstand-X") && TE_Find("Ring-X"));
        if (TE_Click("Beliebig-X")) te.stage++;
        break;
    case 5: if (edtb.any && TE_Click("Beliebige Stufe-X")) te.stage++; break;
    case 6: if (TE_Click("Stufe-X 2")) te.stage++; break;
    case 7: if (TE_Find("Stufe-X 2") && TE_Click("Beliebige Klasse-X")) te.stage++; break;
    case 8: if (TE_Click("Dauerhaft-X")) te.stage++; break;
    case 9: if (TE_Find("Dauerhaft-X") && TE_Click("OK-X")) te.stage++; break;
    case 10:
        if (edtb.sub != TBS_NONE || !TD_Row("Zufallsgegenstand-X (Stufe-X 2,", "100%")) break;
        if (TE_Click("Neues Ding-X")) te.stage++;
        break;
    case 11:
        if (edtb.sub != TBS_PICK) break;
        T_STREQ(edtb.odds, "0");
        if (TE_Click("Rune-X")) te.stage++;
        break;
    case 12: {
        teText_t const *t = TE_Find("Chance-X");
        if (edtb.pick != TD_RUNE || edtb.any || !t) break;
        float const dx = (float)(edtd.parts[TB_UI_CHANCE].x - edtd.parts[TB_UI_CHANCE_LABEL].x) + 5;
        TE_Press(t->rect.x + dx, t->rect.y + t->rect.h / 2, SDL_BUTTON_LEFT, 1), te.release = true, te.stage++;
        break;
    }
    case 13: TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 14: TE_Type("25"), te.stage++; break;
    case 15: if (!strcmp(edtb.odds, "25") && TE_Click("OK-X")) te.stage++; break;
    case 16: if (edtb.sub == TBS_NONE && TD_Row("Rune-X", "25%") && TE_Click("Gegenstände-Set-X 1")) te.stage++; break;
    case 17: if (!TE_Grey("Satz löschen-X") && TE_Click("Satz löschen-X")) te.stage++; break;
    case 18:
        if (TE_Find("ratc") || TE_Find("Gegenstände-Set-X 3")) break;
        T_ASSERT(ARRAY_COUNT(TD_Unit()->drops) == 2 && TD_Unit()->drops[0].items[0].id == TD_RATC); /* not yet */
        if (TE_Click("OK-X")) te.stage++;
        break;
    case 19: {
        char name[ED_MAX_STRING];
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(ed.doc.count == 1 && Ed_UndoCmd()->kind == CMD_MODIFY && TD_Edited(TD_Unit()));
        Ed_DropName(TD_RAND2, name); /* the whole name the list cut */
        T_STREQ(name, "Zufallsgegenstand-X (Stufe-X 2, Dauerhaft-X)");
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    }
    case 20: {
        if (ed.doc.done) break;
        uint32_t size = 0;
        w3MapDoc_t doc;
        char err[160] = "";
        T_ASSERT(ARRAY_COUNT(TD_Unit()->drops) == 2 && TD_Unit()->drops[0].items[0].id == TD_RATC);
        Ed_Redo();
        TE_RemoveSaved(TD_SAVED);
        T_ASSERT(Ed_SaveAs(TD_SAVED));
        uint8_t *saved = TE_ReadSaved(TD_SAVED, &size);
        T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
        if (saved) {
            W3Map_Decode(&doc);
            w3MapFile_t const *f = W3Map_Find(&doc, "war3mapUnits.doo");
            unitsFile_t const *units = f ? f->data : NULL;
            T_ASSERT(units && ARRAY_COUNT(units->units) > TD_FOOTMAN && TD_Edited(&units->units[TD_FOOTMAN]));
            W3Map_Free(&doc);
        }
        free(saved);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++; /* as saved, the editor closes without asking */
        break;
    }
    }
}

TEST(editor, drops_edit_a_units_own_item_sets_with_random_items) {
    TE_Begin(TD_StepSets);
    Cvar_Set("fs_expansion", "1");
    TE_Run(TE_PATHING_TFT);
    T_EQ(te.stage, 21u);
    Cvar_Set("fs_expansion", "0");
}

/* Use Item Table From Map, then Edit Map Item Tables opens Advanced > Item Tables over the properties dialog; its
 * Cancel comes back to the dialog on the same page, and the dialog's Cancel makes no edit. */
static void TD_StepMapTables(void) {
    switch (te.stage) {
    case 0: if (ed.doc.open && TD_OpenFootman()) te.stage++; break;
    case 1: if (ed.dialog == DLG_OBJPROPS && TE_Click("Abgelegte Gegenstände-X")) te.stage++; break;
    case 2: if (TE_Click("Eigene Gegenstand-Tabelle verwenden-X")) te.stage++; break;
    case 3: if (TE_Click("Gegenstand-Tabelle von Karte verwenden-X")) te.stage++; break;
    case 4:
        if (!TE_Find("Item table") || TE_Grey("Karten-Gegenstand-Tabellen bearbeiten-X")) break;
        if (TE_Click("Karten-Gegenstand-Tabellen bearbeiten-X")) te.stage++;
        break;
    case 5:
        if (ed.dialog != DLG_TABLES || !TE_Find("Tabellen-X")) break;
        T_ASSERT(edtb.items && TE_Find("Item table"));
        if (TE_Click("Abbrechen-X")) te.stage++;
        break;
    case 6:
        if (ed.dialog != DLG_OBJPROPS || !TE_Find("Gegenstand-Tabelle von Karte verwenden-X")) break;
        if (TE_Click("Abbrechen-X")) te.stage++;
        break;
    case 7:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(!ed.doc.done && ARRAY_COUNT(TD_Unit()->drops) == 2);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, drops_edit_map_item_tables_returns_to_the_dialog) {
    TE_Begin(TD_StepMapTables);
    Cvar_Set("fs_expansion", "1");
    TE_Run(TE_PATHING_TFT);
    T_EQ(te.stage, 8u);
    Cvar_Set("fs_expansion", "0");
}

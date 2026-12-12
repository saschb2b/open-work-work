/*
 * test_editor_object_marks.c - what marks a changed value in the Object Editor and what names its edits
 * (games/warcraft-3/editor/ed_object_mark.c, ed_object_filter.c, ed_object_undo.c, docs/editor/object-filter.md) with
 * test_editor.h's hand on the pathing maps, in both editions. The fixture's Footman hXft has no changes in the map; its
 * Hit Points are 425 in Reign of Chaos's tables and 435 in The Frozen Throne's, its strings end in the edition's
 * letter, and the reset button's icon is the fixture's [WorldEditArt] ToolBarIcon_Undo, so nothing passes on a
 * constant copied into C.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_object.h"

#define TM_ONLY "Show only modified"           /* OWWSTRING_OE_MODIFIEDONLY */
#define TM_TREE "Modified objects"             /* OWWSTRING_OE_TREEMODIFIED */
#define TM_RESET "Editor-Toolbar-Undo.blp"     /* the fixture's [WorldEditArt] ToolBarIcon_Undo */
#define TM_UHPM MAKEFOURCC('u', 'h', 'p', 'm') /* Hit Points */
#define TM_H001 MAKEFOURCC('h', '0', '0', '1') /* the map's custom unit Wache, of hXft */

/* The edition a test runs in: its fs_expansion, the letter its strings end in, its pathing map and the Footman's Hit
 * Points in its tables. */
static struct {
    cstring_t expansion;
    char tag;
    cstring_t map, hp;
} const tm_editions[] = {
    { "0", 'R', TE_PATHING, "425" },
    { "1", 'X', TE_PATHING_TFT, "435" },
};

static uint32_t tm_ed, tm_click; /* the edition of the running test; the next click of its walk */

static cstring_t TM_T(cstring_t text) {
    static char out[8][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tm_editions[tm_ed].tag, out[next++ % 8], ED_MAX_STRING);
}

static cstring_t const tm_hxft[] = { "Modul-#", "Objekt-Editor-#", "Standard-Einheiten-#", "Mensch-#", "Nahkampf-#",
                                     "Einheiten-#", "Fußvolk-#", NULL };

/* The texts drawn as text: how many (a name is the tree's row and the Name field's value). */
static uint32_t TM_Count(cstring_t text) {
    uint32_t n = 0;
    FOR_LOOP(i, te.num_texts) n += !strcmp(te.texts[i].text, text);
    return n;
}

/* The Hit Points row's label and its value, the text after it. */
static teText_t const *TM_Hp(void) { return TE_Find(TM_T("Werte-# - Trefferpunkte-#")); }
static bool TM_HpIs(cstring_t value) {
    teText_t const *t = TM_Hp();
    return t && t + 1 < te.texts + te.num_texts && !strcmp(t[1].text, value);
}

/* The reset buttons drawn: how many, and where the one on row's height is (false when none is). */
static uint32_t TM_Resets(teText_t const *row, float *x, float *y) {
    float const h = (float)ed.lay[LAY_LABEL].height, mid = row ? row->rect.y + row->rect.h / 2 : -1e9f;
    float ix, iy;
    uint32_t n = 0;
    *x = *y = -1;
    for (; TE_IconN(TM_RESET, n, &ix, &iy); n++)
        if (iy > mid - h / 2 && iy < mid + h / 2) *x = ix, *y = iy;
    return n;
}

/* The last edit's name as Undo shows it. */
static cstring_t TM_Undo(void) {
    edCmd_t const *cmd = Ed_UndoCmd();
    return cmd && cmd->kind == CMD_OBJECTS ? cmd->rec.objs->name : "";
}

/* A changed field's row gets a reset button and its edit a name; Show only modified keeps the changed rows, the tree's
 * Modified objects the changed objects; the reset button resets the field as one edit Undo restores; Ed_ObjEditField
 * opens a field's value dialog for another module. Deleting a custom object is named by the Edit menu's item and the
 * object. */
static void TM_Step(void) {
    static uint32_t base; /* the reset icons drawn before a field changes: the toolbar's Undo */
    float x, y;
    char want[ED_OBJ_UNDO];
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || tm_hxft[tm_click]) {
            if (ed.doc.open && TE_Click(TM_T(tm_hxft[tm_click]))) tm_click++;
            break;
        }
        te.stage++;
        break;
    case 1: {
        if (!TM_HpIs(tm_editions[tm_ed].hp) || !TE_Find(TM_ONLY) || !TE_Find(TM_TREE)) break;
        base = TM_Resets(TM_Hp(), &x, &y);
        T_ASSERT(x < 0); /* an unchanged row has no reset button */
        w3ObjField_t const *f = W3_ObjField(&edoe.data[edoe.tab], TM_UHPM);
        T_ASSERT(f && edoe.sel >= 0 && Ed_ObjSetField(&edoe.objs[edoe.sel], f, 0, "500"));
        te.stage++;
        break;
    }
    case 2:
        if (!TM_HpIs("500")) break;
        snprintf(want, sizeof(want), "%s %s -> 500", TM_T("Fußvolk-#: Trefferpunkte-#"), tm_editions[tm_ed].hp);
        T_STREQ(TM_Undo(), want);
        T_EQ(TM_Resets(TM_Hp(), &x, &y), base + 1);
        T_ASSERT(x >= 0); /* the changed row's */
        { /* Name, unchanged, is the row before: a row high and the gap apart (an empty reset cell took a row more) */
            teText_t const *name = TE_Find(TM_T("Text-# - Name-#")), *hp = TM_Hp();
            float const pitch = (float)ed.lay[LAY_LABEL].height + ed.nk->style.window.spacing.y;
            T_ASSERT(name && hp && hp->rect.y - name->rect.y == pitch);
        }
        T_ASSERT(TE_Find(TM_T("Text-# - Name-#")) && TE_Find(TM_T("Gebäude-#")));
        if (TE_Click(TM_ONLY)) te.stage++;
        break;
    case 3:
        if (TE_Find(TM_T("Text-# - Name-#"))) break;
        T_ASSERT(TM_HpIs("500") && !TE_Find(TM_T("Kampf-# - Rüstungsart-#")));
        if (TE_Click(TM_ONLY)) te.stage++;
        break;
    case 4: if (TE_Find(TM_T("Text-# - Name-#")) && TE_Click(TM_TREE)) te.stage++; break;
    case 5:
        if (TE_Find(TM_T("Gebäude-#"))) break;
        T_ASSERT(TM_Count(TM_T("Fußvolk-#")) == 2u); /* its tree row, its Name value */
        TM_Resets(TM_Hp(), &x, &y);
        T_ASSERT(x >= 0);
        if (x >= 0) TE_Down(x, y), te.release = true, te.stage++;
        break;
    case 6:
        if (!TM_HpIs(tm_editions[tm_ed].hp)) break;
        T_EQ(ed.doc.done, 2u);
        snprintf(want, sizeof(want), "%s -> %s", TM_T("Fußvolk-#: Trefferpunkte-# 500"), tm_editions[tm_ed].hp);
        T_STREQ(TM_Undo(), want);
        T_EQ(TM_Resets(TM_Hp(), &x, &y), base);
        T_EQ(TM_Count(TM_T("Fußvolk-#")), 1u); /* unchanged again: out of the tree, its fields still listed */
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 7: /* another module's way to a value (the search's "Footman: Hit Points"): its dialog, as a double click */
        if (!TM_HpIs("500")) break;
        T_ASSERT(ed.doc.done == 1 && TM_Count(TM_T("Fußvolk-#")) == 2u);
        T_ASSERT(!Ed_ObjEditField(TM_H001, 0)); /* no field of that id: nothing opens */
        T_ASSERT(!Ed_ObjEditField(TM_UHPM, 1)); /* a plain field has no level 1 */
        T_EQ(ed.dialog, DLG_NONE);
        T_ASSERT(Ed_ObjEditField(TM_UHPM, 0));
        te.stage++;
        break;
    case 8:
        if (!TE_Find(TM_T("Abbrechen-#"))) break;
        T_ASSERT(edoe.dialog == OD_FIELD && edoe.data[edoe.tab].fields[edoe.field].id == TM_UHPM);
        T_STREQ(edoe.value, "500");
        if (TE_Click(TM_T("Abbrechen-#"))) te.stage++;
        break;
    case 9: if (ed.dialog == DLG_NONE && TM_HpIs("500") && TE_Click(TM_TREE)) te.stage++; break;
    case 10: {
        if (!TE_Find(TM_T("Gebäude-#"))) break;
        FOR_LOOP(i, ARRAY_COUNT(edoe.objs)) if (edoe.objs[i].custom && edoe.objs[i].id == TM_H001) Ed_ObjSelect((int32_t)i);
        T_ASSERT(edoe.sel >= 0 && edoe.objs[edoe.sel].id == TM_H001);
        te.stage++;
        break;
    }
    case 11: if (TE_Find(TM_T("Wache-#"))) TE_Key(SDLK_DELETE, 0), te.stage++; break;
    case 12:
        if (ed.doc.done != 2) break;
        T_STREQ(TM_Undo(), TM_T("Objekt löschen (Einheit)-#: Wache-#"));
        te.stage++;
        break;
    case 13: /* every edit undone: the map closes without asking to be saved */
        if (ed.doc.done) Ed_Undo();
        else TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, object_editor_marks_and_names_the_changed_values) {
    FOR_LOOP(e, 2) {
        TE_Begin(TM_Step);
        Cvar_Set("fs_expansion", tm_editions[e].expansion);
        tm_ed = e, tm_click = 0;
        TE_Run(tm_editions[e].map);
        T_EQ(te.stage, 14u);
    }
    Cvar_Set("fs_expansion", "0");
}

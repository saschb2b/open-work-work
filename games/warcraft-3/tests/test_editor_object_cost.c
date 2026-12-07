/*
 * test_editor_object_cost.c - what an Object Editor edit makes the editor build again
 * (games/warcraft-3/editor/ed_object.c's Ed_ObjChanged, docs/editor/object-edit-cost.md) with test_editor.h's hand,
 * on the pathing maps in both editions: a value that names no model loads none again, a name still renames the
 * tree's row, the model field still loads the new model, an undo still builds everything.
 */
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_object.h"

#define TC_HFOO MAKEFOURCC('h', 'f', 'o', 'o') /* a unit the pathing maps place */
#define TC_UMDL MAKEFOURCC('u', 'm', 'd', 'l') /* a unit's model file, which the fixture's metadata does not list */
#define TC_MODEL "Units\\Test\\Other" /* a model no fixture names */

static struct {
    cstring_t expansion;
    char tag;
    cstring_t map;
} const tc_editions[] = { { "0", 'R', TE_PATHING }, { "1", 'X', TE_PATHING_TFT } };

static uint32_t tc_ed, tc_click, tc_loads; /* the running edition; its walk's next click; LoadModel calls kept */

static cstring_t TC_T(cstring_t text) {
    static char out[8][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tc_editions[tc_ed].tag, out[next++ % 8], ED_MAX_STRING);
}

/* Every LoadModel call of the run so far. */
static uint32_t TC_Loads(void) {
    uint32_t n = 0;
    FOR_LOOP(i, te.num_models) n += te.loads[i];
    return n;
}

static bool TC_Loaded(cstring_t part) {
    FOR_LOOP(i, te.num_models) if (strstr(te.models[i], part)) return true;
    return false;
}

static uint32_t TC_Drawn(cstring_t text) {
    uint32_t n = 0;
    FOR_LOOP(i, te.num_texts) n += !strcmp(te.texts[i].text, text);
    return n;
}

static void TC_Step(void) {
    static cstring_t const walk[] = { "Modul-#", "Objekt-Editor-#", "Standard-Einheiten-#", "Mensch-#", "Nahkampf-#",
                                      "Einheiten-#", "Fußvolk-#", "Werte-# - Trefferpunkte-#", NULL };
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !walk[tc_click]) te.stage += ed.doc.open && edoe.field >= 0;
        else if (TE_Click(TC_T(walk[tc_click]))) tc_click++;
        break;
    case 1:
        tc_loads = TC_Loads();
        T_ASSERT(tc_loads > 0); /* the map's placements are drawn as models */
        TE_Key(SDLK_RETURN, 0), te.stage++;
        break;
    case 2: if (ed.dialog == DLG_OBJECT) TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 3: TE_Type("777"), te.stage++; break;
    case 4: TE_Key(SDLK_RETURN, 0), te.wait = 3, te.stage++; break;
    case 5:
        T_ASSERT(ed.dialog == DLG_NONE && ed.doc.done == 1);
        T_EQ(TC_Loads(), tc_loads); /* hit points name no model: none is loaded again */
        T_ASSERT(edoe.sel >= 0 && TE_Find(TC_T("Fußvolk-#"))); /* the tree keeps its choice and its rows */
        if (TE_Click(TC_T("Text-# - Name-#"))) te.stage++;
        break;
    case 6: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 7: if (ed.dialog == DLG_OBJECT) TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 8: TE_Type("Renamed"), te.stage++; break;
    case 9: TE_Key(SDLK_RETURN, 0), te.wait = 3, te.stage++; break;
    case 10: {
        T_ASSERT(ed.dialog == DLG_NONE && ed.doc.done == 2);
        T_EQ(TC_Drawn("Renamed"), 2u); /* a name: the tree's row follows, beside the field's value */
        T_EQ(TC_Loads(), tc_loads);
        edObj_t const o = { .id = TC_HFOO, .base = TC_HFOO };
        w3ObjField_t const f = { .id = TC_UMDL, .store = OBJ_STRING };
        T_ASSERT(!TC_Loaded(TC_MODEL) && Ed_ObjSetField(&o, &f, 0, TC_MODEL));
        te.wait = 3, te.stage++;
        break;
    }
    case 11:
        T_ASSERT(TC_Loaded(TC_MODEL)); /* the model field: the placed unit is drawn as its new model */
        tc_loads = TC_Loads();
        TE_Key(SDLK_z, KMOD_LCTRL), te.wait = 3, te.stage++;
        break;
    case 12:
        T_ASSERT(ed.doc.done == 2 && TC_Loads() > tc_loads); /* an undo can be of anything: the models resolve again */
        te.stage++;
        break;
    case 13:
        if (ed.doc.done) {
            Ed_Undo();
            break;
        }
        T_ASSERT(TC_Drawn(TC_T("Fußvolk-#")) >= 1 && !TC_Drawn("Renamed")); /* the undo of a name: the row again */
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, object_editor_edit_builds_again_only_what_the_field_changes) {
    FOR_LOOP(e, 2) {
        TE_Begin(TC_Step);
        Cvar_Set("fs_expansion", tc_editions[e].expansion);
        tc_ed = e, tc_click = 0;
        TE_Run(tc_editions[e].map);
        T_EQ(te.stage, 14u);
    }
    Cvar_Set("fs_expansion", "0");
}

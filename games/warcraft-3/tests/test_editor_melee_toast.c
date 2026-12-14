/*
 * test_editor_melee_toast.c - an edit that ends the melee map says so with a toast (games/warcraft-3/editor/
 * ed_meleetoast.c, docs/editor/melee-toast.md): World Editor's warning and first reason with What changes? and Undo,
 * the Inspector's "Melee Map: No, because ..." line, the What changes? dialog listing every reason with its own Undo,
 * and the toast gone once the map moved on from its edit. Driven by clicks on what the last frame drew, in both
 * editions, whose fixture strings carry the edition's letter (resources-src/EditorData).
 */
#include <stdio.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_meleetoast.h"
#include "editor/edp.h"
#include "common/mapinfo.h"

static uint32_t tmt_ed; /* the edition of the running test: 0 Reign of Chaos, 1 The Frozen Throne */

static cstring_t TMT_T(cstring_t text) {
    static char out[4][2 * ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tmt_ed ? 'X' : 'R', out[next++ & 3], sizeof(out[0]));
}

static bool TMT_Melee(void) { return ed.doc.w3i && ed.doc.w3i->flags & melee_map; }

/* Scenario > Force Properties > Use Custom Forces > OK from stage at, one click a stage: the edit that ends the
 * melee map. True once it is made and a frame with the dialog closed (and the toast, which waits for that) is drawn. */
static bool TMT_Forces(uint32_t at) {
    switch (te.stage - at) {
    case 0: if (ed.dialog == DLG_NONE && TE_Click(TMT_T("Szenario-#"))) te.stage++; return false;
    case 1: if (TE_Click(TMT_T("Streitmacht-Eigenschaften-# ..."))) te.stage++; return false;
    case 2: if (ed.dialog == DLG_SCENARIO && TE_Click(TMT_T("Eigene Streitmächte verwenden-#"))) te.stage++; return false;
    case 3: if (TE_Click(TMT_T("OK-#"))) te.stage++; return false;
    }
    return ed.dialog == DLG_NONE && !TE_Find(TMT_T("OK-#"));
}

static void TMT_Step(void) {
    /* WESTRING_TOOLBAR_UNDO: Reign of Chaos's fixture names WESTRING_MENU_UNDO, whose & goes */
    cstring_t const undo = tmt_ed ? "Rückgängig-X" : "Rückgängig-R:", reason = TMT_T("Eigene Streitkräfte wurden eingerichtet-# ...");
    switch (te.stage) {
    case 0: if (!ed.doc.open && ed.dialog == DLG_NONE) TE_Key(SDLK_n, KMOD_LCTRL), te.stage++; break;
    case 1: if (TE_Find(TMT_T("Neue Karte erzeugen-#")) && TE_Click(TMT_T("OK-#"))) te.stage++; break;
    case 2:
        if (!ed.doc.open || ed.dialog != DLG_NONE) break;
        T_ASSERT(TMT_Melee() && !Edp_ToastCount() && !TE_Find(ED_MELEE_WHAT)); /* a melee map: nothing to explain */
        T_ASSERT(TE_Click("Inspector")); /* the right dock's tab: Map Overview shows the verdict */
        te.stage++;
        break;
    case 7:
        if (!TMT_Forces(3)) break;
        /* the toast: World Editor's warning with the first reason, What changes? and Undo; the Inspector's line */
        T_ASSERT(!TMT_Melee() && Edp_ToastCount() == 1 && Ed_UndoCmd() && Ed_UndoCmd()->melee);
        T_ASSERT(TE_Drawn(TMT_T("Diese Karte wird nicht mehr als Nahkampf-Karte")) && TE_Find(undo) && TE_Find(ED_MELEE_WHAT));
        T_ASSERT(TE_Drawn(TMT_T("Nahkampf-Karte-#: Nein-#, " ED_MELEE_BECAUSE)));
        T_ASSERT(TE_Click(undo));
        te.stage++;
        break;
    case 8: /* the toast's Undo took the edit back: a melee map again, the toast and the Inspector's line gone */
        if (ed.doc.done) break;
        T_ASSERT(TMT_Melee() && !(ed.doc.w3i->flags & use_custom_forces) && !Edp_ToastCount());
        T_ASSERT(!TE_Drawn(ED_MELEE_BECAUSE));
        te.stage++;
        break;
    case 13:
        if (!TMT_Forces(9)) break;
        T_ASSERT(Edp_ToastCount() == 1 && TE_Click(ED_MELEE_WHAT)); /* the toast's, drawn over the Inspector's */
        te.stage++;
        break;
    case 14: /* What changes?: every reason, what the game does, and Undo while the edit is the last */
        if (ed.dialog != DLG_MELEE) break;
        T_EQ(Edp_ToastCount(), 0u); /* pressed: its question is answered */
        T_ASSERT(TE_Drawn(TMT_T("Diese Karte wird nicht mehr als Nahkampf-Karte")) && TE_Find(reason));
        T_ASSERT(TE_Drawn("The game plays it") && TE_Drawn("The lobby lists"));
        T_ASSERT(TE_Click(undo));
        te.stage++;
        break;
    case 15:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(ed.doc.done == 0 && TMT_Melee());
        te.stage++;
        break;
    case 20: /* the edit undone by Ctrl+Z: the toast's Undo would take back something else, so it goes */
        if (!TMT_Forces(16)) break;
        T_EQ(Edp_ToastCount(), 1u);
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 21:
        if (ed.doc.done) break;
        T_ASSERT(TMT_Melee() && !Edp_ToastCount());
        te.stage++;
        break;
    case 26:
        if (!TMT_Forces(22)) break;
        T_ASSERT(Edp_ToastCount() == 1 && TE_Click("Palette")); /* the right dock's tab: its pane is under the toast */
        te.stage++;
        break;
    case 27: /* the click put the pane on top, over the toast: the user went on, the question ends, the edit stays */
        T_ASSERT(!Edp_ToastCount() && !TMT_Melee() && Ed_UndoCmd() && Ed_UndoCmd()->melee);
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++; /* back to the new map, which closes without asking to save */
        break;
    case 28:
        if (ed.doc.done) break;
        TE_Close(), te.stage++;
        break;
    default: TMT_Forces(te.stage < 9 ? 3 : te.stage < 16 ? 9 : te.stage < 22 ? 16 : 22); break;
    }
}

TEST(editor_melee_toast, says_why_and_undoes_by_click) {
    FOR_LOOP(e, 2) {
        tmt_ed = e;
        TE_Begin(TMT_Step);
        Cvar_Set("fs_expansion", e ? "1" : "0");
        TE_Run(NULL);
        T_EQ(te.stage, 29u);
    }
    Cvar_Set("fs_expansion", "0");
}

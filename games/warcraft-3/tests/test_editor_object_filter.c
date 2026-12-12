/*
 * test_editor_object_filter.c - the Object Editor's field filter and Ctrl+F (games/warcraft-3/editor/ed_object_filter.c,
 * docs/editor/object-filter.md) with test_editor.h's hand on the pathing maps Maps\Editor\Pathing.w3m and .w3x, in
 * both editions. The fixture's Units\UnitMetaData.slk gives the Footman hXft fields whose labels carry the edition's
 * letter ("Werte-R - Trefferpunkte-R"), so a filter that matched a constant copied into C would find nothing; the
 * filter's own texts come from the shipped UI\OpenWorkWorkEditStrings.txt.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_object.h"
#include "games/warcraft-3/editor/ed_object_filter.h"

#define TO_HINT "Filter fields by name or ID..." /* OWWSTRING_OE_FILTER */
#define TO_NONE "No field matches the filter."   /* OWWSTRING_OE_NOMATCH */
#define TO_UDTY MAKEFOURCC('u', 'd', 't', 'y')   /* Defense Type, the field the id "udty" finds */

/* The edition a test runs in: its fs_expansion, the letter its strings end in and its pathing map. */
static struct {
    cstring_t expansion;
    char tag;
    cstring_t map;
} const to_editions[] = {
    { "0", 'R', TE_PATHING },
    { "1", 'X', TE_PATHING_TFT },
};

static uint32_t to_ed, to_click; /* the edition of the running test; the next click of its walk */

static cstring_t TO_T(cstring_t text) {
    static char out[8][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, to_editions[to_ed].tag, out[next++ % 8], ED_MAX_STRING);
}

static cstring_t const to_hxft[] = { "Modul-#", "Objekt-Editor-#", "Standard-Einheiten-#", "Mensch-#", "Nahkampf-#",
                                     "Einheiten-#", "Fußvolk-#", NULL };

static bool TO_Walk(cstring_t const *walk) {
    if (!walk[to_click]) return true;
    if (TE_Click(TO_T(walk[to_click]))) to_click++;
    return false;
}

/* Which of the Footman's rows the list draws: Hit Points, Defense Type and Name. */
static bool TO_Hp(void) { return TE_Find(TO_T("Werte-# - Trefferpunkte-#")) != NULL; }
static bool TO_Def(void) { return TE_Find(TO_T("Kampf-# - Rüstungsart-#")) != NULL; }
static bool TO_Name(void) { return TE_Find(TO_T("Text-# - Name-#")) != NULL; }

/* With the Object Editor open but another window active, Ctrl+F puts the keyboard in the filter over the field list;
 * typed words keep the rows whose label holds them ("treff" Hit Points), a field id keeps its row ("udty"), a text no
 * row holds says so. While the filter has the keyboard Delete and letters are its text's (nothing is edited), Down
 * walks the rows it keeps and Enter opens the chosen field's value dialog; the button by the text empties it. */
static void TO_StepFilter(void) {
    switch (te.stage) {
    case 0: if (ed.doc.open && TO_Walk(to_hxft)) te.stage++; break;
    case 1: {
        struct nk_window const *bar = nk_window_find(ed.nk, "toolbar");
        if (!TO_Hp() || !TE_Find(TO_HINT) || !bar) break;
        T_ASSERT(TO_Def() && TO_Name() && !Ed_ObjFilterTyping());
        /* another window has the keyboard, the pointer on it (Nuklear activates the window under a resting pointer):
         * Ctrl+F must still reach the filter */
        TE_Move(bar->bounds.x + bar->bounds.w - 2, bar->bounds.y + bar->bounds.h / 2);
        nk_window_set_focus(ed.nk, "toolbar");
        te.stage++;
        break;
    }
    case 2:
        T_ASSERT(!nk_window_is_active(ed.nk, "objects"));
        TE_Key(SDLK_f, KMOD_LCTRL), te.stage++;
        break;
    case 3:
        if (!Ed_ObjFilterTyping()) break;
        T_ASSERT(ed.dialog == DLG_NONE); /* no Find dialog */
        TE_Type("treff"), te.stage++;
        break;
    case 4:
        if (TO_Def()) break;
        T_ASSERT(TO_Hp() && !TO_Name() && !TE_Find(TO_HINT));
        T_STREQ(Ed_ObjFilterQuery(), "treff");
        TE_Key(SDLK_DELETE, 0), te.stage++; /* the caret is at the end: nothing to delete, and no object goes */
        break;
    case 5:
        T_ASSERT(ed.doc.count == 0 && edoe.sel >= 0);
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 6: TE_Type("UDTY"), te.stage++; break;
    case 7:
        if (TO_Hp()) break;
        T_ASSERT(TO_Def() && !TO_Name());
        TE_Key(SDLK_DOWN, 0), te.stage++;
        break;
    case 8:
        if (edoe.field < 0) break;
        T_EQ(edoe.data[edoe.tab].fields[edoe.field].id, (uint32_t)TO_UDTY);
        TE_Key(SDLK_RETURN, 0), te.stage++;
        break;
    case 9:
        if (ed.dialog != DLG_OBJECT) break;
        if (TE_Click(TO_T("Abbrechen-#"))) te.stage++;
        break;
    case 10:
        if (ed.dialog != DLG_NONE) break;
        TE_Key(SDLK_f, KMOD_LCTRL), te.stage++;
        break;
    case 11: if (Ed_ObjFilterTyping()) TE_Type("wolke"), te.stage++; break;
    case 12:
        if (!TE_Find(TO_NONE)) break;
        T_ASSERT(!TO_Hp() && !TO_Def() && !TO_Name());
        T_STREQ(Ed_ObjFilterQuery(), "wolke"); /* Ctrl+F chose the old text, which the typing replaced */
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 13: TE_Key(SDLK_BACKSPACE, 0), te.stage++; break;
    case 14:
        if (!TO_Hp()) break;
        T_ASSERT(TO_Def() && TO_Name() && !Ed_ObjFilterQuery()[0] && !TE_Find(TO_NONE));
        T_ASSERT(ed.doc.count == 0 && !Ed_Dirty());
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, object_editor_filter_keeps_the_fields_whose_label_or_id_matches) {
    FOR_LOOP(e, 2) {
        TE_Begin(TO_StepFilter);
        Cvar_Set("fs_expansion", to_editions[e].expansion);
        to_ed = e, to_click = 0;
        TE_Run(to_editions[e].map);
        T_EQ(te.stage, 15u);
    }
    Cvar_Set("fs_expansion", "0");
}

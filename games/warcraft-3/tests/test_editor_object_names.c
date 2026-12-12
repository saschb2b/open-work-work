/*
 * test_editor_object_names.c - object ids in the Object Editor's values shown by their objects' names
 * (games/warcraft-3/editor/ed_object_names.c, docs/editor/object-filter.md) with test_editor.h's hand on the pathing
 * maps, in both editions. The fixture's upgrade RXhw requires the Barracks hXbl at its second level and hXbl and the
 * Knight hXca at its third, in Units\HumanUpgradeFunc.txt; its Units\UpgradeMetaData.slk gives Requirements (greq)
 * the type techList, as 1.29.2's does. The names, the Barracks' editor suffix among them, end in the edition's letter.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_object.h"
#include "games/warcraft-3/editor/ed_object_filter.h"

#define TN_RXHW MAKEFOURCC('R', 'X', 'h', 'w') /* the fixture's upgrade of three levels */

static struct {
    cstring_t expansion;
    char tag;
    cstring_t map;
} const tn_editions[] = {
    { "0", 'R', TE_PATHING },
    { "1", 'X', TE_PATHING_TFT },
};

static uint32_t tn_ed, tn_click; /* the edition of the running test; the next click of its walk */

static cstring_t TN_T(cstring_t text) {
    static char out[8][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tn_editions[tn_ed].tag, out[next++ % 8], ED_MAX_STRING);
}

static cstring_t const tn_walk[] = { "Modul-#", "Objekt-Editor-#", "Ausbaustufen-Typ-#", "Standard-Ausbaustufen-#",
                                     "Menschen-#", "Eisenschwerter-# (Ost-#)", NULL };

/* The value drawn after a label: the text after it, as the list draws the pair; NULL when the label is not drawn. */
static cstring_t TN_Drawn(cstring_t label) {
    teText_t const *t = TE_Find(label);
    return t && t + 1 < te.texts + te.num_texts ? t[1].text : NULL;
}

static bool TN_Shows(cstring_t label, cstring_t value) {
    cstring_t const drawn = TN_Drawn(label);
    if (drawn && strcmp(drawn, value)) fprintf(stderr, "%s shows \"%s\", not \"%s\"\n", label, drawn, value);
    return drawn && !strcmp(drawn, value);
}

/* The filter brings RXhw's Requirements up (an id finds its rows); each level's ids are drawn as the objects' names,
 * an empty level as nothing; raw data shows the ids as the map stores them. */
static void TN_Step(void) {
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || tn_walk[tn_click]) {
            if (ed.doc.open && TE_Click(TN_T(tn_walk[tn_click]))) tn_click++;
            break;
        }
        te.stage++;
        break;
    case 1:
        if (edoe.sel < 0 || edoe.objs[edoe.sel].id != TN_RXHW) break;
        TE_Key(SDLK_f, KMOD_LCTRL), te.stage++;
        break;
    case 2: if (Ed_ObjFilterTyping()) TE_Type("greq"), te.stage++; break;
    case 3:
        if (!TE_Find(TN_T("Stufe 3-# - Technik-# - Voraussetzungen-#"))) break;
        T_ASSERT(TN_Shows(TN_T("Stufe 2-# - Technik-# - Voraussetzungen-#"), TN_T("Kaserne-# (Ost-#)")));
        T_ASSERT(TN_Shows(TN_T("Stufe 3-# - Technik-# - Voraussetzungen-#"), TN_T("Kaserne-# (Ost-#), Ritter-#")));
        T_ASSERT(TE_Find(TN_T("Stufe 1-# - Technik-# - Voraussetzungen-#")) && !TE_Drawn("hXbl"));
        TE_Key(SDLK_d, KMOD_LCTRL), te.stage++;
        break;
    case 4:
        if (!edoe.raw || !TE_Drawn("hXbl,hXca")) break;
        T_ASSERT(TE_Find("hXbl") && !TE_Drawn(TN_T("Ritter-#")));
        TE_Key(SDLK_d, KMOD_LCTRL), te.stage++;
        break;
    case 5:
        if (edoe.raw) break;
        T_ASSERT(ed.doc.count == 0 && !Ed_Dirty()); /* looking is no edit */
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, object_editor_shows_object_ids_by_their_names) {
    FOR_LOOP(e, 2) {
        TE_Begin(TN_Step);
        Cvar_Set("fs_expansion", tn_editions[e].expansion);
        tn_ed = e, tn_click = 0;
        TE_Run(tn_editions[e].map);
        T_EQ(te.stage, 6u);
    }
    Cvar_Set("fs_expansion", "0");
}

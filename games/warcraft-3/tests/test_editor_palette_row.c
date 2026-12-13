/* A result is one target, including the field id at the right edge. */
#include "test_editor.h"
#include "editor/edp.h"
#include "games/warcraft-3/editor/ed_object.h"
#include <string.h>

static void pr_step(void) {
    uint32_t count;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        TE_Key(SDLK_k, KMOD_LCTRL), te.stage++;
        break;
    case 1: TE_Type("hXft uhpm"), te.stage++; break;
    case 2: {
        edpPaletteHit_t const *hits = Edp_PaletteHits(&count);
        T_ASSERT(count && !strchr(hits[0].label, '>'));
        T_ASSERT(TE_Click("uhpm"));
        te.stage++;
        break;
    }
    case 3:
        T_ASSERT(!Edp_PaletteIsOpen() && ed.dialog == DLG_OBJECT && edoe.dialog == OD_FIELD);
        T_ASSERT(!Ed_Dirty());
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 4: TE_Close(), te.stage++; break;
    }
}

TEST(editor_field_search, clicking_the_field_id_opens_the_value) {
    FOR_LOOP(e, 2) {
        TE_Begin(pr_step);
        Cvar_Set("fs_expansion", e ? "1" : "0");
        TE_Run(e ? TE_PATHING_TFT : TE_PATHING);
        T_EQ(te.stage, 5u);
    }
    Cvar_Set("fs_expansion", "0");
}

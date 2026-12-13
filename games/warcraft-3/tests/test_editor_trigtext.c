/*
 * test_editor_trigtext.c - a parameter's value in the trigger text as World Editor shows it (ed_trigtext.c,
 * docs/editor/trigger-functions.md): a TRIGSTR_ key as the map's war3map.wts string, a region's, a camera's and a
 * trigger's generated global as the object's name with WESTRING_GENVAR_SUFFIX (the fixture's " <gen-R>", not
 * retail's), a placed unit with its number; a key or name the map lacks shows as it is. Launch-generated has a
 * region, a camera and a Footman (games/warcraft-3/game.mk). Reign of Chaos and The Frozen Throne.
 */
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_trigger_local.h"
#include "games/warcraft-3/editor/ed_trigtext.h"

static struct {
    cstring_t expansion, map;
    char tag;
} const tt_editions[] = {
    { "0", "Maps\\Launch-generated.w3m", 'R' },
    { "1", "Maps\\Launch-generated.w3x", 'X' },
};

static uint32_t tt_ed;

static cstring_t TT_T(cstring_t text) {
    static char out[4][ED_MAX_STRING];
    static uint32_t n;
    return TE_Tagged(text, tt_editions[tt_ed].tag, out[n++ % 4], ED_MAX_STRING);
}

/* value's text, "" when it shows as it is. */
static cstring_t TT_Text(cstring_t value) {
    static char out[ED_MAX_STRING];
    return Ed_TrigValueText(value, out, sizeof(out)) ? out : "";
}

static void TT_Step(void) {
    if (!ed.doc.open || !TE_Drawn(tt_editions[tt_ed].map)) return;
    T_ASSERT(Ed_TrigEnsure());
    T_STREQ(TT_Text("TRIGSTR_001"), TT_T("Noch eine Testkarte-#")); /* the map's name, war3map.wts's STRING 1 */
    T_STREQ(TT_Text("TRIGSTR_999"), "");
    T_STREQ(TT_Text("gg_rct_Region_000"), TT_T("Region 000 <gen-#>"));
    T_STREQ(TT_Text("gg_cam_Camera_001"), TT_T("Camera 001 <gen-#>"));
    T_STREQ(TT_Text(tt_ed ? "gg_trg_Nahkampf_Initialisierung_X" : "gg_trg_Nahkampf_Initialisierung_R"),
            TT_T("Nahkampf-Initialisierung-# <gen-#>"));
    T_ASSERT(strstr(TT_Text("gg_unit_hfoo_0000"), TT_T(" 0000 <gen-#>")) != NULL); /* the Footman's name before */
    T_STREQ(TT_Text("gg_rct_Nowhere"), "");
    T_STREQ(TT_Text("udg_Gold"), "");
    TE_Close(), te.stage++;
}

TEST(editor_trigtext, trigger_text_names_strings_regions_cameras_triggers_and_units) {
    FOR_LOOP(e, 2) {
        tt_ed = e;
        TE_Begin(TT_Step);
        Cvar_Set("fs_expansion", tt_editions[e].expansion);
        TE_Run(tt_editions[e].map);
        T_EQ(te.stage, 1u);
    }
    Cvar_Set("fs_expansion", "0");
}

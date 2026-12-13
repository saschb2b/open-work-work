/*
 * test_editor_trigreveal.c - Ctrl+K's picks in the triggers (ed_search.c) through the Trigger Editor's entry points
 * (Ed_TrigReveal in ed_trigger_ui.c, Ed_TrigVarsChoose in ed_trigvars.c, docs/editor/trigger-references.md): a
 * trigger picked inside a category shut in the tree opens the category and shows its row, and a variable picked opens
 * the Variables dialog with that variable chosen, so its Find References works on it. Before, the pick set the
 * trigger with its row still hidden, and the dialog came up with no variable chosen. Reign of Chaos and The Frozen
 * Throne, through the real windows.
 */
#include <math.h>
#include <string.h>

#include "test_editor.h"
#include "editor/edp.h"
#include "games/warcraft-3/editor/ed_trigger_local.h"

#define TV_ROW_SLOP 4.0f  // pixels; how far a symbol button's triangle centre may sit from its row's text centre
#define TV_INDENT 64.0f   // pixels; how far right of its category's name a trigger's name sits in the tree, at most

static struct {
    cstring_t expansion, map;
    char tag;
} const tv_editions[] = {
    { "0", "Maps\\Launch-generated.w3m", 'R' },
    { "1", "Maps\\Launch-generated.w3x", 'X' },
};

static uint32_t tv_ed;
static int32_t tv_trig;

static cstring_t TV_T(cstring_t text) {
    static char out[4][ED_MAX_STRING];
    static uint32_t n;
    return TE_Tagged(text, tv_editions[tv_ed].tag, out[n++ % 4], ED_MAX_STRING);
}

/* The tree's row of the default trigger's category: its name as drawn, or NULL. The first drawn, the topmost: The
 * Frozen Throne's fixture map has a second category and a trigger of the same name below it, which TE_Find (the
 * last drawn) would give. */
static teText_t const *TV_Category(void) {
    if (tv_trig < 0) return NULL;
    uint32_t const cat = edt.t.triggers[tv_trig].category;
    FOR_EACH_ARRAY(wtgCategory_t, c, edt.t.categories) {
        if (c->id != cat) continue;
        FOR_LOOP(i, te.num_texts) if (!strcmp(te.texts[i].text, c->name)) return &te.texts[i];
    }
    return NULL;
}

/* Whether the trigger's name shows as a row of the tree, under its category's: the trigger's own name field on the
 * right shows it too, so the place tells the two apart. */
static bool TV_InTree(void) {
    teText_t const *cat = TV_Category();
    if (!cat) return false;
    cstring_t const name = edt.t.triggers[tv_trig].name;
    FOR_LOOP(i, te.num_texts) {
        teText_t const *t = &te.texts[i];
        if (!strcmp(t->text, name) && t->rect.y > cat->rect.y && fabsf(t->rect.x - cat->rect.x) < TV_INDENT) return true;
    }
    return false;
}

/* A click on the open-or-shut triangle left of the category's name. */
static bool TV_ToggleCategory(void) {
    teText_t const *cat = TV_Category();
    if (!cat) return false;
    float const mid = cat->rect.y + cat->rect.h / 2;
    FOR_LOOP(i, te.num_tris) {
        struct nk_vec2 const p = te.tris[i];
        if (p.x >= cat->rect.x || fabsf(p.y - mid) > TV_ROW_SLOP) continue;
        TE_Down(p.x, p.y), te.release = true;
        return true;
    }
    fprintf(stderr, "no triangle beside the category's row\n");
    return false;
}

static void TV_Step(void) {
    char why[128] = "";
    switch (te.stage) {
    case 0: /* two variables, so choosing the first by default would not pass */
        if (!ed.doc.open || !TE_Drawn(tv_editions[tv_ed].map)) break;
        T_ASSERT(Ed_TrigEnsure());
        T_ASSERT(Ed_TrigSetVar("Alpha", "integer", 0, "", why, sizeof(why)));
        T_ASSERT(Ed_TrigSetVar("GoldBonus", "integer", 0, "", why, sizeof(why)));
        tv_trig = -1;
        FOR_LOOP(i, ARRAY_COUNT(edt.t.triggers))
            if (!strcmp(edt.t.triggers[i].name, TV_T("Nahkampf-Initialisierung-#"))) tv_trig = (int32_t)i;
        T_ASSERT(tv_trig >= 0);
        TE_Key(SDLK_F4, 0), te.stage++;
        break;
    case 1:
        if (TV_InTree()) te.stage += TV_ToggleCategory();
        break;
    case 2: /* the category shut: its trigger has no row; the module closed, as a pick finds it */
        if (TV_InTree()) break;
        Ed_CmdCloseModule();
        TE_Key(SDLK_k, KMOD_LCTRL), te.stage++;
        break;
    case 3:
        if (Edp_PaletteIsOpen()) TE_Type("nahkampf init"), te.stage++;
        break;
    case 4:
        if (TE_Drawn(TV_T("Nahkampf-Initialisierung-#"))) TE_Key(SDLK_RETURN, 0), te.stage++;
        break;
    case 5: /* the Trigger Editor up on the trigger, its category open again and its row in the tree */
        if (Edp_PaletteIsOpen() || !Ed_TrigShown() || !TV_InTree()) break;
        T_EQ(edt.sel, tv_trig);
        Ed_CmdCloseModule();
        TE_Key(SDLK_k, KMOD_LCTRL), te.stage++;
        break;
    case 6:
        if (Edp_PaletteIsOpen()) TE_Type("goldbonus"), te.stage++;
        break;
    case 7:
        if (TE_Drawn("GoldBonus")) TE_Key(SDLK_RETURN, 0), te.stage++;
        break;
    case 8: /* the Variables dialog with GoldBonus chosen: its Find References is not greyed out */
        if (Edp_PaletteIsOpen() || ed.dialog != DLG_TRIGGER || !TE_Find("Find References")) break;
        T_ASSERT(!TE_Grey("Find References"));
        te.stage += TE_Click("Find References");
        break;
    case 9: /* and it found GoldBonus, not Alpha */
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(TE_Find("GoldBonus") != NULL);
        T_ASSERT(TE_Find("Alpha") == NULL);
        while (Ed_CanUndo()) Ed_Undo(); /* the variables: the map closes without asking to save */
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_trigreveal, ctrl_k_opens_a_shut_category_and_chooses_a_variable) {
    FOR_LOOP(e, 2) {
        tv_ed = e;
        TE_Begin(TV_Step);
        Cvar_Set("fs_expansion", tv_editions[e].expansion);
        TE_Run(tv_editions[e].map);
        T_EQ(te.stage, 10u);
    }
    Cvar_Set("fs_expansion", "0");
}

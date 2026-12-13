/*
 * test_editor_trigpicker.c - the function dialog's searchable picker (ed_trigsearch.c, docs/editor/trigger-search.md)
 * and where a new function goes (ed_trigfuncs.c): with an action of the trigger chosen, New Action's function goes
 * right after it, not at the trigger's end. Reign of Chaos and The Frozen Throne, through the real Trigger Editor
 * window.
 */
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_trigger_local.h"

/* Each edition's default trigger lists its actions in another order: the first action's row and its function. */
static struct {
    cstring_t expansion, map, row, first;
    char tag;
} const tp_editions[] = {
    { "0", "Maps\\Launch-generated.w3m", "Computergegner starten-#", "MeleeStartingAI", 'R' },
    { "1", "Maps\\Launch-generated.w3x", "Siegbedingungen pruefen-#", "TestVictory", 'X' },
};

static uint32_t tp_ed, tp_count;
static int32_t tp_at;

static cstring_t TP_T(cstring_t text) {
    static char out[4][ED_MAX_STRING];
    static uint32_t n;
    return TE_Tagged(text, tp_editions[tp_ed].tag, out[n++ % 4], ED_MAX_STRING);
}

static bool TP_ClickIcon(cstring_t prefix) {
    char name[ED_MAX_STRING];
    float x, y;
    snprintf(name, sizeof(name), "%s-%c.blp", prefix, tp_editions[tp_ed].tag);
    if (!TE_Icon(name, &x, &y)) return false;
    TE_Down(x, y), te.release = true;
    return true;
}

/* The default trigger is the map initialization event, then MeleeStartingAI and TestVictory. */
static void TP_Step(void) {
    wtgTrigger_t const *g = Ed_TrigSel();
    switch (te.stage) {
    case 0:
        if (ed.doc.open && TE_Drawn(tp_editions[tp_ed].map)) TE_Key(SDLK_F4, 0), te.stage++;
        break;
    case 1:
        te.stage += TE_Click(TP_T("Nahkampf-Initialisierung-#"));
        break;
    case 2: /* the first action chosen in the trigger's list */
        if (!g || !TE_Click(TP_T(tp_editions[tp_ed].row))) break;
        tp_count = ARRAY_COUNT(g->funcs), tp_at = -1;
        FOR_LOOP(i, tp_count) if (tp_at < 0 && !strcmp(g->funcs[i].name, tp_editions[tp_ed].first)) tp_at = (int32_t)i;
        T_ASSERT(tp_at >= 0 && (uint32_t)tp_at + 1 < tp_count); /* an action follows it */
        te.stage++;
        break;
    case 3:
        te.stage += TP_ClickIcon("Test-NewAction");
        break;
    case 4:
        if (ed.dialog != DLG_TRIGGER || !TE_Find(TP_T("Neue Aktion-#"))) break;
        TE_Type("Text"), te.stage++; /* DisplayTextToForce's list name: the only match, chosen as typed */
        break;
    case 5:
        if (!TE_Find("Text") || TE_Find("Sieg")) break; /* the list holds the matches only */
        te.stage += TE_Click(TP_T("OK-#"));
        break;
    case 6:
        if (ed.dialog != DLG_NONE || !g) break;
        T_EQ(ARRAY_COUNT(g->funcs), tp_count + 1);
        /* right after the chosen action, before the ones that followed it: it was appended after the last */
        T_ASSERT(ARRAY_COUNT(g->funcs) == tp_count + 1 && !strcmp(g->funcs[tp_at].name, tp_editions[tp_ed].first));
        T_ASSERT(ARRAY_COUNT(g->funcs) == tp_count + 1 && !strcmp(g->funcs[tp_at + 1].name, "DisplayTextToForce"));
        Ed_Undo();
        T_EQ(ARRAY_COUNT(Ed_TrigSel()->funcs), tp_count);
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_trigpicker, search_chooses_a_function_and_it_goes_after_the_chosen_row) {
    FOR_LOOP(e, 2) {
        tp_ed = e;
        TE_Begin(TP_Step);
        Cvar_Set("fs_expansion", tp_editions[e].expansion);
        TE_Run(tp_editions[e].map);
        T_EQ(te.stage, 7u);
    }
    Cvar_Set("fs_expansion", "0");
}

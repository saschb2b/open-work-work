/*
 * test_editor_trigcheck.c - the triggers war3map.j cannot be written from (ed_trigcheck.c, ed_scripterr.c,
 * docs/editor/trigger-check.md). A GUI condition with an unset parameter: its trigger is marked in the tree with the
 * reason, Save As stops with the question and a Console row for it, a row of the question opens the condition, Yes
 * saves at Save As's path (not the map's own), Validate Map Triggers warns while the condition is there and says the
 * check passed once it is gone, and a custom-text trigger's script error names the trigger and its line. Reign of
 * Chaos and The Frozen Throne, through the real windows.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_trigger_local.h"
#include "games/warcraft-3/editor/ed_trigcheck.h"
#include "games/warcraft-3/editor/ed_console.h"
#include "games/warcraft-3/editor/ed_script.h"

static struct {
    cstring_t expansion, map, saved, yes;
    char tag;
} const tk_editions[] = {
    { "0", "Maps\\Launch-generated.w3m", "Maps\\Triggers\\Checked.w3m", "Maps\\Triggers\\CheckedYes.w3m", 'R' },
    { "1", "Maps\\Launch-generated.w3x", "Maps\\Triggers\\Checked.w3x", "Maps\\Triggers\\CheckedYes.w3x", 'X' },
};

static cstring_t const tk_reason = "Condition 1: OperatorCompareInteger has an unset parameter";

static uint32_t tk_ed, tk_logged;
static int32_t tk_trig;

static cstring_t TK_T(cstring_t text) {
    static char out[4][ED_MAX_STRING];
    static uint32_t n;
    return TE_Tagged(text, tk_editions[tk_ed].tag, out[n++ % 4], ED_MAX_STRING);
}

/* A GUI trigger Spawn whose condition's third parameter is not set. */
static void TK_Setup(void) {
    T_ASSERT(Ed_TrigEnsure());
    tk_trig = Ed_TrigAddNamed("Spawn", 0, false);
    T_ASSERT(tk_trig >= 0);
    wtgTrigger_t *g = &edt.t.triggers[tk_trig];
    wtgParam_t *ps = calloc(3, sizeof(*ps));
    wtgFunc_t *grown = realloc(g->funcs, (ARRAY_COUNT(g->funcs) + 1) * sizeof(*grown));
    T_ASSERT(ps && grown);
    ps[0] = (wtgParam_t){ .type = WTG_STRING, .value = strdup("1") };
    ps[1] = (wtgParam_t){ .type = WTG_PRESET, .value = strdup("OperatorIntEqual") };
    ps[2] = (wtgParam_t){ .type = WTG_UNSET, .value = strdup("") };
    g->funcs = grown, g->funcs[ARRAY_COUNT(g->funcs)++] = (wtgFunc_t){ .kind = WTG_CONDITION, .name = strdup("OperatorCompareInteger"), .enabled = 1, .params = ps, .params_count = 3 };
    T_ASSERT(Ed_TrigCommit(TS_UNDO_MODIFY_TRIGGER, false));
}

static void TK_StepAsk(void) {
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !TE_Drawn(tk_editions[tk_ed].map)) break;
        TK_Setup();
        T_ASSERT(Ed_TrigCheckBadge(tk_trig) && !strcmp(Ed_TrigCheckBadge(tk_trig), tk_reason));
        T_ASSERT(Ed_TrigCheckBadge(0) == NULL); /* the default trigger is written */
        TE_Key(SDLK_F4, 0), te.stage++;
        break;
    case 1: /* the tree's mark; Save As stops before it writes, with the question and the Console's rows */
        if (!Ed_TrigShown() || !TE_Find("!")) break;
        tk_logged = Ed_ConsoleCount();
        T_ASSERT(!Ed_SaveAs(tk_editions[tk_ed].saved));
        T_ASSERT(Ed_TrigCheckAsking());
        T_EQ(Ed_ConsoleCount(), tk_logged + 2); /* the condition's row and the status */
        T_ASSERT(strstr(ed.status, "Trigger functions not written to war3map.j: 1.") != NULL);
        T_STREQ(ed.doc.path, tk_editions[tk_ed].map);
        te.stage++;
        break;
    case 2:
        if (!TE_Find("Triggers Not in the Script")) break;
        T_ASSERT(TE_Drawn("Functions of the changed triggers that cannot be written to war3map.j: 1."));
        T_ASSERT(TE_Drawn("Save anyway?"));
        te.stage += TE_Click(tk_reason); /* the row: the question goes, the Trigger Editor shows the condition */
        break;
    case 3:
        if (Ed_TrigCheckAsking()) break;
        T_EQ(ed.dialog, DLG_NONE);
        T_EQ(edt.sel, tk_trig);
        T_ASSERT(Ed_SaveAs(tk_editions[tk_ed].saved)); /* asked at this point already: the second try saves */
        T_STREQ(ed.doc.path, tk_editions[tk_ed].saved);
        te.stage++;
        break;
    }
}

static void TK_StepYes(void) {
    switch (te.stage) {
    case 4: /* a change: the question again, and Yes saves at the path Save As was given */
        T_ASSERT(Ed_TrigSetFlag((uint32_t)tk_trig, ED_TRIG_INITIALLY, false));
        T_ASSERT(!Ed_SaveAs(tk_editions[tk_ed].yes));
        T_STREQ(ed.doc.path, tk_editions[tk_ed].saved);
        te.stage += Ed_TrigCheckAsking();
        break;
    case 5: te.stage += TE_Click(TK_T("Ja-#")); break;
    case 6:
        if (Ed_TrigCheckAsking()) break;
        T_STREQ(ed.doc.path, tk_editions[tk_ed].yes); /* not the map's own path, Checked */
        T_ASSERT(!Ed_Dirty());
        Ed_CmdValidate(); /* the old script passes, the condition still keeps the triggers out: a warning */
        T_EQ(ed.dialog, DLG_NONE);
        te.stage++;
        break;
    case 7:
        if (!TE_Drawn("Trigger functions not written to war3map.j: 1.")) break;
        T_ASSERT(Ed_TrigDeleteAt((uint32_t)tk_trig));
        Ed_CmdValidate();
        te.stage++;
        break;
    case 8:
        if (!TE_Drawn("war3map.j passes the check: no errors.")) break;
        T_ASSERT(Ed_SaveAs(tk_editions[tk_ed].yes)); /* nothing to ask: the triggers reach the script */
        TE_Close(), te.stage++;
        break;
    }
}

static void TK_Step(void) {
    if (te.stage < 4) TK_StepAsk();
    else TK_StepYes();
}

TEST(editor_trigcheck, unwritten_triggers_are_marked_logged_and_asked_about_before_save) {
    FOR_LOOP(e, 2) {
        tk_ed = e;
        TE_Begin(TK_Step);
        Cvar_Set("fs_expansion", tk_editions[e].expansion);
        TE_RemoveSaved(tk_editions[e].saved), TE_RemoveSaved(tk_editions[e].yes);
        TE_Run(tk_editions[e].map);
        T_EQ(te.stage, 9u);
        TE_RemoveSaved(tk_editions[e].saved), TE_RemoveSaved(tk_editions[e].yes);
    }
    Cvar_Set("fs_expansion", "0");
}

/* A custom-text trigger's error on its second line: the script check's row names the trigger and that line. */
static void TK_StepPlace(void) {
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !TE_Drawn(tk_editions[tk_ed].map)) break;
        tk_trig = Ed_TrigAddNamed("Broken", 0, true);
        T_ASSERT(tk_trig >= 0);
        T_ASSERT(Ed_TrigSetCustomCode((uint32_t)tk_trig, "function InitTrig_Broken takes nothing returns nothing\n"
                                                         "    call NoSuchFunction()\nendfunction\n"));
        Ed_CmdValidate();
        T_EQ(ed.dialog, DLG_SCRIPT_ERRORS);
        te.stage++;
        break;
    case 1:
        if (!TE_Drawn("NoSuchFunction")) break;
        T_ASSERT(TE_Drawn("Trigger Broken, line 2"));
        ed.dialog = DLG_NONE;
        while (Ed_Dirty() && Ed_CanUndo()) Ed_Undo(); /* the map as it was: Exit asks nothing */
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_trigcheck, a_script_error_names_its_trigger_and_line) {
    FOR_LOOP(e, 2) {
        tk_ed = e;
        TE_Begin(TK_StepPlace);
        Cvar_Set("fs_expansion", tk_editions[e].expansion);
        TE_Run(tk_editions[e].map);
        T_EQ(te.stage, 2u);
    }
    Cvar_Set("fs_expansion", "0");
}

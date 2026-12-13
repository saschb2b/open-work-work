/*
 * test_editor_trigrefs.c - Find References in the triggers (ed_trigrefs.c, docs/editor/trigger-references.md), the
 * trigger tree's filter (ed_trigsearch.c) and the Variables dialog's uses (ed_trigvaruse.c): a variable used by a GUI
 * condition and twice on a line of a custom-text trigger is found as either name; the References tab lists both
 * places and a row opens the trigger; the filter hides the triggers it does not match; renaming the variable rewrites
 * every use in the same edit; deleting it asks World Editor's question and disables the condition, as World Editor does,
 * and Undo brings both back. Reign of Chaos and The Frozen Throne, through the real windows.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_trigger_local.h"
#include "games/warcraft-3/editor/ed_trigrefs.h"
#include "games/warcraft-3/editor/ed_trigsearch.h"

static struct {
    cstring_t expansion, map, saved, ask;
    char tag;
} const tr_editions[] = {
    { "0", "Maps\\Launch-generated.w3m", "Maps\\Triggers\\Refs.w3m", "Variable 'Coins' wird benutzt-R.", 'R' },
    { "1", "Maps\\Launch-generated.w3x", "Maps\\Triggers\\Refs.w3x", "Variable-X 'Coins' wird benutzt.", 'X' },
};

static uint32_t tr_ed;
static int32_t tr_gui, tr_text;
static uint32_t tr_func;

static cstring_t TR_T(cstring_t text) {
    static char out[4][ED_MAX_STRING];
    static uint32_t n;
    return TE_Tagged(text, tr_editions[tr_ed].tag, out[n++ % 4], ED_MAX_STRING);
}

static bool TR_ClickIcon(cstring_t prefix) {
    char name[ED_MAX_STRING];
    float x, y;
    snprintf(name, sizeof(name), "%s-%c.blp", prefix, tr_editions[tr_ed].tag);
    if (!TE_Icon(name, &x, &y)) return false;
    TE_Down(x, y), te.release = true;
    return true;
}

static int32_t TR_Var(cstring_t name) {
    FOR_LOOP(i, ARRAY_COUNT(edt.t.vars)) if (!strcmp(edt.t.vars[i].name, name)) return (int32_t)i;
    return -1;
}

/* Gold, a GUI trigger Spawn whose new condition compares it, and a custom-text trigger Payout adding to it twice on
 * a line. The condition compiles from operators alone: the fixture's script has none of the natives an action calls. */
static void TR_Setup(void) {
    char why[128] = "";
    T_ASSERT(Ed_TrigEnsure());
    T_ASSERT(Ed_TrigSetVar("Gold", "integer", 0, "", why, sizeof(why)));
    tr_gui = Ed_TrigAddNamed("Spawn", 0, false), tr_text = Ed_TrigAddNamed("Payout", 0, true);
    T_ASSERT(tr_gui >= 0 && tr_text >= 0);
    wtgTrigger_t *g = &edt.t.triggers[tr_gui];
    wtgParam_t *ps = calloc(3, sizeof(*ps));
    wtgFunc_t *grown = realloc(g->funcs, (ARRAY_COUNT(g->funcs) + 1) * sizeof(*grown));
    T_ASSERT(ps && grown);
    ps[0] = (wtgParam_t){ .type = WTG_VARIABLE, .value = strdup("Gold") };
    ps[1] = (wtgParam_t){ .type = WTG_PRESET, .value = strdup("OperatorIntEqual") };
    ps[2] = (wtgParam_t){ .type = WTG_STRING, .value = strdup("7") };
    tr_func = ARRAY_COUNT(g->funcs), g->funcs = grown, ARRAY_COUNT(g->funcs)++;
    g->funcs[tr_func] = (wtgFunc_t){ .kind = WTG_CONDITION, .name = strdup("OperatorCompareInteger"), .enabled = 1, .params = ps, .params_count = 3 };
    T_ASSERT(Ed_TrigCommit(TS_UNDO_MODIFY_TRIGGER, false));
    T_ASSERT(Ed_TrigSetCustomCode((uint32_t)tr_text, "function InitTrig_Payout takes nothing returns nothing\n"
                                                    "    set udg_Gold = udg_Gold + 1\nendfunction\n"));
}

/* The walk: both names find both places, three uses, and the Variables dialog's count. */
static void TR_Walk(void) {
    edTrigRef_t refs[4];
    T_EQ(Ed_TrigRefsCollect("Gold", refs, 4), 2u);
    T_EQ(refs[0].trig, tr_gui);
    T_EQ(refs[0].func, (int32_t)tr_func);
    T_EQ(refs[1].trig, tr_text);
    T_EQ(refs[1].line, 2u);
    T_EQ(refs[1].hits, 2u);
    T_EQ(Ed_TrigRefsCollect("udg_Gold", NULL, 0), 2u);
    T_EQ(Ed_TrigVarUses((uint32_t)TR_Var("Gold")), 3u);
    T_EQ(Ed_TrigRefsCollect("NoSuchName", NULL, 0), 0u);
}

static void TR_StepFind(void) {
    teText_t const *t;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !TE_Drawn(tr_editions[tr_ed].map)) break;
        TR_Setup(), TR_Walk();
        Ed_TrigRefsFind("Gold"), te.stage++;
        break;
    case 1: /* the References tab: the count and both places */
        if (!TE_Find("Uses: 3, places: 2")) break;
        T_ASSERT(TE_Find("Line 2: set udg_Gold = udg_Gold + 1") != NULL);
        T_ASSERT(TE_Find("Spawn") != NULL);
        te.stage += TE_Click("Payout");
        break;
    case 2: /* the row opened the Trigger Editor at the trigger */
        if (!Ed_TrigShown() || edt.sel != tr_text) break;
        te.stage += TE_Click("Filter triggers...");
        break;
    case 3: TE_Type("Pay"), te.stage++; break;
    case 4:
        if (TE_Find(TR_T("Nahkampf-Initialisierung-#"))) break; /* the filter hides what it does not match */
        T_ASSERT(TE_Find("Payout") != NULL);
        Ed_TrigFilterReset(), te.stage++; /* the field emptied: every trigger again */
        break;
    case 5:
        if (!TE_Find(TR_T("Nahkampf-Initialisierung-#"))) break;
        edt.sel = tr_gui;
        te.stage += TR_ClickIcon("Test-Variables");
        break;
    case 6:
        if (ed.dialog != DLG_TRIGGER || !TE_Find(TR_T("Variablenfenster-#")) || !(t = TE_Find("Gold"))) break;
        TE_Down(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2), te.release = true, te.stage++;
        break;
    case 7: te.stage += TR_ClickIcon("Test-EditVar"); break;
    case 8:
        if (TE_Find(TR_T("Variable bearbeiten-#"))) te.wait = 2, te.stage++; /* the name field takes the caret */
        break;
    case 9: TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 10: TE_Type("Coins"), te.stage++; break;
    case 11: te.stage += TE_Click(TR_T("OK-#")); break;
    }
}

static void TR_StepRename(void) {
    teText_t const *t;
    switch (te.stage) {
    case 12: { /* every use has the new name, in the same edit */
        if (TE_Find(TR_T("Variable bearbeiten-#"))) break;
        wtgTrigger_t const *g = &edt.t.triggers[tr_gui], *p = &edt.t.triggers[tr_text];
        T_ASSERT(TR_Var("Coins") >= 0 && TR_Var("Gold") < 0);
        T_STREQ(g->funcs[tr_func].params[0].value, "Coins");
        T_ASSERT(p->text && strstr((char const *)p->text, "set udg_Coins = udg_Coins + 1") != NULL);
        T_ASSERT(strstr(ed.status, "Gold is now Coins. Uses changed: 3.") != NULL);
        if (!(t = TE_Find("Coins"))) break;
        TE_Down(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2), te.release = true, te.stage++;
        break;
    }
    case 13: te.stage += TR_ClickIcon("Test-DelVar"); break;
    case 14: /* World Editor's question, the uses under it */
        if (!TE_Find(tr_editions[tr_ed].ask)) break;
        T_ASSERT(TR_Var("Coins") >= 0);
        T_ASSERT(TE_Find("Line 2: set udg_Coins = udg_Coins + 1") != NULL);
        te.stage += TE_Click(TR_T("Ja-#"));
        break;
    case 15:
        if (TR_Var("Coins") >= 0) break;
        T_EQ(edt.t.triggers[tr_gui].funcs[tr_func].enabled, 0u); /* the condition that used it is disabled */
        Ed_Undo(); /* one edit: the variable and the condition come back together */
        T_ASSERT(TR_Var("Coins") >= 0);
        T_EQ(edt.t.triggers[tr_gui].funcs[tr_func].enabled, 1u);
        T_ASSERT(Ed_SaveAs(tr_editions[tr_ed].saved));
        TE_Close(), te.stage++;
        break;
    }
}

static void TR_Step(void) {
    if (te.stage < 12) TR_StepFind();
    else TR_StepRename();
}

/* The saved map's war3map.j, read with the game's reader: the renamed global and both its uses. */
static void TR_CheckSaved(cstring_t path) {
    w3MapDoc_t map;
    uint32_t size = 0, jn = 0;
    char err[160] = "";
    uint8_t *saved = TE_ReadSaved(path, &size);
    bool const opened = saved && W3Map_Open(&map, saved, size, err, sizeof(err));
    T_ASSERT(opened);
    w3MapFile_t const *jf = opened ? W3Map_Find(&map, "war3map.j") : NULL;
    uint8_t const *jb = jf ? W3Map_Blob(jf, &jn) : NULL;
    char *js = jb ? calloc(1, jn + 1) : NULL;
    T_NOT_NULL(js);
    if (js) {
        memcpy(js, jb, jn);
        T_ASSERT(strstr(js, "set udg_Coins = udg_Coins + 1") && !strstr(js, "udg_Gold"));
        T_ASSERT(strstr(js, "udg_Coins == 7") != NULL);
    }
    free(js), free(saved);
    if (opened) W3Map_Free(&map);
    TE_RemoveSaved(path);
}

TEST(editor_trigrefs, find_filter_rename_and_delete_a_variable_used_in_triggers) {
    FOR_LOOP(e, 2) {
        tr_ed = e;
        TE_Begin(TR_Step);
        Cvar_Set("fs_expansion", tr_editions[e].expansion);
        TE_RemoveSaved(tr_editions[e].saved);
        TE_Run(tr_editions[e].map);
        T_EQ(te.stage, 16u);
        TR_CheckSaved(tr_editions[e].saved);
    }
    Cvar_Set("fs_expansion", "0");
}

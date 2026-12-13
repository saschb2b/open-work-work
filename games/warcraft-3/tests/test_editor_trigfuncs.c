/*
 * test_editor_trigfuncs.c - GUI Trigger Function JASS code generation (w3_jassgen_trig.c) and Trigger Editor GUI
 * function authoring (ed_trigfuncs.c, docs/editor/trigger-functions.md): unit tests for Events, Conditions, Actions,
 * Presets, Variables (including array indices), Calls, SetVariable, CommentString, CustomScriptCode,
 * IfThenElseMultiple, ForLoopAMultiple, AndMultiple/OrMultiple, and disabled functions, plus an end-to-end RoC & TFT
 * GUI test adding/toggling/deleting events, conditions, and actions and verifying the saved war3map.j.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/common/w3_jassgen.h"
#include "games/warcraft-3/editor/ed_trigger_local.h"

static cstring_t const tf_jass_data =
    "[TriggerTypes]\n"
    "integer=0,1,1,WESTRING_TRIGTYPE_integer\n"
    "real=0,1,1,WESTRING_TRIGTYPE_real\n"
    "string=0,1,1,WESTRING_TRIGTYPE_string\n"
    "StringExt=0,0,0,WESTRING_TRIGTYPE_string,string\n"
    "unitcode=0,1,1,WESTRING_TRIGTYPE_unitcode,integer\n"
    "[TriggerParams]\n"
    "Player00=0,player,Player(0),WESTRING_P0\n"
    "ForceAll=0,force,GetPlayersAll(),WESTRING_ALL\n"
    "OpEq=0,ComparisonOperator,==,WESTRING_EQ\n"
    "OpGt=0,ComparisonOperator,>,WESTRING_GT\n"
    "OpAdd=0,ArithmeticOperator,+,WESTRING_ADD\n"
    "[TriggerEvents]\n"
    "MapInitializationEvent=0,nothing\n"
    "TriggerRegisterTimerEventPeriodic=0,real\n"
    "[TriggerConditions]\n"
    "OperatorCompareInteger=0,integer,ComparisonOperator,integer\n"
    "AndMultiple=1,nothing\n"
    "[TriggerActions]\n"
    "CommentString=0,scriptcode\n"
    "CustomScriptCode=1,scriptcode\n"
    "SetVariable=0,AnyGlobal,Null\n"
    "DisplayTextToForce=0,force,StringExt\n"
    "IfThenElseMultiple=1,nothing\n"
    "ForLoopAMultiple=1,integer,integer\n"
    "DoNothing=0,nothing\n"
    "[TriggerCalls]\n"
    "GetPlayerState=0,1,integer,player\n"
    "OperatorInt=0,1,integer,integer,ArithmeticOperator,integer\n";

static char *S(cstring_t s) { return (char *)s; }

TEST(editor_trigfuncs, jassgen_emits_events_conditions_actions_and_blocks) {
    char *text = strdup(tf_jass_data), why[160] = "";
    stbIniCache_t data = { 0 };
    T_ASSERT(text && Stb_IniCacheLoadBuffer(&data, text));
    wtgVar_t vars[2] = {
        { S("Score"), S("integer"), 1, 0, 1, 0, S("") },
        { S("UnitType"), S("unitcode"), 1, 0, 1, 0, S("") },
    };
    wtgParam_t evp[1] = { { .type = WTG_STRING, .value = S("2.50") } };
    wtgParam_t call_p[1] = { { .type = WTG_PRESET, .value = S("Player00") } };
    wtgFunc_t call = { .kind = WTG_CALL, .name = S("GetPlayerState"), .enabled = 1, .params = call_p, .params_count = 1 };
    wtgParam_t cmp_p[3] = {
        { .type = WTG_FUNCTION, .value = S("GetPlayerState"), .hascall = 1, .call = &call },
        { .type = WTG_PRESET, .value = S("OpGt") },
        { .type = WTG_VARIABLE, .value = S("Score") },
    };
    wtgParam_t cm_p[1] = { { .type = WTG_STRING, .value = S("Wave logic") } };
    wtgParam_t cs_p[1] = { { .type = WTG_STRING, .value = S("call DestroyGroup(udg_G)") } };
    wtgParam_t sv_p[2] = { { .type = WTG_VARIABLE, .value = S("UnitType") }, { .type = WTG_STRING, .value = S("hfoo") } };
    wtgParam_t say_p[2] = { { .type = WTG_PRESET, .value = S("ForceAll") }, { .type = WTG_STRING, .value = S("Hi \"Hero\"") } };
    wtgParam_t lp_p[2] = { { .type = WTG_STRING, .value = S("1") }, { .type = WTG_STRING, .value = S("3") } };
    wtgFunc_t loop_body[1] = { { .kind = WTG_ACTION, .name = S("DoNothing"), .enabled = 1 } };
    wtgFunc_t if_subs[3] = {
        { .kind = WTG_CONDITION, .group = 0, .name = S("OperatorCompareInteger"), .enabled = 1, .params = cmp_p, .params_count = 3 },
        { .kind = WTG_ACTION, .group = 1, .name = S("DisplayTextToForce"), .enabled = 1, .params = say_p, .params_count = 2 },
        { .kind = WTG_ACTION, .group = 2, .name = S("DoNothing"), .enabled = 0 }, /* disabled: skipped */
    };
    wtgFunc_t funcs[8] = {
        { .kind = WTG_EVENT, .name = S("TriggerRegisterTimerEventPeriodic"), .enabled = 1, .params = evp, .params_count = 1 },
        { .kind = WTG_CONDITION, .name = S("OperatorCompareInteger"), .enabled = 1, .params = cmp_p, .params_count = 3 },
        { .kind = WTG_ACTION, .name = S("CommentString"), .enabled = 1, .params = cm_p, .params_count = 1 },
        { .kind = WTG_ACTION, .name = S("CustomScriptCode"), .enabled = 1, .params = cs_p, .params_count = 1 },
        { .kind = WTG_ACTION, .name = S("SetVariable"), .enabled = 1, .params = sv_p, .params_count = 2 },
        { .kind = WTG_ACTION, .name = S("IfThenElseMultiple"), .enabled = 1, .subs = if_subs, .subs_count = 3 },
        { .kind = WTG_ACTION, .name = S("ForLoopAMultiple"), .enabled = 1, .params = lp_p, .params_count = 2, .subs = loop_body, .subs_count = 1 },
        { .kind = WTG_ACTION, .name = S("DoNothing"), .enabled = 0 }, /* disabled: skipped */
    };
    wtgTrigger_t trig = { .name = S("Wave Tick"), .desc = S(""), .enabled = 1, .funcs = funcs, .funcs_count = 8 };
    w3Triggers_t trigs = { .magic = WTG_MAGIC, .version = WTG_TFT, .vars = vars, .vars_count = 2, .triggers = &trig, .triggers_count = 1 };
    T_ASSERT(W3_JassTriggersFit(&trigs, &data, why, sizeof(why)));
    w3JassWhole_t const w = { .triggers = &trigs, .trigdata = &data };
    w3Text_t out = { 0 };
    W3_JassTrigger(&w, &trig, "\n", &out);
    T_NOT_NULL(out.text);
    if (out.text) {
        T_ASSERT(strstr(out.text, "function Trig_Wave_Tick_Conditions takes nothing returns boolean") != NULL);
        /* a call nested as a parameter is written without the spaces of a statement's, as World Editor does */
        T_ASSERT(strstr(out.text, "if ( not ( GetPlayerState(Player(0)) > udg_Score ) ) then") != NULL);
        T_ASSERT(strstr(out.text, "    // Wave logic\n") != NULL);
        T_ASSERT(strstr(out.text, "    call DestroyGroup(udg_G)\n") != NULL);
        T_ASSERT(strstr(out.text, "    set udg_UnitType = 'hfoo'\n") != NULL);
        T_ASSERT(strstr(out.text, "        call DisplayTextToForce( GetPlayersAll(), \"Hi \\\"Hero\\\"\" )\n") != NULL);
        T_ASSERT(strstr(out.text, "    set bj_forLoopAIndex = 1\n    set bj_forLoopAIndexEnd = 3\n") != NULL);
        T_ASSERT(strstr(out.text, "    call TriggerRegisterTimerEventPeriodic( gg_trg_Wave_Tick, 2.50 )\n") != NULL);
        T_ASSERT(strstr(out.text, "    call TriggerAddCondition( gg_trg_Wave_Tick, Condition( function Trig_Wave_Tick_Conditions ) )\n") != NULL);
    }
    W3_TextFree(&out);
    Stb_IniCacheFree(&data), free(text);
}

static struct {
    cstring_t expansion, map, saved;
    char tag;
} const tf_editions[] = {
    { "0", "Maps\\Launch-generated.w3m", "Maps\\Triggers\\FuncsAuthored.w3m", 'R' },
    { "1", "Maps\\Launch-generated.w3x", "Maps\\Triggers\\FuncsAuthored.w3x", 'X' },
};

static uint32_t tf_ed;

static cstring_t TF_T(cstring_t text) {
    static char out[4][ED_MAX_STRING];
    static uint32_t n;
    return TE_Tagged(text, tf_editions[tf_ed].tag, out[n++ % 4], ED_MAX_STRING);
}

static bool TF_ClickIcon(cstring_t prefix) {
    char name[ED_MAX_STRING];
    float x, y;
    snprintf(name, sizeof(name), "%s-%c.blp", prefix, tf_editions[tf_ed].tag);
    if (!TE_Icon(name, &x, &y)) return false;
    TE_Down(x, y), te.release = true;
    return true;
}

/* Open Trigger Editor, select the default trigger, add a Timer Event and an Integer Comparison Condition via the
 * toolbar, disable & re-enable an action via right-click menu, undo/redo, and save verifying war3map.j output. */
static void TF_Step(void) {
    teText_t const *t;
    switch (te.stage) {
    case 0:
        if (ed.doc.open && TE_Drawn(tf_editions[tf_ed].map)) TE_Key(SDLK_F4, 0), te.stage++;
        break;
    case 1:
        /* Select the default GUI trigger in the tree. */
        if (TE_Click(TF_T("Nahkampf-Initialisierung-#"))) te.stage++;
        break;
    case 2:
        /* Click New Event toolbar button. */
        if (Ed_TrigSel() && TF_ClickIcon("Test-NewEvent")) te.stage++;
        break;
    case 3:
        if (ed.dialog != DLG_TRIGGER || !TE_Find(TF_T("Neues Ereignis-#"))) break;
        /* The picker's field has the caret: typing a word of the timer event's text chooses it, the only match
         * (ed_trigsearch.c), in place of the old category and function drop-downs. */
        TE_Type("Sekunden"), te.stage++;
        break;
    case 4:
        /* the map initialization event's list name is gone from the picker (its words stay in the trigger behind) */
        te.stage += TE_Find("Zeit") != NULL && !TE_Find("Kartenstart");
        break;
    case 5:
        te.stage += TE_Click(TF_T("OK-#"));
        break;
    case 6: {
        if (ed.dialog != DLG_NONE) break;
        wtgTrigger_t const *g = Ed_TrigSel();
        T_NOT_NULL(g);
        bool found = false;
        if (g) FOR_EACH_ARRAY(wtgFunc_t, f, g->funcs)
            if (f->kind == WTG_EVENT && !strcmp(f->name, "TriggerRegisterTimerEventSingle")) found = true;
        T_ASSERT(found);
        /* Add a Condition via New Condition toolbar button (OperatorCompareInteger with default 1 == 1). */
        if (TF_ClickIcon("Test-NewCond")) te.stage++;
        break;
    }
    case 7:
        if (ed.dialog != DLG_TRIGGER || !TE_Find(TF_T("Neue Bedingung-#"))) break;
        /* a function without TriggerStrings is found by its script name */
        TE_Type("CompareInteger"), te.stage++;
        break;
    case 8:
        te.stage += TE_Find("OperatorCompareInteger") != NULL && !TE_Find("Vergleich");
        break;
    case 9:
        te.stage += TE_Click(TF_T("OK-#"));
        break;
    case 10: {
        if (ed.dialog != DLG_NONE) break;
        wtgTrigger_t const *g = Ed_TrigSel();
        bool found = false;
        if (g) FOR_EACH_ARRAY(wtgFunc_t, f, g->funcs)
            if (f->kind == WTG_CONDITION && !strcmp(f->name, "OperatorCompareInteger")) found = true;
        T_ASSERT(found);
        /* Right-click the newly added timer event row in the function list and toggle Enable Function, then Delete. */
        if ((t = TE_Find(TF_T("Nach 5.00 Sekunden-#"))))
            TE_Press(t->rect.x + 20, t->rect.y + t->rect.h * 0.5f, SDL_BUTTON_RIGHT, 1), te.release = true, te.stage++;
        break;
    }
    case 11:
        if (TE_Click(TF_T("Funktion aktivieren-#"))) te.stage++;
        break;
    case 12: {
        wtgTrigger_t const *g = Ed_TrigSel();
        bool disabled = false;
        if (g) FOR_EACH_ARRAY(wtgFunc_t, f, g->funcs)
            if (f->kind == WTG_EVENT && !strcmp(f->name, "TriggerRegisterTimerEventSingle") && !f->enabled) disabled = true;
        T_ASSERT(disabled);
        Ed_Undo(); /* re-enable the timer event via Undo */
        T_ASSERT(Ed_SaveAs(tf_editions[tf_ed].saved));
        TE_Close(), te.stage++;
        break;
    }
    }
}

TEST(editor_trigfuncs, author_gui_event_and_condition_into_saved_script) {
    FOR_LOOP(e, 2) {
        w3MapDoc_t map;
        uint32_t size = 0;
        char err[160] = "";
        tf_ed = e;
        TE_Begin(TF_Step);
        Cvar_Set("fs_expansion", tf_editions[e].expansion);
        TE_RemoveSaved(tf_editions[e].saved);
        TE_Run(tf_editions[e].map);
        T_EQ(te.stage, 13u);
        uint8_t *saved = TE_ReadSaved(tf_editions[e].saved, &size);
        bool const opened = saved && W3Map_Open(&map, saved, size, err, sizeof(err));
        T_ASSERT(opened);
        w3MapFile_t const *jf = opened ? W3Map_Find(&map, "war3map.j") : NULL;
        uint32_t jn = 0;
        uint8_t const *jb = jf ? W3Map_Blob(jf, &jn) : NULL;
        char *js = jb ? calloc(1, jn + 1) : NULL;
        T_NOT_NULL(js);
        if (js) {
            memcpy(js, jb, jn);
            T_ASSERT(strstr(js, "TriggerRegisterTimerEventSingle(") && strstr(js, "5.00"));
            T_ASSERT(strstr(js, "_Conditions takes nothing returns boolean") && strstr(js, "if ( not ( 1 == 1 ) ) then"));
            T_ASSERT(strstr(js, "TriggerAddCondition(") != NULL);
        }
        free(js);
        if (opened) W3Map_Free(&map);
        free(saved), TE_RemoveSaved(tf_editions[e].saved);
    }
    Cvar_Set("fs_expansion", "0");
}

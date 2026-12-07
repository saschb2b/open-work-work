/*
 * test_editor_trigfiles.c - war3map.wtg and war3map.wct through their codec (games/warcraft-3/common/w3_triggers.c)
 * and the script World Editor writes from them (w3_jassgen_trig.c; docs/editor/triggers.md), on triggers built here
 * in both file versions, 4 (Reign of Chaos) and 7 (The Frozen Throne): variables, a comment and a custom-text
 * trigger, functions with parameters of each kind, a call as a parameter, a variable's array index and, in version
 * 7, functions nested in the lists of an if. The trigger data is the test's own, with defaults no retail file has.
 * `tools/oww.py roundtrip` runs the same codec over every map of the install.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/common/w3_jassgen.h"

/* UI\TriggerData.txt, cut to what the triggers below name. */
static cstring_t const tf_data =
    "[TriggerTypes]\n"
    "integer=0,1,1,WESTRING_TRIGTYPE_integer\n"
    "timer=0,1,0,WESTRING_TRIGTYPE_timer\n"
    "unitcode=0,1,1,WESTRING_TRIGTYPE_unitcode,integer\n"
    "string=0,1,1,WESTRING_TRIGTYPE_string\n"
    "[TriggerTypeDefaults]\n"
    "integer=7\n"
    "timer=CreateTimer()\n"
    "[TriggerEvents]\n"
    "MapInitializationEvent=0,nothing\n"
    "TimerOnce=0,real\n"
    "[TriggerConditions]\n"
    "CompareInt=0,integer,ComparisonOperator,integer\n"
    "[TriggerActions]\n"
    "DoNothing=0,nothing\n"
    "Tell=0,force,StringExt\n"
    "IfThenElseMultiple=1,nothing\n"
    "[TriggerCalls]\n"
    "CountUnits=0,1,integer,player\n";

static char *TF_S(cstring_t s) { return (char *)s; }

/* The triggers of a file version: two categories, three variables and four triggers, the last two version 7's. The
 * records are the test's own storage; nothing frees them. */
static w3Triggers_t TF_Model(uint32_t version) {
    static wtgCategory_t cats[2];
    static wtgVar_t vars[3];
    static wtgTrigger_t trigs[4];
    static wtgFunc_t funcs[4], subs[3], call;
    static wtgParam_t time[1], cmp[3], tell[2], who[1], index;
    static char const text[] = "function Trig_Own_Actions takes nothing returns nothing\r\nendfunction\r\n";
    static char const code[] = "function Own takes nothing returns nothing\r\nendfunction";
    bool const tft = version >= WTG_TFT;
    w3Triggers_t t = { .magic = WTG_MAGIC, .version = version, .sub = tft ? WTG_TFT_SUB : WTG_ROC_SUB, .wct = tft };
    cats[0] = (wtgCategory_t){ 3, TF_S("First") }, cats[1] = (wtgCategory_t){ 9, TF_S("Notes"), tft };
    vars[0] = (wtgVar_t){ TF_S("Count"), TF_S("integer"), 1, 0, 1, 0, TF_S("") };
    vars[1] = (wtgVar_t){ TF_S("Clocks"), TF_S("timer"), 1, 1, 2, 0, TF_S("") };
    vars[2] = (wtgVar_t){ TF_S("Kind"), TF_S("unitcode"), 1, 0, 1, 1, TF_S("hfoo") };
    index = (wtgParam_t){ .type = WTG_STRING, .value = TF_S("1") };
    who[0] = (wtgParam_t){ .type = WTG_PRESET, .value = TF_S("Player00") };
    call = (wtgFunc_t){ .kind = WTG_CALL, .name = TF_S("CountUnits"), .enabled = 1, .params = who, .params_count = 1 };
    time[0] = (wtgParam_t){ .type = WTG_STRING, .value = TF_S("2.00") };
    cmp[0] = (wtgParam_t){ .type = WTG_FUNCTION, .value = TF_S("CountUnits"), .hascall = 1, .call = &call };
    cmp[1] = (wtgParam_t){ .type = WTG_PRESET, .value = TF_S("OperatorGreater") };
    cmp[2] = (wtgParam_t){ .type = WTG_VARIABLE, .value = TF_S("Clocks"), .array = 1, .index = &index };
    tell[0] = (wtgParam_t){ .type = WTG_UNSET, .value = TF_S("") };
    tell[1] = (wtgParam_t){ .type = WTG_STRING, .value = TF_S("TRIGSTR_004") };
    subs[0] = (wtgFunc_t){ .kind = WTG_CONDITION, .group = 0, .name = TF_S("CompareInt"), .enabled = 1, .params = cmp, .params_count = 3 };
    subs[1] = (wtgFunc_t){ .kind = WTG_ACTION, .group = 1, .name = TF_S("Tell"), .enabled = 1, .params = tell, .params_count = 2 };
    subs[2] = (wtgFunc_t){ .kind = WTG_ACTION, .group = 2, .name = TF_S("DoNothing"), .enabled = 0 };
    funcs[0] = (wtgFunc_t){ .kind = WTG_EVENT, .name = TF_S("TimerOnce"), .enabled = 1, .params = time, .params_count = 1 };
    funcs[1] = (wtgFunc_t){ .kind = WTG_CONDITION, .name = TF_S("CompareInt"), .enabled = 1, .params = cmp, .params_count = 3 };
    funcs[2] = (wtgFunc_t){ .kind = WTG_ACTION, .name = TF_S("Tell"), .enabled = 0, .params = tell, .params_count = 2 };
    funcs[3] = (wtgFunc_t){ .kind = WTG_ACTION, .name = TF_S("IfThenElseMultiple"), .enabled = 1, .subs = subs, .subs_count = 3 };
    trigs[0] = (wtgTrigger_t){ .name = TF_S("With Words"), .desc = TF_S("two\r\n\r\nlines"), .enabled = 1, .off = 1, .category = 3, .funcs = funcs, .funcs_count = tft ? 4 : 3 };
    trigs[1] = (wtgTrigger_t){ .name = TF_S("Own"), .desc = TF_S(""), .enabled = 1, .custom = 1, .runinit = 1, .category = 3, .text = (uint8_t *)text, .text_count = sizeof(text) };
    trigs[2] = (wtgTrigger_t){ .name = TF_S("-------"), .desc = TF_S(""), .comment = 1, .enabled = 1, .category = 9 };
    trigs[3] = (wtgTrigger_t){ .name = TF_S("Off"), .desc = TF_S(""), .enabled = 0, .custom = 1, .category = 9, .text = (uint8_t *)text, .text_count = sizeof(text) };
    t.categories = cats, ARRAY_COUNT(t.categories) = 2;
    t.vars = vars, ARRAY_COUNT(t.vars) = 3;
    t.triggers = trigs, ARRAY_COUNT(t.triggers) = tft ? 4 : 2;
    if (tft) t.note = TF_S("the map's own"), t.code = (uint8_t *)code, ARRAY_COUNT(t.code) = sizeof(code);
    return t;
}

/* Both versions write, read and write again to the same bytes, every record as built; a file cut anywhere, one with
 * a byte after its end and one of another version are refused with a reason. */
TEST(editor, trigger_files_read_and_write_both_versions_byte_for_byte) {
    static uint32_t const versions[] = { WTG_ROC, WTG_TFT };
    char *text = strdup(tf_data), err[160];
    stbIniCache_t data = { 0 };
    T_ASSERT(text && Stb_IniCacheLoadBuffer(&data, text));
    FOR_LOOP(v, 2) {
        bool const tft = versions[v] >= WTG_TFT;
        w3Triggers_t const t = TF_Model(versions[v]);
        w3Triggers_t back = { 0 }, none = { 0 };
        w3Bytes_t wtg = { 0 }, wct = { 0 }, wtg2 = { 0 }, wct2 = { 0 };
        T_ASSERT(W3_WriteTriggers(&t, &wtg, &wct));
        err[0] = '\0';
        T_ASSERT(W3_ReadTriggers(wtg, wct, &data, &back, err, sizeof(err)));
        T_STREQ(err, "");
        T_ASSERT(W3_WriteTriggers(&back, &wtg2, &wct2));
        T_ASSERT(ARRAY_COUNT(wtg.bytes) == ARRAY_COUNT(wtg2.bytes) && !memcmp(wtg.bytes, wtg2.bytes, ARRAY_COUNT(wtg.bytes)));
        T_ASSERT(ARRAY_COUNT(wct.bytes) == ARRAY_COUNT(wct2.bytes) && !memcmp(wct.bytes, wct2.bytes, ARRAY_COUNT(wct.bytes)));
        T_ASSERT(back.version == versions[v] && back.wct == (uint32_t)tft && ARRAY_COUNT(back.categories) == 2 && ARRAY_COUNT(back.vars) == 3);
        T_EQ(ARRAY_COUNT(back.triggers), tft ? 4u : 2u);
        T_ASSERT(back.categories[1].id == 9 && back.categories[1].comment == (uint32_t)tft);
        T_ASSERT(back.vars[1].array == 1 && back.vars[1].size == (tft ? 2u : 0u) && back.vars[2].init == 1);
        T_STREQ(back.vars[2].value, "hfoo");
        wtgTrigger_t const *g = &back.triggers[0];
        T_STREQ(g->desc, "two\r\n\r\nlines");
        T_ASSERT(g->off == 1 && g->category == 3 && ARRAY_COUNT(g->funcs) == (tft ? 4u : 3u));
        wtgParam_t const *p = ARRAY_COUNT(g->funcs) > 1 ? g->funcs[1].params : NULL;
        T_ASSERT(p && ARRAY_COUNT(g->funcs[1].params) == 3 && p[0].hascall && p[0].call && p[0].call->kind == WTG_CALL);
        if (p && p[0].call) {
            T_STREQ(p[0].call->params[0].value, "Player00");
            T_ASSERT(p[2].type == WTG_VARIABLE && p[2].array && p[2].index);
            T_STREQ(p[2].index->value, "1");
        }
        T_ASSERT(!g->funcs[2].enabled && g->funcs[2].params[0].type == WTG_UNSET);
        if (tft) {
            wtgFunc_t const *f = &g->funcs[3];
            T_ASSERT(ARRAY_COUNT(f->subs) == 3 && f->subs[0].kind == WTG_CONDITION && f->subs[1].group == 1 && f->subs[2].group == 2);
            T_STREQ(f->subs[1].params[1].value, "TRIGSTR_004");
            T_ASSERT(back.triggers[2].comment == 1 && !back.triggers[3].enabled);
            T_STREQ(back.note, "the map's own");
            T_ASSERT(ARRAY_COUNT(back.code) == ARRAY_COUNT(t.code) && !memcmp(back.code, t.code, ARRAY_COUNT(t.code)));
        }
        T_ASSERT(back.triggers[1].custom && back.triggers[1].runinit && ARRAY_COUNT(back.triggers[1].text) == ARRAY_COUNT(t.triggers[1].text));
        T_ASSERT(!memcmp(back.triggers[1].text, t.triggers[1].text, ARRAY_COUNT(t.triggers[1].text)));
        W3_FreeTriggers(&back);

        /* cut anywhere: refused, with the reason, and nothing is left behind */
        uint32_t refused = 0;
        FOR_LOOP(n, ARRAY_COUNT(wtg.bytes)) {
            w3Bytes_t cut = { .bytes = wtg.bytes };
            ARRAY_COUNT(cut.bytes) = n, err[0] = '\0';
            refused += !W3_ReadTriggers(cut, wct, &data, &none, err, sizeof(err)) && err[0] && !none.triggers && !none.vars;
        }
        T_EQ(refused, ARRAY_COUNT(wtg.bytes));
        w3Bytes_t cut = { .bytes = wct.bytes };
        ARRAY_COUNT(cut.bytes) = ARRAY_COUNT(wct.bytes) - 1;
        T_ASSERT(!W3_ReadTriggers(wtg, cut, &data, &none, err, sizeof(err)) && err[0]);
        /* a byte after the end, and a version that is neither */
        uint8_t *more = malloc(ARRAY_COUNT(wtg.bytes) + 1);
        T_ASSERT(more != NULL);
        if (more) {
            w3Bytes_t longer = { .bytes = more };
            memcpy(more, wtg.bytes, ARRAY_COUNT(wtg.bytes)), more[ARRAY_COUNT(wtg.bytes)] = 0, ARRAY_COUNT(longer.bytes) = ARRAY_COUNT(wtg.bytes) + 1;
            T_ASSERT(!W3_ReadTriggers(longer, wct, &data, &none, err, sizeof(err)) && err[0]);
            more[4] = 5; /* the version, after the magic */
            T_ASSERT(!W3_ReadTriggers(longer, wct, &data, &none, err, sizeof(err)) && strstr(err, "is not 4 or 7"));
        }
        free(more), free(wtg.bytes), free(wct.bytes), free(wtg2.bytes), free(wct2.bytes);
    }
    Stb_IniCacheFree(&data), free(text);
}

static bool TF_Has(w3Text_t const *out, cstring_t part) {
    bool const has = out->text && strstr(out->text, part);
    if (!has) fprintf(stderr, "the piece lacks '%s':\n%s\n", part, out->text ? out->text : "(nothing)");
    return has;
}

/* The pieces of the script World Editor writes from the triggers, in its forms: the variables' globals with their
 * types' defaults (the data's, not a constant's: an integer starts at 7 here), InitGlobals with a loop for an array
 * to its size (1 for a version 4 file, which holds none), the custom script code, a custom-text trigger's text as it
 * is under its header, without the empty line of its comment, InitCustomTriggers and RunInitializationTriggers for
 * the triggers that are written: not a comment, not a disabled one. A trigger with a condition has no form yet,
 * said. */
TEST(editor, trigger_script_pieces_take_world_editors_forms) {
    static uint32_t const versions[] = { WTG_ROC, WTG_TFT };
    char *text = strdup(tf_data), why[160];
    stbIniCache_t data = { 0 };
    T_ASSERT(text && Stb_IniCacheLoadBuffer(&data, text));
    FOR_LOOP(v, 2) {
        bool const tft = versions[v] >= WTG_TFT;
        w3Triggers_t t = TF_Model(versions[v]);
        w3JassWhole_t const w = { .triggers = &t, .trigdata = &data };
        w3Text_t out = { 0 };
        W3_JassTrigPart(&w, JT_VARS, "\n", &out);
        T_ASSERT(TF_Has(&out, "    // User-defined\n"));
        T_ASSERT(TF_Has(&out, "    integer                 udg_Count                  = 7\n"));
        T_ASSERT(TF_Has(&out, "    timer array             udg_Clocks\n"));
        T_ASSERT(TF_Has(&out, "    integer                 udg_Kind                   = 7\n"));
        W3_TextFree(&out), out = (w3Text_t){ 0 };
        W3_JassTrigPart(&w, JT_INITGLOBALS, "\n", &out);
        T_ASSERT(TF_Has(&out, "function InitGlobals takes nothing returns nothing\n    local integer i = 0\n    set udg_Count = 7\n"));
        T_ASSERT(TF_Has(&out, tft ? "        exitwhen (i > 2)\n        set udg_Clocks[i] = CreateTimer()\n" : "        exitwhen (i > 1)\n        set udg_Clocks[i] = CreateTimer()\n"));
        T_ASSERT(TF_Has(&out, "    endloop\n\n    set udg_Kind = 'hfoo'\nendfunction\n"));
        W3_TextFree(&out), out = (w3Text_t){ 0 };
        W3_JassTrigPart(&w, JT_CODE, "\n", &out);
        T_ASSERT(!tft == !(out.text && strstr(out.text, "function Own takes nothing returns nothing\r\nendfunction\n")));
        W3_TextFree(&out), out = (w3Text_t){ 0 };
        W3_JassTrigger(&w, &t.triggers[1], "\n", &out);
        T_ASSERT(TF_Has(&out, "// Trigger: Own\n") && TF_Has(&out, "\nfunction Trig_Own_Actions takes nothing returns nothing\r\nendfunction\r\n"));
        W3_TextFree(&out), out = (w3Text_t){ 0 };
        W3_JassTrigPart(&w, JT_INIT, "\n", &out);
        T_ASSERT(TF_Has(&out, "function InitCustomTriggers takes nothing returns nothing\n") && TF_Has(&out, "    call InitTrig_Own(  )\n"));
        T_ASSERT(TF_Has(&out, "    call InitTrig_With_Words(  )\n") && !strstr(out.text, "InitTrig_Off") && !strstr(out.text, "InitTrig_-"));
        W3_TextFree(&out), out = (w3Text_t){ 0 };
        W3_JassTrigPart(&w, JT_RUNINIT, "\n", &out);
        T_ASSERT(TF_Has(&out, "function RunInitializationTriggers takes nothing returns nothing\n    call ConditionalTriggerExecute( gg_trg_Own )\n"));
        W3_TextFree(&out);
        /* the first trigger holds an event with a parameter and a condition: no script form yet */
        why[0] = '\0';
        T_ASSERT(!W3_JassTriggersFit(&t, &data, why, sizeof(why)) && strstr(why, "With Words"));
        /* without it the rest fits: custom text and what is not written are no obstacle */
        t.triggers++, ARRAY_COUNT(t.triggers)--;
        T_ASSERT(W3_JassTriggersFit(&t, &data, why, sizeof(why)));
        /* a trigger's comment over its header: its lines, the empty one left out */
        t.triggers[0].desc = TF_S("two\r\n\r\nlines");
        out = (w3Text_t){ 0 };
        W3_JassTrigger(&w, &t.triggers[0], "\n", &out);
        T_ASSERT(TF_Has(&out, "// Trigger: Own\n//\n// two\n// lines\n//="));
        W3_TextFree(&out);
    }
    Stb_IniCacheFree(&data), free(text);
}

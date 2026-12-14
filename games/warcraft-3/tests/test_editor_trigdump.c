/*
 * test_editor_trigdump.c - a map's GUI triggers as text (games/warcraft-3/common/w3_trigtext.c, maptool -trigtext,
 * docs/editor/trigger-text.md): variables, categories, a trigger's switches, heads and rows in UI\TriggerStrings.txt's
 * words with presets, calls, array indexes, map strings and unset parameters, nested lists under their names, a
 * disabled row, a comment trigger, a custom text trigger, a trigger whose category is gone and the custom script code.
 * The words are made up here, so no retail constant can pass.
 */
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/common/w3_trigtext.h"

static cstring_t const td_words =
    "[TriggerEventStrings]\n"
    "TimerOnce=\"Elapsed game time is \",~Time,\" seconds\"\n"
    "[TriggerConditionStrings]\n"
    "PlayerDead=~Player,\" is dead\"\n"
    "[TriggerActionStrings]\n"
    "IfThenElseMultiple=\"If (All Conditions are True) then do (Then Actions) else do (Else Actions)\"\n"
    "KillUnit=\"Kill \",~Unit\n"
    "DisplayText=\"Say \",~Text\n"
    "[TriggerCallStrings]\n"
    "GetTriggerUnit=\"Triggering unit\"\n";

static cstring_t const td_data =
    "[TriggerParams]\n"
    "PlayerNC00=0,player,Player(0),WESTRING_TD_PLAYER00\n";

/* The made-up World Editor strings; WESTRING_CUSTOMSCRIPT is left out, so its key shows. */
static cstring_t const td_keys[][2] = {
    { "WESTRING_TD_PLAYER00", "Player 1 (Red)" },
    { "WESTRING_VARIABLES", "Variables" },
    { "WESTRING_EVENTS", "Events" },
    { "WESTRING_CONDITIONS", "Conditions" },
    { "WESTRING_ACTIONS", "Actions" },
    { "WESTRING_TRIGGERENABLED", "Enabled" },
    { "WESTRING_TRIGGERINITENABLED", "Initially On" },
    { "WESTRING_TRIGGERCUSTOMMAPINIT", "Run on Map Initialization" },
    { "WESTRING_TRIGGERCOMMENT", "Comment" },
    { "WESTRING_TRIGSUBFUNC_IFCONDITIONS", "If - Conditions" },
    { "WESTRING_TRIGSUBFUNC_IFTHENACTIONS", "Then - Actions" },
    { "WESTRING_TRIGSUBFUNC_IFELSEACTIONS", "Else - Actions" },
};

static cstring_t const td_expect =
    "Variables\n"
    "    hero[3]: unit\n"
    "    count: integer = 0\n"
    "Main\n"
    "    Start [Enabled, Initially On]\n"
    "        Events\n"
    "            Elapsed game time is 5 seconds\n"
    "        Conditions\n"
    "        Actions\n"
    "            If (All Conditions are True) then do (Then Actions) else do (Else Actions)\n"
    "                If - Conditions\n"
    "                    Player 1 (Red) is dead\n"
    "                Then - Actions\n"
    "                    Kill hero[2]\n"
    "                Else - Actions\n"
    "                    - Kill Unit\n"
    "            Kill (Triggering unit)\n"
    "            Say Hello\n"
    "            CustomScriptCode call X()\n"
    "    Code [Enabled, Initially On, Run on Map Initialization]\n"
    "        function X takes nothing returns nothing\n"
    "        endfunction\n"
    "Notes [comment]\n"
    "    Readme [Comment]\n"
    "        // line one\n"
    "        // line two\n"
    "? [category 9]\n"
    "    Lost []\n"
    "        Events\n"
    "        Conditions\n"
    "        Actions\n"
    "WESTRING_CUSTOMSCRIPT\n"
    "    // the code\n"
    "    // code\n";

static char *TD_S(cstring_t s) { return (char *)s; }

static cstring_t TD_Text(void *ctx, cstring_t key) {
    (void)ctx;
    FOR_LOOP(i, sizeof(td_keys) / sizeof(*td_keys)) if (!strcmp(td_keys[i][0], key)) return td_keys[i][1];
    return NULL;
}

static bool TD_Value(void *ctx, cstring_t value, char *out, size_t size) {
    (void)ctx;
    return !strcmp(value, "TRIGSTR_001") && snprintf(out, size, "Hello") > 0;
}

TEST(editor_trigdump, triggers_dump_as_the_trigger_editor_shows_them) {
    stbIniCache_t words = { 0 }, data = { 0 };
    T_ASSERT(Stb_IniCacheLoadBuffer(&words, td_words) && Stb_IniCacheLoadBuffer(&data, td_data));
    wtgParam_t two = { .type = WTG_STRING, .value = TD_S("2") }, five = { .type = WTG_STRING, .value = TD_S("5") };
    wtgParam_t red = { .type = WTG_PRESET, .value = TD_S("PlayerNC00") }, hero = { .type = WTG_VARIABLE, .value = TD_S("hero"), .array = 1, .index = &two };
    wtgParam_t unset = { .type = WTG_UNSET }, hello = { .type = WTG_STRING, .value = TD_S("TRIGSTR_001") };
    wtgParam_t code = { .type = WTG_STRING, .value = TD_S("call X()") };
    wtgFunc_t trig = { .kind = WTG_CALL, .name = TD_S("GetTriggerUnit"), .enabled = 1 };
    wtgParam_t called = { .type = WTG_FUNCTION, .value = TD_S("GetTriggerUnit"), .hascall = 1, .call = &trig };
    wtgFunc_t subs[3] = {
        { .kind = WTG_CONDITION, .group = 0, .name = TD_S("PlayerDead"), .enabled = 1, .params = &red, .params_count = 1 },
        { .kind = WTG_ACTION, .group = 1, .name = TD_S("KillUnit"), .enabled = 1, .params = &hero, .params_count = 1 },
        { .kind = WTG_ACTION, .group = 2, .name = TD_S("KillUnit"), .enabled = 0, .params = &unset, .params_count = 1 },
    };
    wtgFunc_t funcs[5] = {
        { .kind = WTG_EVENT, .name = TD_S("TimerOnce"), .enabled = 1, .params = &five, .params_count = 1 },
        { .kind = WTG_ACTION, .name = TD_S("IfThenElseMultiple"), .enabled = 1, .subs = subs, .subs_count = 3 },
        { .kind = WTG_ACTION, .name = TD_S("KillUnit"), .enabled = 1, .params = &called, .params_count = 1 },
        { .kind = WTG_ACTION, .name = TD_S("DisplayText"), .enabled = 1, .params = &hello, .params_count = 1 },
        { .kind = WTG_ACTION, .name = TD_S("CustomScriptCode"), .enabled = 1, .params = &code, .params_count = 1 },
    };
    static char text[] = "function X takes nothing returns nothing\r\nendfunction", body[] = "// code";
    wtgCategory_t cats[2] = { { 1, TD_S("Main"), 0 }, { 2, TD_S("Notes"), 1 } };
    wtgVar_t vars[2] = {
        { .name = TD_S("hero"), .type = TD_S("unit"), .one = 1, .array = 1, .size = 3 },
        { .name = TD_S("count"), .type = TD_S("integer"), .one = 1, .init = 1, .value = TD_S("0") },
    };
    wtgTrigger_t trigs[4] = {
        { .name = TD_S("Start"), .desc = TD_S(""), .enabled = 1, .category = 1, .funcs = funcs, .funcs_count = 5 },
        { .name = TD_S("Code"), .enabled = 1, .custom = 1, .runinit = 1, .category = 1, .text = (uint8_t *)text, .text_count = sizeof(text) },
        { .name = TD_S("Readme"), .desc = TD_S("line one\r\nline two"), .comment = 1, .enabled = 1, .category = 2 },
        { .name = TD_S("Lost"), .off = 1, .category = 9 },
    };
    w3Triggers_t t = { .version = WTG_TFT, .wct = 1, .categories = cats, .categories_count = 2, .vars = vars, .vars_count = 2,
                       .triggers = trigs, .triggers_count = 4, .note = TD_S("the code"), .code = (uint8_t *)body, .code_count = sizeof(body) };
    w3TrigWords_t const w = { .words = &words, .data = &data, .text = TD_Text, .value = TD_Value };
    w3Text_t out = { 0 };
    W3_TrigDump(&w, &t, &out);
    T_ASSERT(out.text != NULL);
    T_STREQ(out.text ? out.text : "", td_expect);
    /* one row alone, as the Trigger Editor draws it: the same words */
    char row[256];
    W3_TrigFuncText(&w, &subs[1], row, sizeof(row));
    T_STREQ(row, "Kill hero[2]");
    W3_TrigFuncText(&w, &funcs[2], row, 8);
    T_STREQ(row, "Kill (T"); /* cut at its size, closed */
    W3_TextFree(&out), Stb_IniCacheFree(&words), Stb_IniCacheFree(&data);
}

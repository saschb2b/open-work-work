/*
 * test_editor_jassgen_frame.c - what World Editor 1.29.2 writes around a trigger's functions in war3map.j
 * (w3_jassgen_trig.c, docs/editor/trigger-callbacks.md): a global for every trigger but a comment, a disabled
 * trigger's too though only the enabled ones are created in InitCustomTriggers; and the trigger's comment over its
 * section, which opens with an empty line when it starts with a line break and leaves out its other empty lines.
 */
#include "test_editor.h"
#include "games/warcraft-3/common/w3_jassgen.h"

/* An enabled trigger, a disabled one and a comment, in file order: both triggers declared, the comment not, and only
 * the enabled one created. */
TEST(editor_jassgen_frame, a_disabled_trigger_keeps_its_global_and_a_comment_has_none) {
    wtgTrigger_t g[] = {
        { .name = (char *)"On", .desc = (char *)"", .enabled = 1 },
        { .name = (char *)"Off Now", .desc = (char *)"", .enabled = 0 },
        { .name = (char *)"Note", .desc = (char *)"", .enabled = 1, .comment = 1 },
    };
    w3Triggers_t const t = { .magic = WTG_MAGIC, .version = WTG_TFT, .triggers = g, .triggers_count = 3 };
    w3JassWhole_t const w = { .triggers = &t };
    w3Text_t out = { 0 };
    T_ASSERT(!W3_JassTrigPart(&w, JT_REFS, "\n", &out)); /* no trigger runs at map initialization */
    T_NOT_NULL(out.text);
    T_STREQ(out.text ? out.text : "", "    trigger                 gg_trg_On                  = null\n"
                                      "    trigger                 gg_trg_Off_Now             = null\n");
    W3_TextFree(&out), out = (w3Text_t){ 0 };
    W3_JassTrigPart(&w, JT_INIT, "\n", &out);
    T_NOT_NULL(out.text);
    T_ASSERT(out.text && strstr(out.text, "    call InitTrig_On(  )\n") && !strstr(out.text, "Off_Now") && !strstr(out.text, "Note"));
    W3_TextFree(&out);
}

/* A custom-text trigger's header under each comment: none for an empty one; "// " first for one that starts with a
 * line break, however many; the empty lines after its first text left out. */
TEST(editor_jassgen_frame, a_comment_starting_with_a_line_break_opens_with_an_empty_line) {
    static struct {
        cstring_t desc, head;
    } const cases[] = {
        { "", "" },
        { "\r\n", "//\n// \n" },
        { "\r\n\r\n\r\n\r\n", "//\n// \n" },
        { "\r\n\r\nFirst\r\n\r\nSecond", "//\n// \n// First\n// Second\n" },
        { "First\r\n\r\nSecond\r\n", "//\n// First\n// Second\n" },
    };
    static char text[] = "function Trig_Noted_Actions takes nothing returns nothing\nendfunction\n";
    static cstring_t const line = "//===========================================================================";
    char want[512];
    FOR_LOOP(i, sizeof(cases) / sizeof(cases[0])) {
        wtgTrigger_t g = { .name = (char *)"Noted", .desc = (char *)cases[i].desc, .enabled = 1, .custom = 1,
                           .text = (uint8_t *)text, .text_count = sizeof(text) };
        w3Triggers_t const t = { .magic = WTG_MAGIC, .version = WTG_TFT, .triggers = &g, .triggers_count = 1 };
        w3JassWhole_t const w = { .triggers = &t };
        w3Text_t out = { 0 };
        W3_JassTrigger(&w, &g, "\n", &out);
        snprintf(want, sizeof(want), "%s\n// Trigger: Noted\n%s%s\n%s", line, cases[i].head, line, text);
        T_STREQ(out.text ? out.text : "", want);
        W3_TextFree(&out);
    }
}

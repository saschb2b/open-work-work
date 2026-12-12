/*
 * test_editor_ai_trig_vars.c - ed_trig_var and ed_trig_header (games/warcraft-3/editor/ed_ai_trig.c,
 * docs/editor/ai-triggers.md): a global variable made and changed, and the map's custom script code set, each one
 * undoable edit as the Variable editor and the map's row make them; a trigger's custom text then calls the header's
 * function and reads the variables, validation passes, and the saved war3map.j declares and sets them. Before them an
 * agent could write a trigger's code but no global for it to keep state in, and no function two triggers share. The
 * commands run from the command buffer in the host's real loop, as a bridge request's lines do.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_trigger_local.h"

static struct { cstring_t expansion, map, saved; } const tv_editions[] = {
    { "0", "Maps\\Launch-generated.w3m", "Maps\\AI\\TrigVars.w3m" },
    { "1", "Maps\\Launch-generated.w3x", "Maps\\AI\\TrigVars.w3x" },
};

static cstring_t const tv_header = "function Lib_Twice takes integer i returns integer\n    return i * 2\nendfunction\n";
static cstring_t const tv_code = "function InitTrig_Uses takes nothing returns nothing\n"
                                 "    set udg_Count = Lib_Twice(udg_Count)\n    set udg_Names[3] = \"x\"\nendfunction\n";

static uint32_t tv_edition, tv_ran, tv_done, tv_vars, tv_wct;
static char tv_dir[256];

static void TV_Run(cstring_t cmds) {
    char text[1024];
    T_ASSERT(snprintf(text, sizeof(text), "%s\nset tv_done %u\n", cmds, ++tv_ran) < (int)sizeof(text));
    Cbuf_AddText(text);
    te.stage++;
}

static wtgVar_t const *TV_Var(cstring_t name) {
    FOR_EACH_ARRAY(wtgVar_t, v, edt.t.vars) if (v->name && !strcmp(v->name, name)) return v;
    return NULL;
}

/* A file under build/tests holding text, for ed_trig_header and ed_trig_code to read; its path into out. */
static void TV_File(cstring_t name, cstring_t text, char *out, size_t size) {
    snprintf(out, size, "%s/%s", tv_dir, name);
    FILE *f = fopen(out, "wb");
    T_ASSERT(f && fputs(text, f) >= 0);
    if (f) fclose(f);
}

/* Whether the saved map's war3map.j holds text. */
static bool TV_Saved(cstring_t text) {
    uint32_t size = 0;
    uint8_t *saved = TE_ReadSaved(tv_editions[tv_edition].saved, &size);
    w3MapDoc_t doc;
    char err[160] = "";
    bool found = false;
    T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
    if (!saved) return false;
    W3Map_Decode(&doc);
    w3MapFile_t const *f = W3Map_Find(&doc, "war3map.j");
    blobFile_t const *b = f ? f->data : NULL;
    uint32_t const n = b ? ARRAY_COUNT(b->bytes) : 0, len = (uint32_t)strlen(text);
    for (uint32_t i = 0; i + len <= n && !found; i++) found = !memcmp(b->bytes + i, text, len);
    W3Map_Free(&doc);
    free(saved);
    return found;
}

static void TV_Step(void) {
    char cmds[1024], hdr[320], code[320];
    if (Cvar_Integer("tv_done", 0) != (int)tv_ran || !ed.doc.open) return;
    switch (te.stage) {
    case 0:
        T_ASSERT(Ed_TrigEnsure());
        tv_vars = ARRAY_COUNT(edt.t.vars), tv_done = ed.doc.done, tv_wct = edt.t.wct;
        TV_File("header.j", tv_header, hdr, sizeof(hdr)), TV_File("uses.j", tv_code, code, sizeof(code));
        snprintf(cmds, sizeof(cmds), "ed_trig_var Clock timer\ned_trig_var Count integer 0 5\ned_trig_var Names string 64\n"
                 "ed_trig_var Count integer 0 7\ned_trig_header %s\ned_trig_new Uses 0 1\ned_trig_code %u %s",
                 hdr, ARRAY_COUNT(edt.t.triggers), code);
        TV_Run(cmds);
        break;
    case 1: {
        wtgVar_t const *clock = TV_Var("Clock"), *count = TV_Var("Count"), *names = TV_Var("Names");
        T_EQ(ARRAY_COUNT(edt.t.vars), tv_vars + 3); /* the second Count changed the first */
        T_ASSERT(clock && count && names);
        if (!clock || !count || !names) return TE_Close(), te.stage = 6, (void)0;
        T_STREQ(clock->type, "timer");
        T_EQ(clock->array, 0u);
        T_EQ(count->init, 1u);
        T_STREQ(count->value, "7");
        T_STREQ(names->type, "string");
        T_EQ(names->array, 1u);
        T_EQ(names->size, 64u);
        /* a map whose war3map.wct is version 0 has no custom script code: refused, no edit */
        T_EQ(ARRAY_COUNT(edt.t.code) > 0 && !strcmp((cstring_t)edt.t.code, tv_header), tv_wct != 0);
        T_EQ(ed.doc.done, tv_done + 6 + (tv_wct != 0));
        /* refused: a name no JASS name, a type this data's [TriggerTypes] does not give a global, an array past JASS's 8192, a missing file */
        TV_Run("ed_trig_var 9lives integer\ned_trig_var Bad hashtable\ned_trig_var Big integer 9000\n"
               "ed_trig_header /nonexistent/header.j");
        break;
    }
    case 2:
        T_EQ(ARRAY_COUNT(edt.t.vars), tv_vars + 3);
        T_EQ(ed.doc.done, tv_done + 6 + (tv_wct != 0));
        if (!tv_wct) return TV_Run(""), (void)0; /* no header for Uses to call: the save would refuse */
        snprintf(cmds, sizeof(cmds), "ed_validate\ned_saveas %s", tv_editions[tv_edition].saved);
        TV_Run(cmds);
        break;
    case 3:
        if (tv_wct) {
            T_ASSERT(!Ed_Dirty());
            T_ASSERT(TV_Saved("timer                   udg_Clock"));
            T_ASSERT(TV_Saved("string array            udg_Names"));
            T_ASSERT(TV_Saved("set udg_Count = 7"));
            T_ASSERT(TV_Saved("function Lib_Twice takes integer i returns integer"));
            T_ASSERT(TV_Saved("set udg_Count = Lib_Twice(udg_Count)"));
        }
        snprintf(cmds, sizeof(cmds), "ed_undo %u", 6 + (tv_wct != 0));
        TV_Run(cmds);
        break;
    case 4: /* undone: Reign of Chaos's map as opened, so it closes without asking to save */
        T_EQ(ARRAY_COUNT(edt.t.vars), tv_vars);
        T_ASSERT(!TV_Var("Count"));
        if (!tv_wct) return TE_Close(), te.stage = 6, (void)0;
        snprintf(cmds, sizeof(cmds), "ed_redo %u", 6 + (tv_wct != 0));
        TV_Run(cmds);
        break;
    case 5: /* redone: The Frozen Throne's map as saved */
        T_EQ(ARRAY_COUNT(edt.t.vars), tv_vars + 3);
        T_ASSERT(!Ed_Dirty());
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_ai_trig_vars, ed_trig_var_and_ed_trig_header_give_custom_text_globals_and_shared_functions) {
    snprintf(tv_dir, sizeof(tv_dir), "build/tests");
    FOR_LOOP(e, sizeof(tv_editions) / sizeof(*tv_editions)) {
        tv_edition = e, tv_ran = 0;
        TE_Begin(TV_Step);
        Cvar_Set("fs_expansion", tv_editions[e].expansion);
        Cvar_Set("tv_done", "0");
        TE_Run(tv_editions[e].map);
        T_EQ(te.stage, 6u);
        if (e == 1) T_EQ(tv_wct, 1u); /* The Frozen Throne's map has custom script code */
        TE_RemoveSaved(tv_editions[e].saved);
    }
    Cvar_Set("fs_expansion", "0");
}

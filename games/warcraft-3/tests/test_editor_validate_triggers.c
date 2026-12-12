/*
 * test_editor_validate_triggers.c - validation checks the script the changed triggers make
 * (games/warcraft-3/editor/ed_script.c, docs/editor/ai-bridge.md). A trigger's custom code changes the triggers,
 * and war3map.j is written from them only at the next save: ed_validate and Validate Map Triggers checked the
 * script as it was and said ok, and the save then refused the map with "war3map.j has 1 errors". The commands run
 * from the command buffer in the host's real loop, as a bridge request's lines do.
 */
#include <stdio.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_script.h"
#include "games/warcraft-3/editor/ed_trigger.h"

static struct { cstring_t expansion, map, saved; } const tv_editions[] = {
    { "0", "Maps\\Launch-generated.w3m", "Maps\\AI\\Validated.w3m" },
    { "1", "Maps\\Launch-generated.w3x", "Maps\\AI\\Validated.w3x" },
};

static uint32_t tv_edition;
static int32_t tv_trig;

static void TV_Step(void) {
    uint32_t line = 0;
    char msg[256] = "", text[128];
    if (!ed.doc.open || (te.stage == 1 && !Cvar_Integer("tv_done", 0))) return;
    switch (te.stage) {
    case 0:
        tv_trig = Ed_TrigAddNamed("Broken", 0, true);
        T_ASSERT(tv_trig >= 0);
        T_ASSERT(Ed_TrigSetCustomCode((uint32_t)tv_trig, "function InitTrig_Broken takes nothing returns nothing\n"
                                                         "    call NoSuchFunction()\nendfunction\n"));
        Ed_CmdValidate(); /* File > Validate Map Triggers: its errors in ScriptErrorDialog, none shown before */
        T_EQ(ed.dialog, DLG_SCRIPT_ERRORS);
        ed.dialog = DLG_NONE;
        T_ASSERT(Ed_TrigSetCustomCode((uint32_t)tv_trig, "function InitTrig_Broken takes nothing returns nothing\n"
                                                         "    call NoSuchOther()\nendfunction\n"));
        T_ASSERT(Ed_ScriptValidate(&line, msg, sizeof(msg)) > 0); /* ed_validate's: was 0, the script as it was */
        T_ASSERT(line > 0);
        T_ASSERT(Ed_TrigSetCustomCode((uint32_t)tv_trig, "function InitTrig_Broken takes nothing returns nothing\n"
                                                         "endfunction\n"));
        T_EQ(Ed_ScriptValidate(&line, msg, sizeof(msg)), 0u);
        snprintf(text, sizeof(text), "ed_saveas %s\nset tv_done 1\n", tv_editions[tv_edition].saved);
        Cbuf_AddText(text), te.stage++;
        break;
    case 1:
        T_ASSERT(!Ed_Dirty()); /* the save took the script validation passed */
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_validate_triggers, validation_checks_the_script_changed_triggers_make) {
    FOR_LOOP(e, sizeof(tv_editions) / sizeof(*tv_editions)) {
        tv_edition = e;
        TE_Begin(TV_Step);
        Cvar_Set("tv_done", "0");
        Cvar_Set("fs_expansion", tv_editions[e].expansion);
        TE_Run(tv_editions[e].map);
        T_EQ(te.stage, 2u);
        TE_RemoveSaved(tv_editions[e].saved);
    }
    Cvar_Set("fs_expansion", "0");
}

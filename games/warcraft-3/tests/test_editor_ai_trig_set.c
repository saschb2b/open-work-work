/*
 * test_editor_ai_trig_set.c - ed_trig_set and ed_trig_delete (games/warcraft-3/editor/ed_ai_trig.c,
 * docs/editor/ai-triggers.md): a trigger's Enabled and Initially On turned off and on, and a trigger deleted, each one
 * undoable edit, as the Trigger Editor's context menu makes them; a custom-text trigger has no Initially On and an
 * index past the list is refused. The saved war3map.j leaves a disabled trigger out. The commands run from the
 * command buffer in the host's real loop, as a bridge request's lines do.
 */
#include <stdio.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_trigger_local.h"

static struct { cstring_t expansion, map, saved; } const tg_editions[] = {
    { "0", "Maps\\Launch-generated.w3m", "Maps\\AI\\TrigSet.w3m" },
    { "1", "Maps\\Launch-generated.w3x", "Maps\\AI\\TrigSet.w3x" },
};

static uint32_t tg_edition, tg_ran, tg_done, tg_count;

static void TG_Run(cstring_t cmds) {
    char text[640];
    T_ASSERT(snprintf(text, sizeof(text), "%s\nset tg_done %u\n", cmds, ++tg_ran) < (int)sizeof(text));
    Cbuf_AddText(text);
    te.stage++;
}

static wtgTrigger_t const *TG_Named(cstring_t name) {
    FOR_EACH_ARRAY(wtgTrigger_t, g, edt.t.triggers) if (g->name && !strcmp(g->name, name)) return g;
    return NULL;
}

/* Whether the saved map's war3map.j holds text. */
static bool TG_SavedScript(cstring_t text) {
    uint32_t size = 0;
    uint8_t *saved = TE_ReadSaved(tg_editions[tg_edition].saved, &size);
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

static void TG_Step(void) {
    char cmds[640];
    if (Cvar_Integer("tg_done", 0) != (int)tg_ran || !ed.doc.open) return;
    switch (te.stage) {
    case 0:
        T_ASSERT(Ed_TrigEnsure());
        tg_count = ARRAY_COUNT(edt.t.triggers), tg_done = ed.doc.done;
        snprintf(cmds, sizeof(cmds), "ed_trig_new Dawn 0 0\ned_trig_new Dusk 0 0\ned_trig_new Text 0 1\n"
                 "ed_trig_set %u enabled 0\ned_trig_set %u initially 0\ned_trig_delete %u", tg_count, tg_count, tg_count + 1);
        TG_Run(cmds);
        break;
    case 1:
        T_ASSERT(TG_Named("Dawn") && !TG_Named("Dusk") && TG_Named("Text"));
        /* custom text with its init function, so the map saves (an empty one has none) */
        T_ASSERT(Ed_TrigSetCustomCode(tg_count + 1, "function InitTrig_Text takes nothing returns nothing\nendfunction\n"));
        if (!TG_Named("Dawn")) return;
        T_EQ(TG_Named("Dawn")->enabled, 0u);
        T_EQ(TG_Named("Dawn")->off, 1u);
        T_EQ(ARRAY_COUNT(edt.t.triggers), tg_count + 2);
        T_EQ(ed.doc.done, tg_done + 7);
        /* refused: Initially On of custom text, a word, an index past the list; and a set that changes nothing */
        snprintf(cmds, sizeof(cmds), "ed_trig_set %u initially 0\ned_trig_set %u hidden 1\ned_trig_set 999 enabled 1\n"
                 "ed_trig_delete 999\ned_trig_set %u enabled 0", tg_count + 1, tg_count, tg_count);
        TG_Run(cmds);
        break;
    case 2:
        T_EQ(ed.doc.done, tg_done + 7);
        T_EQ(TG_Named("Text")->off, 0u);
        snprintf(cmds, sizeof(cmds), "ed_trig_set %u enabled 1\ned_trig_set %u initially 1\ned_saveas %s", tg_count, tg_count,
                 tg_editions[tg_edition].saved);
        TG_Run(cmds);
        break;
    case 3: /* enabled again: the saved script runs Dawn's init, and Text's */
        T_EQ(TG_Named("Dawn")->enabled, 1u);
        T_EQ(TG_Named("Dawn")->off, 0u);
        T_ASSERT(TG_SavedScript("InitTrig_Dawn"));
        snprintf(cmds, sizeof(cmds), "ed_trig_set %u enabled 0\ned_save", tg_count);
        TG_Run(cmds);
        break;
    case 4: /* disabled: left out of the script */
        T_ASSERT(!TG_SavedScript("InitTrig_Dawn"));
        TG_Run("ed_undo 10");
        break;
    case 5:
        T_EQ(ARRAY_COUNT(edt.t.triggers), tg_count);
        T_ASSERT(!TG_Named("Dawn") && !TG_Named("Dusk"));
        TG_Run("ed_redo 10");
        break;
    case 6: /* the map as saved, so it closes without asking to save */
        T_ASSERT(TG_Named("Dawn") && !TG_Named("Dusk"));
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_ai_trig_set, ed_trig_set_and_ed_trig_delete_edit_triggers_undoably) {
    FOR_LOOP(e, sizeof(tg_editions) / sizeof(*tg_editions)) {
        tg_edition = e, tg_ran = 0;
        TE_Begin(TG_Step);
        Cvar_Set("fs_expansion", tg_editions[e].expansion);
        Cvar_Set("tg_done", "0");
        TE_Run(tg_editions[e].map);
        T_EQ(te.stage, 7u);
        TE_RemoveSaved(tg_editions[e].saved);
    }
    Cvar_Set("fs_expansion", "0");
}

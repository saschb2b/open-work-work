/*
 * ed_ai_trig.c - a trigger's flags and its deletion for the AI bridge (ed_ai.h, docs/editor/ai-triggers.md):
 * ed_trig_set turns a trigger's Enabled or Initially On on or off and ed_trig_delete deletes it, as the Trigger
 * Editor's context menu does (ed_trigger.c: Ed_TrigSetFlag, Ed_TrigDeleteAt), each one undoable CMD_TRIGGERS edit.
 * Without them an agent could only overwrite a trigger it did not want, such as a new map's Melee Initialization,
 * with an empty custom script.
 */
#include "ed_ai.h"
#include "ed_trigger.h"

/* ed_trig_set's flag words. */
static struct { cstring_t name; edTrigFlag_t flag; } const ed_ai_trig_flags[] = {
    { "enabled", ED_TRIG_ENABLED },
    { "initially", ED_TRIG_INITIALLY },
};

/* ed_trig_set <trig_idx> <enabled|initially> <0|1>, the index as ed_trig_list numbers the triggers. */
static void Ed_TrigSet_f(void) {
    int32_t idx = -1, on = -1, f = -1;
    if (!Ed_AINeedMap("ed_trig_set")) return;
    if (ed.ei.Argc() == 4)
        FOR_LOOP(i, sizeof(ed_ai_trig_flags) / sizeof(*ed_ai_trig_flags))
            if (!strcasecmp(ed.ei.Argv(2), ed_ai_trig_flags[i].name)) f = (int32_t)i;
    if (f < 0 || !Ed_AIInt(ed.ei.Argv(1), &idx) || idx < 0 || !Ed_AIInt(ed.ei.Argv(3), &on) || (on != 0 && on != 1))
        return Ed_ReplyError("usage: ed_trig_set <trigger_idx> <enabled|initially> <0|1>");
    if (!Ed_TrigSetFlag((uint32_t)idx, ed_ai_trig_flags[f].flag, on))
        return Ed_ReplyError("ed_trig_set: trigger %d has no %s (no such trigger, a comment, or custom text's Initially On)", idx, ed.ei.Argv(2));
    Ed_Reply("trigger %d %s=%d", idx, ed_ai_trig_flags[f].name, on);
}

/* ed_trig_delete <trig_idx>: the trigger out, as the Trigger Editor's Delete takes the chosen one. */
static void Ed_TrigDelete_f(void) {
    int32_t idx = -1;
    if (!Ed_AINeedMap("ed_trig_delete")) return;
    if (ed.ei.Argc() != 2 || !Ed_AIInt(ed.ei.Argv(1), &idx) || idx < 0) return Ed_ReplyError("usage: ed_trig_delete <trigger_idx>");
    if (!Ed_TrigDeleteAt((uint32_t)idx)) return Ed_ReplyError("ed_trig_delete: no trigger %d (ed_trig_list numbers them)", idx);
    Ed_Reply("deleted trigger %d", idx);
}

void Ed_AITrigInit(void) {
    ed.ei.AddCommand("ed_trig_set", Ed_TrigSet_f);
    ed.ei.AddCommand("ed_trig_delete", Ed_TrigDelete_f);
}

void Ed_AITrigShutdown(void) {
    ed.ei.RemoveCommand("ed_trig_set");
    ed.ei.RemoveCommand("ed_trig_delete");
}

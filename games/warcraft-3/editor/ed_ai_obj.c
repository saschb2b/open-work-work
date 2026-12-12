/*
 * ed_ai_obj.c - AI backdoor commands for the Object Editor, Trigger Editor and JASS script validation
 * (docs/editor/ai-bridge.md). Every change flows through Ed_ObjNew / Ed_ObjSet / Ed_ObjResetField / Ed_ObjDelete
 * (CMD_OBJECTS; ed_obj_delete: docs/editor/ai-obj-delete.md) and
 * Ed_TrigAddNamed / Ed_TrigSetCustomCode (CMD_TRIGGERS), keeping undo/redo and live palette/model updates intact.
 */
#include "ed_ai.h"
#include "ed_object.h"
#include "ed_script.h"
#include <ctype.h>
#include <stdlib.h>

#define ED_AI_OBJ_LIMIT 200 // maximum rows ed_obj_list emits in one call
#define ED_AI_CODE_MAX (512 * 1024) // bytes; cap for a custom trigger JASS file loaded by ed_trig_code

/* Object Editor tab names accepted by ed_obj_* commands. */
static struct { cstring_t name; w3ObjKind_t kind; } const ed_ai_kinds[] = {
    { "unit", W3O_UNITS }, { "units", W3O_UNITS },
    { "item", W3O_ITEMS }, { "items", W3O_ITEMS },
    { "dest", W3O_DESTS }, { "destructable", W3O_DESTS },
    { "doodad", W3O_DOODADS }, { "doodads", W3O_DOODADS },
    { "ability", W3O_ABILITIES }, { "abilities", W3O_ABILITIES },
    { "buff", W3O_BUFFS }, { "buffs", W3O_BUFFS },
    { "upgrade", W3O_UPGRADES }, { "upgrades", W3O_UPGRADES },
};

static bool Ed_AIKind(cstring_t arg, w3ObjKind_t *out) {
    FOR_LOOP(i, sizeof(ed_ai_kinds) / sizeof(*ed_ai_kinds))
        if (!strcasecmp(arg, ed_ai_kinds[i].name)) return *out = ed_ai_kinds[i].kind, true;
    return false;
}

/* Case-insensitive substring match without platform-specific strcasestr. */
static bool Ed_AIContains(cstring_t hay, cstring_t needle) {
    if (!needle || !*needle) return true;
    size_t const n = strlen(needle);
    for (cstring_t p = hay ? hay : ""; *p; p++) {
        size_t i = 0;
        while (i < n && p[i] && tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i])) i++;
        if (i == n) return true;
    }
    return false;
}

/* Switch Object Editor to kind and look up an object by 4CC id. */
static edObj_t const *Ed_AIFindObj(w3ObjKind_t kind, uint32_t id) {
    if (!Ed_ObjCan()) return NULL;
    Ed_ObjTab(kind);
    FOR_EACH_ARRAY(edObj_t, o, edoe.objs) if (o->id == id) return o;
    return NULL;
}

/* Look up a field of kind by its 4CC modification id (e.g. unam, uhpm, uabi) or metadata field name. */
static w3ObjField_t const *Ed_AIFindField(w3ObjKind_t kind, cstring_t key) {
    uint32_t id = 0;
    bool const is_id = Ed_AIId(key, &id);
    FOR_EACH_ARRAY(w3ObjField_t, f, edoe.data[kind].fields)
        if ((is_id && f->id == id) || (f->field && !strcasecmp(f->field, key))) return f;
    return NULL;
}

/* ed_obj_list <kind> [custom|all] [filter]: list standard and/or custom objects of an Object Editor tab. */
static void Ed_ObjList_f(void) {
    w3ObjKind_t kind;
    int const argc = ed.ei.Argc();
    if (!Ed_AINeedMap("ed_obj_list")) return;
    if (argc < 2 || argc > 4 || !Ed_AIKind(ed.ei.Argv(1), &kind))
        return Ed_ReplyError("usage: ed_obj_list <unit|item|dest|doodad|ability|buff|upgrade> [custom|all] [filter]");
    if (!Ed_ObjCan()) return Ed_ReplyError("ed_obj_list: Object Editor metadata is not loaded");
    bool const custom_only = argc >= 3 && !strcasecmp(ed.ei.Argv(2), "custom");
    cstring_t const filter = argc == 4 ? ed.ei.Argv(3) : (argc == 3 && !custom_only && strcasecmp(ed.ei.Argv(2), "all") ? ed.ei.Argv(2) : "");
    Ed_ObjTab(kind);
    uint32_t shown = 0, total = 0;
    FOR_EACH_ARRAY(edObj_t, o, edoe.objs) {
        char id[5], base[5];
        if (custom_only && !o->custom) continue;
        Ed_AIIdStr(o->id, id), Ed_AIIdStr(o->base, base);
        if (!Ed_AIContains(o->name, filter) && !Ed_AIContains(id, filter)) continue;
        total++;
        if (shown < ED_AI_OBJ_LIMIT)
            Ed_Reply("obj %s base=%s custom=%d name=\"%s\"", id, base, o->custom, o->name), shown++;
    }
    Ed_Reply("obj_list %s shown=%u total=%u", ed.ei.Argv(1), shown, total);
}

/* ed_obj_new <kind> <base4cc> <name> [id4cc]: create a custom object as one undoable CMD_OBJECTS edit. */
static void Ed_ObjNew_f(void) {
    w3ObjKind_t kind;
    uint32_t base = 0, custom_id = 0;
    int const argc = ed.ei.Argc();
    if (!Ed_AINeedMap("ed_obj_new")) return;
    if (argc < 4 || argc > 5 || !Ed_AIKind(ed.ei.Argv(1), &kind) || !Ed_AIId(ed.ei.Argv(2), &base) ||
        (argc == 5 && !Ed_AIId(ed.ei.Argv(4), &custom_id)))
        return Ed_ReplyError("usage: ed_obj_new <kind> <base4cc> <name> [id4cc]");
    if (!Ed_ObjCan()) return Ed_ReplyError("ed_obj_new: Object Editor metadata is not loaded");
    Ed_ObjTab(kind);
    if (!Ed_ObjNew(base, ed.ei.Argv(3), custom_id))
        return Ed_ReplyError("ed_obj_new: failed to create custom %s from %s (%s)", ed.ei.Argv(1), ed.ei.Argv(2), ed.status);
    char nid[5] = "????";
    if (edoe.sel >= 0 && (uint32_t)edoe.sel < ARRAY_COUNT(edoe.objs)) Ed_AIIdStr(edoe.objs[edoe.sel].id, nid);
    Ed_Reply("created obj %s kind=%s base=%s name=\"%s\"", nid, ed.ei.Argv(1), ed.ei.Argv(2), ed.ei.Argv(3));
}

/* ed_obj_get <kind> <id4cc> <field> [level]: read one Object Editor field value and modified flag. */
static void Ed_ObjGet_f(void) {
    w3ObjKind_t kind;
    uint32_t id = 0;
    int32_t lvl = 0;
    int const argc = ed.ei.Argc();
    if (!Ed_AINeedMap("ed_obj_get")) return;
    if (argc < 4 || argc > 5 || !Ed_AIKind(ed.ei.Argv(1), &kind) || !Ed_AIId(ed.ei.Argv(2), &id) ||
        (argc == 5 && (!Ed_AIInt(ed.ei.Argv(4), &lvl) || lvl < 0)))
        return Ed_ReplyError("usage: ed_obj_get <kind> <id4cc> <field4cc|name> [level]");
    edObj_t const *o = Ed_AIFindObj(kind, id);
    w3ObjField_t const *f = o ? Ed_AIFindField(kind, ed.ei.Argv(3)) : NULL;
    if (!o) return Ed_ReplyError("ed_obj_get: object %s not found in %s", ed.ei.Argv(2), ed.ei.Argv(1));
    if (!f) return Ed_ReplyError("ed_obj_get: field %s not found in %s", ed.ei.Argv(3), ed.ei.Argv(1));
    uint32_t const lv = f->repeat ? (uint32_t)MAX(1, lvl) : 0;
    char val[W3O_MAX_VALUE] = "", fid[5];
    Ed_ObjValue(o, f, lv, val, sizeof(val));
    Ed_Reply("field %s.%s level=%u modified=%d value=\"%s\"", ed.ei.Argv(2), Ed_AIIdStr(f->id, fid), lv,
             Ed_ObjModified(o, f, lv), val);
}

/* ed_obj_set <kind> <id4cc> <field> <value> [level] [unbounded]: set an Object Editor field as one undoable edit. */
static void Ed_ObjSet_f(void) {
    w3ObjKind_t kind;
    uint32_t id = 0;
    int32_t lvl = 0;
    int const argc = ed.ei.Argc();
    if (!Ed_AINeedMap("ed_obj_set")) return;
    if (argc < 5 || argc > 7 || !Ed_AIKind(ed.ei.Argv(1), &kind) || !Ed_AIId(ed.ei.Argv(2), &id))
        return Ed_ReplyError("usage: ed_obj_set <kind> <id4cc> <field4cc|name> <value> [level] [unbounded]");
    bool unbounded = false;
    if (argc >= 6) {
        if (!strcasecmp(ed.ei.Argv(5), "unbounded")) unbounded = true;
        else if (!Ed_AIInt(ed.ei.Argv(5), &lvl) || lvl < 0)
            return Ed_ReplyError("ed_obj_set: invalid level %s", ed.ei.Argv(5));
    }
    if (argc == 7) unbounded = !strcasecmp(ed.ei.Argv(6), "unbounded") || !strcmp(ed.ei.Argv(6), "1");
    edObj_t const *o = Ed_AIFindObj(kind, id);
    w3ObjField_t const *f = o ? Ed_AIFindField(kind, ed.ei.Argv(3)) : NULL;
    if (!o) return Ed_ReplyError("ed_obj_set: object %s not found in %s", ed.ei.Argv(2), ed.ei.Argv(1));
    if (!f) return Ed_ReplyError("ed_obj_set: field %s not found in %s", ed.ei.Argv(3), ed.ei.Argv(1));
    uint32_t const lv = f->repeat ? (uint32_t)MAX(1, lvl) : 0;
    if (!Ed_ObjSet(o, f, lv, ed.ei.Argv(4), unbounded))
        return Ed_ReplyError("ed_obj_set: rejected %s.%s=%s (%s)", ed.ei.Argv(2), ed.ei.Argv(3), ed.ei.Argv(4), ed.status);
    char fid[5];
    Ed_Reply("set %s.%s level=%u value=\"%s\"", ed.ei.Argv(2), Ed_AIIdStr(f->id, fid), lv, ed.ei.Argv(4));
}

/* ed_obj_reset <kind> <id4cc> <field> [level]: reset one Object Editor field to its default value. */
static void Ed_ObjReset_f(void) {
    w3ObjKind_t kind;
    uint32_t id = 0;
    int32_t lvl = 0;
    int const argc = ed.ei.Argc();
    if (!Ed_AINeedMap("ed_obj_reset")) return;
    if (argc < 4 || argc > 5 || !Ed_AIKind(ed.ei.Argv(1), &kind) || !Ed_AIId(ed.ei.Argv(2), &id) ||
        (argc == 5 && (!Ed_AIInt(ed.ei.Argv(4), &lvl) || lvl < 0)))
        return Ed_ReplyError("usage: ed_obj_reset <kind> <id4cc> <field4cc|name> [level]");
    edObj_t const *o = Ed_AIFindObj(kind, id);
    w3ObjField_t const *f = o ? Ed_AIFindField(kind, ed.ei.Argv(3)) : NULL;
    if (!o || !f) return Ed_ReplyError("ed_obj_reset: object %s or field %s not found", ed.ei.Argv(2), ed.ei.Argv(3));
    uint32_t const lv = f->repeat ? (uint32_t)MAX(1, lvl) : 0;
    if (!Ed_ObjResetField(o, f, lv)) return Ed_ReplyError("ed_obj_reset: reset failed");
    Ed_Reply("reset %s.%s level=%u", ed.ei.Argv(2), ed.ei.Argv(3), lv);
}

/* ed_obj_delete <kind> <id4cc>: a custom object chosen in its tab and taken out by the Object Editor's own Delete
 * (Ed_ObjDelete), so the history, the window and the saved files are those of a click. A standard object is refused:
 * ed_obj_reset takes its changes back. */
static void Ed_ObjDelete_f(void) {
    w3ObjKind_t kind;
    uint32_t id = 0;
    char nid[5];
    if (!Ed_AINeedMap("ed_obj_delete")) return;
    if (ed.ei.Argc() != 3 || !Ed_AIKind(ed.ei.Argv(1), &kind) || !Ed_AIId(ed.ei.Argv(2), &id))
        return Ed_ReplyError("usage: ed_obj_delete <unit|item|dest|doodad|ability|buff|upgrade> <id4cc>");
    if (!Ed_ObjCan()) return Ed_ReplyError("ed_obj_delete: Object Editor metadata is not loaded");
    edObj_t const *o = Ed_AIFindObj(kind, id);
    if (!o) return Ed_ReplyError("ed_obj_delete: object %s not found in %s", ed.ei.Argv(2), ed.ei.Argv(1));
    if (!o->custom) return Ed_ReplyError("ed_obj_delete: %s is a standard object; ed_obj_reset resets its fields", ed.ei.Argv(2));
    Ed_ObjSelect((int32_t)(o - edoe.objs));
    if (!Ed_ObjDelete()) return Ed_ReplyError("ed_obj_delete: %s not deleted (%s)", ed.ei.Argv(2), ed.status);
    Ed_Reply("deleted obj %s kind=%s", Ed_AIIdStr(id, nid), ed.ei.Argv(1));
}

static void Ed_AITrigEmit(cstring_t line) { Ed_Reply("%s", line); }

/* ed_trig_list: list trigger categories, triggers and global variables. */
static void Ed_TrigList_f(void) {
    if (!Ed_AINeedMap("ed_trig_list")) return;
    if (!Ed_TrigEnsure()) return Ed_ReplyError("ed_trig_list: map has no readable war3map.wtg/wct");
    Ed_TrigDump(Ed_AITrigEmit);
}

/* ed_trig_new <name> [cat_idx] [custom:0|1]: create a trigger (or custom-text trigger) as one undoable edit. */
static void Ed_TrigNew_f(void) {
    int32_t cat = 0, custom = 0;
    int const argc = ed.ei.Argc();
    if (!Ed_AINeedMap("ed_trig_new")) return;
    if (argc < 2 || argc > 4 || (argc >= 3 && (!Ed_AIInt(ed.ei.Argv(2), &cat) || cat < 0)) ||
        (argc == 4 && !Ed_AIInt(ed.ei.Argv(3), &custom)))
        return Ed_ReplyError("usage: ed_trig_new <name> [category_idx] [custom:0|1]");
    int32_t const idx = Ed_TrigAddNamed(ed.ei.Argv(1), (uint32_t)cat, custom != 0);
    if (idx < 0) return Ed_ReplyError("ed_trig_new: could not add trigger \"%s\"", ed.ei.Argv(1));
    Ed_Reply("created trigger %d name=\"%s\" custom=%d", idx, ed.ei.Argv(1), custom != 0);
}

char *Ed_AIReadText(cstring_t cmd, cstring_t path) {
    FILE *f = fopen(path, "rb");
    long const sz = f && !fseek(f, 0, SEEK_END) ? ftell(f) : -1;
    char *buf = sz >= 0 && sz <= ED_AI_CODE_MAX ? malloc((size_t)sz + 1) : NULL;
    bool const ok = buf && !fseek(f, 0, SEEK_SET) && fread(buf, 1, (size_t)sz, f) == (size_t)sz;
    if (f) fclose(f);
    if (!ok) return free(buf), Ed_ReplyError("%s: cannot read %s", cmd, path), NULL;
    return buf[sz] = '\0', buf;
}

/* ed_trig_code <trig_idx> <file_path>: replace a trigger's custom JASS code from a file on disk. */
static void Ed_TrigCode_f(void) {
    int32_t idx = 0;
    if (!Ed_AINeedMap("ed_trig_code")) return;
    if (ed.ei.Argc() != 3 || !Ed_AIInt(ed.ei.Argv(1), &idx) || idx < 0)
        return Ed_ReplyError("usage: ed_trig_code <trigger_idx> <jass_file_path>");
    char *buf = Ed_AIReadText("ed_trig_code", ed.ei.Argv(2));
    if (!buf) return;
    size_t const sz = strlen(buf);
    bool const set = Ed_TrigSetCustomCode((uint32_t)idx, buf);
    free(buf);
    if (!set) return Ed_ReplyError("ed_trig_code: trigger %d not updated", idx);
    Ed_Reply("trigger %d code=%zu bytes", idx, sz);
}

/* ed_validate: validate war3map.j with jass_check and return pass or the first error and line number. */
static void Ed_Validate_f(void) {
    uint32_t line = 0;
    char msg[ED_MAX_STRING] = "";
    if (!Ed_AINeedMap("ed_validate")) return;
    uint32_t const n = Ed_ScriptValidate(&line, msg, sizeof(msg)); /* writes war3map.j from changed triggers first */
    if (n) return Ed_ReplyError("validate failed: line %u: %s (%u errors)", line, msg, n);
    Ed_Reply(Ed_HasScript() ? "validate ok" : "validate ok (no war3map.j)");
}

static struct { cstring_t name; void (*func)(void); } const ed_ai_obj_cmds[] = {
    { "ed_obj_list", Ed_ObjList_f },
    { "ed_obj_new", Ed_ObjNew_f },
    { "ed_obj_get", Ed_ObjGet_f },
    { "ed_obj_set", Ed_ObjSet_f },
    { "ed_obj_reset", Ed_ObjReset_f },
    { "ed_obj_delete", Ed_ObjDelete_f },
    { "ed_trig_list", Ed_TrigList_f },
    { "ed_trig_new", Ed_TrigNew_f },
    { "ed_trig_code", Ed_TrigCode_f },
    { "ed_validate", Ed_Validate_f },
};

void Ed_AIObjInit(void) {
    FOR_LOOP(i, sizeof(ed_ai_obj_cmds) / sizeof(*ed_ai_obj_cmds))
        ed.ei.AddCommand(ed_ai_obj_cmds[i].name, ed_ai_obj_cmds[i].func);
}

void Ed_AIObjShutdown(void) {
    FOR_LOOP(i, sizeof(ed_ai_obj_cmds) / sizeof(*ed_ai_obj_cmds))
        ed.ei.RemoveCommand(ed_ai_obj_cmds[i].name);
}

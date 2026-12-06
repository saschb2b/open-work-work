/*
 * w3_triggers.c - war3map.wtg and war3map.wct as far as the editor reads them (w3_triggers.h,
 * docs/editor/map-script.md): triggers of functions without parameters. The grammar is a table over w3Triggers_t
 * (w3_codec.h); a function's parameters are the one production the table does not walk, and the place a file with
 * more than the editor reads is refused.
 */
#include "games/warcraft-3/common/w3_triggers.h"
#include <stdio.h>

#define WTG_INIT_EVENT "MapInitializationEvent" /* UI\TriggerData.txt's event that registers nothing: World Editor
                                                 * runs its trigger from RunInitializationTriggers instead */
#define WTG_NAME 64 // bytes; a key of [DefaultTriggers] ("Trigger01Action08") or of a function's script name

/* What a walk needs that its records do not hold: the data's function lists and the file's version. One walk at a
 * time (the editor's and the tools' threads read maps one by one). */
static struct {
    stbIniCache_t const *data;
    uint32_t version;
} wtg_ctx;

static cstring_t const wtg_sections[WTG_KINDS] = { "TriggerEvents", "TriggerConditions", "TriggerActions" };

/* A function's parameters and, in version 7, the functions nested in it: none of either, or the file is refused.
 * UI\TriggerData.txt lists a function as its lowest version and its parameters' types, "nothing" for none. */
static bool WTG_Params(mcIO_t *io, void *rec) {
    wtgFunc_t const *f = rec;
    uint32_t nested = 0;
    if (!io->write) {
        cstring_t const def = f->kind < WTG_KINDS ? Stb_IniCacheFind(wtg_ctx.data, wtg_sections[f->kind], f->name) : NULL;
        cstring_t const args = def ? strchr(def, ',') : NULL;
        if (!def) return MC_Fail(io, "function %s is not in UI\\TriggerData.txt", f->name), false;
        if (!args || strcmp(args + 1, "nothing")) return MC_Fail(io, "function %s takes parameters", f->name), false;
    }
    if (wtg_ctx.version >= WTG_TFT) MC_Bytes(io, &nested, sizeof(nested));
    if (nested) MC_Fail(io, "function %s holds %u functions", f->name, nested);
    return io->ok;
}

static bool WTG_Vars(mcIO_t *io, void *rec) {
    w3Triggers_t const *t = rec;
    wtg_ctx.version = t->version;
    if (t->version != WTG_ROC && t->version != WTG_TFT) MC_Fail(io, "version %u is not 4 or 7", t->version);
    else if (t->vars) MC_Fail(io, "it holds %u variables", t->vars);
    return io->ok;
}

static mcField_t const wtg_category[] = {
    MC_ROW(wtgCategory_t, id, MC_U32),
    MC_ROW(wtgCategory_t, name, MC_STR),
    MC_ROW(wtgCategory_t, comment, MC_U32, MC_IF(MC_ROOT, w3Triggers_t, version, MC_GE, WTG_TFT)),
    MC_ENDROW,
};

static mcField_t const wtg_func[] = {
    MC_ROW(wtgFunc_t, kind, MC_U32),
    MC_ROW(wtgFunc_t, name, MC_STR),
    MC_ROW(wtgFunc_t, enabled, MC_U32),
    { .name = "parameters", .type = MC_CALL, .call = WTG_Params },
    MC_ENDROW,
};

static mcField_t const wtg_trigger[] = {
    MC_ROW(wtgTrigger_t, name, MC_STR),
    MC_ROW(wtgTrigger_t, desc, MC_STR),
    MC_ROW(wtgTrigger_t, comment, MC_U32, MC_IF(MC_ROOT, w3Triggers_t, version, MC_GE, WTG_TFT)),
    MC_ROW(wtgTrigger_t, enabled, MC_U32),
    MC_ROW(wtgTrigger_t, custom, MC_U32),
    MC_ROW(wtgTrigger_t, off, MC_U32),
    MC_ROW(wtgTrigger_t, runinit, MC_U32),
    MC_ROW(wtgTrigger_t, category, MC_U32),
    MC_ARR(wtgTrigger_t, funcs, MC_LIST, MC_N_U32, sizeof(wtgFunc_t), .sub = wtg_func),
    MC_ENDROW,
};

static mcField_t const wtg_file[] = {
    MC_ROW(w3Triggers_t, magic, MC_U32),
    MC_ROW(w3Triggers_t, magic, MC_CHECK, MC_IF(MC_ROOT, w3Triggers_t, magic, MC_EQ, WTG_MAGIC)),
    MC_ROW(w3Triggers_t, version, MC_U32),
    MC_ARR(w3Triggers_t, categories, MC_LIST, MC_N_U32, sizeof(wtgCategory_t), .sub = wtg_category),
    MC_ROW(w3Triggers_t, sub, MC_U32),
    MC_ROW(w3Triggers_t, vars, MC_U32),
    { .name = "variables", .type = MC_CALL, .call = WTG_Vars },
    MC_ARR(w3Triggers_t, triggers, MC_LIST, MC_N_U32, sizeof(wtgTrigger_t), .sub = wtg_trigger),
    MC_ENDROW,
};

/* war3map.wct: its version (1 with The Frozen Throne's war3map.wtg), then in version 1 the comment over the map's
 * custom script code and that code's size, then each trigger's custom text's size. The editor reads no text: a size
 * other than 0 refuses the file. */
static void WCT_Walk(mcIO_t *io, w3Triggers_t *t) {
    uint32_t version = t->version >= WTG_TFT, size = 0, count = ARRAY_COUNT(t->triggers);
    MC_Bytes(io, &version, sizeof(version));
    if (io->ok && version != (t->version >= WTG_TFT)) MC_Fail(io, "war3map.wct's version %u is not war3map.wtg's", version);
    if (version) MC_String(io, &t->note), MC_Bytes(io, &size, sizeof(size));
    if (io->ok && size) MC_Fail(io, "the map holds %u bytes of custom script code", size);
    MC_Bytes(io, &count, sizeof(count));
    if (io->ok && count != ARRAY_COUNT(t->triggers)) MC_Fail(io, "war3map.wct holds %u triggers' texts", count);
    FOR_LOOP(i, io->ok ? count : 0) {
        MC_Bytes(io, &size, sizeof(size));
        if (io->ok && size) MC_Fail(io, "trigger %s is custom text", t->triggers[i].name);
    }
}

bool W3_TriggerRunsAtInit(wtgTrigger_t const *t) {
    FOR_EACH_ARRAY(wtgFunc_t, f, t->funcs) if (f->kind == WTG_EVENT && !strcmp(f->name, WTG_INIT_EVENT)) return true;
    return false;
}

cstring_t W3_TriggerScriptName(stbIniCache_t const *data, cstring_t action) {
    char key[WTG_NAME * 2];
    snprintf(key, sizeof(key), "_%s_ScriptName", action);
    cstring_t const name = Stb_IniCacheFind(data, wtg_sections[WTG_ACTION], key);
    return name && *name ? name : action;
}

/* What of a read file the script generator has no form for: the first such thing as the reason, NULL for none. */
static cstring_t WTG_Unread(w3Triggers_t const *t, char *why, size_t size) {
    FOR_EACH_ARRAY(wtgTrigger_t, g, t->triggers) {
        cstring_t const what = g->comment ? "is a comment" : !g->enabled ? "is disabled" : g->custom ? "is custom text" :
                               g->off ? "is initially off" : NULL;
        if (what) return snprintf(why, size, "trigger %s %s", g->name, what), why;
        FOR_EACH_ARRAY(wtgFunc_t, f, g->funcs) {
            cstring_t const bad = !f->enabled ? "is disabled" : f->kind == WTG_CONDITION ? "is a condition" :
                                  f->kind == WTG_EVENT && strcmp(f->name, WTG_INIT_EVENT) ? "is an event" : NULL;
            if (bad) return snprintf(why, size, "trigger %s's %s %s", g->name, f->name, bad), why;
        }
    }
    return NULL;
}

void W3_FreeTriggers(w3Triggers_t *t) {
    MC_Release(wtg_file, t);
    free(t->note);
    *t = (w3Triggers_t){ 0 };
}

bool W3_ReadTriggers(w3Bytes_t wtg, w3Bytes_t wct, stbIniCache_t const *data, w3Triggers_t *out, char *err, size_t errsz) {
    mcIO_t io = { .ok = true, .src = wtg.bytes, .size = ARRAY_COUNT(wtg.bytes) };
    mcIO_t text = { .ok = true, .src = wct.bytes, .size = ARRAY_COUNT(wct.bytes) };
    char why[sizeof(io.err)];
    *out = (w3Triggers_t){ 0 };
    wtg_ctx.data = data;
    if (MC_Walk(&io, wtg_file, out) && MC_Remaining(&io)) MC_Fail(&io, "%u bytes follow its triggers", MC_Remaining(&io));
    if (io.ok) WCT_Walk(&text, out);
    if (io.ok && text.ok && WTG_Unread(out, why, sizeof(why))) MC_Fail(&io, "%s", why);
    if (io.ok && text.ok) return true;
    snprintf(err, errsz, "%s", io.ok ? text.err : io.err);
    return W3_FreeTriggers(out), false;
}

bool W3_WriteTriggers(w3Triggers_t const *t, w3Bytes_t *wtg, w3Bytes_t *wct) {
    mcIO_t io = { .write = true, .ok = true }, text = { .write = true, .ok = true };
    MC_Walk(&io, wtg_file, (void *)t);
    WCT_Walk(&text, (w3Triggers_t *)t);
    if (!io.ok || !text.ok) return free(io.dst), free(text.dst), false;
    wtg->bytes = io.dst, ARRAY_COUNT(wtg->bytes) = io.pos, wct->bytes = text.dst, ARRAY_COUNT(wct->bytes) = text.pos;
    return true;
}

/* A numbered key of [DefaultTriggers] or [DefaultTriggerCategories] ("Trigger01Action08"); NULL when data lacks it. */
static cstring_t WTG_Default(stbIniCache_t const *data, cstring_t section, cstring_t fmt, uint32_t a, uint32_t b) {
    char key[WTG_NAME];
    snprintf(key, sizeof(key), fmt, a, b);
    return Stb_IniCacheFind(data, section, key);
}

static uint32_t WTG_Count(cstring_t value) { return value ? (uint32_t)strtoul(value, NULL, 10) : 0; }

bool W3_DefaultTriggers(stbIniCache_t const *data, w3TrigText_f text, void *ctx, bool tft, w3Triggers_t *out) {
    static struct { cstring_t count, item; uint32_t kind; } const lists[] = {
        { "Trigger%02uEvents", "Trigger%02uEvent%02u", WTG_EVENT },
        { "Trigger%02uConditions", "Trigger%02uCondition%02u", WTG_CONDITION },
        { "Trigger%02uActions", "Trigger%02uAction%02u", WTG_ACTION },
    };
    cstring_t const cats = "DefaultTriggerCategories", trigs = "DefaultTriggers";
    uint32_t const nc = WTG_Count(Stb_IniCacheFind(data, cats, "NumCategories")), nt = WTG_Count(Stb_IniCacheFind(data, trigs, "NumTriggers"));
    *out = (w3Triggers_t){ .magic = WTG_MAGIC, .version = tft ? WTG_TFT : WTG_ROC, .sub = tft ? WTG_TFT_SUB : WTG_ROC_SUB };
    out->categories = calloc(MAX(nc, 1u), sizeof(*out->categories)), out->triggers = calloc(MAX(nt, 1u), sizeof(*out->triggers));
    if (!nt || !out->categories || !out->triggers) {
        fprintf(stderr, "w3_triggers: UI\\TriggerData.txt has no [DefaultTriggers]; a new map gets no triggers\n");
        return W3_FreeTriggers(out), false;
    }
    ARRAY_COUNT(out->categories) = nc, ARRAY_COUNT(out->triggers) = nt;
    if (tft) out->note = strdup(text(ctx, "WESTRING_CUSTOMSCRIPTCODE_DEFAULTCOMMENT"));
    FOR_LOOP(i, nc) {
        cstring_t const key = WTG_Default(data, cats, "Category%02u", i + 1, 0);
        out->categories[i] = (wtgCategory_t){ .id = i, .name = strdup(key ? text(ctx, key) : "") };
    }
    FOR_LOOP(i, nt) {
        wtgTrigger_t *g = &out->triggers[i];
        cstring_t const name = WTG_Default(data, trigs, "Trigger%02uName", i + 1, 0);
        cstring_t const desc = WTG_Default(data, trigs, "Trigger%02uComment", i + 1, 0);
        uint32_t const cat = WTG_Count(WTG_Default(data, trigs, "Trigger%02uCategory", i + 1, 0));
        uint32_t total = 0, at = 0;
        FOR_LOOP(k, WTG_KINDS) total += WTG_Count(WTG_Default(data, trigs, lists[k].count, i + 1, 0));
        *g = (wtgTrigger_t){ .name = strdup(name ? text(ctx, name) : ""), .desc = strdup(desc ? text(ctx, desc) : ""),
                             .enabled = 1, .category = cat ? cat - 1 : 0, .funcs = calloc(MAX(total, 1u), sizeof(*g->funcs)) };
        if (!g->funcs) return W3_FreeTriggers(out), false;
        FOR_LOOP(k, WTG_KINDS) FOR_LOOP(n, WTG_Count(WTG_Default(data, trigs, lists[k].count, i + 1, 0))) {
            cstring_t const fn = WTG_Default(data, trigs, lists[k].item, i + 1, n + 1);
            g->funcs[at++] = (wtgFunc_t){ .kind = lists[k].kind, .name = strdup(fn ? fn : ""), .enabled = 1 };
        }
        ARRAY_COUNT(g->funcs) = at;
    }
    return true;
}

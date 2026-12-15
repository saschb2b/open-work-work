/* Build native WTG trees for the block view. One whole tree change is one document command, including defaults
 * nested inside expressions. A missing input stays WTG_UNSET so the existing save check can point to it. */
#include "ed_trigblocks.h"
#include "games/warcraft-3/common/w3_jassgen_local.h"
#include <errno.h>

#define ED_BLOCK_DEPTH 12 // calls; bound cyclic defaults in map-supplied data before they can exhaust the stack

/* Callback types name a function from a different catalog. All other expressions are typed calls. */
static struct {
    cstring_t type;
    wtgKind_t kind;
} const ed_block_kinds[] = {
    { "code", WTG_ACTION },
    { "boolexpr", WTG_CONDITION },
    { "boolcall", WTG_CONDITION },
    { "eventcall", WTG_EVENT },
};

/* A starter substitutes only its authored inputs. Empty fields take the same defaults as a manual insertion.
 * The income example pays even at a melee map's starting 500 gold, so the first tick is visible. */
static struct {
    cstring_t key, inputs;
    int32_t argc;
} const ed_examples[][3] = {
    [TB_WELCOME - TB_WELCOME] = {
        [WTG_EVENT] = { WTG_INIT_EVENT, NULL, 0 },
        [WTG_ACTION] = { "DisplayTextToForce", NULL, 2 },
    },
    [TB_DELAY - TB_WELCOME] = {
        [WTG_EVENT] = { "TriggerRegisterTimerEventSingle", NULL, 1 },
        [WTG_ACTION] = { "DisplayTextToForce", NULL, 2 },
    },
    [TB_GOLD - TB_WELCOME] = {
        [WTG_EVENT] = { "TriggerRegisterTimerEventPeriodic", "10", 1 },
        [WTG_CONDITION] = { "OperatorCompareInteger", "GetPlayerState,OperatorLess,900", 3 },
        [WTG_ACTION] = { "AdjustPlayerStateBJ", "100", 3 },
    },
};

wtgKind_t Ed_BlockKind(cstring_t type) {
    FOR_LOOP(i, sizeof(ed_block_kinds) / sizeof(*ed_block_kinds))
        if (!strcmp(type, ed_block_kinds[i].type)) return ed_block_kinds[i].kind;
    return WTG_CALL;
}

wtgParam_t *Ed_BlockParam(edBlockSlot_t slot) {
    wtgParam_t *p = &slot.func->params[slot.idx];
    FOR_LOOP(i, slot.index) p = p->index;
    return p;
}

/* SetVariable declares a Null placeholder whose actual type depends on the selected global. */
void Ed_BlockType(edBlockSlot_t slot, char *out) {
    wtgFunc_t const *f = slot.func;
    cstring_t const line = Stb_IniCacheFind(&edt.data, W3_TriggerSection(f->kind), f->name);
    uint32_t const at = (f->kind == WTG_CALL ? 3 : 1) + slot.idx;
    if (slot.index) return (void)snprintf(out, ED_MAX_STRING, "integer");
    if (!W3_DataField(line, at, out, ED_MAX_STRING)) out[0] = '\0';
    if (slot.idx != 1 || strcmp(f->name, "SetVariable") || !f->params[0].value) return;
    FOR_EACH_ARRAY(wtgVar_t, v, edt.t.vars) if (!strcmp(v->name, f->params[0].value))
        return (void)snprintf(out, ED_MAX_STRING, "%s", v->type);
}

bool Ed_BlockCanType(cstring_t type) {
    char base[ED_MAX_STRING];
    W3_JassType(&edt.data, type, base, sizeof(base));
    return !strcmp(type, "integer") || !strcmp(type, "real") || !strcmp(type, "StringExt") || !strcmp(base, "string");
}

/* JASS numeric inputs are decimals, not arbitrary source text or C's infinities, hex or exponents. */
bool Ed_BlockValid(cstring_t type, cstring_t value) {
    bool const whole = !strcmp(type, "integer");
    if (!whole && strcmp(type, "real")) return Ed_BlockCanType(type) && !strpbrk(value, "\r\n");
    cstring_t p = value + (*value == '-');
    size_t const n = strspn(p, "0123456789");
    if (!n) return false;
    p += n;
    if (!whole && *p == '.') p++, p += strspn(p, "0123456789");
    if (*p) return false;
    errno = 0;
    if (!whole) return isfinite(strtof(value, NULL)) && !errno;
    long const v = strtol(value, NULL, 10);
    return !errno && v >= INT32_MIN && v <= INT32_MAX;
}

static bool Ed_BlockBuild(wtgFunc_t *f, cstring_t inputs, uint32_t depth);

/* Allocate the replacement separately so a failed allocation never destroys an existing expression. */
static bool Ed_BlockMake(wtgParam_t *p, edBlockValue_t v, uint32_t depth) {
    *p = (wtgParam_t){ .type = v.type, .value = strdup(v.key) };
    if (!p->value) return false;
    if (v.type == WTG_FUNCTION) {
        p->call = calloc(1, sizeof(*p->call)), p->hascall = 1;
        if (!p->call) return false;
        p->call->kind = v.kind, p->call->name = strdup(v.key);
        return p->call->name && Ed_BlockBuild(p->call, NULL, depth + 1);
    }
    if (!v.array) return true;
    p->index = calloc(1, sizeof(*p->index)), p->array = 1;
    return p->index && Ed_BlockMake(p->index, (edBlockValue_t){ WTG_STRING, "0" }, depth);
}

/* A named default can be a preset or another function, for example GetRectCenter(GetPlayableMapRect()). */
static edBlockValue_t Ed_BlockDefault(cstring_t type, char *key) {
    wtgKind_t const kind = Ed_BlockKind(type);
    cstring_t const preset = Stb_IniCacheFind(&edt.data, "TriggerParams", key);
    cstring_t const call = Stb_IniCacheFind(&edt.data, W3_TriggerSection(kind), key);
    uint32_t const ver = edt.t.version >= WTG_TFT;
    if (!*key || !strcmp(key, "_")) return (edBlockValue_t){ WTG_UNSET, "" };
    if (preset && (uint32_t)atoi(preset) <= ver) return (edBlockValue_t){ WTG_PRESET, key };
    if (call && (uint32_t)atoi(call) <= ver) return (edBlockValue_t){ WTG_FUNCTION, key, kind };
    size_t const n = strlen(key);
    if (n >= 2 && *key == '"' && key[n - 1] == '"') key[n - 1] = '\0', key++;
    char base[ED_MAX_STRING];
    W3_JassType(&edt.data, type, base, sizeof(base));
    if (Ed_BlockValid(type, key) || (strcmp(type, "integer") && !strcmp(base, "integer") && strlen(key) == 4) ||
        (!strcmp(type, "boolean") && (!strcmp(key, "true") || !strcmp(key, "false"))))
        return (edBlockValue_t){ WTG_STRING, key };
    fprintf(stderr, "editor: unresolved trigger default %s for %s\n", key, type);
    return (edBlockValue_t){ WTG_UNSET, "" };
}

/* WTG stores no argument count, so even an unfinished block needs every slot in the data's signature. */
static bool Ed_BlockBuild(wtgFunc_t *f, cstring_t inputs, uint32_t depth) {
    cstring_t const key = f->name;
    cstring_t const sec = W3_TriggerSection(f->kind);
    int32_t const n = W3_TriggerArgc(&edt.data, f->kind, key);
    char name[ED_MAX_STRING];
    if (n < 0 || depth > ED_BLOCK_DEPTH || (uint32_t)atoi(Stb_IniCacheFind(&edt.data, sec, key)) > (edt.t.version >= WTG_TFT))
        return fprintf(stderr, "editor: unavailable or recursive block %s in [%s]\n", key, sec), false;
    f->enabled = 1;
    if (n && !(f->params = calloc(n, sizeof(*f->params)))) return false;
    ARRAY_COUNT(f->params) = (uint32_t)n;
    snprintf(name, sizeof(name), "_%s_Defaults", key);
    cstring_t const defs = Stb_IniCacheFind(&edt.data, sec, name);
    FOR_LOOP(i, ARRAY_COUNT(f->params)) {
        char type[ED_MAX_STRING], def[ED_MAX_STRING] = "";
        Ed_BlockType((edBlockSlot_t){ f, i }, type);
        if (!W3_DataField(inputs, i, def, sizeof(def))) W3_DataField(defs, i, def, sizeof(def));
        if (!Ed_BlockMake(&f->params[i], Ed_BlockDefault(type, def), depth)) return false;
    }
    return true;
}

/* Keep the right-hand expression only when its type still fits the new target. */
bool Ed_BlockSet(edBlockSlot_t slot, edBlockValue_t value) {
    wtgParam_t *p = Ed_BlockParam(slot), next, empty = { 0 };
    wtgFunc_t *f = slot.func;
    if (value.type == p->type && !strcmp(value.key, p->value) && value.array == !!p->array) return true;
    if (!Ed_BlockMake(&next, value, 0)) goto fail;
    if (!slot.idx && !slot.index && !strcmp(f->name, "SetVariable") && ARRAY_COUNT(f->params) == 2) {
        char was[ED_MAX_STRING], now[ED_MAX_STRING];
        edBlockSlot_t const rhs = { f, 1 };
        wtgParam_t const old = *p;
        Ed_BlockType(rhs, was);
        *p = next, Ed_BlockType(rhs, now), *p = old;
        if (strcmp(was, now)) {
            if (!Ed_BlockMake(&empty, (edBlockValue_t){ WTG_UNSET, "" }, 0)) goto fail;
            W3_FreeTrigParam(&f->params[1]), f->params[1] = empty;
        }
    }
    W3_FreeTrigParam(p), *p = next;
    return Ed_TrigCommit(TS_UNDO_MODIFY_TRIGGER, false);
fail:
    W3_FreeTrigParam(&next);
    return Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "could not build trigger value %s", value.key), false;
}

/* Insert after the last sibling, keeping the three lists of an If in file order. */
bool Ed_BlockAdd(edBlockList_t list, cstring_t key) {
    wtgFunc_t f = { .kind = list.kind, .group = list.group, .name = strdup(key) };
    uint32_t at = *list.count;
    if (!f.name || !Ed_BlockBuild(&f, NULL, 0)) goto fail;
    wtgFunc_t *items = realloc(*list.items, (*list.count + 1) * sizeof(*items));
    if (!items) goto fail;
    while (at && items[at - 1].group > list.group) at--;
    memmove(items + at + 1, items + at, (*list.count - at) * sizeof(*items));
    *list.items = items, items[at] = f, (*list.count)++;
    if (!Ed_TrigCommit(TS_UNDO_MODIFY_TRIGGER, false)) return false;
    Ed_BlocksReveal(&items[at]);
    return true;
fail:
    W3_FreeTrigFunc(&f);
    return Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "could not build trigger block %s", key), false;
}

/* The map can override the catalog. Only offer recipes whose ingredients it supplies. */
bool Ed_BlockExample(edBlockText_t example) {
    if (example < TB_WELCOME || example > TB_GOLD) return false;
    uint32_t const row = example - TB_WELCOME;
    FOR_LOOP(k, 3) {
        cstring_t const key = ed_examples[row][k].key;
        if (key && W3_TriggerArgc(&edt.data, k, key) != ed_examples[row][k].argc) return false;
    }
    return example != TB_GOLD || (W3_TriggerArgc(&edt.data, WTG_CALL, "GetPlayerState") == 2 &&
                                 Stb_IniCacheFind(&edt.data, "TriggerParams", "OperatorLess"));
}

/* The entire example replaces an empty rule in one undo step. */
bool Ed_BlockStart(wtgTrigger_t *g, edBlockText_t example) {
    if (ARRAY_COUNT(g->funcs) || g->custom || g->comment || !Ed_BlockExample(example)) return false;
    uint32_t const row = example - TB_WELCOME;
    wtgFunc_t *fs = calloc(3, sizeof(*fs));
    uint32_t count = 0;
    if (!fs) return Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for a trigger example"), false;
    FOR_LOOP(k, 3) {
        cstring_t const key = ed_examples[row][k].key;
        if (!key) continue;
        wtgFunc_t *f = &fs[count++];
        f->kind = k, f->name = strdup(key);
        if (!f->name || !Ed_BlockBuild(f, ed_examples[row][k].inputs, 0)) goto fail;
        if (k == WTG_ACTION && example != TB_GOLD) {
            W3_FreeTrigParam(&f->params[1]);
            if (!Ed_BlockMake(&f->params[1], (edBlockValue_t){ WTG_STRING, ed_block_text[TB_MESSAGE] }, 0)) goto fail;
        }
        FOR_EACH_ARRAY(wtgParam_t, p, f->params) if (p->type == WTG_UNSET) goto fail;
    }
    free(g->funcs), g->funcs = fs, ARRAY_COUNT(g->funcs) = count;
    return Ed_TrigCommit(TS_UNDO_MODIFY_TRIGGER, false);
fail:
    FOR_LOOP(i, count) W3_FreeTrigFunc(&fs[i]);
    free(fs);
    return Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "could not build the %s example", ed_block_text[example]), false;
}

void Ed_BlockRemove(edBlockList_t list, uint32_t at) {
    wtgFunc_t *f = *list.items + at;
    W3_FreeTrigFunc(f);
    memmove(f, f + 1, (--*list.count - at) * sizeof(*f));
    Ed_TrigCommit(TS_UNDO_MODIFY_TRIGGER, false);
}

/* Carry the entire subtree. Never exchange an action with a condition or another branch. */
void Ed_BlockMove(edBlockList_t list, uint32_t from, uint32_t to) {
    wtgFunc_t *fs = *list.items;
    if (from >= *list.count || to >= *list.count || from == to) return;
    if (fs[from].group != fs[to].group || fs[from].kind != fs[to].kind) return;
    wtgFunc_t const held = fs[from];
    if (from < to) memmove(fs + from, fs + from + 1, (to - from) * sizeof(*fs));
    else memmove(fs + to + 1, fs + to, (from - to) * sizeof(*fs));
    fs[to] = held;
    Ed_TrigCommit(TS_UNDO_MODIFY_TRIGGER, false);
}

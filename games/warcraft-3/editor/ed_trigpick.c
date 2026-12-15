/* The block view's picker. Borrow a socket or list only while the same document revision is selected. Build
 * choices once on open, like the function dialog. Cancel never changes the map. */
#include "ed_trigblocks.h"
#include "ed_trigfuncs.h"
#include "ed_trigtext.h"
#include "ed_names.h"
#include "ed_object.h"
#include "ed_unit.h"
#include "editor/edp.h"
#include "games/warcraft-3/common/w3_jassgen_local.h"

#define ED_BP_TEXT 384 // bytes; room for escaping a typed string in a generated JASS line
#define ED_BP_PAD 12.0f // pixels; inset between the modal border and its controls
#define ED_BP_QUICK 6 // shortcuts; two rows of three common blocks before the full catalog

/* Plain-language shortcuts identify existing catalog rows. Each must pass the normal version gate. */
static struct {
    cstring_t key;
    edBlockText_t text;
} const ed_shortcuts[] = {
    { WTG_INIT_EVENT, TB_MAP },
    { "TriggerRegisterTimerEventSingle", TB_AFTER },
    { "TriggerRegisterTimerEventPeriodic", TB_EVERY },
    { "TriggerRegisterEnterRectSimple", TB_ENTER },
    { "TriggerRegisterAnyUnitEventBJ", TB_UNIT },
    { "TriggerRegisterPlayerChatEvent", TB_CHAT },
    { "OperatorComparePlayer", TB_OWNER },
    { "OperatorCompareUnitCode", TB_KIND },
    { "OperatorCompareInteger", TB_COMPARE },
    { "DisplayTextToForce", TB_SEND },
    { "TriggerSleepAction", TB_WAIT },
    { "AdjustPlayerStateBJ", TB_GIVE },
    { "CreateNUnitsAtLoc", TB_CREATE },
    { "IfThenElseMultiple", TB_IF },
    { "ForLoopAMultiple", TB_LOOP },
};

/* A picker's private copy, including generated globals and the names of map objects. */
typedef struct {
    edBlockValue_t v;
    char name[ED_MAX_STRING], detail[ED_MAX_STRING], key[ED_MAX_STRING];
} edBlockChoice_t;

/* A modal borrows either a list for insertion or a slot for replacement. */
static struct {
    edBlockList_t list;
    edBlockSlot_t slot;
    int32_t sel, cur;
    uint32_t gen, edits, cap;
    ARRAY(edBlockChoice_t, choices);
    edTrigPickRow_t *rows;
    char title[ED_MAX_STRING], type[ED_MAX_STRING], value[ED_BP_TEXT];
    edBlockText_t quick[ED_BP_QUICK];
    uint32_t rows_at[ED_BP_QUICK], shortcuts;
    bool opening, literal, focus, can_type;
} bp;

void Ed_BlockDismiss(void) {
    free(bp.choices), free(bp.rows);
    memset(&bp, 0, sizeof(bp));
}

/* Store keys by value until the array stops growing. A truncated key must never be selectable. */
static void Ed_BpChoice(edBlockValue_t v, cstring_t name, cstring_t detail) {
    if (strlen(v.key) >= ED_MAX_STRING)
        return (void)fprintf(stderr, "editor: trigger value is too long for the block picker: %s\n", v.key);
    if (ARRAY_COUNT(bp.choices) == bp.cap) {
        uint32_t const cap = bp.cap ? 2 * bp.cap : 32;
        edBlockChoice_t *more = realloc(bp.choices, cap * sizeof(*more));
        if (!more) return Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for %u trigger choices", cap);
        bp.choices = more, bp.cap = cap;
    }
    edBlockChoice_t *c = &bp.choices[ARRAY_COUNT(bp.choices)++];
    c->v = v, c->v.key = NULL;
    snprintf(c->key, sizeof(c->key), "%s", v.key);
    snprintf(c->name, sizeof(c->name), "%s", *name ? name : v.key);
    snprintf(c->detail, sizeof(c->detail), "%s", detail);
}

/* StringExt is an editable text field that accepts ordinary string functions and globals. Object types such as
 * unitcode are kept distinct from integers, even though the script represents both with the same base type. */
static bool Ed_BpMatch(cstring_t type) {
    return !strcmp(type, bp.type) || (!strcmp(bp.type, "StringExt") && !strcmp(type, "string"));
}

/* A parameter call has no sublists in WTG. Never offer an If or loop with unrepresentable branches there. */
static void Ed_BpFunctions(wtgKind_t kind) {
    uint32_t n;
    edTrigPickRow_t const *rows = Ed_TrigCatalog(kind, &n);
    FOR_LOOP(i, n) {
        cstring_t const key = rows[i].key;
        if (!strcmp(key, "WaitForCondition") || !strcmp(key, "CustomScriptCode")) continue;
        if (kind == WTG_CALL) {
            char ret[ED_MAX_STRING], events[8];
            cstring_t const line = Stb_IniCacheFind(&edt.data, W3_TriggerSection(kind), key);
            if (!W3_DataField(line, 2, ret, sizeof(ret)) || !Ed_BpMatch(ret)) continue;
            if (bp.slot.event && (!W3_DataField(line, 1, events, sizeof(events)) || !atoi(events))) continue;
        } else if (bp.slot.func) {
            int32_t const args = W3_TriggerArgc(&edt.data, kind, key);
            wtgFunc_t const f = { .kind = kind, .name = (char *)key, .params_count = (uint32_t)args };
            if (W3_JassGuiGroups(&f) || !strcmp(key, WTG_INIT_EVENT)) continue;
        }
        Ed_BpChoice((edBlockValue_t){ WTG_FUNCTION, key, kind }, rows[i].name, rows[i].words);
    }
}

/* The same edition gate as the function list applies to preset rows. */
static void Ed_BpPresets(void) {
    stbIniPair_t *pairs = NULL;
    uint32_t const n = Stb_IniCacheKeys(&edt.data, "TriggerParams", &pairs);
    FOR_LOOP(i, n) {
        char type[ED_MAX_STRING], name[ED_MAX_STRING];
        cstring_t const line = pairs[i].value;
        if ((uint32_t)atoi(line) > (edt.t.version >= WTG_TFT)) continue;
        if (!W3_DataField(line, 1, type, sizeof(type)) || !Ed_BpMatch(type)) continue;
        wtgParam_t const p = { .type = WTG_PRESET, .value = (char *)pairs[i].key };
        Ed_TrigParamText(&p, name, sizeof(name));
        Ed_BpChoice((edBlockValue_t){ WTG_PRESET, p.value }, name, "");
    }
    free(pairs);
    if (!strcmp(bp.type, "boolean")) {
        char name[ED_MAX_STRING];
        Ed_Resolve(Ed_Strings(), "WESTRING_TRUE", name);
        Ed_BpChoice((edBlockValue_t){ WTG_STRING, "true" }, name, "");
        Ed_Resolve(Ed_Strings(), "WESTRING_FALSE", name);
        Ed_BpChoice((edBlockValue_t){ WTG_STRING, "false" }, name, "");
    }
}

/* The active palette already knows the edition, localized names and custom objects. Placed units use the
 * editor id stored on the placement, not its index in the current selection or the unit palette. */
static void Ed_BpObjects(void) {
    bool const item = !strcmp(bp.type, "itemcode");
    if (item || !strcmp(bp.type, "unitcode")) {
        FOR_EACH_ARRAY(uint32_t, at, edu.listed) {
            edUnitObj_t const *o = &edu.objects[*at];
            if (o->kind == W3_UK_START || (o->kind == W3_UK_ITEM) != item) continue;
            char key[5] = "";
            memcpy(key, &o->b.value, 4);
            Ed_BpChoice((edBlockValue_t){ WTG_STRING, key }, o->b.text, key);
        }
    } else if (!strcmp(bp.type, "unit")) {
        edList_t const *list = Ed_List(LAYER_UNITS);
        FOR_LOOP(i, list ? ARRAY_COUNT(list->recs) : 0) {
            dooUnit_t const *u = (dooUnit_t const *)list->recs + i;
            edUnitObj_t const *o = Ed_UnitObjOf(u->id);
            if (!o || o->kind >= W3_UK_ITEM) continue;
            char key[ED_MAX_STRING], num[24];
            snprintf(key, sizeof(key), "gg_unit_%.4s_%04u", (char const *)&u->id, u->editorId);
            snprintf(num, sizeof(num), "#%04u", u->editorId);
            Ed_BpChoice((edBlockValue_t){ WTG_VARIABLE, key }, o->b.text, num);
        }
    }
}

/* Variable targets are lvalues. The value on the right of SetVariable gets choices only after a target is set. */
static void Ed_BpValues(void) {
    bool const any = !strcmp(bp.type, "AnyGlobal"), integer = !strcmp(bp.type, "integervar");
    FOR_EACH_ARRAY(wtgVar_t, v, edt.t.vars) {
        if (!any && !Ed_BpMatch(v->type) && !(integer && !strcmp(v->type, "integer"))) continue;
        char type[ED_MAX_STRING];
        Ed_BpChoice((edBlockValue_t){ .type = WTG_VARIABLE, .key = v->name, .array = v->array }, v->name, Ed_TrigTypeName(v->type, type));
    }
    if (any || integer) return;
    for (uint32_t i = 0;; i++) {
        char key[ED_MAX_STRING];
        cstring_t const name = Ed_TrigNamedValue(bp.type, i, key);
        if (!name) break;
        if (*name) Ed_BpChoice((edBlockValue_t){ WTG_VARIABLE, key }, name, "");
    }
    Ed_BpPresets(), Ed_BpObjects(), Ed_BpFunctions(Ed_BlockKind(bp.type));
}

/* Freeze the row storage while the search widget holds pointers into it. */
static void Ed_BpOpen(wtgParam_t const *p) {
    bp.sel = edt.sel, bp.gen = edt.gen, bp.edits = edt.edits, bp.cur = -1;
    bp.rows = calloc(MAX(1u, ARRAY_COUNT(bp.choices)), sizeof(*bp.rows));
    if (!bp.rows) return Ed_BlockDismiss(), Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for block picker");
    FOR_LOOP(i, ARRAY_COUNT(bp.choices)) {
        edBlockChoice_t *c = &bp.choices[i];
        c->v.key = c->key;
        bp.rows[i] = (edTrigPickRow_t){ c->name, c->detail, c->key };
        if (p && p->type == c->v.type && !strcmp(p->value, c->key)) bp.cur = (int32_t)i;
    }
    Ed_TrigPickOpen(bp.cur);
    bp.opening = true, ed.dialog = DLG_TRIGGER;
}

void Ed_BlockPick(edBlockList_t list) {
    Ed_BlockDismiss(), bp.list = list;
    snprintf(bp.title, sizeof(bp.title), "%s", edt.text[TS_EVENTS + list.kind]);
    Ed_BpFunctions(list.kind);
    FOR_LOOP(i, sizeof(ed_shortcuts) / sizeof(*ed_shortcuts)) {
        FOR_LOOP(j, ARRAY_COUNT(bp.choices)) {
            if (strcmp(bp.choices[j].key, ed_shortcuts[i].key)) continue;
            if (bp.shortcuts == ED_BP_QUICK) break;
            bp.quick[bp.shortcuts] = ed_shortcuts[i].text, bp.rows_at[bp.shortcuts++] = j;
            break;
        }
    }
    Ed_BpOpen(NULL);
}

void Ed_BlockEdit(edBlockSlot_t slot, cstring_t hint) {
    wtgParam_t const *p = Ed_BlockParam(slot);
    Ed_BlockDismiss(), bp.slot = slot;
    Ed_BlockType(slot, bp.type);
    if (*hint) snprintf(bp.title, sizeof(bp.title), "%s", hint);
    else Ed_TrigTypeName(bp.type, bp.title);
    bp.can_type = Ed_BlockCanType(bp.type);
    bp.literal = bp.focus = bp.can_type && (p->type == WTG_STRING || p->type == WTG_UNSET);
    if (bp.literal && p->type == WTG_STRING && strlen(p->value) >= sizeof(bp.value))
        return Ed_BlockDismiss(), Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "trigger text exceeds %zu bytes", sizeof(bp.value) - 1);
    if (bp.literal && p->type == WTG_STRING) snprintf(bp.value, sizeof(bp.value), "%s", p->value);
    Ed_BpValues(), Ed_BpOpen(p);
}

/* Numeric limits in TriggerData are pairs per parameter, with _ denoting an open end. */
static bool Ed_BpInRange(void) {
    if (bp.slot.index || (strcmp(bp.type, "integer") && strcmp(bp.type, "real"))) return true;
    wtgFunc_t const *f = bp.slot.func;
    char key[ED_MAX_STRING], bound[32];
    snprintf(key, sizeof(key), "_%s_Limits", f->name);
    cstring_t const limits = Stb_IniCacheFind(&edt.data, W3_TriggerSection(f->kind), key);
    double const value = strtod(bp.value, NULL);
    FOR_LOOP(i, 2) {
        if (!W3_DataField(limits, 2 * bp.slot.idx + i, bound, sizeof(bound)) || !strcmp(bound, "_")) continue;
        double const limit = strtod(bound, NULL);
        if (i ? value > limit : value < limit) return false;
    }
    return true;
}

/* Choose between an ordinary number or message and a calculated value without exposing script types. */
static bool Ed_BpLiteral(float w, float y) {
    struct nk_context *nk = ed.nk;
    Ed_Put(ED_BP_PAD, y, w, EDP_ROW_H);
    /* Wait for the opening press to finish. Otherwise Nuklear immediately drops the new field's focus. */
    struct nk_mouse_button const *left = &nk->input.mouse.buttons[NK_BUTTON_LEFT];
    if (bp.focus && !(left->clicked && left->down)) {
        nk_edit_focus(nk, NK_EDIT_FIELD), bp.focus = false;
        nk->current->edit.sel_start = 0;
        nk->current->edit.sel_end = nk->current->edit.cursor = nk_utf_len(bp.value, (int)strlen(bp.value));
    }
    nk_edit_string_zero_terminated(nk, NK_EDIT_FIELD, bp.value, sizeof(bp.value), NULL);
    bool const valid = Ed_BlockValid(bp.type, bp.value);
    if (valid && Ed_BpInRange()) return true;
    Ed_Put(ED_BP_PAD, y + EDP_ROW_H, w, EDP_ROW_H);
    nk_label_colored(nk, ed_block_text[valid ? TB_LIMIT : TB_NUMBER], NK_TEXT_LEFT, Edp_Theme()->warning);
    return false;
}

/* Keep direct input and choosing a computed value separate. Neither an empty search nor invalid input can
 * accidentally commit the previously selected row. */
static bool Ed_BpBody(float w, float h, bool *quick) {
    struct nk_context *nk = ed.nk;
    float const pad = ED_BP_PAD, inner = w - 2 * pad;
    float y = pad;
    if (bp.can_type && ARRAY_COUNT(bp.choices)) {
        Ed_Put(pad, y, inner / 2, EDP_ROW_H);
        if (Edp_ButtonPill(nk, ed_block_text[TB_VALUE], bp.literal) && !bp.literal)
            return bp.literal = bp.focus = true, false;
        Ed_Put(pad + inner / 2, y, inner / 2, EDP_ROW_H);
        if (Edp_ButtonPill(nk, ed_block_text[TB_OPTIONS], !bp.literal) && bp.literal)
            return bp.literal = false, Ed_TrigPickOpen(bp.cur), false;
        y += EDP_ROW_H + pad;
    }
    if (bp.literal) return Ed_BpLiteral(inner, y);
    if (bp.shortcuts) {
        float const cell = inner / MIN(3u, bp.shortcuts);
        FOR_LOOP(i, bp.shortcuts) {
            Ed_Put(pad + (i % 3) * cell, y + (i / 3) * (EDP_ROW_H + 4), cell - 4, EDP_ROW_H);
            if (nk_button_label(nk, ed_block_text[bp.quick[i]]))
                return bp.cur = (int32_t)bp.rows_at[i], *quick = true, true;
        }
        y += ((bp.shortcuts + 2) / 3) * (EDP_ROW_H + 4) + 6;
    }
    struct nk_rect const r = nk_rect(pad, y, inner, h - y - 54);
    int32_t const got = Ed_TrigPickDraw(bp.rows, ARRAY_COUNT(bp.choices), bp.cur, r);
    if (got >= 0) bp.cur = got;
    if (Ed_TrigPickMatches() && bp.cur >= 0) return true;
    Ed_Put(pad, h - 54, inner, EDP_ROW_H);
    edBlockText_t const why = !strcmp(bp.type, "Null") ? TB_FIRST : !strcmp(bp.type, "AnyGlobal") ? TB_VARIABLE : TB_NONE;
    if (!Ed_TrigPickMatches()) nk_label_colored(nk, ed_block_text[why], NK_TEXT_LEFT, Edp_Theme()->warning);
    else nk_label_colored(nk, ed_block_text[bp.slot.func ? TB_OPTIONS : TB_PICK], NK_TEXT_LEFT, Edp_Theme()->text_muted);
    return false;
}

bool Ed_BlockDialog(void) {
    if (!bp.rows) return false;
    if (bp.gen != edt.gen || bp.edits != edt.edits || bp.sel != edt.sel)
        return Ed_BlockDismiss(), ed.dialog = DLG_NONE, true;
    /* The editor draws dialogs after the map in the same frame. Let the slot consume the opening click,
     * otherwise the popup selects whichever player, unit or shortcut appears under the pointer. */
    if (bp.opening) return bp.opening = false, true;
    float const w = MIN(bp.literal ? 440.0f : 610.0f, ed.window.width - 30.0f);
    float const h = MIN(bp.literal ? 128.0f : 400.0f, ed.window.height - 60.0f);
    bool const shown = Ed_DialogBegin(bp.literal ? "trig_value" : "trig_block", bp.title, w, h);
    if (shown) {
        bool quick = false;
        bool const ready = Ed_BpBody(w, h, &quick);
        edString_t const buttons[] = { S_OK, S_CANCEL };
        int hit = -1;
        if (quick) hit = 0;
        else if (ready) hit = Ed_Buttons(w, h, buttons, 2);
        /* Return normally presses the first button. Keep invalid text editable when only Cancel is shown. */
        else if (Ed_Buttons(w, h, buttons + 1, 1) == 0 && !nk_input_is_key_pressed(&ed.nk->input, NK_KEY_ENTER)) hit = 1;
        if (hit >= 0) {
            if (hit == 0) {
                edBlockValue_t const v = bp.literal ? (edBlockValue_t){ WTG_STRING, bp.value } : bp.choices[bp.cur].v;
                if (bp.slot.func) Ed_BlockSet(bp.slot, v);
                else Ed_BlockAdd(bp.list, v.key);
            }
            Ed_BlockDismiss();
            if (ed.dialog == DLG_TRIGGER) ed.dialog = DLG_NONE;
        }
    }
    Ed_DialogEnd(shown);
    return true;
}

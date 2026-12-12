/*
 * w3_jassgen_trig.c - what World Editor 1.29.2 writes into war3map.j from war3map.wtg and war3map.wct (w3_jassgen.h,
 * docs/editor/triggers.md, docs/editor/trigger-functions.md): the variables' globals and InitGlobals, the Custom
 * Script Code section, each trigger (custom-text triggers verbatim, GUI triggers with events, conditions, actions,
 * parameters, calls, presets, variables, and structured control-flow blocks), InitCustomTriggers and
 * RunInitializationTriggers.
 */
#include "games/warcraft-3/common/w3_jassgen_local.h"

#define JT_TYPE_BASE 4   // field of a [TriggerTypes] line: the script type a variable of the type is declared as
#define JT_PARAM_CODE 2  // field of a [TriggerParams] line: a preset's script text
#define JT_ROC_ARRAY 1   // elements; a version 4 war3map.wtg holds no array size and World Editor initialises [0..1]
#define JT_EXPR 2048     // bytes; buffer for one formatted JASS expression or argument list

static cstring_t const jt_line = "//===========================================================================";

/* A trigger World Editor writes into the script: comments and disabled triggers are left out of it. */
static bool JT_Written(wtgTrigger_t const *g) { return !g->comment && g->enabled; }

/* The script type of a variable type: its base type where UI\TriggerData.txt gives one (unitcode is an integer). */
static void JT_Type(stbIniCache_t const *data, cstring_t type, char *out, size_t size) {
    if (!type || !*type) {
        if (size) out[0] = '\0';
        return;
    }
    if (!W3_DataField(Stb_IniCacheFind(data, "TriggerTypes", type), JT_TYPE_BASE, out, size)) snprintf(out, size, "%s", type);
}

/* Parameter idx's declared type in UI\TriggerData.txt for function name of kind. */
static void JT_ArgType(stbIniCache_t const *data, uint32_t kind, cstring_t name, uint32_t idx, char *out, size_t size) {
    cstring_t const sec = W3_TriggerSection((wtgKind_t)kind);
    cstring_t const line = data && sec ? Stb_IniCacheFind(data, sec, name) : NULL;
    uint32_t const field = (kind == WTG_CALL ? 3u : 1u) + idx;
    if (!W3_DataField(line, field, out, size)) out[0] = '\0';
}

/* Look up a user variable's declared type in war3map.wtg (for typing SetVariable's RHS value). */
static cstring_t JT_VarType(w3Triggers_t const *t, cstring_t name) {
    if (!t || !name) return "";
    FOR_EACH_ARRAY(wtgVar_t, v, t->vars) if (v->name && !strcmp(v->name, name)) return v->type ? v->type : "";
    return "";
}

/* What a variable is set to in InitGlobals: its initial value in script form, else its type's default; false for a
 * type without one (a handle stays null). */
static bool JT_Value(stbIniCache_t const *data, wtgVar_t const *v, char *out, size_t size) {
    char base[W3_JASS_NAME], text[W3_JASS_LINE - 2]; /* the two quotes around it fit a line with it */
    JT_Type(data, v->type, base, sizeof(base));
    bool const str = !strcmp(base, "string"), code = !strcmp(base, "integer") && strcmp(v->type, "integer");
    if (!v->init || !v->value) {
        if (str) return snprintf(out, size, "\"\""), true;
        return W3_DataField(Stb_IniCacheFind(data, "TriggerTypeDefaults", v->type), 0, out, size);
    }
    if (str) return W3_Quote(v->value, text, sizeof(text)), snprintf(out, size, "\"%s\"", text), true;
    if (code) return snprintf(out, size, "'%s'", v->value), true;
    /* a preset's script text, its strings between backquotes in the data; any other value is script text already */
    if (!W3_DataField(Stb_IniCacheFind(data, "TriggerParams", v->value), JT_PARAM_CODE, out, size)) snprintf(out, size, "%s", v->value);
    for (char *p = out; *p; p++) if (*p == '`') *p = '"';
    return true;
}

/* The variables' lines of the globals block: a default where the type has one, null for a handle, nothing for a
 * string or an array. */
static void JT_Vars(w3JassWhole_t const *w, cstring_t eol, w3Text_t *t) {
    char type[W3_JASS_NAME], name[W3_JASS_NAME + 4], def[W3_JASS_NAME + 8]; /* with "udg_", with " array" */
    if (!ARRAY_COUNT(w->triggers->vars)) return;
    W3_Line(t, eol, 1, "// User-defined");
    FOR_EACH_ARRAY(wtgVar_t, v, w->triggers->vars) {
        JT_Type(w->trigdata, v->type, type, sizeof(type)), snprintf(name, sizeof(name), "udg_%s", v->name);
        if (v->array) {
            snprintf(def, sizeof(def), "%s array", type), W3_Line(t, eol, 1, "%-23s %s", def, name);
            continue;
        }
        /* a value type starts as its script type's default; a handle as null, also one InitGlobals creates */
        bool const has = W3_DataField(Stb_IniCacheFind(w->trigdata, "TriggerTypeDefaults", type), 0, def, sizeof(def)) && !strchr(def, '(');
        if (!strcmp(type, "string")) W3_Line(t, eol, 1, "%-23s %s", type, name);
        else W3_Line(t, eol, 1, "%-23s %-26s = %s", type, name, has ? def : "null");
    }
    W3_Line(t, eol, 0, "");
}

/* InitGlobals: each variable with a value set, an array's elements in a loop to its size. */
static void JT_InitGlobals(w3JassWhole_t const *w, cstring_t eol, w3Text_t *t) {
    char value[W3_JASS_LINE];
    W3_Line(t, eol, 0, "function InitGlobals takes nothing returns nothing");
    bool loops = false;
    /* the loops' counter, declared when a variable is an array, also when no array is set */
    FOR_EACH_ARRAY(wtgVar_t, v, w->triggers->vars) loops |= v->array != 0;
    if (loops) W3_Line(t, eol, 1, "local integer i = 0");
    FOR_EACH_ARRAY(wtgVar_t, v, w->triggers->vars) {
        if (!JT_Value(w->trigdata, v, value, sizeof(value))) continue;
        if (!v->array) {
            W3_Line(t, eol, 1, "set udg_%s = %s", v->name, value);
            continue;
        }
        W3_Line(t, eol, 1, "set i = 0");
        W3_Line(t, eol, 1, "loop");
        W3_Line(t, eol, 2, "exitwhen (i > %u)", w->triggers->version >= WTG_TFT ? v->size : JT_ROC_ARRAY);
        W3_Line(t, eol, 2, "set udg_%s[i] = %s", v->name, value);
        W3_Line(t, eol, 2, "set i = i + 1");
        W3_Line(t, eol, 1, "endloop");
        W3_Line(t, eol, 0, "");
    }
    W3_Line(t, eol, 0, "endfunction");
    W3_Line(t, eol, 0, "");
}

/* The Custom Script Code section: the map's own code as it stands, one line end after it. */
static void JT_Code(w3JassWhole_t const *w, cstring_t eol, w3Text_t *t) {
    w3Triggers_t const *g = w->triggers;
    uint32_t const len = g->code ? (uint32_t)strnlen((char const *)g->code, ARRAY_COUNT(g->code)) : 0;
    if (!len) return;
    W3_Header("Custom Script Code", eol, t);
    t->len -= (uint32_t)strlen(eol); /* no blank line stands between this header and the code */
    W3_Append(t, (char const *)g->code, len);
    W3_Line(t, eol, 0, "");
}

static void JT_FuncExpr(w3JassWhole_t const *w, wtgFunc_t const *f, char *out, size_t size);

/* Format one wtgParam_t as a JASS expression according to its kind and expected TriggerData type. */
static void JT_Param(w3JassWhole_t const *w, wtgParam_t const *p, cstring_t expected, char *out, size_t size) {
    if (!p) { snprintf(out, size, "null"); return; }
    if (p->hascall && p->call) return JT_FuncExpr(w, p->call, out, size);
    cstring_t const val = p->value ? p->value : "";
    if (p->type == WTG_PRESET) {
        if (!W3_DataField(Stb_IniCacheFind(w->trigdata, "TriggerParams", val), JT_PARAM_CODE, out, size))
            snprintf(out, size, "%s", val);
        for (char *c = out; *c; c++) if (*c == '`') *c = '"';
        return;
    }
    if (p->type == WTG_VARIABLE) {
        cstring_t const pre = !strncmp(val, "gg_", 3) ? "" : "udg_";
        if (p->array && p->index) {
            char idx[256];
            JT_Param(w, p->index, "integer", idx, sizeof(idx));
            snprintf(out, size, "%s%s[%s]", pre, val, idx);
        } else snprintf(out, size, "%s%s", pre, val);
        return;
    }
    char base[W3_JASS_NAME], quoted[W3_JASS_LINE - 2];
    JT_Type(w->trigdata, expected, base, sizeof(base));
    if (expected && !strcmp(expected, "scriptcode")) snprintf(out, size, "%s", val);
    else if (!strcmp(base, "string") || (expected && !strcmp(expected, "StringExt"))) {
        size_t const qcap = size > 2 ? MIN(sizeof(quoted), size - 2) : 1;
        W3_Quote(val, quoted, qcap);
        snprintf(out, size, "\"%.*s\"", (int)(qcap - 1), quoted);
    } else if (!strcmp(base, "integer") && expected && strcmp(expected, "integer") && strlen(val) == 4)
        snprintf(out, size, "'%s'", val);
    else snprintf(out, size, "%s", val);
}

/* Join enabled subfunctions of a given group with a boolean operator ("and" / "or") into out. */
static void JT_JoinConds(w3JassWhole_t const *w, wtgFunc_t const *f, uint32_t group, cstring_t op, char *out, size_t size) {
    size_t pos = 0;
    uint32_t n = 0;
    FOR_EACH_ARRAY(wtgFunc_t, s, f->subs) {
        char sub[JT_EXPR];
        if (!s->enabled || s->group != group) continue;
        JT_FuncExpr(w, s, sub, sizeof(sub));
        pos += (size_t)snprintf(out + pos, pos < size ? size - pos : 0, n ? " %s ( %s )" : "( %s )", n ? op : sub, sub);
        n++;
    }
    if (!n) snprintf(out, size, "%s", !strcmp(op, "or") ? "false" : "true");
}

/* Format a condition, call, or action call expression (without leading "call "). */
static void JT_FuncExpr(w3JassWhole_t const *w, wtgFunc_t const *f, char *out, size_t size) {
    if (!strcmp(f->name, "AndMultiple")) return JT_JoinConds(w, f, 0, "and", out, size);
    if (!strcmp(f->name, "OrMultiple")) return JT_JoinConds(w, f, 0, "or", out, size);
    bool const cmp = !strncmp(f->name, "OperatorCompare", 15) && ARRAY_COUNT(f->params) == 3;
    bool const arith = (!strcmp(f->name, "OperatorInt") || !strcmp(f->name, "OperatorReal") || !strcmp(f->name, "OperatorString")) &&
                       ARRAY_COUNT(f->params) == 3;
    if (cmp || arith) {
        char t0[W3_JASS_NAME], t2[W3_JASS_NAME], a[JT_EXPR / 2], op[64], b[JT_EXPR / 2];
        JT_ArgType(w->trigdata, f->kind, f->name, 0, t0, sizeof(t0));
        JT_ArgType(w->trigdata, f->kind, f->name, 2, t2, sizeof(t2));
        JT_Param(w, &f->params[0], t0, a, sizeof(a));
        JT_Param(w, &f->params[1], "", op, sizeof(op));
        JT_Param(w, &f->params[2], t2, b, sizeof(b));
        snprintf(out, size, arith ? "( %s %s %s )" : "%s %s %s", a, op, b);
        return;
    }
    cstring_t const sname = W3_TriggerScriptName(w->trigdata, f->name);
    if (!ARRAY_COUNT(f->params)) { snprintf(out, size, "%s(  )", sname); return; }
    size_t pos = (size_t)snprintf(out, size, "%s( ", sname);
    FOR_LOOP(i, ARRAY_COUNT(f->params)) {
        char pt[W3_JASS_NAME], arg[JT_EXPR / 2];
        JT_ArgType(w->trigdata, f->kind, f->name, i, pt, sizeof(pt));
        JT_Param(w, &f->params[i], pt, arg, sizeof(arg));
        pos += (size_t)snprintf(out + pos, pos < size ? size - pos : 0, i ? ", %s" : "%s", arg);
    }
    snprintf(out + pos, pos < size ? size - pos : 0, " )");
}

/* Emit one GUI action (and any structured subfunctions) at indent tabs. */
static void JT_EmitAction(w3JassWhole_t const *w, wtgFunc_t const *f, uint32_t indent, cstring_t eol, w3Text_t *t) {
    char expr[JT_EXPR];
    if (!f->enabled) return;
    if (!strcmp(f->name, "CommentString") && ARRAY_COUNT(f->params) >= 1)
        return (void)W3_Line(t, eol, indent, "// %s", f->params[0].value ? f->params[0].value : "");
    if (!strcmp(f->name, "CustomScriptCode") && ARRAY_COUNT(f->params) >= 1)
        return (void)W3_Line(t, eol, indent, "%s", f->params[0].value ? f->params[0].value : "");
    if (!strcmp(f->name, "SetVariable") && ARRAY_COUNT(f->params) >= 2) {
        char lhs[JT_EXPR / 2], rhs[JT_EXPR / 2];
        cstring_t const vt = JT_VarType(w->triggers, f->params[0].value);
        JT_Param(w, &f->params[0], vt, lhs, sizeof(lhs));
        JT_Param(w, &f->params[1], vt, rhs, sizeof(rhs));
        return (void)W3_Line(t, eol, indent, "set %s = %s", lhs, rhs);
    }
    if (!strcmp(f->name, "IfThenElseMultiple")) {
        JT_JoinConds(w, f, 0, "and", expr, sizeof(expr));
        W3_Line(t, eol, indent, "if ( %s ) then", expr);
        FOR_EACH_ARRAY(wtgFunc_t, s, f->subs) if (s->group == 1) JT_EmitAction(w, s, indent + 1, eol, t);
        W3_Line(t, eol, indent, "else");
        FOR_EACH_ARRAY(wtgFunc_t, s, f->subs) if (s->group == 2) JT_EmitAction(w, s, indent + 1, eol, t);
        return (void)W3_Line(t, eol, indent, "endif");
    }
    if ((!strcmp(f->name, "ForLoopAMultiple") || !strcmp(f->name, "ForLoopBMultiple")) && ARRAY_COUNT(f->params) >= 2) {
        cstring_t const idx = !strcmp(f->name, "ForLoopAMultiple") ? "bj_forLoopAIndex" : "bj_forLoopBIndex";
        char lo[256], hi[256];
        JT_Param(w, &f->params[0], "integer", lo, sizeof(lo)), JT_Param(w, &f->params[1], "integer", hi, sizeof(hi));
        W3_Line(t, eol, indent, "set %s = %s", idx, lo);
        W3_Line(t, eol, indent, "set %sEnd = %s", idx, hi);
        W3_Line(t, eol, indent, "loop");
        W3_Line(t, eol, indent + 1, "exitwhen %s > %sEnd", idx, idx);
        FOR_EACH_ARRAY(wtgFunc_t, s, f->subs) JT_EmitAction(w, s, indent + 1, eol, t);
        W3_Line(t, eol, indent + 1, "set %s = %s + 1", idx, idx);
        return (void)W3_Line(t, eol, indent, "endloop");
    }
    JT_FuncExpr(w, f, expr, sizeof(expr));
    W3_Line(t, eol, indent, "call %s", expr);
}

/* Emit one event registration inside InitTrig_<var> (skipping MapInitializationEvent, run by RunInitializationTriggers). */
static void JT_EmitEvent(w3JassWhole_t const *w, wtgFunc_t const *f, cstring_t var, cstring_t eol, w3Text_t *t) {
    char args[JT_EXPR];
    if (!f->enabled || !strcmp(f->name, WTG_INIT_EVENT)) return;
    cstring_t const sname = W3_TriggerScriptName(w->trigdata, f->name);
    size_t pos = (size_t)snprintf(args, sizeof(args), "gg_trg_%s", var);
    FOR_LOOP(i, ARRAY_COUNT(f->params)) {
        char pt[W3_JASS_NAME], arg[JT_EXPR / 2];
        JT_ArgType(w->trigdata, f->kind, f->name, i, pt, sizeof(pt));
        JT_Param(w, &f->params[i], pt, arg, sizeof(arg));
        pos += (size_t)snprintf(args + pos, pos < sizeof(args) ? sizeof(args) - pos : 0, ", %s", arg);
    }
    W3_Line(t, eol, 1, "call %s( %s )", sname, args);
}

void W3_JassTrigger(w3JassWhole_t const *w, wtgTrigger_t const *g, cstring_t eol, w3Text_t *t) {
    char var[W3_JASS_NAME], expr[JT_EXPR];
    if (!JT_Written(g)) return;
    W3_VarName("", g->name, var, sizeof(var));
    W3_Line(t, eol, 0, "%s", jt_line);
    W3_Line(t, eol, 0, "// Trigger: %s", g->name);
    if (g->desc && *g->desc) {
        W3_Line(t, eol, 0, "//");
        /* an empty line of the comment is left out ((8)AzerothGrandPrix's Place Functions) */
        for (cstring_t p = g->desc; *p; p += strcspn(p, "\r\n"), p += strspn(p, "\r\n"))
            if (strcspn(p, "\r\n")) W3_Line(t, eol, 0, "// %.*s", (int)strcspn(p, "\r\n"), p);
    }
    W3_Line(t, eol, 0, "%s", jt_line);
    if (g->custom) return W3_Append(t, (char const *)g->text, g->text ? (uint32_t)strnlen((char const *)g->text, ARRAY_COUNT(g->text)) : 0);
    bool has_conds = false;
    FOR_EACH_ARRAY(wtgFunc_t, f, g->funcs) has_conds |= f->kind == WTG_CONDITION && f->enabled != 0;
    if (has_conds) {
        W3_Line(t, eol, 0, "function Trig_%s_Conditions takes nothing returns boolean", var);
        FOR_EACH_ARRAY(wtgFunc_t, f, g->funcs) {
            if (f->kind != WTG_CONDITION || !f->enabled) continue;
            JT_FuncExpr(w, f, expr, sizeof(expr));
            W3_Line(t, eol, 1, "if ( not ( %s ) ) then", expr);
            W3_Line(t, eol, 2, "return false");
            W3_Line(t, eol, 1, "endif");
        }
        W3_Line(t, eol, 1, "return true");
        W3_Line(t, eol, 0, "endfunction");
        W3_Line(t, eol, 0, "");
    }
    W3_Line(t, eol, 0, "function Trig_%s_Actions takes nothing returns nothing", var);
    FOR_EACH_ARRAY(wtgFunc_t, f, g->funcs) if (f->kind == WTG_ACTION) JT_EmitAction(w, f, 1, eol, t);
    W3_Line(t, eol, 0, "endfunction");
    W3_Line(t, eol, 0, "");
    W3_Line(t, eol, 0, "%s", jt_line);
    W3_Line(t, eol, 0, "function InitTrig_%s takes nothing returns nothing", var);
    W3_Line(t, eol, 1, "set gg_trg_%s = CreateTrigger(  )", var);
    if (g->off) W3_Line(t, eol, 1, "call DisableTrigger( gg_trg_%s )", var);
    FOR_EACH_ARRAY(wtgFunc_t, f, g->funcs) if (f->kind == WTG_EVENT) JT_EmitEvent(w, f, var, eol, t);
    if (has_conds) W3_Line(t, eol, 1, "call TriggerAddCondition( gg_trg_%s, Condition( function Trig_%s_Conditions ) )", var, var);
    W3_Line(t, eol, 1, "call TriggerAddAction( gg_trg_%s, function Trig_%s_Actions )", var, var);
    W3_Line(t, eol, 0, "endfunction");
    W3_Line(t, eol, 0, "");
}

/* InitCustomTriggers, which creates every trigger, or RunInitializationTriggers, which runs those of the map
 * initialization event; that function only when one has it. */
static void JT_Calls(w3JassWhole_t const *w, bool run, cstring_t eol, w3Text_t *t) {
    char var[W3_JASS_NAME];
    bool any = !run;
    FOR_EACH_ARRAY(wtgTrigger_t, g, w->triggers->triggers) any |= JT_Written(g) && W3_TriggerRunsAtInit(g);
    if (!any) return;
    W3_Line(t, eol, 0, "%s", jt_line);
    W3_Line(t, eol, 0, "function %s takes nothing returns nothing", run ? "RunInitializationTriggers" : "InitCustomTriggers");
    FOR_EACH_ARRAY(wtgTrigger_t, g, w->triggers->triggers) {
        if (!JT_Written(g) || (run && !W3_TriggerRunsAtInit(g))) continue;
        W3_VarName("", g->name, var, sizeof(var));
        if (run) W3_Line(t, eol, 1, "call ConditionalTriggerExecute( gg_trg_%s )", var);
        else W3_Line(t, eol, 1, "call InitTrig_%s(  )", var);
    }
    W3_Line(t, eol, 0, "endfunction");
    W3_Line(t, eol, 0, "");
}

/* The triggers' own globals, which the generated globals follow, and whether main calls RunInitializationTriggers. */
static bool JT_Refs(w3JassWhole_t const *w, cstring_t eol, w3Text_t *t) {
    char var[W3_JASS_NAME];
    bool runinit = false;
    FOR_EACH_ARRAY(wtgTrigger_t, g, w->triggers->triggers) {
        if (!JT_Written(g)) continue;
        W3_VarName("gg_trg_", g->name, var, sizeof(var)), W3_Line(t, eol, 1, "%-23s %-26s = null", "trigger", var);
        runinit |= W3_TriggerRunsAtInit(g);
    }
    return runinit;
}

bool W3_JassTrigPart(w3JassWhole_t const *w, w3JassTrig_t part, cstring_t eol, w3Text_t *t) {
    switch (part) {
    case JT_VARS: return JT_Vars(w, eol, t), true;
    case JT_INITGLOBALS: return JT_InitGlobals(w, eol, t), true;
    case JT_CODE: return JT_Code(w, eol, t), true;
    case JT_INIT: return JT_Calls(w, false, eol, t), true;
    case JT_RUNINIT: return JT_Calls(w, true, eol, t), true;
    case JT_REFS: return JT_Refs(w, eol, t);
    default: return false;
    }
}

static bool JT_FuncFits(wtgFunc_t const *f, stbIniCache_t const *data, cstring_t trig, char *why, size_t size);

static bool JT_ParamFits(wtgParam_t const *p, stbIniCache_t const *data, cstring_t trig, cstring_t fn, char *why, size_t size) {
    if (p->type == WTG_UNSET) return snprintf(why, size, "trigger %s's %s has an unset parameter", trig, fn), false;
    if (p->hascall) return p->call ? JT_FuncFits(p->call, data, trig, why, size)
                                   : (snprintf(why, size, "trigger %s's %s lacks a parameter call", trig, fn), false);
    if (p->type == WTG_FUNCTION) return snprintf(why, size, "trigger %s's %s lacks a function call", trig, fn), false;
    if (p->type == WTG_PRESET && (!p->value || !Stb_IniCacheFind(data, "TriggerParams", p->value)))
        return snprintf(why, size, "trigger %s's %s names unknown preset %s", trig, fn, p->value ? p->value : ""), false;
    if (p->type == WTG_VARIABLE && p->array && p->index) return JT_ParamFits(p->index, data, trig, fn, why, size);
    return true;
}

static bool JT_FuncFits(wtgFunc_t const *f, stbIniCache_t const *data, cstring_t trig, char *why, size_t size) {
    if (!f->enabled) return true;
    if (ARRAY_COUNT(f->subs)) {
        bool const ok = !strcmp(f->name, "IfThenElseMultiple") || !strcmp(f->name, "AndMultiple") ||
                        !strcmp(f->name, "OrMultiple") || !strcmp(f->name, "ForLoopAMultiple") ||
                        !strcmp(f->name, "ForLoopBMultiple");
        if (!ok) return snprintf(why, size, "trigger %s's %s uses nested subfunctions", trig, f->name), false;
    }
    FOR_LOOP(i, ARRAY_COUNT(f->params)) {
        char pt[W3_JASS_NAME];
        JT_ArgType(data, f->kind, f->name, i, pt, sizeof(pt));
        if (!strcmp(pt, "code") || (!strcmp(pt, "boolexpr") && strncmp(f->name, "OperatorCompare", 15)))
            return snprintf(why, size, "trigger %s's %s takes a %s callback", trig, f->name, pt), false;
        if (!JT_ParamFits(&f->params[i], data, trig, f->name, why, size)) return false;
    }
    FOR_EACH_ARRAY(wtgFunc_t, s, f->subs) if (!JT_FuncFits(s, data, trig, why, size)) return false;
    return true;
}

bool W3_JassTriggersFit(w3Triggers_t const *t, stbIniCache_t const *trigdata, char *why, size_t size) {
    FOR_EACH_ARRAY(wtgTrigger_t, g, t->triggers) {
        if (!JT_Written(g) || g->custom) continue;
        FOR_EACH_ARRAY(wtgFunc_t, f, g->funcs) if (!JT_FuncFits(f, trigdata, g->name, why, size)) return false;
    }
    return true;
}

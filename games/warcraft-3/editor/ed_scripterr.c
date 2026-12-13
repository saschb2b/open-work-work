/*
 * ed_scripterr.c - where a line of war3map.j comes from (ed_scripterr.h). One walk over the script's lines with
 * World Editor's markers: the "Custom Script Code" header opens the map's code two lines on (its closing rule),
 * "// Trigger: <name>" opens a trigger whose text starts after the next rule of '=' (the comment's end), and the
 * "Triggers" header, InitCustomTriggers and RunInitializationTriggers close what is open. A custom-text trigger's
 * text and the code are written as they are, so a line inside them is the same line of the text; a rule inside them
 * closes nothing.
 */
#include "ed_scripterr.h"
#include "ed_trigger_local.h"
#include "ed_trigcheck.h"
#include "ed_console.h"
#include "ed_ownstr.h"

/* The texts of the places and of the check's answer (UI\OpenWorkWorkEditStrings.txt). */
typedef enum { PS_TRIGGER, PS_LINE, PS_CODE, PS_PASSED, PS_STALE, PS_STR_COUNT } edPlaceString_t;

static cstring_t const ed_place_keys[PS_STR_COUNT] = {
    [PS_TRIGGER] = "OWWSTRING_SCRIPTERR_TRIGGER",
    [PS_LINE] = "OWWSTRING_SCRIPTERR_LINE",
    [PS_CODE] = "OWWSTRING_REFS_CODE",
    [PS_PASSED] = "OWWSTRING_VALIDATE_PASSED",
    [PS_STALE] = "OWWSTRING_TRIGCHECK_STATUS",
};

/* The markers, as w3_jassgen_trig.c and w3_jassgen.c's W3_Header write them; what each opens or closes. */
typedef enum { PM_CODE, PM_TRIGGER, PM_RULE, PM_CLOSE } edPlaceMark_t;

static struct {
    cstring_t text;
    edPlaceMark_t mark;
} const ed_place_marks[] = {
    { "//*  Custom Script Code", PM_CODE },
    { "// Trigger: ", PM_TRIGGER },
    { "//===========", PM_RULE },
    { "//*  Triggers", PM_CLOSE },
    { "function InitCustomTriggers ", PM_CLOSE },
    { "function RunInitializationTriggers ", PM_CLOSE },
};

static struct {
    char text[PS_STR_COUNT][ED_MAX_STRING];
    bool read;
} edps;

static void Ed_PlaceRead(void) {
    if (!edps.read) Ed_OwnStrings(ed_place_keys, PS_STR_COUNT, edps.text), edps.read = true;
}

/* The trigger named name (len bytes), ED_PLACE_NONE when the triggers hold none of that name. */
static int32_t Ed_PlaceTrigger(char const *name, size_t len) {
    FOR_LOOP(i, ARRAY_COUNT(edt.t.triggers)) {
        cstring_t const n = edt.t.triggers[i].name;
        if (n && strlen(n) == len && !strncmp(n, name, len)) return (int32_t)i;
    }
    return ED_PLACE_NONE;
}

/* The marker line s (len bytes, without its line end) is, or -1. */
static int32_t Ed_PlaceMark(char const *s, size_t len) {
    FOR_LOOP(i, sizeof(ed_place_marks) / sizeof(*ed_place_marks)) {
        size_t const n = strlen(ed_place_marks[i].text);
        if (len >= n && !strncmp(s, ed_place_marks[i].text, n)) return (int32_t)ed_place_marks[i].mark;
    }
    return -1;
}

void Ed_ScriptPlaces(uint8_t const *text, uint32_t len, uint32_t const *lines, uint32_t n, edScriptPlace_t *out) {
    char const *s = (char const *)text;
    int32_t trig = ED_PLACE_NONE;
    uint32_t base = 0, last = 0; /* the line before the open text's first; 0 while a trigger's comment is open */
    bool code = false, have = Ed_TrigEnsure();
    FOR_LOOP(i, n) out[i] = (edScriptPlace_t){ .trig = ED_PLACE_NONE }, last = MAX(last, lines[i]);
    for (uint32_t at = 0, line = 1; at < len && line <= last; line++) {
        char const *nl = memchr(s + at, '\n', len - at);
        uint32_t const end = nl ? (uint32_t)(nl - s) : len;
        size_t const llen = end - at - (end > at && s[end - 1] == '\r');
        int32_t const mark = Ed_PlaceMark(s + at, llen);
        bool const inside = code || (trig != ED_PLACE_NONE && base); /* a rule in a text closes nothing */
        if (mark == PM_CODE) code = true, trig = ED_TRIG_ROOT, base = line + 2;
        else if (mark == PM_TRIGGER) {
            size_t const k = strlen(ed_place_marks[1].text);
            code = false, base = 0, trig = have ? Ed_PlaceTrigger(s + at + k, llen - k) : ED_PLACE_NONE;
        } else if (mark == PM_RULE && !inside && trig != ED_PLACE_NONE) base = line;
        else if (mark == PM_CLOSE) code = false, trig = ED_PLACE_NONE;
        FOR_LOOP(i, n) {
            if (lines[i] != line || trig == ED_PLACE_NONE || !base || line <= base) continue;
            bool const custom = trig == ED_TRIG_ROOT || edt.t.triggers[trig].custom;
            out[i] = (edScriptPlace_t){ .trig = trig, .line = custom ? line - base : 0 };
        }
        at = end + 1;
    }
}

void Ed_ScriptPlaceText(edScriptPlace_t const *at, char *out, size_t size) {
    Ed_PlaceRead();
    out[0] = '\0';
    if (at->trig == ED_PLACE_NONE || (at->trig >= 0 && (uint32_t)at->trig >= ARRAY_COUNT(edt.t.triggers))) return;
    cstring_t const name = at->trig == ED_TRIG_ROOT ? edps.text[PS_CODE] : edt.t.triggers[at->trig].name;
    int const n = snprintf(out, size, at->trig == ED_TRIG_ROOT ? "%s" : edps.text[PS_TRIGGER], name ? name : "");
    if (at->line && n > 0 && (size_t)n < size) snprintf(out + n, size - (size_t)n, edps.text[PS_LINE], at->line);
}

void Ed_ScriptPassed(void) {
    char text[ED_MAX_STRING];
    uint32_t const probs = Ed_TrigStale() ? Ed_TrigCheckLog() : 0;
    Ed_PlaceRead();
    if (probs) snprintf(text, sizeof(text), edps.text[PS_STALE], probs);
    edpToastKind_t const kind = probs ? EDP_TOAST_WARNING : EDP_TOAST_SUCCESS;
    cstring_t const msg = probs ? text : edps.text[PS_PASSED];
    Ed_ConsoleLog(kind, msg), Edp_Toast(kind, msg);
}

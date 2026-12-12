/*
 * ed_mapscript.c - the map script from the map's own files (ed_mapscript.h, docs/editor/map-script.md). World Editor
 * 1.29.2 writes war3map.j on every save: the globals, the sounds, regions, cameras, placed units, items and
 * destructables, the players and main from the map's files, the triggers from war3map.wtg. The generator is
 * games/warcraft-3/common/w3_jassgen*.c; this file gives it the open map and the game's data and puts the result
 * into the document. TODO: the editor has no Trigger Editor for GUI triggers yet, so a map whose war3map.wtg holds
 * more than actions without parameters keeps the script it has, with its generated parts rewritten.
 */
#include "ed_local.h"
#include "ed_mapscript.h"
#include "ed_console.h"
#include "ed_object.h"
#include "ed_scen.h"
#include "ed_unit.h"
#include <time.h>

#define ED_MS_DATE 32 // bytes; the header comment's date, "Fri May 09 11:39:44 2003"
#define ED_MS_NAMED 5 // parts; what the status bar's one line names before "+N", the log naming them all

/* What one call of the generator holds besides the map: UI\WorldEditData.txt for main's environment, read for the
 * call and freed after it. */
typedef struct {
    stbIniCache_t ini;
    char *text;
} edScriptData_t;

static PATHSTR ed_ms_told[2]; /* the map last told of rewritten parts, and of a script in another form */
static void *ed_ms_own; /* the bytes Ed_MapRead copied out of the map, which free() releases */

static void *Ed_MsFile(cstring_t name) {
    w3MapFile_t const *f = W3Map_Find(&ed.doc.map, name);
    return f ? f->data : NULL;
}

/* A file as the game finds it for the map: the map's own (an imported sound) before the data's. */
int Ed_MapRead(cstring_t name, void **buf) {
    w3MapFile_t const *own = W3Map_Find(&ed.doc.map, name);
    if (!own || own->data) return ed.ei.FS_ReadFile(name, buf);
    if (!(*buf = ed_ms_own = malloc(MAX(ARRAY_COUNT(own->bytes), 1u)))) return -1;
    return memcpy(*buf, own->bytes, ARRAY_COUNT(own->bytes)), (int)ARRAY_COUNT(own->bytes);
}

void Ed_MapRelease(void *buf) {
    if (buf == ed_ms_own) free(buf), ed_ms_own = NULL;
    else ed.ei.FS_FreeFile(buf);
}

static w3JassData_t ed_ms_data = { .read = Ed_MapRead, .release = Ed_MapRelease };

/* The sound tables are read for the call and freed after it, as the generator's. */
bool Ed_MapNewSound(w3sFile_t const *w3s, cstring_t path, bool music, w3sSound_t *out) {
    bool const ok = W3_NewSound(w3s, path, music, music ? NULL : W3_SoundRow(&ed_ms_data, path), out);
    W3_FreeJassData(&ed_ms_data);
    return ok;
}

/* The generator's inputs for the open map. False, logged by Ed_ReadText, without UI\WorldEditData.txt. */
static bool Ed_MsIn(w3iFile_t const *w3i, w3JassIn_t *in, edScriptData_t *d) {
    *d = (edScriptData_t){ .text = Ed_ReadText("UI\\WorldEditData.txt") };
    if (!d->text || !Stb_IniCacheLoadBuffer(&d->ini, d->text)) return free(d->text), false;
    ed_ms_data.units = &edu.tables, ed_ms_data.w3u = Ed_MsFile("war3map.w3u"), ed_ms_data.w3t = Ed_MsFile("war3map.w3t");
    ed_ms_data.w3a = Ed_MsFile("war3map.w3a");
    *in = (w3JassIn_t){ .w3i = w3i, .w3e = ed.doc.w3e, .ability = Ed_IsAbility, .w3r = Ed_MsFile("war3map.w3r"),
                        .w3c = Ed_MsFile("war3map.w3c"), .w3s = Ed_MsFile("war3map.w3s"),
                        .units = Ed_MsFile("war3mapUnits.doo"), .doo = Ed_MsFile("war3map.doo"),
                        .wts = Ed_MsFile("war3map.wts"), .data = &ed_ms_data };
    return W3_JassEnv(&d->ini, w3i, &in->env), true;
}

static void Ed_MsDone(edScriptData_t *d) {
    W3_FreeJassData(&ed_ms_data);
    Stb_IniCacheFree(&d->ini), free(d->text);
}

w3JassResult_t Ed_MapScriptParts(w3iFile_t const *w3i, uint8_t const *script, uint32_t size, w3Text_t *out) {
    edScriptData_t d;
    w3JassIn_t in;
    *out = (w3Text_t){ 0 };
    if (!Ed_MsIn(w3i, &in, &d)) return (w3JassResult_t){ 0 };
    w3JassResult_t const r = W3_JassRewrite(&in, (char const *)script, size, out);
    return Ed_MsDone(&d), r;
}

void Ed_MapScriptTell(w3JassResult_t r) {
    uint32_t const mask = r.foreign ? r.foreign : r.changed;
    char parts[ED_MAX_STRING] = "war3map.j";
    size_t len = strlen(parts);
    if (!mask) return;
    fprintf(stderr, "editor: %s: %s\n", ed.doc.path, r.foreign ? "its script is not in World Editor's form in these "
            "parts and was left as it was" : "these parts of its script were rewritten from the map's files");
    uint32_t named = 0;
    FOR_LOOP(p, JG_COUNT) {
        if (!(mask & 1u << p) || len >= sizeof(parts)) continue;
        if (named++ < ED_MS_NAMED) len += (size_t)snprintf(parts + len, sizeof(parts) - len, "%s %s", named > 1 ? "," : ":", w3_jass_parts[p]);
        fprintf(stderr, "editor:   war3map.j's %s\n", w3_jass_parts[p]);
    }
    if (named > ED_MS_NAMED && len < sizeof(parts)) snprintf(parts + len, sizeof(parts) - len, ", +%u", named - ED_MS_NAMED);
    if (!strcmp(ed_ms_told[!!r.foreign], ed.doc.path)) return;
    snprintf(ed_ms_told[!!r.foreign], sizeof(ed_ms_told[0]), "%s", ed.doc.path);
    /* a note, not a failure: it went through Ed_Fail, a red toast and an ERR row for a save that worked */
    snprintf(ed.status, sizeof(ed.status), "%s (%s)", Ed_Text(S_CUSTOMSCRIPT), parts);
    Ed_ConsoleLog(EDP_TOAST_INFO, ed.status);
}

void Ed_MapScriptReset(void) { memset(ed_ms_told, 0, sizeof(ed_ms_told)); }

static cstring_t Ed_MsString(void *ctx, cstring_t key) {
    static char text[ED_MAX_STRING];
    return Ed_Resolve(ctx, key, text), text;
}

/* UI\TriggerData.txt as an ini; false, logged by Ed_ReadText, without it. */
static bool Ed_MsTriggerData(stbIniCache_t *ini, char **text) {
    *ini = (stbIniCache_t){ 0 }, *text = Ed_ReadText("UI\\TriggerData.txt");
    if (*text && Stb_IniCacheLoadBuffer(ini, *text)) return true;
    return free(*text), *text = NULL, false;
}

bool Ed_MapScriptTriggers(bool tft, w3Triggers_t *out) {
    stbIniCache_t ini;
    char *text;
    *out = (w3Triggers_t){ 0 };
    if (!Ed_Strings() || !Ed_MsTriggerData(&ini, &text)) return false;
    bool const ok = W3_DefaultTriggers(&ini, Ed_MsString, (void *)Ed_Strings(), tft, out);
    return Stb_IniCacheFree(&ini), free(text), ok;
}

/* The whole script of the open map, which has none. False with the reason in err when the editor does not read the
 * map's triggers or the data lacks a table. */
static bool Ed_MsWhole(w3Text_t *out, char *err, size_t errsz) {
    time_t const now = time(NULL);
    char date[ED_MS_DATE] = "", *text;
    stbIniCache_t trig;
    w3Triggers_t t;
    edScriptData_t d;
    w3JassIn_t in;
    if (!Ed_MsTriggerData(&trig, &text)) return snprintf(err, errsz, "the data has no UI\\TriggerData.txt"), false;
    bool ok = W3Map_ReadTriggers(&ed.doc.map, &trig, &t, err, errsz);
    if (ok && !(ok = W3_JassTriggersFit(&t, &trig, err, errsz))) W3_FreeTriggers(&t);
    if (ok && !(ok = Ed_MsIn(ed.doc.w3i, &in, &d))) W3_FreeTriggers(&t), snprintf(err, errsz, "the data has no UI\\WorldEditData.txt");
    if (ok) {
        strftime(date, sizeof(date), "%a %b %d %H:%M:%S %Y", localtime(&now));
        W3_JassWhole(&in, &(w3JassWhole_t){ W3_TextOf(in.wts, in.w3i->name), W3_TextOf(in.wts, in.w3i->author), date, &t, &trig }, "\r\n", out);
        Ed_MsDone(&d), W3_FreeTriggers(&t);
    }
    return Stb_IniCacheFree(&trig), free(text), ok;
}

bool Ed_MapScriptSave(void) {
    w3MapFile_t *file = W3Map_Find(&ed.doc.map, "war3map.j");
    blobFile_t *blob = file ? file->data : NULL;
    char err[160] = "";
    w3Text_t out = { 0 };
    if (!ed.doc.w3i || !ed.doc.w3e || (file && !blob)) return false; /* a map kept as read: said when it was opened */
    if (!file && W3Map_Find(&ed.doc.map, "scripts\\war3map.j")) return false; /* TODO: a script in the old folder is not rewritten */
    /* Triggers changed in the Trigger Editor write the whole script again, as World Editor's every save does, when
     * the generator has a form for each of them (w3_jassgen_trig.c); else the script the map has stays, said here. */
    bool const have = blob && ARRAY_COUNT(blob->bytes), whole = Ed_TrigStale() && Ed_MsWhole(&out, err, sizeof(err));
    if (Ed_TrigStale() && !whole) {
        fprintf(stderr, "editor: %s: war3map.j is not written again from the changed triggers: %s. It stays as it is; "
                "World Editor 1.29.2 would write it from them\n", ed.doc.path, err);
        W3_TextFree(&out), out = (w3Text_t){ 0 };
    }
    /* the triggers stay changed until a script is written from them: this cleared it whatever happened, and the
     * next save neither tried again nor told (ed_trigcheck.c asks before a save while they do not fit) */
    if (whole) Ed_TrigWritten();
    if (whole) {
        fprintf(stderr, "editor: %s: war3map.j written from the map's triggers, %u bytes\n", ed.doc.path, out.len);
    } else if (have) {
        w3JassResult_t const r = Ed_MapScriptParts(ed.doc.w3i, blob->bytes, ARRAY_COUNT(blob->bytes), &out);
        Ed_MapScriptTell(r);
        if (!r.changed) return W3_TextFree(&out), false;
    } else if (!Ed_MsWhole(&out, err, sizeof(err))) {
        fprintf(stderr, "editor: %s gets no war3map.j: %s. The game runs no script for it and Warcraft III 1.29.2 does not "
                "start it until one is pasted into Module > Trigger Editor\n", ed.doc.path, err);
        return W3_TextFree(&out), false;
    }
    if (!blob) {
        w3MapFile_t const made = { .name = "war3map.j", .kind = W3F_J, .data = calloc(1, sizeof(blobFile_t)) };
        if (!made.data || !W3Map_Add(&ed.doc.map, &made, err, sizeof(err))) /* W3Map_Add freed the blob */
            return Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "no war3map.j to write: %s", made.data ? err : "out of memory"), W3_TextFree(&out), false;
        blob = W3Map_Find(&ed.doc.map, "war3map.j")->data;
    }
    free(blob->bytes), blob->bytes = (uint8_t *)out.text, ARRAY_COUNT(blob->bytes) = out.len;
    return Ed_ScriptReload(), true;
}

/*
 * ed_script.c - the map script, war3map.j (docs/editor/script.md). Module > Trigger Editor shows it as text with line
 * numbers in a window titled as World Editor titles its Trigger Editor (WESTRING_MODULE_SCRIPTS), under the label of
 * its map header's script (WESTRING_CUSTOMSCRIPT_TEXT).
 * TODO: World Editor 1.29.2 writes war3map.j itself on every save, from its Trigger Editor's GUI triggers
 * (war3map.wtg) and custom script (war3map.wct); that window is M6. Until then this one stands in for it: the text is
 * the whole script, war3map.wtg and war3map.wct are kept as read, and the first edit of a map holding them warns once
 * that World Editor would write the script again from them (OWWSTRING_WARNING_GUITRIGGERS in the editor's own
 * UI\OpenWorkWorkEditStrings.txt, as World Editor's data has no such warning).
 * A run of typing is one edit (CMD_SCRIPT, World Editor's "Modify Trigger"): it begins at the first change and grows
 * while the caret only moves with the typing; a click or key that moves the caret, undo, redo, a save and closing the
 * window end it. Before a save and test-play a changed script is checked as World Editor checks it (jass_check in
 * jcheck.c, against Scripts\common.j and Scripts\Blizzard.j: the map's own copy, else the edition's); with errors
 * nothing is written and ScriptErrorDialog lists them, placed by UI\WorldEditLayout.txt, each with World Editor's
 * message (WESTRING_SCRIPTERR_*). File > Validate Map Triggers checks on demand. An unchanged script is never
 * checked, so a map whose own script World Editor would refuse still saves byte for byte.
 */
#include "ed_local.h"
#include "ed_filter.h"
#include "ed_mapscript.h"
#include "ed_melee.h"
#include "ed_workspace.h"
#include "ed_trigcheck.h"
#include "ed_trigrefs.h"
#include "ed_scripterr.h"
#include "games/warcraft-3/jass/jass_api.h"
#include <math.h>

#define ED_MAX_ERRORS 64    // errors the dialog lists; a check counts them all (its info label's number)
#define ED_GUTTER "99999"   // the widest line number the gutter makes room for: five digits
#define ED_TAB_SPACES 4     // spaces a tab shows as in the dialog's script view: Nuklear's labels draw no tab
#define ED_VIEW_BYTES 256   // bytes of one line the dialog's script view shows; the rest of the line is cut
#define ED_GO_ABOVE 3       // lines the window shows above the line an error's OK goes to

/* The scripts war3map.j stands on, in the order the game reads them, before the map's own script. */
static cstring_t const ed_script_bases[] = { "Scripts\\common.j", "Scripts\\Blizzard.j" };
#define ED_BASES (sizeof(ed_script_bases) / sizeof(*ed_script_bases)) // scripts checked before war3map.j: 2

/* World Editor's strings the window and the dialogs show. */
typedef enum { SCR_TITLE, SCR_CUSTOM, SCR_ERRORS, SCR_LINE, SCR_ONE, SCR_MANY, SCR_COUNT } edScrString_t;

static cstring_t const ed_script_keys[SCR_COUNT] = {
    [SCR_TITLE] = "WESTRING_MODULE_SCRIPTS",
    [SCR_CUSTOM] = "WESTRING_CUSTOMSCRIPT_TEXT",
    [SCR_ERRORS] = "WESTRING_SCRIPTERRORS",
    [SCR_LINE] = "WESTRING_SCRIPTERRORS_LINE",
    [SCR_ONE] = "WESTRING_COMPILE_ERROR_SING",
    [SCR_MANY] = "WESTRING_COMPILE_ERROR_MULT",
};

/* The editor's own warning: its section and key in UI\OpenWorkWorkEditStrings.txt (games/warcraft-3/share). */
static cstring_t const ed_gui_string[2] = { "OpenWorkWorkEditStrings", "OWWSTRING_WARNING_GUITRIGGERS" };

/* UI\WorldEditLayout.txt's [ScriptErrorDialog], in pixels from the dialog's client area: the dialog's size, the gap
 * (Border) around its list and its script view, the strip along its bottom (BottomH) and, from its bottom left, the
 * Line label and the line's number. */
typedef struct {
    cstring_t name;
    edRect_t dlg, named, info, list, linelab, linetxt;
    int32_t border, bottom;
} edScriptLay_t;

static slkField_t const ed_script_schema[] = {
    { "", offsetof(edScriptLay_t, name), STB_SLK_STR },
    { "Dlg_Size", offsetof(edScriptLay_t, dlg.w), STB_SLK_INT, .list = 1 },
    { "Dlg_Size", offsetof(edScriptLay_t, dlg.h), STB_SLK_INT, .list = 2 },
    { "Border", offsetof(edScriptLay_t, border), STB_SLK_INT },
    { "BottomH", offsetof(edScriptLay_t, bottom), STB_SLK_INT },
    { "NameLabel_Pos", offsetof(edScriptLay_t, named.x), STB_SLK_INT, .list = 1 },
    { "NameLabel_Pos", offsetof(edScriptLay_t, named.y), STB_SLK_INT, .list = 2 },
    { "NameLabel_Size", offsetof(edScriptLay_t, named.w), STB_SLK_INT, .list = 1 },
    { "NameLabel_Size", offsetof(edScriptLay_t, named.h), STB_SLK_INT, .list = 2 },
    { "InfoLabel_Pos", offsetof(edScriptLay_t, info.x), STB_SLK_INT, .list = 1 },
    { "InfoLabel_Pos", offsetof(edScriptLay_t, info.y), STB_SLK_INT, .list = 2 },
    { "InfoLabel_Size", offsetof(edScriptLay_t, info.w), STB_SLK_INT, .list = 1 },
    { "InfoLabel_Size", offsetof(edScriptLay_t, info.h), STB_SLK_INT, .list = 2 },
    { "List_Pos", offsetof(edScriptLay_t, list.x), STB_SLK_INT, .list = 1 },
    { "List_Pos", offsetof(edScriptLay_t, list.y), STB_SLK_INT, .list = 2 },
    { "ListH", offsetof(edScriptLay_t, list.h), STB_SLK_INT },
    { "LineLabel_Pos", offsetof(edScriptLay_t, linelab.x), STB_SLK_INT, .list = 1 },
    { "LineLabel_Pos", offsetof(edScriptLay_t, linelab.y), STB_SLK_INT, .list = 2 },
    { "LineLabel_Size", offsetof(edScriptLay_t, linelab.w), STB_SLK_INT, .list = 1 },
    { "LineLabel_Size", offsetof(edScriptLay_t, linelab.h), STB_SLK_INT, .list = 2 },
    { "LineText_Pos", offsetof(edScriptLay_t, linetxt.x), STB_SLK_INT, .list = 1 },
    { "LineText_Pos", offsetof(edScriptLay_t, linetxt.y), STB_SLK_INT, .list = 2 },
    { "LineText_Size", offsetof(edScriptLay_t, linetxt.w), STB_SLK_INT, .list = 1 },
    { "LineText_Size", offsetof(edScriptLay_t, linetxt.h), STB_SLK_INT, .list = 2 },
    { NULL, 0, 0 },
};

/* The window, the run of typing under way and the last check. */
static struct {
    struct nk_text_edit edit; /* the window's text; Nuklear's own undo never runs (it gets no Ctrl+Z) */
    bool init, shown, focus;  /* the edit exists; the window is up; it takes the front on its next frame */
    bool loaded;              /* the edit holds the document's script */
    uint32_t caret;           /* a byte of the script the caret goes to when the edit is loaded */
    int32_t go;               /* a line the window shows near its top when it is next drawn; -1: none */
    int cursor;               /* the caret after the last frame, in characters */
    bool run;                 /* the history's last edit is the run of typing under way */
    ARRAY(uint8_t, base);     /* the script as the run found it */
    bool warned;              /* the warning about war3map.wtg and war3map.wct was shown for this document */
    uint32_t gen, checked;    /* the script's generation (a change adds one); the one the errors are for */
    uint32_t count, pick;     /* errors the last check found; the one the dialog shows */
    jassCheckError_t errors[ED_MAX_ERRORS];
    edScriptPlace_t places[ED_MAX_ERRORS]; /* the trigger or the custom script code each error's line is in */
    char text[SCR_COUNT][ED_MAX_STRING];
    char *gui;                /* the editor's own warning, whole: it is longer than ED_MAX_STRING */
    char messages[JASS_ERR_COUNT][ED_MAX_STRING]; /* WESTRING_SCRIPTERR_<jass_checkname> */
    edScriptLay_t lay;
} ed_scr = { .gen = 1, .go = -1 };

/* war3map.j, or scripts\war3map.j, of the open map; NULL when it has neither or keeps it as read (logged at open). */
static w3MapFile_t *Ed_ScriptFile(void) {
    w3MapFile_t *file = ed.doc.open ? W3Map_Find(&ed.doc.map, "war3map.j") : NULL;
    return file || !ed.doc.open ? file : W3Map_Find(&ed.doc.map, "scripts\\war3map.j");
}

static blobFile_t *Ed_ScriptBlob(void) {
    w3MapFile_t *file = Ed_ScriptFile();
    return file ? file->data : NULL;
}

bool Ed_HasScript(void) { return Ed_ScriptBlob() != NULL; }

/* The open map has no war3map.j, or an empty one: what New Map makes until a script is pasted in. */
bool Ed_ScriptMissing(void) {
    w3MapFile_t const *file = Ed_ScriptFile();
    blobFile_t const *blob = file ? file->data : NULL;
    return !file || !(blob ? ARRAY_COUNT(blob->bytes) : ARRAY_COUNT(file->bytes));
}
static bool Ed_ScriptUp(void) { return ed_scr.shown && Ed_HasScript(); }
/* A module's window is up: this one, or the Trigger Editor's for a map whose triggers read (ed_trigger.c). */
bool Ed_ScriptShown(void) { return Ed_ScriptUp() || Ed_TrigShown(); }
/* Plain keys (Delete, the layers' letters, F4) are the text's while the caret is in it. */
bool Ed_ScriptTyping(void) { return (Ed_ScriptUp() && ed_scr.edit.active) || Ed_TrigTyping() || Ed_FilterTyping() || Ed_TrigRefsTyping(); }

/* World Editor's strings for the window, the dialog and each error code; the editor's own warning from its own file. */
void Ed_ScriptStrings(stbIniCache_t const *ini) {
    char key[ED_MAX_STRING], *own = Ed_ReadText("UI\\OpenWorkWorkEditStrings.txt");
    stbIniCache_t mine = { 0 };
    Ed_TrigStrings(ini);
    FOR_LOOP(s, SCR_COUNT) Ed_Resolve(ini, ed_script_keys[s], ed_scr.text[s]);
    FOR_LOOP(c, JASS_ERR_COUNT) {
        snprintf(key, sizeof(key), "WESTRING_SCRIPTERR_%s", jass_checkname((jassCheckCode_t)c));
        Ed_Resolve(ini, key, ed_scr.messages[c]);
    }
    bool const ok = own && Stb_IniCacheLoadBuffer(&mine, own);
    cstring_t const gui = ok ? Stb_IniCacheFind(&mine, ed_gui_string[0], ed_gui_string[1]) : NULL;
    if (!gui) fprintf(stderr, "editor: UI\\OpenWorkWorkEditStrings.txt has no %s\n", ed_gui_string[1]);
    /* a copy of its own: in a 160-byte string slot the warning was cut after "war3map.j again" */
    free(ed_scr.gui);
    if (!(ed_scr.gui = strdup(gui ? gui : ed_gui_string[1])))
        fprintf(stderr, "editor: out of memory for %s\n", ed_gui_string[1]);
    Stb_IniCacheFree(&mine);
    free(own);
}

/* [ScriptErrorDialog] through ed_script_schema; each key the section lacks is logged and stays 0. */
void Ed_ScriptLayout(stbIniCache_t const *ini) {
    edScriptLay_t *rows = NULL;
    uint32_t const count = ini ? Stb_IniDecode(ini, ed_script_schema, (void **)&rows, sizeof(*rows)) : 0;
    Ed_TrigLayout(ini);
    ed_scr.lay = (edScriptLay_t){ 0 };
    FOR_LOOP(i, count) if (rows[i].name && !strcmp(rows[i].name, "ScriptErrorDialog")) ed_scr.lay = rows[i];
    ed_scr.lay.name = NULL;
    for (slkField_t const *f = ed_script_schema + 1; ini && f->column; f++)
        if (f->list < 2 && !Stb_IniCacheFind(ini, "ScriptErrorDialog", f->column))
            fprintf(stderr, "editor: UI\\WorldEditLayout.txt has no %s in [ScriptErrorDialog]\n", f->column);
    FS_SLKFreeRows(ed_script_schema, rows, count, sizeof(*rows));
}

/* The run of typing ends: the next change begins another edit. */
static void Ed_ScriptEnd(void) {
    free(ed_scr.base);
    ed_scr.base = NULL, ARRAY_COUNT(ed_scr.base) = 0, ed_scr.run = false;
}

/* A map opened or closed: its window closes with it (F4 shows the next map's script), its first edit may warn again,
 * no check stands. */
void Ed_ScriptReset(void) {
    Ed_CmdCloseModule(), Ed_TrigReset();
    ed_scr.loaded = ed_scr.warned = false, ed_scr.caret = 0, ed_scr.go = -1, ed_scr.gen++, ed_scr.count = 0;
    /* The next map's script shows from its first line: the scroll stayed where the last map's text was left, so after
     * the end of a long script a short one's window drew nothing until the wheel brought it back
     * (editor.scripts_drive_the_editor_through_com_cmdfile, its second edition). */
    ed_scr.edit.scrollbar = nk_vec2(0, 0);
    if (ed.dialog >= DLG_SCRIPT_ERRORS) ed.dialog = DLG_NONE;
}

/* bytes, count bytes of them, into an array the caller owns; false, logged, when they do not fit in memory. */
static bool Ed_ScriptCopy(uint8_t **out, uint32_t *n, uint8_t const *bytes, uint32_t count) {
    uint8_t *copy = malloc(MAX(count, 1u));
    if (!copy) return fprintf(stderr, "editor: out of memory for %u bytes of war3map.j\n", count), false;
    memcpy(copy, bytes, count);
    free(*out);
    *out = copy, *n = count;
    return true;
}

void Ed_ScriptFree(edScriptCmd_t *cmd) {
    free(cmd->old), free(cmd->now);
    *cmd = (edScriptCmd_t){ 0 };
}

/* The edit Undo takes back: the bytes between the run's start and now that differ, after their common start and end. */
static void Ed_ScriptDiff(edScriptCmd_t *cmd, uint8_t const *a, uint32_t alen, uint8_t const *b, uint32_t blen) {
    uint32_t at = 0, end = 0;
    while (at < alen && at < blen && a[at] == b[at]) at++;
    while (end < alen - at && end < blen - at && a[alen - 1 - end] == b[blen - 1 - end]) end++;
    cmd->at = at;
    Ed_ScriptCopy(&cmd->old, &ARRAY_COUNT(cmd->old), a + at, alen - at - end);
    Ed_ScriptCopy(&cmd->now, &ARRAY_COUNT(cmd->now), b + at, blen - at - end);
}

/* The document's script into the window's text, the caret at ed_scr.caret. */
static void Ed_ScriptLoad(blobFile_t const *blob) {
    struct nk_text_edit *e = &ed_scr.edit;
    uint32_t const len = ARRAY_COUNT(blob->bytes);
    if (!ed_scr.init) nk_textedit_init_default(e), ed_scr.init = true;
    nk_str_clear(&e->string);
    if (len && nk_str_append_text_char(&e->string, (char const *)blob->bytes, (int)len) <= 0)
        fprintf(stderr, "editor: the %u bytes of war3map.j do not fit in the window's text\n", len);
    /* an empty script (Ed_CmdScripts gives a map without one) has no buffer, which nk_utf_len asserts on */
    int const at = len ? nk_utf_len((char const *)blob->bytes, (int)MIN(ed_scr.caret, len)) : 0;
    e->cursor = e->select_start = e->select_end = at;
    ed_scr.cursor = e->cursor, ed_scr.loaded = true;
}

/* Undo and redo of a run: its bytes out and the others in. The window's text follows on its next frame. */
void Ed_ScriptApply(edScriptCmd_t const *cmd, bool forward) {
    blobFile_t *blob = Ed_ScriptBlob();
    uint8_t const *put = forward ? cmd->now : cmd->old;
    uint32_t const n = forward ? ARRAY_COUNT(cmd->now) : ARRAY_COUNT(cmd->old);
    uint32_t const cut = forward ? ARRAY_COUNT(cmd->old) : ARRAY_COUNT(cmd->now), len = ARRAY_COUNT(blob->bytes);
    uint8_t *bytes = malloc(MAX(len - cut + n, 1u));
    Ed_ScriptEnd();
    if (!bytes) {
        Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for %u bytes of war3map.j", len - cut + n);
        return;
    }
    memcpy(bytes, blob->bytes, cmd->at), memcpy(bytes + cmd->at, put, n);
    memcpy(bytes + cmd->at + n, blob->bytes + cmd->at + cut, len - cmd->at - cut);
    free(blob->bytes);
    blob->bytes = bytes, ARRAY_COUNT(blob->bytes) = len - cut + n;
    ed_scr.caret = cmd->at + n;
    Ed_ScriptReload();
}

void Ed_ScriptReload(void) { Ed_ScriptEnd(), ed_scr.loaded = false, ed_scr.gen++; }

/* The window's text changed this frame: the document takes it, the run of typing grows (or begins as a new edit),
 * and the first edit of a map with GUI triggers warns. When the caret moved without a change the run ends. */
static void Ed_ScriptSync(blobFile_t *blob) {
    edDoc_t *doc = &ed.doc;
    char const *text = nk_str_get_const(&ed_scr.edit.string);
    uint32_t const len = (uint32_t)nk_str_len_char(&ed_scr.edit.string), had = ARRAY_COUNT(blob->bytes);
    bool const same = len == had && (!len || !memcmp(text, blob->bytes, len));
    edCmd_t const *last = doc->done && doc->done == doc->count ? &doc->history[doc->done - 1] : NULL;
    if (same && ed_scr.edit.cursor != ed_scr.cursor) Ed_ScriptEnd();
    ed_scr.cursor = ed_scr.edit.cursor;
    if (same) return;
    if (!ed_scr.run || !last || last->kind != CMD_SCRIPT) {
        Ed_ScriptEnd();
        ed_scr.loaded = false; /* unless the run begins: the text goes back to the script the document holds */
        if (!Ed_ScriptCopy(&ed_scr.base, &ARRAY_COUNT(ed_scr.base), blob->bytes, had)) return;
        Ed_Push(&(edCmd_t){ .kind = CMD_SCRIPT }), ed_scr.run = ed_scr.loaded = true;
    }
    if (!Ed_ScriptCopy(&blob->bytes, &ARRAY_COUNT(blob->bytes), (uint8_t const *)text, len)) {
        ed_scr.loaded = false;
        return;
    }
    ed_scr.gen++;
    Ed_ScriptDiff(&doc->history[doc->done - 1].rec.script, ed_scr.base, ARRAY_COUNT(ed_scr.base), blob->bytes, len);
    Ed_MeleeSync(); /* the run's edit joined the history before the script changed: a first byte makes it a script */
    if (ed_scr.warned || !W3Map_Find(&doc->map, "war3map.wtg") || !W3Map_Find(&doc->map, "war3map.wct")) return;
    ed_scr.warned = true, ed.dialog = DLG_SCRIPT_GUI;
}

static handle_t Ed_JassAlloc(long size) { return calloc(1, (size_t)size); }

/* The script checked as World Editor checks it, once per change: the errors and how many. A script the check cannot
 * read its common.j or Blizzard.j for has one error (UNKNOWN) on that file, so it never passes unchecked. */
static uint32_t Ed_ScriptCheck(void) {
    blobFile_t const *blob = Ed_ScriptBlob();
    jassSource_t src[ED_BASES + 1] = { 0 };
    void *bufs[ED_BASES] = { 0 };
    int32_t missing = -1;
    if (ed_scr.checked == ed_scr.gen) return ed_scr.count;
    FOR_LOOP(i, ED_BASES) {
        w3MapFile_t const *own = W3Map_Find(&ed.doc.map, ed_script_bases[i]);
        int const size = own ? (int)ARRAY_COUNT(own->bytes) : ed.ei.FS_ReadFile(ed_script_bases[i], &bufs[i]);
        if (size < 0) missing = (int32_t)i;
        if (size < 0) fprintf(stderr, "editor: %s is not in the game data; no check\n", ed_script_bases[i]);
        src[i] = (jassSource_t){ own ? (cstring_t)own->bytes : bufs[i], size < 0 ? 0 : (uint32_t)size };
    }
    src[ED_BASES] = (jassSource_t){ (cstring_t)blob->bytes, ARRAY_COUNT(blob->bytes) };
    /* The editor process runs no map (test-play is a process of its own): the VM's host is the check's. */
    jass_sethost(&(jassHost_t){ .MemAlloc = Ed_JassAlloc, .MemFree = free });
    if (missing >= 0) ed_scr.errors[0] = (jassCheckError_t){ .code = JASS_ERR_UNKNOWN, .source = (uint32_t)missing };
    ed_scr.count = missing >= 0 ? 1 : jass_check(src, ED_BASES + 1, ed_scr.errors, ED_MAX_ERRORS);
    FOR_LOOP(i, ED_BASES) if (bufs[i]) ed.ei.FS_FreeFile(bufs[i]);
    uint32_t lines[ED_MAX_ERRORS];
    FOR_LOOP(i, MIN(ed_scr.count, ED_MAX_ERRORS)) lines[i] = ed_scr.errors[i].source == ED_BASES ? ed_scr.errors[i].line : 0;
    Ed_ScriptPlaces(blob->bytes, ARRAY_COUNT(blob->bytes), lines, MIN(ed_scr.count, ED_MAX_ERRORS), ed_scr.places);
    FOR_LOOP(i, MIN(ed_scr.count, ED_MAX_ERRORS)) {
        jassCheckError_t const *e = &ed_scr.errors[i];
        cstring_t const where = e->source < ED_BASES ? ed_script_bases[e->source] : "war3map.j";
        fprintf(stderr, "editor: %s line %u: %s %s\n", where, e->line, jass_checkname(e->code), e->name);
    }
    ed_scr.checked = ed_scr.gen, ed_scr.pick = 0;
    return ed_scr.count;
}

/* Changed triggers write the script first, as a save does (ed_doc.c's Ed_Write): a check of the script as it was said
 * ok to custom code that called nothing there, and the save then refused the map for the errors it made. */
static void Ed_ScriptFollowTriggers(void) {
    if (Ed_TrigStale()) Ed_MapScriptSave();
}

/* Validate Map Triggers: the check now; its errors in ScriptErrorDialog. World Editor's answer to a script that passes
 * is its code's, not in its data: the editor's own is a toast (ed_scripterr.c's Ed_ScriptPassed). */
void Ed_CmdValidate(void) {
    Ed_ScriptEnd(), Ed_ScriptFollowTriggers();
    if (Ed_ScriptCheck()) ed.dialog = DLG_SCRIPT_ERRORS;
    else Ed_ScriptPassed(); /* an OK toast, or the triggers the script was not written from */
}

/* Before a save or test-play: a changed script with errors is not written; ScriptErrorDialog shows them and the status
 * bar World Editor's error (WESTRING_ERROR_CANTSAVE, or WESTRING_ERROR_TESTABORTED_SCRIPTERRS for test-play). */
bool Ed_ScriptReady(bool test) {
    w3MapFile_t const *file = Ed_ScriptFile();
    Ed_ScriptEnd(), Ed_TrigEndRun();
    if (!Ed_TrigCheckReady(test)) return false; /* changed triggers that do not reach the script ask first */
    if (!file || !file->data || !W3Map_Changed(file) || !Ed_ScriptCheck()) return true;
    ed.dialog = DLG_SCRIPT_ERRORS;
    Ed_Fail(test ? S_ERROR_TESTABORTED : S_ERROR_CANTSAVE, ed.doc.path, "war3map.j has %u errors", ed_scr.count);
    return false;
}

/* Validate war3map.j without opening ScriptErrorDialog (ed_ai_obj.c's ed_validate); returns error count and first error. */
uint32_t Ed_ScriptValidate(uint32_t *line, char *msg, size_t msgsz) {
    Ed_ScriptFollowTriggers();
    if (!Ed_HasScript()) return 0;
    uint32_t const n = Ed_ScriptCheck();
    if (n && line) *line = ed_scr.errors[0].line;
    if (n && msg && msgsz) snprintf(msg, msgsz, "%s", ed_scr.messages[ed_scr.errors[0].code]);
    return n;
}

/* Module > Trigger Editor. A map without a script (New Map makes none, w3_newmap.c) gets an empty war3map.j to type or
 * paste one into: as long as it stays empty the map is unchanged, and a save without other changes writes the archive
 * as read, without it. */
void Ed_CmdScripts(void) {
    char err[160] = "";
    w3MapFile_t const empty = { .name = "war3map.j", .kind = W3F_J, .data = calloc(1, sizeof(blobFile_t)) };
    if (Ed_TrigOpen()) return free(empty.data); /* the map's triggers read: their window, not the script as text */
    if (!ed.doc.open || Ed_ScriptFile()) free(empty.data);
    else if (!empty.data || !W3Map_Add(&ed.doc.map, &empty, err, sizeof(err))) { /* W3Map_Add freed the blob */
        Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "no war3map.j to write: %s", empty.data ? err : "out of memory");
        return;
    }
    ed_scr.shown = ed_scr.focus = true;
}

void Ed_CmdCloseModule(void) { ed_scr.shown = false, ed_scr.edit.active = false, Ed_ScriptEnd(), Ed_TrigClose(); }

/* The Module menu's item and F4: the window when it is not shown, and shut again when it is. Beyond World Editor,
 * whose Trigger Editor is a window of its own beside the main one: this one covers the whole view, so the key that
 * brought it takes it away. */
void Ed_CmdScriptsToggle(void) {
    if (Ed_ScriptShown()) Ed_CmdCloseModule();
    else Ed_CmdScripts();
}

/* Escape with no menu and no dialog up (ed_ui.c's Ed_Shortcut): true when the window was shown and closed, and the key
 * is then nothing else's. The text is the document's script already, so closing loses nothing. */
bool Ed_ScriptEscape(void) {
    if (!Ed_ScriptShown()) return false;
    Ed_CmdCloseModule();
    return true;
}

/* The line numbers beside the text, in the gutter g, row for row with the edit's text as Nuklear lays it out. */
static void Ed_ScriptGutter(struct nk_rect g, uint32_t lines, float scroll) {
    struct nk_style_edit const *s = &ed.nk->style.edit;
    struct nk_user_font const *font = ed.nk->style.font;
    struct nk_command_buffer *out = nk_window_get_canvas(ed.nk);
    struct nk_rect const old = out->clip;
    float const row = font->height + s->row_padding, top = g.y + s->padding.y + s->border;
    float const h = g.h - 2 * (s->padding.y + s->border);
    nk_push_scissor(out, nk_rect(g.x, top, g.w, h));
    for (uint32_t i = (uint32_t)(scroll / row); i < lines && (float)i * row - scroll < h; i++) {
        char num[16];
        int const n = snprintf(num, sizeof(num), "%u", i + 1);
        float const w = Ed_TextWidth(num);
        struct nk_rect const r = nk_rect(g.x + g.w - w - s->padding.x, top + (float)i * row - scroll, w, row);
        nk_draw_text(out, r, num, n, font, nk_rgba(0, 0, 0, 0), s->text_normal);
    }
    nk_push_scissor(out, old);
}

/* A line's first byte in the script, or its end when the script has fewer lines. */
static uint32_t Ed_LineAt(uint8_t const *text, uint32_t len, uint32_t line) {
    uint32_t at = 0;
    for (uint32_t l = 1; l < line && at < len; at++) l += text[at] == '\n';
    return at;
}

void Ed_ScriptBox(struct nk_text_edit *e, float h) {
    struct nk_context *nk = ed.nk;
    struct nk_style const *s = &nk->style;
    float const gw = Ed_TextWidth(ED_GUTTER) + 2 * s->edit.padding.x, w = nk_window_get_content_region(nk).w;
    char const *text = nk_str_get_const(&e->string);
    int const len = nk_str_len_char(&e->string);
    uint32_t lines = 1;
    FOR_LOOP(i, len) lines += text[i] == '\n';
    nk_layout_row_begin(nk, NK_STATIC, h, 2);
    nk_layout_row_push(nk, gw);
    struct nk_rect const g = nk_widget_bounds(nk);
    nk_spacing(nk, 1);
    nk_layout_row_push(nk, w - gw - s->window.spacing.x);
    nk_edit_buffer(nk, NK_EDIT_BOX, e, nk_filter_default);
    nk_layout_row_end(nk);
    Ed_ScriptGutter(g, lines, e->scrollbar.y);
}

/* The Trigger Editor's window between the toolbar and the status bar: the label, then the line numbers and the text.
 * Its close box closes the module, as Close Module does. */
void Ed_ScriptFrame(void) {
    struct nk_context *nk = ed.nk;
    blobFile_t *blob = Ed_ScriptBlob();
    Ed_TrigFrame();
    float const lab = (float)ed.lay[LAY_LABEL].height;
    struct nk_rect const r = Ed_WorkspaceCenterRect();
    nk_flags const flags = NK_WINDOW_BORDER | NK_WINDOW_TITLE | NK_WINDOW_CLOSABLE | Ed_BarFlags();
    if (!ed_scr.shown || !blob) return;
    if (!ed_scr.loaded) Ed_ScriptLoad(blob);
    /* before nk_begin: a window that takes the front inside its own nk_begin is read-only for that frame, and the
     * first key typed after a dialog's OK was lost */
    if (ed_scr.focus) nk_window_set_focus(nk, "scripts"), ed_scr.focus = false;
    if (nk_begin_titled(nk, "scripts", ed_scr.text[SCR_TITLE], r, flags)) {
        struct nk_style const *s = &nk->style;
        struct nk_rect const area = nk_window_get_content_region(nk);
        float const row = s->font->height + s->edit.row_padding;
        if (ed_scr.go >= 0)
            ed_scr.edit.scrollbar.y = MAX(0.0f, (float)(ed_scr.go - 1 - ED_GO_ABOVE) * row), ed_scr.go = -1;
        nk_layout_row_dynamic(nk, lab, 1);
        nk_label(nk, ed_scr.text[SCR_CUSTOM], NK_TEXT_LEFT);
        Ed_ScriptBox(&ed_scr.edit, area.h - lab - s->window.spacing.y);
        Ed_ScriptSync(blob);
    }
    nk_end(nk);
    if (nk_window_is_closed(nk, "scripts")) Ed_CmdCloseModule();
}

/* WESTRING_COMPILE_ERROR_SING or _MULT with its %d as the number: the format is the data's, so it is not printf's. */
static cstring_t Ed_ErrorCount(char *out, size_t size, uint32_t count) {
    cstring_t const fmt = ed_scr.text[count == 1 ? SCR_ONE : SCR_MANY], at = strstr(fmt, "%d");
    if (!at) snprintf(out, size, "%s", fmt);
    else snprintf(out, size, "%.*s%u%s", (int)(at - fmt), fmt, count, at + 2);
    return out;
}

/* The script around an error's line in the dialog's view, its line marked as the list marks the error. An error in
 * common.j or Blizzard.j shows no text: the script view is war3map.j's. */
static void Ed_ScriptView(jassCheckError_t const *e, float h) {
    struct nk_context *nk = ed.nk;
    blobFile_t const *blob = Ed_ScriptBlob();
    float const lab = (float)ed.lay[LAY_LABEL].height;
    uint32_t const rows = (uint32_t)MAX(1.0f, h / lab), len = ARRAY_COUNT(blob->bytes);
    uint32_t const first = e->line > rows / 2 ? e->line - rows / 2 : 1;
    if (!nk_group_begin(nk, "scriptview", NK_WINDOW_BORDER | NK_WINDOW_NO_SCROLLBAR)) return;
    nk_layout_row_dynamic(nk, lab, 1);
    uint32_t at = e->source == ED_BASES ? Ed_LineAt(blob->bytes, len, first) : len;
    for (uint32_t l = first; at < len && l < first + rows; l++, at++) {
        char line[ED_VIEW_BYTES];
        uint32_t n = 0;
        for (; at < len && blob->bytes[at] != '\n'; at++)
            for (uint32_t k = 0; blob->bytes[at] != '\r' && k < (blob->bytes[at] == '\t' ? ED_TAB_SPACES : 1u); k++)
                if (n + 1 < sizeof(line)) line[n++] = blob->bytes[at] == '\t' ? ' ' : (char)blob->bytes[at];
        line[n] = '\0';
        if (l == e->line) nk_select_label(nk, line, NK_TEXT_LEFT, nk_true);
        else nk_label(nk, line, NK_TEXT_LEFT);
    }
    nk_group_end(nk);
}

/* ScriptErrorDialog as [ScriptErrorDialog] places it: the map, how many errors, the list of World Editor's messages,
 * the chosen error's script below it and its line at the bottom left, OK at [OKCancelButtons]' Right_Pos. OK shows
 * the window at that line. TODO: the script view between the list and BottomH is the editor's reading of the gap the
 * layout leaves there; World Editor 1.29.2's dialog is not compared. */
static void Ed_ErrorDialog(void) {
    struct nk_context *nk = ed.nk;
    edScriptLay_t const *l = &ed_scr.lay;
    float const w = (float)l->dlg.w, h = (float)l->dlg.h, b = (float)l->border;
    float const top = (float)(l->list.y + l->list.h) + b;
    uint32_t const shown = MIN(ed_scr.count, ED_MAX_ERRORS);
    jassCheckError_t const *pick = &ed_scr.errors[MIN(ed_scr.pick, shown - 1)];
    char info[ED_MAX_STRING], num[16], row[3 * ED_MAX_STRING + JASS_CHECK_NAME]; /* base, message, name, place */
    bool const up = Ed_DialogBegin("scripterrors", ed_scr.text[SCR_ERRORS], w, h);
    if (up) {
        Ed_Put((float)l->named.x, (float)l->named.y, (float)l->named.w, (float)l->named.h);
        nk_label(nk, ed.doc.path, NK_TEXT_LEFT);
        Ed_Put((float)l->info.x, (float)l->info.y, (float)l->info.w, (float)l->info.h);
        nk_label(nk, Ed_ErrorCount(info, sizeof(info), ed_scr.count), NK_TEXT_LEFT);
        Ed_Put((float)l->list.x, (float)l->list.y, w - 2 * b, (float)l->list.h);
        if (nk_group_begin(nk, "scripterrorlist", NK_WINDOW_BORDER)) {
            nk_layout_row_dynamic(nk, (float)ed.lay[LAY_LABEL].height, 1);
            FOR_LOOP(i, shown) {
                jassCheckError_t const *e = &ed_scr.errors[i];
                char place[ED_MAX_STRING];
                /* World Editor's message, then the name it is about and the trigger the line is in: the message alone
                 * ("Undeclared variable") did not say which, nor where in the triggers to look */
                Ed_ScriptPlaceText(&ed_scr.places[i], place, sizeof(place));
                snprintf(row, sizeof(row), "%s%s%s%s%s%s%s", e->source < ED_BASES ? ed_script_bases[e->source] : "",
                         e->source < ED_BASES ? ": " : "", ed_scr.messages[e->code], e->name[0] ? ": " : "", e->name,
                         place[0] ? "  - " : "", place);
                if (nk_select_label(nk, row, NK_TEXT_LEFT, i == ed_scr.pick)) ed_scr.pick = i;
            }
            nk_group_end(nk);
        }
        Ed_Put(b, top, w - 2 * b, h - (float)l->bottom - top);
        Ed_ScriptView(pick, h - (float)l->bottom - top);
        Ed_Put((float)l->linelab.x, h - (float)l->linelab.y, (float)l->linelab.w, (float)l->linelab.h);
        nk_label(nk, ed_scr.text[SCR_LINE], NK_TEXT_LEFT);
        snprintf(num, sizeof(num), "%u", pick->line);
        Ed_Put((float)l->linetxt.x, h - (float)l->linetxt.y, (float)l->linetxt.w, (float)l->linetxt.h);
        nk_label(nk, num, NK_TEXT_LEFT);
        if (Ed_Buttons(w, h, (edString_t[]){ S_OK }, 1) == 0) {
            blobFile_t const *blob = Ed_ScriptBlob();
            edScriptPlace_t const *at = &ed_scr.places[MIN(ed_scr.pick, shown - 1)];
            ed.dialog = DLG_NONE;
            /* a line in a trigger or the custom script code opens that in the Trigger Editor, where the map's script
             * is written from; else the script's own window at the line */
            bool const opened = pick->source == ED_BASES && at->trig != ED_PLACE_NONE && Ed_TrigGoto(at->trig, -1);
            if (!opened && pick->source == ED_BASES) {
                ed_scr.caret = Ed_LineAt(blob->bytes, ARRAY_COUNT(blob->bytes), pick->line), ed_scr.loaded = false;
                ed_scr.go = (int32_t)pick->line, ed_scr.edit.active = true, Ed_CmdScripts();
            }
        }
    }
    Ed_DialogEnd(up);
}

/* The editor's warning before the first edit of a map whose script World Editor writes from its GUI triggers: a
 * message box as wide as [StringDialog], growing by its MsgIncrement for each further line the text takes. */
static void Ed_GuiDialog(void) {
    edLayout_t const *s = &ed.lay[LAY_STRING];
    cstring_t const text = ed_scr.gui ? ed_scr.gui : ed_gui_string[1];
    struct nk_vec2 const pad = ed.nk->style.text.padding;
    float const w = (float)s->dlg[0], mw = w - 2 * (float)s->msg_pos[0], row = ed.nk->style.font->height + 2 * pad.y;
    /* The box takes the text's lines as nk_label_wrap sets them (each line the font's height and the text style's
     * padding twice, the box padded too, a line drawn only while it ends above the box's bottom): it was MsgIncrement
     * per line, World Editor's row, shorter than these, and the text was cut after its third line. One line more than
     * the width asks for, as words wrap before the edge. */
    float const lines = mw > 2 * pad.x ? ceilf(Ed_TextWidth(text) / (mw - 2 * pad.x)) + 1 : 1;
    float const box = MAX((float)s->msg_size[1], lines * row + 2 * pad.y + 1);
    float const h = (float)s->dlg[1] - (float)s->msg_size[1] + box;
    bool const up = Ed_DialogBegin("scriptgui", Ed_Text(S_APPNAME), w, h);
    if (up) {
        Ed_Put((float)s->msg_pos[0], (float)s->msg_pos[1], mw, box);
        nk_label_wrap(ed.nk, text);
        if (Ed_Buttons(w, h, (edString_t[]){ S_OK }, 1) == 0) ed.dialog = DLG_NONE, ed_scr.focus = true; /* typing on */
    }
    Ed_DialogEnd(up);
}

void Ed_ScriptDialog(void) {
    if (ed.dialog == DLG_TRIGGER) return Ed_TrigDialog();
    if (ed.dialog == DLG_SCRIPT_ERRORS && ed_scr.count) Ed_ErrorDialog();
    else if (ed.dialog == DLG_SCRIPT_GUI) Ed_GuiDialog();
    else ed.dialog = DLG_NONE;
}

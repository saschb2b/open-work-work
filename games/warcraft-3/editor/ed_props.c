/*
 * ed_props.c - Scenario > Map Description, Map Options, Map Size and Camera Bounds, Map Loading Screen and Map
 * Prologue Screen (docs/editor/map-properties.md): World Editor 1.29.2's Map Properties dialog on war3map.w3i.
 * UI\WorldEditLayout.txt's [MapPropsDialog], [MP_Description], [MP_Options], [FogControls], [MP_Size],
 * [MP_LoadScreen] and [MP_Prologue] place its pages, UI\WorldEditStrings.txt gives their texts, UI\WorldEditData.txt
 * their choices ([LoadingScreens], [PrologueScreens], [MapSizes], [SoundEnvironment], [TileSets], [WorldEditColors])
 * with TerrainArt\Weather.slk and UI\SoundInfo\EnvironmentSounds.slk. The dialog works on copies of the map's files
 * that Cancel drops; OK rewrites war3map.j's World Editor parts and makes one edit of the files' bytes before and
 * after (CMD_PROPS, which the Scenario dialog makes too), and none when nothing changed. A text the map keeps in
 * war3map.wts behind a TRIGSTR_ reference is edited there (w3_props.c). The Frozen Throne's fields (fog, weather,
 * sound and light environments, water tint, game data set, an imported loading screen, the prologue screen) show for
 * war3map.w3i format 25 and later, which holds them.
 */
#include "ed_scen.h"
#include "ed_dialogkeys.h"
#include "ed_resize.h"
#include "ed_mapscript.h"
#include "ed_fit.h"
#include "common/mapinfo.h"

#define ED_PROPS_TEXT 2048  // bytes; a text field's buffer: the longest text of the 187 1.29.2 maps is 426 (Blizzard
                            // TD's loading screen text); a longer one shows read-only, logged
#define ED_PROPS_NUMBER 32  // bytes; a fog number as its field shows and takes it
#define ED_TAB_PAD 12.0f    // pixels; a page tab's room beside its text
#define ED_FOG_STYLES 3     // Fog style's choices: WESTRING_FOGSTYLE_LINEAR, EXP1, EXP2, war3map.w3i's 0, 1 and 2
#define ED_DATA_SETS 3      // Game Data Set's choices: default, custom, melee, war3map.w3i's 0, 1 and 2 as the game
                            // reads them (g_local.h's wc3MapGameDataSet_t)
#define ED_FOG_NUMBERS 3    // Fog's number fields: Z start, Z end, density
#define ED_NO_SCREEN 0xFFFFFFFFu // war3map.w3i's background: no [LoadingScreens] row, the default screen

/* The dialog's pages, in its tabs' order. TODO: World Editor's Preferences page ([MP_Prefs]: sky, time of day, custom
 * data) keeps nothing in war3map.w3i and is left out. */
typedef enum { PAGE_DESC, PAGE_OPTIONS, PAGE_SIZE, PAGE_LOAD, PAGE_PROLOGUE, PAGE_COUNT } edPropPage_t;

/* The text fields, by war3map.w3i field: the page, label and field parts, the label's string, whether it takes
 * lines. */
static struct {
    edPropPage_t page;
    edPropPart_t label, edit;
    edPropString_t text;
    bool box;
} const ed_mp_fields[W3P_COUNT] = {
    [W3P_NAME] = { PAGE_DESC, MP_NAME_LABEL, MP_NAME, P_NAME, false },
    [W3P_SUGGESTED] = { PAGE_DESC, MP_SUGG_LABEL, MP_SUGG, P_SUGGESTED, false },
    [W3P_DESC] = { PAGE_DESC, MP_DESC_LABEL, MP_DESC, P_DESC, true },
    [W3P_AUTHOR] = { PAGE_DESC, MP_AUTHOR_LABEL, MP_AUTHOR, P_AUTHOR, false },
    [W3P_LOAD_TITLE] = { PAGE_LOAD, MP_LS_TITLE_LABEL, MP_LS_TITLE, P_LS_TITLE, false },
    [W3P_LOAD_SUB] = { PAGE_LOAD, MP_LS_SUB_LABEL, MP_LS_SUB, P_LS_SUBTITLE, false },
    [W3P_LOAD_TEXT] = { PAGE_LOAD, MP_LS_TEXT_LABEL, MP_LS_TEXT, P_LS_TEXT, true },
    [W3P_PROL_TITLE] = { PAGE_PROLOGUE, MP_PR_TITLE_LABEL, MP_PR_TITLE, P_PR_TITLE, false },
    [W3P_PROL_SUB] = { PAGE_PROLOGUE, MP_PR_SUB_LABEL, MP_PR_SUB, P_PR_SUBTITLE, false },
    [W3P_PROL_TEXT] = { PAGE_PROLOGUE, MP_PR_TEXT_LABEL, MP_PR_TEXT, P_PR_TEXT, true },
};

/* The map flags' checkboxes in WorldEditStrings.txt's order, each CheckH below the one before: four bits the game
 * names (common/mapinfo.h) and the item classification system (w3_props.h). */
static struct {
    edPropString_t text;
    uint32_t flag;
} const ed_mp_flags[] = {
    { P_FLAG_HIDEMINIMAP, hide_minimap_in_preview_screens },
    { P_FLAG_DARKMASK, masked_area_are_partially_visible },
    { P_FLAG_CLIFFWAVES, show_water_waves_on_cliff_shores },
    { P_FLAG_ROLLINGWAVES, show_water_waves_on_rolling_shores },
    { P_FLAG_ITEMCLASS, W3I_ITEM_CLASSES },
};

/* The files a properties edit holds, in edCopies_t's order, and their structs' sizes. */
static struct {
    cstring_t name;
    w3FileKind_t kind;
    size_t size;
} const ed_mp_files[ED_PROPS_FILES] = {
    { "war3map.w3i", W3F_W3I, sizeof(w3iFile_t) },
    { "war3map.wts", W3F_WTS, sizeof(wtsFile_t) },
    [ED_PROPS_J] = { "war3map.j", W3F_J, sizeof(blobFile_t) },
    { "war3mapUnits.doo", W3F_UNITS, sizeof(unitsFile_t) },
};

/* The Size page's arrows by war3map.w3i margin (left, right, bottom, top): the symbol of the one that moves the camera
 * bounds out and of the one that moves them in. */
static struct {
    enum nk_symbol_type grow, shrink;
} const ed_mp_sides[4] = {
    { NK_SYMBOL_TRIANGLE_LEFT, NK_SYMBOL_TRIANGLE_RIGHT },
    { NK_SYMBOL_TRIANGLE_RIGHT, NK_SYMBOL_TRIANGLE_LEFT },
    { NK_SYMBOL_TRIANGLE_DOWN, NK_SYMBOL_TRIANGLE_UP },
    { NK_SYMBOL_TRIANGLE_UP, NK_SYMBOL_TRIANGLE_DOWN },
};

/* The dialog while it is up: the copies OK makes its edit of, the text fields as edited and
 * as they opened (a field is written only when they differ), and the page's own choices. */
static struct {
    edPropPage_t page;
    edCopies_t work;
    char text[W3P_COUNT][ED_PROPS_TEXT], shown[W3P_COUNT][ED_PROPS_TEXT];
    bool fixed[W3P_COUNT];    /* read-only: a reference war3map.wts lacks, or a text past ED_PROPS_TEXT */
    char fog[ED_FOG_NUMBERS][ED_PROPS_NUMBER], fog_shown[ED_FOG_NUMBERS][ED_PROPS_NUMBER];
    bool crlf;                /* the map's war3map.wts ends its lines with CR LF */
    bool camera, bounds;      /* Modify Camera Bounds, Modify Map Bounds: what the Size page's arrows move */
    int32_t add[4];           /* tiles the arrows added at the map's left, right, bottom and top (ed_resize.c) */
    PATHSTR imports[ED_MAX_CHOICES]; /* the map's imported models, an imported loading screen's choices */
    uint32_t num_imports;
} ed_mp;

/* ------------------------------------------------------------------------------------------------ the edit */

/* The document's decoded struct of one of the dialog's files; NULL when the map keeps it as read or has none. */
static void *Ed_DocFile(uint32_t f) {
    w3MapFile_t const *file = W3Map_Find(&ed.doc.map, ed_mp_files[f].name);
    return file ? file->data : NULL;
}

/* doc takes work's contents and work the old ones, which are freed: whoever holds doc's pointer sees the new file. */
static void Ed_Take(uint32_t f, void *doc, void *work) {
    union { w3iFile_t w3i; wtsFile_t wts; blobFile_t j; unitsFile_t units; } old;
    size_t const size = ed_mp_files[f].size;
    memcpy(&old, doc, size), memcpy(doc, work, size), memcpy(work, &old, size);
    W3_FreeFile(ed_mp_files[f].kind, work);
}

/* The files as an edit left them; the Scenario dialog's change the players the Unit palette offers and may add or
 * take start locations, which drops the selection. */
void Ed_PropsApply(struct edProps const *p, bool forward) {
    FOR_LOOP(f, ED_PROPS_FILES) {
        char err[160] = "";
        void *doc = Ed_DocFile(f), *file;
        uint8_t const *bytes = p->file[f][forward].bytes;
        if (!doc || IS_ARRAY_EMPTY(p->file[f][forward].bytes)) continue;
        file = W3_DecodeFile(ed_mp_files[f].kind, bytes, ARRAY_COUNT(p->file[f][forward].bytes), &ed.doc.map.ctx, err,
                             sizeof(err));
        if (file) Ed_Take(f, doc, file);
        else fprintf(stderr, "editor: %s as %s wrote it does not read: %s\n", ed_mp_files[f].name, Ed_Text(p->name), err);
    }
    if (p->name == S_SCENARIOPROPS) Ed_UnitOpen(), ed.sel.index = -1;
    if (!IS_ARRAY_EMPTY(p->file[ED_PROPS_J][forward].bytes)) Ed_ScriptReload();
}

void Ed_PropsFree(struct edProps *p) {
    if (!p) return;
    FOR_LOOP(f, ED_PROPS_FILES) free(p->file[f][0].bytes), free(p->file[f][1].bytes);
    free(p);
}

void Ed_WorkClose(edCopies_t *w) {
    FOR_LOOP(f, ED_PROPS_FILES) W3_FreeFile(ed_mp_files[f].kind, w->file[f]), free(w->before[f].bytes);
    memset(w, 0, sizeof(*w));
}

/* A copy of a file of the document through its bytes, which w keeps as before; NULL, logged, when it does not write
 * or read back. */
static void *Ed_Copy(edCopies_t *w, uint32_t f, void const *doc) {
    char err[160] = "";
    uint8_t *bytes;
    uint32_t size;
    if (!W3_EncodeFile(ed_mp_files[f].kind, doc, &bytes, &size, err, sizeof(err)))
        return Ed_Fail(S_ERROR_SYSTEM, ed_mp_files[f].name, "%s", err), NULL;
    w->before[f].bytes = bytes, ARRAY_COUNT(w->before[f].bytes) = size;
    void *copy = W3_DecodeFile(ed_mp_files[f].kind, bytes, size, &ed.doc.map.ctx, err, sizeof(err));
    if (!copy) Ed_Fail(S_ERROR_SYSTEM, ed_mp_files[f].name, "%s", err);
    return copy;
}

bool Ed_WorkOpen(edCopies_t *w) {
    memset(w, 0, sizeof(*w));
    FOR_LOOP(f, ED_PROPS_FILES) {
        void const *doc = Ed_DocFile(f);
        if (doc && !(w->file[f] = Ed_Copy(w, f, doc))) return Ed_WorkClose(w), false;
    }
    return true;
}

/* war3map.j's World Editor parts from the copy of war3map.w3i and the map's other files (ed_mapscript.c). A script
 * in another form stays as it is; either way the status bar says so once a map, naming the parts. A map without a
 * script is left for the save, which writes the whole one. TODO: World Editor 1.29.2 has no string for a script it
 * did not write: the status bar shows WESTRING_CUSTOMSCRIPT with war3map.j. */
static void Ed_WorkScript(edCopies_t *w) {
    w3Text_t out = { 0 };
    if (!w->j) return (void)fprintf(stderr, "editor: %s has no war3map.j the codecs read; it was not updated\n", ed.doc.path);
    if (!ARRAY_COUNT(w->j->bytes)) return;
    w3JassResult_t const r = Ed_MapScriptParts(w->w3i, w->j->bytes, ARRAY_COUNT(w->j->bytes), &out);
    if (r.changed) free(w->j->bytes), w->j->bytes = (uint8_t *)out.text, ARRAY_COUNT(w->j->bytes) = out.len;
    else W3_TextFree(&out);
    Ed_MapScriptTell(r);
}

bool Ed_WorkOK(edCopies_t *w, edString_t name) {
    edBytes_t after[ED_PROPS_FILES] = { 0 };
    struct edProps *p = calloc(1, sizeof(*p));
    bool same = true;
    if (!p) return Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for an edit"), false;
    if (w->w3i && ed.doc.w3e) Ed_WorkScript(w);
    FOR_LOOP(f, ED_PROPS_FILES) {
        char err[160] = "";
        if (!w->file[f] ||
            W3_EncodeFile(ed_mp_files[f].kind, w->file[f], &after[f].bytes, &ARRAY_COUNT(after[f].bytes), err, sizeof(err)))
            continue;
        Ed_Fail(S_ERROR_SYSTEM, ed_mp_files[f].name, "%s", err);
        FOR_LOOP(k, f) free(after[k].bytes);
        return free(p), false;
    }
    p->name = name;
    FOR_LOOP(f, ED_PROPS_FILES) {
        uint32_t const n = ARRAY_COUNT(after[f].bytes);
        if (!w->file[f] || (n == ARRAY_COUNT(w->before[f].bytes) && (!n || !memcmp(after[f].bytes, w->before[f].bytes, n)))) {
            free(after[f].bytes);
            continue;
        }
        p->file[f][0] = w->before[f], p->file[f][1] = after[f], w->before[f] = (edBytes_t){ 0 }, same = false;
    }
    if (same) return Ed_PropsFree(p), Ed_WorkClose(w), true;
    FOR_LOOP(f, ED_PROPS_FILES)
        if (!IS_ARRAY_EMPTY(p->file[f][1].bytes)) Ed_Take(f, Ed_DocFile(f), w->file[f]), w->file[f] = NULL;
    Ed_WorkClose(w);
    Ed_Push(&(edCmd_t){ .kind = CMD_PROPS, .rec.props = p });
    if (name == S_SCENARIOPROPS) Ed_UnitOpen(), ed.sel.index = -1;
    /* The script window shows the rewritten war3map.j: without it, its old text read as typing put the old script back
     * as an edit of its own (ed_script.c's Ed_ScriptSync). */
    if (!IS_ARRAY_EMPTY(p->file[ED_PROPS_J][1].bytes)) Ed_ScriptReload();
    return true;
}

/* The dialog goes down; its copies go with it. */
static void Ed_PropsClose(void) {
    Ed_WorkClose(&ed_mp.work);
    ed.dialog = DLG_NONE;
}

bool Ed_HasProps(void) { return ed.doc.open && ed.doc.w3i && ed.doc.w3e; }

/* A text as its field shows it: the file's CR LF as one line break. False when it does not fit the field. */
static bool Ed_Shown(char *out, cstring_t text) {
    size_t n = 0;
    for (; *text && n + 1 < ED_PROPS_TEXT; text++)
        if (text[0] != '\r' || text[1] != '\n') out[n++] = *text;
    out[n] = '\0';
    return !*text;
}

/* A field's text as the map keeps it: each line break CR LF where the map's war3map.wts has them. */
static void Ed_Kept(char *out, size_t size, cstring_t text) {
    size_t n = 0;
    for (; *text && n + 2 < size; text++) {
        if (*text == '\n' && ed_mp.crlf) out[n++] = '\r';
        out[n++] = *text;
    }
    out[n] = '\0';
}

/* The map's imported models, the choices of an imported loading screen; the screen it has comes first when the import
 * list lacks it. A file under war3mapImported\ (flags 5 and 8) has that folder before its path. TODO: whether World
 * Editor 1.29.2 lists models only is not compared. */
static void Ed_ListImports(void) {
    impFile_t const *imp = W3Map_Find(&ed.doc.map, "war3map.imp") ? W3Map_Find(&ed.doc.map, "war3map.imp")->data : NULL;
    cstring_t const model = ed_mp.work.w3i->loadModel;
    ed_mp.num_imports = 0;
    if (model && *model) snprintf(ed_mp.imports[ed_mp.num_imports++], sizeof(PATHSTR), "%s", model);
    FOR_LOOP(i, imp ? ARRAY_COUNT(imp->files) : 0) {
        impEntry_t const *e = &imp->files[i];
        char *at = ed_mp.imports[MIN(ed_mp.num_imports, ED_MAX_CHOICES - 1)];
        size_t const len = e->path ? strlen(e->path) : 0;
        if (len < 4 || (strcasecmp(e->path + len - 4, ".mdx") && strcasecmp(e->path + len - 4, ".mdl"))) continue;
        snprintf(at, sizeof(PATHSTR), "%s%s", e->flags == 5 || e->flags == 8 ? "war3mapImported\\" : "", e->path);
        if (ed_mp.num_imports == ED_MAX_CHOICES)
            fprintf(stderr, "editor: more than %d imported models\n", ED_MAX_CHOICES);
        else if (!model || strcasecmp(at, model)) ed_mp.num_imports++;
    }
}

/* The dialog on a page, with copies of the map's files; each text field as the map shows it, read-only when
 * it names a war3map.wts entry the file lacks (the reference is kept) or does not fit its field (both logged). */
static void Ed_PropsOpen(edPropPage_t page) {
    memset(&ed_mp, 0, sizeof(ed_mp));
    ed_mp.page = page;
    if (!Ed_WorkOpen(&ed_mp.work) || !ed_mp.work.w3i) return Ed_PropsClose();
    if (ed_mp.work.wts)
        FOR_EACH_ARRAY(wtsString_t, s, ed_mp.work.wts->strings) ed_mp.crlf |= s->close && *s->close == '\r';
    FOR_LOOP(t, W3P_COUNT) {
        cstring_t const value = *W3_PropText(ed_mp.work.w3i, t);
        bool const lost = value && !strncmp(value, "TRIGSTR_", 8) && W3_TrigStr(ed_mp.work.wts, value) < 0;
        bool const fits = Ed_Shown(ed_mp.shown[t], W3_TextOf(ed_mp.work.wts, value));
        ed_mp.fixed[t] = lost || !fits;
        if (lost) fprintf(stderr, "editor: %s's %s is %s, which its war3map.wts lacks\n", ed.doc.path,
                          w3_prop_texts[t].key, value);
        if (!fits) fprintf(stderr, "editor: %s's %s is longer than its field; it is shown read-only\n", ed.doc.path,
                           w3_prop_texts[t].key);
        memcpy(ed_mp.text[t], ed_mp.shown[t], sizeof(ed_mp.text[t]));
    }
    float const *fog[ED_FOG_NUMBERS] = { &ed_mp.work.w3i->fogStart, &ed_mp.work.w3i->fogEnd, &ed_mp.work.w3i->fogDense };
    FOR_LOOP(i, ED_FOG_NUMBERS) snprintf(ed_mp.fog_shown[i], ED_PROPS_NUMBER, "%g", *fog[i]);
    memcpy(ed_mp.fog, ed_mp.fog_shown, sizeof(ed_mp.fog));
    Ed_ListImports();
    ed.dialog = DLG_MAPPROPS;
}

void Ed_CmdMapDescription(void) { Ed_PropsOpen(PAGE_DESC); }
void Ed_CmdMapOptions(void) { Ed_PropsOpen(PAGE_OPTIONS); }
void Ed_CmdMapSize(void) { Ed_PropsOpen(PAGE_SIZE); }
void Ed_CmdLoadScreen(void) { Ed_PropsOpen(PAGE_LOAD); }
void Ed_CmdPrologue(void) { Ed_PropsOpen(PAGE_PROLOGUE); }

/* The fields as edited go into the copies: each text that changed (into its war3map.wts entry, or a new one for a field
 * that was empty), each fog number that changed. False, logged, when memory ran out. */
static bool Ed_PropsWrite(void) {
    bool ok = true;
    float *fog[ED_FOG_NUMBERS] = { &ed_mp.work.w3i->fogStart, &ed_mp.work.w3i->fogEnd, &ed_mp.work.w3i->fogDense };
    FOR_LOOP(t, W3P_COUNT) {
        static char kept[2 * ED_PROPS_TEXT];
        if (ed_mp.fixed[t] || !strcmp(ed_mp.text[t], ed_mp.shown[t])) continue;
        Ed_Kept(kept, sizeof(kept), ed_mp.text[t]);
        ok &= W3_SetText(W3_PropText(ed_mp.work.w3i, t), ed_mp.work.wts, kept);
    }
    FOR_LOOP(i, ED_FOG_NUMBERS) if (strcmp(ed_mp.fog[i], ed_mp.fog_shown[i])) *fog[i] = strtof(ed_mp.fog[i], NULL);
    if (!ok) Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for the map's texts");
    return ok;
}

/* OK: the fields go into the copies, war3map.w3i says its properties were opened, and the copies make the edit. Other
 * map bounds resize the map (ed_resize.c), and so do other camera margins where the map can be resized: the terrain's
 * map edge follows them. A map that cannot (a file kept as read, logged at Open) keeps its map edge. */
static void Ed_PropsOK(void) {
    cstring_t why;
    int32_t const *add = ed_mp.add;
    bool const moved = memcmp(ed_mp.work.w3i->margins, ed.doc.w3i->margins, sizeof(ed.doc.w3i->margins));
    bool const sized = add[0] || add[1] || add[2] || add[3] || (moved && Ed_CanResize(&why));
    if (!Ed_PropsWrite()) return;
    ed_mp.work.w3i->flags |= map_properties_menu_opened_at_least_once_since_map_creation;
    if (sized ? Ed_ResizeOK(&ed_mp.work, add) : Ed_WorkOK(&ed_mp.work, S_MAPPROPS)) Ed_PropsClose();
}

/* ------------------------------------------------------------------------------------------------ the dialog */

/* A part in the dialog's client area (ed_props_data.c adds the origins). */
static struct nk_rect Ed_MP(edPropPart_t p) {
    edRect_t const r = edp.parts[p];
    return nk_rect((float)r.x, (float)r.y, (float)r.w, (float)r.h);
}

static void Ed_PutRect(struct nk_rect r) { Ed_Put(r.x, r.y, r.w, r.h); }

/* A label at part p, at least its text wide (TODO: the layout's widths are for World Editor's font, Windows' MS Sans
 * Serif, narrower than the editor's; a text they cut would not show whole), a label high when the part has no size. */
static void Ed_MPLabel(edPropPart_t p, cstring_t text) {
    struct nk_rect r = Ed_MP(p);
    r.w = MAX(r.w, Ed_TextWidth(text)), r.h = r.h ? r.h : (float)ed.lay[LAY_LABEL].height;
    Ed_PutRect(r);
    nk_label(ed.nk, text, NK_TEXT_LEFT);
}

/* A checkbox or radio button's rectangle at r: at least its text and box wide (as Ed_MPLabel), h high when the layout
 * gives it no size. */
static struct nk_rect Ed_Boxed(struct nk_rect r, cstring_t text, float h) {
    r.w = MAX(r.w, Ed_TextWidth(text) + ED_CHECK_W), r.h = r.h ? r.h : h;
    return r;
}

/* A checkbox on bit flag of flags at r; true when it was clicked. */
static bool Ed_MPCheck(struct nk_rect r, edPropString_t text, uint32_t *flags, uint32_t flag) {
    unsigned int bits = *flags;
    Ed_PutRect(Ed_Boxed(r, edp.text[text], (float)ed.lay[LAY_LABEL].height));
    bool const hit = nk_checkbox_flags_label(ed.nk, edp.text[text], &bits, flag);
    *flags = bits;
    return hit;
}

/* A radio button at part p; true when it was clicked while not chosen. */
static bool Ed_MPRadio(edPropPart_t p, edPropString_t text, bool chosen, bool can) {
    Ed_PutRect(Ed_Boxed(Ed_MP(p), edp.text[text], (float)ed.lay[LAY_LABEL].height));
    if (!can) Ed_Grey(true);
    bool const hit = nk_option_label(ed.nk, edp.text[text], chosen) && !chosen;
    if (!can) Ed_Grey(false);
    return hit && can;
}

/* A drop-down at part p, greyed while it cannot be used; the row picked, else -1. */
static int32_t Ed_MPMenu(edPropPart_t p, cstring_t const *names, uint32_t count, uint32_t chosen, bool can) {
    if (!can) Ed_Grey(true);
    int32_t const hit = Ed_Combo(Ed_MP(p), names, count, chosen);
    if (!can) Ed_Grey(false);
    return can ? hit : -1;
}

/* A push button at part p that World Editor's colour chooser is behind; greyed. TODO: Windows' colour dialog is not
 * World Editor's data; the colours are kept as the map has them. */
static void Ed_MPColor(edPropPart_t button, edPropPart_t image, edPropString_t text, uint8_t const rgba[4]) {
    struct nk_rect const r = nk_layout_space_rect_to_screen(ed.nk, Ed_MP(image));
    Ed_PutRect(Ed_MP(button));
    Ed_Grey(true);
    nk_button_label(ed.nk, edp.text[text]);
    Ed_Grey(false);
    nk_fill_rect(nk_window_get_canvas(ed.nk), r, 0, nk_rgba(rgba[0], rgba[1], rgba[2], 255));
}

/* A text field of war3map.w3i: its label and its field, read-only when it is fixed. */
static void Ed_MPField(w3PropText_t t) {
    /* A box takes no Tab: Tab leaves it for the next field (ed_dialogkeys.c); it typed four spaces. */
    nk_flags flags = ed_mp_fields[t].box ? NK_EDIT_BOX & ~(nk_flags)NK_EDIT_ALLOW_TAB : NK_EDIT_FIELD;
    flags |= ed_mp.fixed[t] ? NK_EDIT_READ_ONLY : 0;
    Ed_MPLabel(ed_mp_fields[t].label, edp.text[ed_mp_fields[t].text]);
    Ed_PutRect(Ed_MP(ed_mp_fields[t].edit));
    nk_edit_string_zero_terminated(ed.nk, flags, ed_mp.text[t], ED_PROPS_TEXT, NULL);
    if (ed_mp_fields[t].box) Ed_FieldMark(FIELD_LINES);
    if (ed_mp.fixed[t]) Ed_FieldMark(FIELD_READONLY);
}

static void Ed_MPFields(edPropPage_t page) {
    FOR_LOOP(t, W3P_COUNT) if (ed_mp_fields[t].page == page) Ed_MPField(t);
}

/* Description: name, suggested players, description, author; whether The Frozen Throne is needed (war3map.w3i's flag;
 * TODO: World Editor's reasons below it are its code's), the map's saves and the editor version that saved it. */
static void Ed_PageDesc(w3iFile_t const *w) {
    char ver[2][ED_PROPS_KEY];
    Ed_MPFields(PAGE_DESC);
    Ed_MPLabel(MP_EXP_LABEL, edp.text[P_EXPANSION]);
    Ed_MPLabel(MP_EXP_YESNO, Ed_Text(w->flags & W3I_EXPANSION ? S_YES : S_NO));
    snprintf(ver[0], sizeof(ver[0]), "%u", w->saves), snprintf(ver[1], sizeof(ver[1]), "%u", w->editor);
    Ed_MPLabel(MP_VER_LABEL, edp.text[P_MAPVERSION]);
    Ed_MPLabel(MP_VER, ver[0]);
    Ed_MPLabel(MP_EDVER_LABEL, edp.text[P_EDITORVERSION]);
    Ed_MPLabel(MP_EDVER, ver[1]);
}

/* The choice of a list whose value is v, else 0. */
static uint32_t Ed_Chosen(edChoice_t const *c, uint32_t n, uint32_t v) {
    FOR_LOOP(i, n) if (c[i].value == v) return i;
    return 0;
}

static uint32_t Ed_ChosenId(edChoice_t const *c, uint32_t n, cstring_t id) {
    FOR_LOOP(i, n) if (id && !strcmp(c[i].id, id)) return i;
    return 0;
}

static void Ed_SetString(char **at, cstring_t text) {
    char *copy = strdup(text);
    if (copy) free(*at), *at = copy;
    else Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for a map property");
}

/* Terrain fog (the flag), its style, Z start, Z end and density, its colour; greyed without the flag. */
static void Ed_Fog(w3iFile_t *w) {
    cstring_t const styles[ED_FOG_STYLES] = { edp.text[P_FOG_LINEAR], edp.text[P_FOG_EXP1], edp.text[P_FOG_EXP2] };
    edPropPart_t const edits[ED_FOG_NUMBERS] = { MP_FOG_START, MP_FOG_END, MP_FOG_DENSE };
    edPropPart_t const labels[ED_FOG_NUMBERS] = { MP_FOG_START_LABEL, MP_FOG_END_LABEL, MP_FOG_DENSE_LABEL };
    edPropString_t const texts[ED_FOG_NUMBERS] = { P_FOGZSTART, P_FOGZEND, P_FOGDENSITY };
    bool const on = w->flags & W3I_TERRAIN_FOG;
    Ed_MPCheck(Ed_MP(MP_FOG_CHECK), P_USEFOG, &w->flags, W3I_TERRAIN_FOG);
    if (!on) Ed_Grey(true);
    Ed_MPLabel(MP_FOG_STYLE_LABEL, edp.text[P_FOGSTYLE]);
    int32_t const style = Ed_Combo(Ed_MP(MP_FOG_STYLE_MENU), styles, ED_FOG_STYLES, w->fogStyle);
    if (style >= 0 && on) w->fogStyle = (uint32_t)style;
    FOR_LOOP(i, ED_FOG_NUMBERS) {
        Ed_MPLabel(labels[i], edp.text[texts[i]]);
        Ed_PutRect(Ed_MP(edits[i]));
        nk_edit_string_zero_terminated(ed.nk, NK_EDIT_FIELD, ed_mp.fog[i], ED_PROPS_NUMBER, nk_filter_float);
    }
    Ed_MPLabel(MP_FOG_COLOR_LABEL, edp.text[P_FOGCOLOR]);
    if (!on) Ed_Grey(false);
    Ed_MPColor(MP_FOG_COLOR_BUTTON, MP_FOG_COLOR_IMAGE, P_SETFOGCOLOR, w->fogColor);
}

/* Global weather, a custom sound environment and a custom light environment: a checkbox and its menu each. Checked,
 * the weather takes Weather.slk's first effect, the sound [SoundEnvironment]'s for the map's tileset, the light the
 * map's tileset. TODO: World Editor 1.29.2's first choices are not compared. */
static void Ed_Environments(w3iFile_t *w) {
    cstring_t names[ED_MAX_CHOICES + ED_MAX_TILESETS];
    uint32_t on;
    on = w->weather != 0;
    if (Ed_MPCheck(Ed_MP(MP_WEATHER_CHECK), P_USEWEATHER, &on, 1))
        w->weather = on && edp.num_weather ? edp.weather[0].value : 0;
    FOR_LOOP(i, edp.num_weather) names[i] = edp.weather[i].name;
    uint32_t const sky = Ed_Chosen(edp.weather, edp.num_weather, w->weather);
    int32_t hit = Ed_MPMenu(MP_WEATHER_MENU, names, edp.num_weather, sky, on);
    if (hit >= 0) w->weather = edp.weather[hit].value;
    on = w->soundEnv && *w->soundEnv;
    if (Ed_MPCheck(Ed_MP(MP_SOUND_CHECK), P_SOUNDENV, &on, 1)) {
        uint32_t const d = Ed_Chosen(edp.defaults, edp.num_defaults, w->ground);
        cstring_t const id = edp.num_defaults ? edp.defaults[d].id : edp.num_sounds ? edp.sounds[0].id : "";
        Ed_SetString(&w->soundEnv, on ? id : "");
    }
    FOR_LOOP(i, edp.num_sounds) names[i] = edp.sounds[i].name;
    hit = Ed_MPMenu(MP_SOUND_MENU, names, edp.num_sounds, Ed_ChosenId(edp.sounds, edp.num_sounds, w->soundEnv), on);
    if (hit >= 0) Ed_SetString(&w->soundEnv, edp.sounds[hit].id);
    on = w->light != 0;
    if (Ed_MPCheck(Ed_MP(MP_LIGHT_CHECK), P_LIGHTENV, &on, 1)) w->light = on ? w->ground : 0;
    uint32_t light = 0;
    FOR_LOOP(i, ed.num_tilesets) names[i] = ed.tilesets[i].name, light = ed.tilesets[i].id == w->light ? i : light;
    hit = Ed_MPMenu(MP_LIGHT_MENU, names, ed.num_tilesets, light, on);
    if (hit >= 0) w->light = ed.tilesets[hit].id;
}

/* Options: the map flags; in The Frozen Throne's format also the fog, the environments, the water tint and the game
 * data set (DEFAULT, CUSTOM_V1, MELEE_V1 as 0, 1, 2; -1, which the game takes as the default, shows the default).
 * TODO: World Editor 1.29.2's data set menu, which offers V0 strings too, is not compared. */
static void Ed_PageOptions(w3iFile_t *w) {
    struct nk_rect const checks = Ed_MP(MP_CHECKS);
    cstring_t const sets[ED_DATA_SETS] = { edp.text[P_DATASET_DEFAULT], edp.text[P_DATASET_CUSTOM],
                                           edp.text[P_DATASET_MELEE] };
    float const h = (float)edp.values[MPV_CHECK_H];
    Ed_MPLabel(MP_OPT_LABEL, edp.text[P_OPTIONS]);
    FOR_LOOP(i, sizeof(ed_mp_flags) / sizeof(*ed_mp_flags))
    {
        struct nk_rect const r = nk_rect(checks.x, checks.y + (float)i * h, 0, h);
        Ed_MPCheck(r, ed_mp_flags[i].text, &w->flags, ed_mp_flags[i].flag);
    }
    if (w->format < 25) return;
    Ed_Fog(w);
    Ed_Environments(w);
    Ed_MPCheck(Ed_MP(MP_WATER_CHECK), P_WATERCOLOR, &w->flags, W3I_WATER_TINT);
    Ed_MPColor(MP_WATER_BUTTON, MP_WATER_IMAGE, P_WATERCOLOR_SET, w->water);
    Ed_MPLabel(MP_DATASET_LABEL, edp.text[P_GAMEDATASET]);
    uint32_t const cur = w->dataset < ED_DATA_SETS ? w->dataset : 0;
    int32_t const set = Ed_MPMenu(MP_DATASET_MENU, sets, ED_DATA_SETS, cur, true);
    if (set >= 0 && (w->dataset < ED_DATA_SETS || set)) w->dataset = (uint32_t)set;
}

/* A side's arrow moves it by d tiles (below 0: outwards): the camera margin while Modify Camera Bounds is on, as long
 * as it stays a margin, or the map's own edge while Modify Map Bounds is on; either way as long as the camera bounds
 * that follow stay in order. True when it can, and with move it does. */
static bool Ed_MoveSide(w3iFile_t *w, uint32_t side, int32_t d, bool move) {
    w3iFile_t t = *w;
    int32_t add[4];
    memcpy(add, ed_mp.add, sizeof(add));
    if (ed_mp.bounds) add[side] -= d;
    else if (ed_mp.camera && w->margins[side] + d >= 0) t.margins[side] += d;
    else return false;
    w3eFile_t const e = Ed_Resized(add);
    if ((int32_t)e.width < 2 || (int32_t)e.height < 2) return false;
    W3_CameraBounds(&t, &e);
    if (t.camera[0] >= t.camera[2] || t.camera[1] >= t.camera[3]) return false;
    if (!move) return true;
    memcpy(ed_mp.add, add, sizeof(add)), memcpy(w->margins, t.margins, sizeof(t.margins));
    W3_CameraBounds(w, &e);
    return true;
}

/* The Size page's image at img (screen): the terrain as the arrows leave it scaled into it, the border overlay
 * ([WorldEditColors]) over the margins, the terrain the arrows added in MapSizeDlg_NewTerrain and the camera bounds'
 * outline. TODO: World Editor draws the minimap under them; the editor has none yet. */
static void Ed_SizeImage(w3iFile_t const *w, struct nk_rect img) {
    w3eFile_t const resized = Ed_Resized(ed_mp.add), *e = &resized;
    int32_t const *add = ed_mp.add;
    struct nk_command_buffer *c = nk_window_get_canvas(ed.nk);
    float const fw = (float)(e->width - 1), fh = (float)(e->height - 1), k = img.w / MAX(fw, fh);
    float const l = (w->camera[0] - e->center[0]) / TILE_SIZE, b = (w->camera[1] - e->center[1]) / TILE_SIZE;
    float const r = (w->camera[2] - e->center[0]) / TILE_SIZE, t = (w->camera[3] - e->center[1]) / TILE_SIZE;
    struct nk_rect const map = nk_rect(img.x + (img.w - fw * k) / 2, img.y + (img.h - fh * k) / 2, fw * k, fh * k);
    nk_fill_rect(c, map, 0, edp.border);
    float const px = map.x + (float)w->margins[0] * k, py = map.y + (float)w->margins[3] * k;
    nk_fill_rect(c, nk_rect(px, py, (float)w->width * k, (float)w->height * k), 0, ed.nk->style.window.background);
    float const al = (float)MAX(add[0], 0) * k, ar = (float)MAX(add[1], 0) * k, ab = (float)MAX(add[2], 0) * k;
    if (al > 0) nk_fill_rect(c, nk_rect(map.x, map.y, al, map.h), 0, edp.fresh);
    if (ar > 0) nk_fill_rect(c, nk_rect(map.x + map.w - ar, map.y, ar, map.h), 0, edp.fresh);
    if (ab > 0) nk_fill_rect(c, nk_rect(map.x + al, map.y + map.h - ab, map.w - al - ar, ab), 0, edp.fresh);
    if (add[3] > 0) nk_fill_rect(c, nk_rect(map.x + al, map.y, map.w - al - ar, (float)add[3] * k), 0, edp.fresh);
    nk_stroke_rect(c, nk_rect(map.x + l * k, map.y + (fh - t) * k, (r - l) * k, (t - b) * k), 0, 1, edp.camera);
}

/* Each side's two arrows beside the image (the left and right ones one above the other, the bottom and top ones side by
 * side), ArrowSpace off it, and its margin in a BorderLabel beyond them. TODO: World Editor's own spots for the labels
 * are its code's; these are the layout's sizes put next to the arrows. */
static void Ed_SizeSides(w3iFile_t *w, struct nk_rect I) {
    float const a = (float)edp.values[MPV_ARROW], g = (float)edp.values[MPV_ARROW_GAP];
    float const bw = (float)edp.parts[MP_BORDER_LABEL].w, bh = (float)edp.parts[MP_BORDER_LABEL].h;
    float const cx = I.x + I.w / 2, cy = I.y + I.h / 2;
    float const ax[4] = { I.x - g - a, I.x + I.w + g, cx - a, cx - a };
    float const ay[4] = { cy - a, cy - a, I.y + I.h + g, I.y - g - a };
    float const lx[4] = { ax[0] - g - bw, ax[1] + a + g, cx + a + g, cx + a + g };
    float const ly[4] = { cy - bh / 2, cy - bh / 2, ay[2], I.y - g - bh };
    FOR_LOOP(i, 4) {
        char margin[ED_PROPS_KEY];
        FOR_LOOP(k, 2) {
            int32_t const d = k ? 1 : -1;
            float const off = (float)k * a;
            struct nk_rect const r = nk_rect(ax[i] + (i >= 2 ? off : 0), ay[i] + (i < 2 ? off : 0), a, a);
            bool const can = Ed_MoveSide(w, i, d, false);
            Ed_PutRect(r);
            if (!can) Ed_Grey(true);
            bool const hit = nk_button_symbol(ed.nk, k ? ed_mp_sides[i].shrink : ed_mp_sides[i].grow);
            if (!can) Ed_Grey(false);
            if (nk_input_is_mouse_hovering_rect(&ed.nk->input, nk_layout_space_rect_to_screen(ed.nk, r)))
                Ed_Tooltip(edp.text[k ? P_ADJUST_SUB : P_ADJUST_ADD]);
            if (hit && can) Ed_MoveSide(w, i, d, true);
        }
        snprintf(margin, sizeof(margin), "%d", w->margins[i]);
        Ed_Put(lx[i], ly[i], bw, bh);
        nk_label(ed.nk, margin, i ? NK_TEXT_LEFT : NK_TEXT_RIGHT);
    }
}

/* The [MapSizes] name of a playable area: the first row whose area is at least as large. TODO: whether World Editor
 * counts tiles or vertices, and its name past the last row, are not compared. */
cstring_t Ed_SizeName(uint32_t area) {
    FOR_LOOP(i, edp.num_sizes) if (area <= edp.sizes[i].value) return edp.sizes[i].name;
    return edp.num_sizes ? edp.sizes[edp.num_sizes - 1].name : "";
}

/* Size and camera bounds: the image with its arrows, Modify Camera Bounds and Modify Map Bounds (the arrows move the
 * one that is on: each takes the other off; TODO: whether World Editor lets both be on is not compared), the map's
 * size name and its playable and full sizes as the arrows leave them. Modify Map Bounds is greyed on a map that
 * cannot be resized (Ed_CanResize; the log says why when it is opened). */
static void Ed_PageSize(w3iFile_t *w) {
    struct nk_rect const c = Ed_MP(MP_CENTER);
    float const s = (float)edp.values[MPV_IMAGE], h = (float)ed.lay[LAY_LABEL].height;
    struct nk_rect const img = nk_rect(c.x - s / 2, c.y - s / 2, s, s);
    char play[2 * ED_PROPS_KEY], full[2 * ED_PROPS_KEY];
    w3eFile_t const e = Ed_Resized(ed_mp.add);
    cstring_t why;
    bool const fixed = !Ed_CanResize(&why);
    snprintf(play, sizeof(play), "%u x %u", w->width, w->height);
    snprintf(full, sizeof(full), "%u x %u", e.width - 1, e.height - 1);
    Ed_SizeImage(w, nk_layout_space_rect_to_screen(ed.nk, img));
    Ed_SizeSides(w, img);
    Ed_PutRect(Ed_Boxed(Ed_MP(MP_CAMERA_CHECK), edp.text[P_MODIFYCAMERABOUNDS], h));
    if (nk_checkbox_label(ed.nk, edp.text[P_MODIFYCAMERABOUNDS], &ed_mp.camera) && ed_mp.camera) ed_mp.bounds = false;
    Ed_PutRect(Ed_Boxed(Ed_MP(MP_BOUNDS_CHECK), edp.text[P_MODIFYMAPBOUNDS], h));
    if (fixed) Ed_Grey(true);
    if (nk_checkbox_label(ed.nk, edp.text[P_MODIFYMAPBOUNDS], &ed_mp.bounds) && ed_mp.bounds) ed_mp.camera = false;
    if (fixed) ed_mp.bounds = false, Ed_Grey(false);
    Ed_MPLabel(MP_SIZE_LABEL, edp.text[P_MAPSIZE]);
    Ed_MPLabel(MP_SIZE_DESC, edp.text[P_SIZE]);
    Ed_MPLabel(MP_SIZE_TEXT, Ed_SizeName(w->width * w->height));
    Ed_MPLabel(MP_PLAY_LABEL, edp.text[P_PLAYABLE]);
    Ed_MPLabel(MP_PLAY, play);
    Ed_MPLabel(MP_FULL_LABEL, edp.text[P_FULL]);
    Ed_MPLabel(MP_FULL, full);
}

/* The rows of a screen list a map of format may use: The Frozen Throne's only from format 25 on. TODO: World Editor
 * 1.29.2's list for a Reign of Chaos map is not compared. */
static uint32_t Ed_Screens(edScreen_t const *s, uint32_t n, uint32_t format, cstring_t *names, uint32_t *rows) {
    uint32_t count = 0;
    FOR_LOOP(i, n) if (format >= 25 || !s[i].tft) names[count] = s[i].name, rows[count++] = i;
    return count;
}

static uint32_t Ed_Row(uint32_t const *rows, uint32_t n, uint32_t row) {
    FOR_LOOP(i, n) if (rows[i] == row) return i;
    return 0;
}

/* Loading screen: the default screen (war3map.w3i's background -1 and no model), a campaign screen ([LoadingScreens]'
 * row as background, which the game reads in both formats: hud_loading.c) or, from format 25, an imported model;
 * then its title, subtitle and text. */
static void Ed_PageLoad(w3iFile_t *w) {
    cstring_t names[ED_MAX_SCREENS], imports[ED_MAX_CHOICES];
    uint32_t rows[ED_MAX_SCREENS];
    uint32_t const n = Ed_Screens(edp.screens, edp.num_screens, w->format, names, rows);
    bool const tft = w->format >= 25, model = tft && w->loadModel && *w->loadModel;
    bool const campaign = !model && w->background != ED_NO_SCREEN;
    FOR_LOOP(i, ed_mp.num_imports) imports[i] = ed_mp.imports[i];
    Ed_MPLabel(MP_LS_LABEL, edp.text[P_LS_GRAPHIC]);
    if (Ed_MPRadio(MP_LS_DEFAULT, P_LS_DEFAULT, !model && !campaign, true))
        w->background = ED_NO_SCREEN, tft ? Ed_SetString(&w->loadModel, "") : (void)0;
    if (Ed_MPRadio(MP_LS_CUSTOM, P_LS_CAMPAIGN, campaign, n > 0))
        w->background = rows[0], tft ? Ed_SetString(&w->loadModel, "") : (void)0;
    int32_t hit = Ed_MPMenu(MP_LS_CUSTOM_MENU, names, n, Ed_Row(rows, n, w->background), campaign);
    if (hit >= 0) w->background = rows[hit];
    if (Ed_MPRadio(MP_LS_IMPORT, P_LS_IMPORT, model, tft && ed_mp.num_imports > 0))
        w->background = ED_NO_SCREEN, Ed_SetString(&w->loadModel, imports[0]);
    uint32_t chosen = 0;
    FOR_LOOP(i, ed_mp.num_imports) chosen = model && !strcasecmp(imports[i], w->loadModel) ? i : chosen;
    hit = Ed_MPMenu(MP_LS_IMPORT_MENU, imports, ed_mp.num_imports, chosen, model);
    if (hit >= 0) Ed_SetString(&w->loadModel, imports[hit]);
    Ed_MPFields(PAGE_LOAD);
}

/* Prologue screen: from format 25, the default screen (no model) or a [PrologueScreens] row's model; then its title,
 * subtitle and text. TODO: what World Editor writes for a campaign prologue screen is not compared (no 1.29.2 map has
 * one). */
static void Ed_PagePrologue(w3iFile_t *w) {
    cstring_t names[ED_MAX_CHOICES];
    uint32_t rows[ED_MAX_CHOICES], chosen = 0;
    uint32_t const n = Ed_Screens(edp.prologues, edp.num_prologues, w->format, names, rows);
    bool const tft = w->format >= 25, campaign = tft && w->prolModel && *w->prolModel;
    FOR_LOOP(i, n) chosen = campaign && !strcasecmp(edp.prologues[rows[i]].model, w->prolModel) ? i : chosen;
    Ed_MPLabel(MP_PR_LABEL, edp.text[P_PR_GRAPHIC]);
    if (Ed_MPRadio(MP_PR_DEFAULT, P_PR_DEFAULT, !campaign, tft)) Ed_SetString(&w->prolModel, "");
    if (Ed_MPRadio(MP_PR_CUSTOM, P_PR_CAMPAIGN, campaign, tft && n > 0))
        Ed_SetString(&w->prolModel, edp.prologues[rows[0]].model);
    int32_t const hit = Ed_MPMenu(MP_PR_CUSTOM_MENU, names, n, chosen, campaign);
    if (hit >= 0) Ed_SetString(&w->prolModel, edp.prologues[rows[hit]].model);
    Ed_MPFields(PAGE_PROLOGUE);
}

/* What the page tabs are wider than Tabs_Size, each its text's width and ED_TAB_PAD each side wide; 0 when they fit.
 * World Editor's MS Sans Serif fits them. The editor's font is wider, and a Windows tab strip that overflows scrolls
 * or takes rows, which the page's fixed Pane_Pos leaves no room for: the dialog is this much wider instead, with its
 * frame and its OK and Cancel, so every tab shows its whole text. The pages stay where the layout puts them. */
static float Ed_TabsGrow(void) {
    float total = 0;
    FOR_LOOP(p, PAGE_COUNT) total += Ed_TextWidth(edp.text[P_TAB_DESC + p]) + 2 * ED_TAB_PAD;
    return MAX(0, total - Ed_MP(MP_TABS).w);
}

/* The page tabs along Tabs_Pos, as high as the page starts below them, and the frame of Tabs_Size, wider by grow,
 * around the page. */
static void Ed_Tabs(float grow) {
    struct nk_rect const tabs = Ed_MP(MP_TABS), pane = Ed_MP(MP_PANE);
    struct nk_rect const frame = nk_rect(tabs.x, pane.y, tabs.w + grow, tabs.y + tabs.h - pane.y);
    float x = tabs.x;
    nk_stroke_rect(nk_window_get_canvas(ed.nk), nk_layout_space_rect_to_screen(ed.nk, frame), 0, 1,
                   ed.nk->style.window.border_color);
    FOR_LOOP(p, PAGE_COUNT) {
        cstring_t const text = edp.text[P_TAB_DESC + p];
        float const w = Ed_TextWidth(text) + 2 * ED_TAB_PAD;
        Ed_Put(x, tabs.y, w, pane.y - tabs.y);
        if (nk_select_label(ed.nk, text, NK_TEXT_CENTERED, ed_mp.page == p)) ed_mp.page = p;
        x += w;
    }
}

/* The dialog, a frame of it: the tabs, the page, Reset (TODO: World Editor's defaults for each page are its code's;
 * greyed), OK and Cancel. */
void Ed_PropsFrame(void) {
    edRect_t const *dlg = &edp.parts[MP_DLG];
    float const grow = Ed_TabsGrow(), w = (float)dlg->w + grow, h = (float)dlg->h;
    w3iFile_t *mp = ed_mp.work.w3i;
    bool const shown = Ed_DialogBegin("mapprops", Ed_Text(S_MAPPROPS), w, h);
    if (shown) {
        Ed_Tabs(grow);
        if (ed_mp.page == PAGE_DESC) Ed_PageDesc(mp);
        else if (ed_mp.page == PAGE_OPTIONS) Ed_PageOptions(mp);
        else if (ed_mp.page == PAGE_SIZE) Ed_PageSize(mp);
        else if (ed_mp.page == PAGE_LOAD) Ed_PageLoad(mp);
        else Ed_PagePrologue(mp);
        Ed_PutRect(Ed_MP(MP_RESET));
        Ed_Grey(true);
        nk_button_label(ed.nk, edp.text[P_RESET_DESC + ed_mp.page]);
        Ed_Grey(false);
        int const ok = Ed_Buttons(w, h, (edString_t[]){ S_OK, S_CANCEL }, 2);
        if (ok == 0) Ed_PropsOK();
        else if (ok == 1) Ed_PropsClose();
    }
    Ed_DialogEnd(shown);
}

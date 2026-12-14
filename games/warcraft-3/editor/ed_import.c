/*
 * ed_import.c - World Editor's Import Manager (ed_import.h, docs/editor/import-manager.md). The window lists
 * war3map.imp's entries with World Editor's columns and its info bar ([ImportManager]); its File and Edit menus
 * import a file from disk, export one, open [ImportDialog] on one and delete one. World Editor asks Windows' file
 * dialog for a disk path; the editor asks in a [StringDialog], as its Save As does. Import Files, Export All Files
 * and a dropped folder are ed_import_files.c's. Every change goes through
 * w3_imports.c between Ed_FilesBegin and Ed_FilesEnd, so it is one edit that Undo takes back, file and list.
 */
#include "ed_import.h"
#include "ed_import_dis.h"
#include "ed_import_files.h"
#include "ed_import_preview.h"
#include "ed_import_uses.h"

#define ED_IMP_TIP 512 // bytes; WESTRING_IMPORTPROPS_PATHTIP, 1.29.2's longest string of the module: 158 characters
                       // in German, more than a string of the shell holds
#define ED_IMP_NAME (W3_IMPORT_PATH - 17) // bytes; a file's name under war3mapImported\ (16 characters) at most
#define ED_IMP_KB 1024u// bytes in the list's and the info bar's KB, rounded up so that no file shows as 0
/* TODO: World Editor's list is a Windows list view whose column widths are its code's and the user's; these shares of
 * the window's width are the editor's own: name, type, size, full path. */
#define ED_IMP_COLUMNS { 0.3f, 0.15f, 0.1f, 0.45f }
#define ED_IMP_PREVIEW 5 // label rows; the preview strip's height: Play, Stop and two lines of a sound, an icon's
                         // thumbnail at 64 pixels and more

/* The module's strings: one key of UI\WorldEditStrings.txt each (ed_imp_keys). */
typedef enum {
    IK_TITLE, IK_IMPORT, IK_EXPORT, IK_MODIFY, IK_DELETE, IK_COL_NAME, IK_COL_TYPE, IK_COL_SIZE, IK_COL_PATH,
    IK_INFOBAR, IK_EXPORTAS, IK_PROPS, IK_P_NAME, IK_P_TYPE, IK_P_SIZE, IK_P_BYTES, IK_P_PATH, IK_P_CUSTOM, IK_P_USED,
    IK_ERR_MISSING, IK_ERR_LONG, IK_ERR_COPY, IK_ERR_EXISTS, IK_ERR_EXPORT, IK_ASK_UNUSED, IK_ASK_ONE, IK_ASK_MUL,
    IK_T_OTHER, IK_T_MODEL, IK_T_IMAGE, IK_T_SOUND, IK_T_AISCRIPT, IK_T_AIDATA, IK_T_TEXT, IK_T_PRELOAD, IK_IMPORTMULT,
    IK_EXPORTALL, IK_REPLACE, IK_IMPORTDIR, IK_EXPORTDIR, IK_COUNT
} edImpKey_t;

/* [ImportDialog]'s parts: a key each with _Pos and _Size after it (ed_imp_parts). */
typedef enum {
    IP_DLG, IP_NAME_LABEL, IP_NAME, IP_TYPE_LABEL, IP_TYPE, IP_SIZE_LABEL, IP_SIZE, IP_PATH_LABEL, IP_PATH, IP_CHECK,
    IP_TIP, IP_USED_LABEL, IP_USED, IP_COUNT
} edImpPart_t;

/* The dialog the module has up while ed.dialog is DLG_MODULE. */
typedef enum { IMD_NONE, IMD_IMPORT, IMD_EXPORT, IMD_PROPS, IMD_DELETE, IMD_FOLDER, IMD_EXPORTALL, IMD_REPLACE, IMD_COUNT } edImpDialog_t;

/* A dialog that asks for one disk path in a [StringDialog]: its window's id, its title, its OK, whether it acts on
 * the chosen file (ed_imp_asks). */
typedef struct {
    cstring_t id;
    edImpKey_t title;
    void (*ok)(void);
    bool sel;
} edImpAsk_t;

static cstring_t const ed_imp_keys[IK_COUNT] = {
    [IK_TITLE] = "WESTRING_MODULE_IMPORT",
    [IK_IMPORT] = "WESTRING_MENU_IM_IMPORT",
    [IK_EXPORT] = "WESTRING_MENU_IM_EXPORT",
    [IK_MODIFY] = "WESTRING_MENU_IM_MODIFY",
    [IK_DELETE] = "WESTRING_MENU_IM_DELETE",
    [IK_COL_NAME] = "WESTRING_IMP_FILENAME",
    [IK_COL_TYPE] = "WESTRING_IMP_FILETYPE",
    [IK_COL_SIZE] = "WESTRING_IMP_FILESIZE",
    [IK_COL_PATH] = "WESTRING_IMP_FILEPATH",
    [IK_INFOBAR] = "WESTRING_IM_INFOBAR",
    [IK_EXPORTAS] = "WESTRING_IM_EXPORTFILEAS",
    [IK_PROPS] = "WESTRING_IMPORTPROPS",
    [IK_P_NAME] = "WESTRING_IMPORTPROPS_NAME",
    [IK_P_TYPE] = "WESTRING_IMPORTPROPS_TYPE",
    [IK_P_SIZE] = "WESTRING_IMPORTPROPS_SIZE",
    [IK_P_BYTES] = "WESTRING_IMPORTPROPS_BYTES",
    [IK_P_PATH] = "WESTRING_IMPORTPROPS_PATH",
    [IK_P_CUSTOM] = "WESTRING_IMPORTPROPS_CUSTOMPATH",
    [IK_P_USED] = "WESTRING_IMPORTPROPS_USED",
    [IK_ERR_MISSING] = "WESTRING_ERROR_IMPORTFILEDOESNTEXIST",
    [IK_ERR_LONG] = "WESTRING_ERROR_IMPORTFILENAMETOOLONG",
    [IK_ERR_COPY] = "WESTRING_ERROR_IMPORTCANTCOPY",
    [IK_ERR_EXISTS] = "WESTRING_ERROR_IMPORTALREADYEXISTS",
    [IK_ERR_EXPORT] = "WESTRING_ERROR_FILEEXPORTFAILED",
    [IK_ASK_UNUSED] = "WESTRING_WARNING_CONFIRMDELETEIMPORT_UNUSED",
    [IK_ASK_ONE] = "WESTRING_WARNING_CONFIRMDELETEIMPORT_USED_ONE",
    [IK_ASK_MUL] = "WESTRING_WARNING_CONFIRMDELETEIMPORT_USED_MUL",
    [IK_T_OTHER] = "WESTRING_IMP_TYPE_OTHER",
    [IK_T_MODEL] = "WESTRING_IMP_TYPE_MODEL",
    [IK_T_IMAGE] = "WESTRING_IMP_TYPE_IMAGE",
    [IK_T_SOUND] = "WESTRING_IMP_TYPE_SOUND",
    [IK_T_AISCRIPT] = "WESTRING_IMP_TYPE_AISCRIPT",
    [IK_T_AIDATA] = "WESTRING_IMP_TYPE_AIDATA",
    [IK_T_TEXT] = "WESTRING_IMP_TYPE_TEXT",
    [IK_T_PRELOAD] = "WESTRING_IMP_TYPE_PRELOAD",
    [IK_IMPORTMULT] = "WESTRING_MENU_IM_IMPORTMULT",
    [IK_EXPORTALL] = "WESTRING_MENU_IM_EXPORTALL",
    [IK_REPLACE] = "WESTRING_MENU_IM_REPLACE",
    [IK_IMPORTDIR] = "WESTRING_IM_CHOOSEIMPORTDIR",
    [IK_EXPORTDIR] = "WESTRING_IM_CHOOSEEXPORTDIR",
};

static cstring_t const ed_imp_parts[IP_COUNT] = {
    [IP_DLG] = "Dlg",
    [IP_NAME_LABEL] = "NameLabel",
    [IP_NAME] = "NameText",
    [IP_TYPE_LABEL] = "TypeLabel",
    [IP_TYPE] = "TypeText",
    [IP_SIZE_LABEL] = "SizeLabel",
    [IP_SIZE] = "SizeText",
    [IP_PATH_LABEL] = "PathLabel",
    [IP_PATH] = "PathEdit",
    [IP_CHECK] = "PathCheck",
    [IP_TIP] = "PathTip",
    [IP_USED_LABEL] = "UsedLabel",
    [IP_USED] = "UsedText",
};

/* World Editor's error for each refusal of w3_imports.c. */
static edImpKey_t const ed_imp_errors[W3_IMP_RESULTS] = {
    [W3_IMP_EXISTS] = IK_ERR_EXISTS,
    [W3_IMP_TOO_LONG] = IK_ERR_LONG,
    [W3_IMP_NO_LIST] = IK_ERR_COPY,
};

/* A file's type by its name's end, and what the preview shows of it. TODO: World Editor 1.29.2 tells the types
 * apart in its code; these are the extensions its WESTRING_IMP_TYPE_* names stand for, not compared file by file. */
typedef struct {
    cstring_t ext;
    edImpKey_t type;
    edImpView_t view;
} edImpType_t;

static edImpType_t const ed_imp_types[] = {
    { ".mdx", IK_T_MODEL, IMPV_MODEL },
    { ".mdl", IK_T_MODEL, IMPV_MODEL },
    { ".blp", IK_T_IMAGE, IMPV_IMAGE },
    { ".tga", IK_T_IMAGE, IMPV_IMAGE },
    { ".wav", IK_T_SOUND, IMPV_SOUND },
    { ".mp3", IK_T_SOUND, IMPV_SOUND },
    { ".ai", IK_T_AISCRIPT, IMPV_NONE },
    { ".wai", IK_T_AIDATA, IMPV_NONE },
    { ".txt", IK_T_TEXT, IMPV_NONE },
    { ".pld", IK_T_PRELOAD, IMPV_NONE },
};

static char const ed_imp_list[] = "war3map.imp", ed_imp_id[] = "imports";

static struct {
    char text[IK_COUNT][ED_MAX_STRING], tip[ED_IMP_TIP];
    edRect_t parts[IP_COUNT];
    int32_t bar;             /* [ImportManager] InfoBarH: the info bar's height in pixels */
    bool open, front, focus; /* the window; it comes to the front; the dialog's field takes the keyboard */
    int32_t sel;             /* the chosen entry of war3map.imp, -1: none */
    edImpDialog_t dialog;
    char value[2 * MAX_PATHLEN]; /* the dialog's field: a disk path, or the file's path in the archive */
    nk_bool custom;          /* [ImportDialog]'s "use custom path" as it stands */
} edim = { .sel = -1 };

static void Ed_ImCmdImport(void);
static void Ed_ImCmdExport(void);
static void Ed_ImCmdModify(void);
static void Ed_ImCmdDelete(void);
static void Ed_ImCmdUses(void);
static void Ed_ImCmdFolder(void);
static void Ed_ImCmdExportAll(void);
static void Ed_ImCmdReplace(void);
static void Ed_ImImport(void);
static void Ed_ImExport(void);
static void Ed_ImFolder(void);
static void Ed_ImExportAll(void);
static void Ed_ImReplace(void);
static bool Ed_ImHasSel(void) { return edim.sel >= 0 && (uint32_t)edim.sel < Ed_ImportCount(); }
static bool Ed_ImHasAny(void) { return Ed_ImportCount() > 0; }

/* File - Import File, Import Files, Export File and Export All Files, Edit - Modify File Properties, Replace File and
 * Delete File, as World Editor's commands name their menus (WESTRING_WECOMMAND_IM_*). Enter and Delete are the
 * editor's keys, World Editor's accelerators being in its code. */
static edModItem_t const ed_imp_file[] = {
    { edim.text[IK_IMPORT], 0, 0, Ed_ImCmdImport, Ed_HasMap },
    { edim.text[IK_IMPORTMULT], 0, 0, Ed_ImCmdFolder, Ed_HasMap },
    { edim.text[IK_EXPORT], 0, 0, Ed_ImCmdExport, Ed_ImHasSel },
    { edim.text[IK_EXPORTALL], 0, 0, Ed_ImCmdExportAll, Ed_ImHasAny },
};

static edModItem_t const ed_imp_edit[] = {
    { edim.text[IK_MODIFY], SDLK_RETURN, 0, Ed_ImCmdModify, Ed_ImHasSel },
    { edim.text[IK_REPLACE], 0, 0, Ed_ImCmdReplace, Ed_ImHasSel },
    { edim.text[IK_DELETE], SDLK_DELETE, 0, Ed_ImCmdDelete, Ed_ImHasSel },
    { ed_imu_menu, 0, 0, Ed_ImCmdUses, Ed_ImHasSel }, /* the editor's own (ed_import_uses.c) */
};

/* The path dialogs: Import Files asks for a folder, Export All for the folder the files go below. */
static edImpAsk_t const ed_imp_asks[IMD_COUNT] = {
    [IMD_IMPORT] = { "importfile", IK_IMPORT, Ed_ImImport, false },
    [IMD_EXPORT] = { "exportfile", IK_EXPORTAS, Ed_ImExport, true },
    [IMD_FOLDER] = { "importfiles", IK_IMPORTDIR, Ed_ImFolder, false },
    [IMD_EXPORTALL] = { "exportall", IK_EXPORTDIR, Ed_ImExportAll, false },
    [IMD_REPLACE] = { "replacefile", IK_REPLACE, Ed_ImReplace, true },
};

static edModMenu_t const ed_imp_menus[] = {
    { S_MENU_FILE, ed_imp_file, sizeof(ed_imp_file) / sizeof(*ed_imp_file) },
    { S_MENU_EDIT, ed_imp_edit, sizeof(ed_imp_edit) / sizeof(*ed_imp_edit) },
};

void Ed_LoadImport(stbIniCache_t const *strings) {
    FOR_LOOP(k, IK_COUNT) Ed_Resolve(strings, ed_imp_keys[k], edim.text[k]);
    Ed_ModLong(strings, "WESTRING_IMPORTPROPS_PATHTIP", edim.tip, sizeof(edim.tip));
    Ed_ImportUsesLoad(), Ed_ImportPreviewLoad(), Ed_ImportFilesLoad(), Ed_ImportDisLoad();
    /* An editor started again in the same program begins with the window closed and nothing chosen. */
    edim.open = false, edim.sel = -1, edim.dialog = IMD_NONE;
}

void Ed_ImportLayout(stbIniCache_t const *layout) {
    cstring_t const bar = layout ? Stb_IniCacheFind(layout, "ImportManager", "InfoBarH") : NULL;
    if (layout && !bar) fprintf(stderr, "editor: UI\\WorldEditLayout.txt has no InfoBarH in [ImportManager]\n");
    edim.bar = bar ? atoi(bar) : 0;
    FOR_LOOP(p, IP_COUNT)
        if (layout) Ed_ReadPart(layout, "ImportDialog", ed_imp_parts[p], &edim.parts[p]);
        else edim.parts[p] = (edRect_t){ 0 };
}

uint32_t Ed_ImportCount(void) {
    impFile_t const *imp = ed.doc.open ? W3_Imports(&ed.doc.map) : NULL;
    return imp ? ARRAY_COUNT(imp->files) : 0;
}

void Ed_ImportPath(uint32_t index, char *out, size_t size) {
    W3_ImportName(&W3_Imports(&ed.doc.map)->files[index], out, size);
}

void Ed_ImportOpen(void) { edim.open = edim.front = true; }
void Ed_ImportClose(void) { edim.open = false; }

void Ed_ImportReset(void) {
    if (!Ed_ImHasSel()) edim.sel = -1;
    if (edim.dialog != IMD_NONE) edim.dialog = IMD_NONE, ed.dialog = DLG_NONE;
}

bool Ed_ImportShortcut(SDL_Event const *e) {
    return edim.open && Ed_ModKeys(ed_imp_id, ed_imp_menus, sizeof(ed_imp_menus) / sizeof(*ed_imp_menus), e);
}

/* The part of a path after its last slash of either kind. */
static cstring_t Ed_ImBase(cstring_t path) {
    cstring_t slash = strrchr(path, '/'), back = strrchr(path, '\\');
    if (back > slash) slash = back;
    return slash ? slash + 1 : path;
}

/* A file's row of ed_imp_types; NULL: an Other file. */
static edImpType_t const *Ed_ImKind(cstring_t name) {
    size_t const n = strlen(name);
    FOR_LOOP(i, sizeof(ed_imp_types) / sizeof(*ed_imp_types)) {
        size_t const k = strlen(ed_imp_types[i].ext);
        if (n > k && !strcasecmp(name + n - k, ed_imp_types[i].ext)) return &ed_imp_types[i];
    }
    return NULL;
}

static cstring_t Ed_ImType(cstring_t name) { return edim.text[Ed_ImKind(name) ? Ed_ImKind(name)->type : IK_T_OTHER]; }

/* An entry's bytes in the archive: 0 for a file war3map.imp lists and the map lacks (w3_imports.c logs that). */
static uint32_t Ed_ImSize(cstring_t name) {
    w3MapFile_t const *file = W3Map_Find(&ed.doc.map, name);
    return file ? ARRAY_COUNT(file->bytes) : 0;
}

static void Ed_ImAsk(edImpDialog_t dialog, cstring_t value) {
    edim.dialog = dialog, ed.dialog = DLG_MODULE, edim.focus = true;
    snprintf(edim.value, sizeof(edim.value), "%s", value);
}

static void Ed_ImDone(void) { edim.dialog = IMD_NONE, ed.dialog = DLG_NONE; }

static void Ed_ImCmdImport(void) { Ed_ImAsk(IMD_IMPORT, ""); }
static void Ed_ImCmdExport(void) { Ed_ImAsk(IMD_EXPORT, ""); }
static void Ed_ImCmdDelete(void) { Ed_ImAsk(IMD_DELETE, ""); }
static void Ed_ImCmdFolder(void) { Ed_ImAsk(IMD_FOLDER, ""); }
static void Ed_ImCmdExportAll(void) { Ed_ImAsk(IMD_EXPORTALL, ""); }
static void Ed_ImCmdReplace(void) { Ed_ImAsk(IMD_REPLACE, ""); }

static void Ed_ImCmdUses(void) {
    char name[W3_IMPORT_PATH];
    Ed_ImportPath((uint32_t)edim.sel, name, sizeof(name));
    Ed_ImportFindUses(name);
}

static void Ed_ImCmdModify(void) {
    char name[W3_IMPORT_PATH];
    Ed_ImportPath((uint32_t)edim.sel, name, sizeof(name));
    edim.custom = !W3_ImportStandard(W3_Imports(&ed.doc.map)->files[edim.sel].flags);
    Ed_ImAsk(IMD_PROPS, name);
}

/* A disk file's bytes, the caller's to free; NULL when it does not open or read. */
static uint8_t *Ed_ImRead(cstring_t disk, uint32_t *size) {
    FILE *f = fopen(disk, "rb");
    long const len = f && !fseek(f, 0, SEEK_END) ? ftell(f) : -1;
    uint8_t *bytes = len >= 0 && (unsigned long)len <= UINT32_MAX ? malloc(MAX((size_t)len, 1u)) : NULL;
    bool const ok = bytes && !fseek(f, 0, SEEK_SET) && fread(bytes, 1, (size_t)len, f) == (size_t)len;
    if (f) fclose(f);
    if (!ok) return free(bytes), NULL;
    return *size = (uint32_t)len, bytes;
}

bool Ed_ImportAdd(cstring_t path, bool custom, uint8_t const *bytes, uint32_t size) {
    char name[W3_IMPORT_PATH];
    /* a name that does not fit an archive path is refused here, as W3_ImportAdd would refuse it */
    if (snprintf(name, sizeof(name), "%s%s", custom ? "" : W3_IMPORT_DIR, path) >= (int)sizeof(name))
        return Ed_ModSay(edim.text[IK_ERR_LONG], path), false;
    if (!Ed_FilesBegin((cstring_t[]){ ed_imp_list, name }, 2)) return false;
    w3ImpResult_t const r = W3_ImportAdd(&ed.doc.map, path, custom, bytes, size);
    Ed_FilesEnd(S_MENU_IMPORTMANAGER);
    if (r != W3_IMP_OK) return Ed_ModSay(edim.text[ed_imp_errors[r]], path), false;
    edim.sel = (int32_t)Ed_ImportCount() - 1;
    Ed_ImportPath((uint32_t)edim.sel, name, sizeof(name));
    return Ed_ImportDisNote(name), true; /* a BTN icon without its DISBTN is offered one (ed_import_dis.c) */
}

bool Ed_ImportDisk(cstring_t disk, cstring_t path) {
    uint32_t size = 0;
    uint8_t *bytes = Ed_ImRead(disk, &size);
    if (!bytes) return Ed_ModSay(edim.text[IK_ERR_MISSING], disk), false;
    bool const ok = Ed_ImportAdd(path ? path : Ed_ImBase(disk), path != NULL, bytes, size);
    return free(bytes), ok;
}

/* Import File's OK: the dialog stays up with World Editor's error on the status bar when the file does not join. */
static void Ed_ImImport(void) {
    if (Ed_ImportDisk(edim.value, NULL)) Ed_ImDone();
}

bool Ed_ImportWrite(uint32_t index, cstring_t disk) {
    char name[W3_IMPORT_PATH];
    Ed_ImportPath(index, name, sizeof(name));
    w3MapFile_t const *file = W3Map_Find(&ed.doc.map, name);
    FILE *f = file ? fopen(disk, "wb") : NULL;
    bool const ok = f && fwrite(file->bytes, 1, ARRAY_COUNT(file->bytes), f) == ARRAY_COUNT(file->bytes);
    if ((f && fclose(f)) || !ok) return Ed_ModSay(edim.text[IK_ERR_EXPORT], disk), false;
    return fprintf(stderr, "editor: exported %s to %s\n", name, disk), true;
}

/* Export File's OK: the chosen file's bytes to the disk path. */
static void Ed_ImExport(void) {
    if (Ed_ImportWrite((uint32_t)edim.sel, edim.value)) Ed_ImDone();
}

/* Import Files' OK: the dialog stays up when nothing of the folder joined, with the refusal on the status bar. */
static void Ed_ImFolder(void) {
    if (Ed_ImportFolder(edim.value)) Ed_ImDone();
}

/* Export All Files' OK: an empty field would put the files below the disk's root, so it is refused. */
static void Ed_ImExportAll(void) {
    if (!*edim.value) return Ed_ModSay(edim.text[IK_ERR_EXPORT], "no folder given");
    if (Ed_ImportExportAll(edim.value)) Ed_ImDone();
}

/* Replace File's OK: the chosen file takes the disk file's bytes under its path, one edit Undo takes back. */
static void Ed_ImReplace(void) {
    char name[W3_IMPORT_PATH];
    uint32_t size = 0;
    uint8_t *bytes = Ed_ImRead(edim.value, &size);
    if (!bytes) return Ed_ModSay(edim.text[IK_ERR_MISSING], edim.value);
    Ed_ImportPath((uint32_t)edim.sel, name, sizeof(name));
    if (Ed_FilesBegin((cstring_t[]){ name }, 1)) {
        w3ImpResult_t const r = W3_ImportReplace(&ed.doc.map, (uint32_t)edim.sel, bytes, size);
        Ed_FilesEnd(S_MENU_IMPORTMANAGER);
        if (r != W3_IMP_OK) Ed_ModSay(edim.text[ed_imp_errors[r]], name);
        else Ed_ImDone();
    }
    free(bytes);
}

/* [ImportDialog]'s OK: the entry takes the path, whole with "use custom path", else the file's name under
 * war3mapImported\; the archive's file is renamed with it. */
static void Ed_ImMove(void) {
    char old[W3_IMPORT_PATH], now[W3_IMPORT_PATH];
    cstring_t const path = edim.custom ? edim.value : Ed_ImBase(edim.value);
    Ed_ImportPath((uint32_t)edim.sel, old, sizeof(old));
    if (snprintf(now, sizeof(now), "%s%s", edim.custom ? "" : W3_IMPORT_DIR, path) >= (int)sizeof(now))
        return Ed_ModSay(edim.text[IK_ERR_LONG], path);
    for (char *c = now; *c; c++)
        if (*c == '/') *c = '\\';
    if (!Ed_FilesBegin((cstring_t[]){ ed_imp_list, old, now }, strcasecmp(old, now) ? 3 : 2)) return;
    w3ImpResult_t const r = W3_ImportMove(&ed.doc.map, (uint32_t)edim.sel, path, edim.custom);
    Ed_FilesEnd(S_MENU_IMPORTMANAGER);
    if (r != W3_IMP_OK) Ed_ModSay(edim.text[ed_imp_errors[r]], now);
    else Ed_ImDone();
}

static void Ed_ImDelete(void) {
    char name[W3_IMPORT_PATH];
    Ed_ImportPath((uint32_t)edim.sel, name, sizeof(name));
    Ed_ImDone();
    if (!Ed_FilesBegin((cstring_t[]){ ed_imp_list, name }, 2)) return;
    W3_ImportRemove(&ed.doc.map, (uint32_t)edim.sel);
    Ed_FilesEnd(S_MENU_IMPORTMANAGER);
    if (!Ed_ImHasSel()) edim.sel = (int32_t)Ed_ImportCount() - 1;
}

static struct nk_rect Ed_ImPart(edImpPart_t p) {
    edRect_t const *r = &edim.parts[p];
    return nk_rect((float)r->x, (float)r->y, (float)r->w, (float)r->h);
}

static void Ed_ImLabel(edImpPart_t p, cstring_t text) {
    struct nk_rect const r = Ed_ImPart(p);
    Ed_Put(r.x, r.y, r.w, r.h);
    nk_label(ed.nk, text, NK_TEXT_LEFT);
}

/* [ImportDialog]: the file's name, type and size, its path, a field with "use custom path" and else greyed as World
 * Editor's, the tip, and how often the map's files name the path. */
static void Ed_ImPropsDialog(void) {
    struct nk_context *nk = ed.nk;
    struct nk_rect const dlg = Ed_ImPart(IP_DLG), check = Ed_ImPart(IP_CHECK), tip = Ed_ImPart(IP_TIP);
    char name[W3_IMPORT_PATH], line[ED_MOD_TEXT], fixed[W3_IMPORT_PATH];
    Ed_ImportPath((uint32_t)edim.sel, name, sizeof(name));
    bool const shown = Ed_DialogBegin("importprops", edim.text[IK_PROPS], dlg.w, dlg.h);
    if (shown) {
        Ed_ImLabel(IP_NAME_LABEL, edim.text[IK_P_NAME]), Ed_ImLabel(IP_NAME, Ed_ImBase(name));
        Ed_ImLabel(IP_TYPE_LABEL, edim.text[IK_P_TYPE]), Ed_ImLabel(IP_TYPE, Ed_ImType(name));
        snprintf(line, sizeof(line), "%u %s", Ed_ImSize(name), edim.text[IK_P_BYTES]);
        Ed_ImLabel(IP_SIZE_LABEL, edim.text[IK_P_SIZE]), Ed_ImLabel(IP_SIZE, line);
        Ed_ImLabel(IP_PATH_LABEL, edim.text[IK_P_PATH]);
        snprintf(fixed, sizeof(fixed), "%s%.*s", W3_IMPORT_DIR, ED_IMP_NAME, Ed_ImBase(edim.value));
        if (!edim.custom) Ed_Grey(true);
        bool const enter = Ed_ModField(Ed_ImPart(IP_PATH), edim.custom ? edim.value : fixed, W3_IMPORT_PATH, &edim.focus);
        if (!edim.custom) Ed_Grey(false);
        nk_bool const was = edim.custom;
        Ed_Put(check.x, check.y, dlg.w - 2 * check.x, (float)ed.lay[LAY_LABEL].height);
        nk_checkbox_label(nk, edim.text[IK_P_CUSTOM], &edim.custom);
        /* ticked, the field starts from the path the file has now; unticked, it shows where the file goes back to */
        if (edim.custom && !was) snprintf(edim.value, sizeof(edim.value), "%s", fixed), edim.focus = true;
        Ed_Put(tip.x, tip.y, tip.w, tip.h);
        nk_label_wrap(nk, edim.tip);
        uint32_t const uses = W3_ImportUses(&ed.doc.map, name);
        struct nk_rect const used = Ed_ImPart(IP_USED);
        snprintf(line, sizeof(line), "%u", uses);
        Ed_ImLabel(IP_USED_LABEL, edim.text[IK_P_USED]), Ed_Put(used.x, used.y, used.w, used.h);
        /* a count above 0 is a link: Find Uses, the dialog closed so the rows' places can open (ed_import_uses.c) */
        bool const find = uses ? nk_button_label(nk, line) : (nk_label(nk, line, NK_TEXT_LEFT), false);
        int const hit = Ed_Buttons(dlg.w, dlg.h, (edString_t[]){ S_OK, S_CANCEL }, 2);
        if (hit == 0 || (enter && hit < 0)) Ed_ImMove();
        else if (hit == 1 || find) Ed_ImDone();
        if (find) Ed_ImportFindUses(name);
    }
    Ed_DialogEnd(shown);
}

/* World Editor's question before a file is deleted, with how often the map still names it. */
static void Ed_ImDeleteDialog(void) {
    char name[W3_IMPORT_PATH], text[ED_MOD_TEXT];
    Ed_ImportPath((uint32_t)edim.sel, name, sizeof(name));
    uint32_t const uses = W3_ImportUses(&ed.doc.map, name);
    cstring_t const fmt = edim.text[uses > 1 ? IK_ASK_MUL : uses ? IK_ASK_ONE : IK_ASK_UNUSED];
    Ed_ModFormat(text, sizeof(text), fmt, (edArg_t[]){ { 's', 0, name }, { 'd', uses, NULL } }, 2);
    int const hit = Ed_ModAsk("importdelete", text);
    if (hit == 0) Ed_ImDelete();
    else if (hit == 1) Ed_ImDone();
}

bool Ed_ImportDialog(void) {
    edImpAsk_t const *ask = &ed_imp_asks[edim.dialog];
    if (edim.dialog == IMD_NONE) return false;
    if (!Ed_ImHasSel() && (!ask->id || ask->sel)) return Ed_ImDone(), true; /* properties and delete act on it too */
    if (edim.dialog == IMD_PROPS) return Ed_ImPropsDialog(), true;
    if (edim.dialog == IMD_DELETE) return Ed_ImDeleteDialog(), true;
    int const hit = Ed_ModPrompt(ask->id, edim.text[ask->title], edim.value, sizeof(edim.value), &edim.focus);
    if (hit == 1) Ed_ImDone();
    else if (hit == 0) ask->ok();
    return true;
}

/* The list: World Editor's column heads, a row for each entry of war3map.imp. A click chooses a file, a double click
 * opens its properties. Returns the bytes of all of them. */
static uint64_t Ed_ImList(void) {
    struct nk_context *nk = ed.nk;
    float const h = (float)ed.lay[LAY_LABEL].height, cols[] = ED_IMP_COLUMNS;
    uint64_t total = 0;
    nk_layout_row(nk, NK_DYNAMIC, h, 4, cols);
    FOR_LOOP(c, 4) nk_label(nk, edim.text[IK_COL_NAME + c], NK_TEXT_LEFT);
    FOR_LOOP(i, Ed_ImportCount()) {
        char name[W3_IMPORT_PATH], size[32];
        bool const chosen = edim.sel == (int32_t)i;
        Ed_ImportPath(i, name, sizeof(name));
        uint32_t const bytes = Ed_ImSize(name);
        total += bytes;
        snprintf(size, sizeof(size), "%u", (bytes + ED_IMP_KB - 1) / ED_IMP_KB);
        nk_layout_row(nk, NK_DYNAMIC, h, 4, cols);
        bool const twice = nk_input_is_mouse_click_in_rect(&nk->input, NK_BUTTON_DOUBLE, nk_widget_bounds(nk));
        if (nk_select_label(nk, Ed_ImBase(name), NK_TEXT_LEFT, chosen) != chosen || twice) edim.sel = (int32_t)i;
        nk_label(nk, Ed_ImType(name), NK_TEXT_LEFT);
        nk_label(nk, size, NK_TEXT_LEFT);
        nk_label(nk, name, NK_TEXT_LEFT);
        if (twice && ed.dialog == DLG_NONE) Ed_ImCmdModify();
    }
    return total;
}

/* The preview under the list: the chosen file's, or a line that none is chosen (ed_import_preview.c). */
static void Ed_ImPreview(float h) {
    char name[W3_IMPORT_PATH];
    if (!Ed_ImHasSel()) return Ed_ImportPreview(NULL, IMPV_NONE, h);
    Ed_ImportPath((uint32_t)edim.sel, name, sizeof(name));
    Ed_ImportPreview(name, Ed_ImKind(name) ? Ed_ImKind(name)->view : IMPV_NONE, h);
}

void Ed_ImportFrame(void) {
    struct nk_context *nk = ed.nk;
    char kb[32], bar[ED_MOD_TEXT];
    if (!edim.open || !ed.doc.open) return;
    if (Ed_ModBegin(ed_imp_id, edim.text[IK_TITLE], &edim.front)) {
        Ed_ModMenu(ed_imp_menus, sizeof(ed_imp_menus) / sizeof(*ed_imp_menus));
        struct nk_rect const area = nk_window_get_content_region(nk);
        float const preview = (float)(ED_IMP_PREVIEW * ed.lay[LAY_LABEL].height);
        float const used = ED_MENU_H + (float)edim.bar + preview + 4 * nk->style.window.spacing.y;
        uint64_t total = 0;
        nk_layout_row_dynamic(nk, MAX(area.h - used, ED_MENU_H), 1);
        if (nk_group_begin(nk, "importlist", NK_WINDOW_BORDER)) total = Ed_ImList(), nk_group_end(nk);
        Ed_ImPreview(preview);
        snprintf(kb, sizeof(kb), "%llu", (unsigned long long)((total + ED_IMP_KB - 1) / ED_IMP_KB));
        Ed_ModFormat(bar, sizeof(bar), edim.text[IK_INFOBAR], (edArg_t[]){ { 'd', Ed_ImportCount(), NULL }, { 's', 0, kb } }, 2);
        nk_layout_row_dynamic(nk, (float)edim.bar, 1);
        nk_label(nk, bar, NK_TEXT_LEFT);
    }
    if (Ed_ModEnd(ed_imp_id)) edim.open = false;
}

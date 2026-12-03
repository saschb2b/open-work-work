/*
 * ed_we.c - World Editor's own data files in the player's archives, which make the shell look and work like World
 * Editor the way the game's UI comes from FDF (docs/editor.md): UI\WorldEditStrings.txt for every menu item, button,
 * label and message, UI\WorldEditLayout.txt for where a dialog puts its parts. The edition's archives decide which copy
 * is read: War3Local.mpq's in Reign of Chaos; in The Frozen Throne War3xLocal.mpq's, which replaces War3x.mpq's whole.
 * A missing file, section or key is logged; a missing string shows its key.
 */
#include "ed_local.h"
#include "common/stb_slk.h"

#define ED_STRING_DEPTH 4 // keys followed from one key; a value may name another (WESTRING_DTYPE_TERRAIN=WESTRING_TERRAIN)
#define ED_SECTION_KEYS 7 // keys checked in one section, with the list's NULL end

static cstring_t const ed_string_keys[S_COUNT] = {
    [S_APPNAME] = "WESTRING_APPNAME",
    [S_MENU_FILE] = "WESTRING_MENU_FILE",
    [S_MENU_EDIT] = "WESTRING_MENU_EDIT",
    [S_MENU_VIEW] = "WESTRING_MENU_VIEW",
    [S_MENU_OPEN] = "WESTRING_MENU_OPEN",
    [S_MENU_SAVE] = "WESTRING_MENU_SAVE",
    [S_MENU_SAVEAS] = "WESTRING_MENU_SAVEAS",
    [S_MENU_TESTMAP] = "WESTRING_MENU_TESTMAP",
    [S_MENU_EXIT] = "WESTRING_MENU_EXIT",
    [S_MENU_UNDO] = "WESTRING_MENU_UNDO",
    [S_MENU_REDO] = "WESTRING_MENU_REDO",
    [S_MENU_CLEAR] = "WESTRING_MENU_CLEAR",
    [S_UNDO_TRANSLATE_DOODAD] = "WESTRING_UNDO_TRANSLATE_DOODAD",
    [S_UNDO_TRANSLATE_UNIT] = "WESTRING_UNDO_TRANSLATE_UNIT",
    [S_UNDO_DELETE_DOODAD] = "WESTRING_UNDO_DELETE_DOODAD",
    [S_UNDO_DELETE_UNIT] = "WESTRING_UNDO_DELETE_UNIT",
    [S_MENU_DOODADS] = "WESTRING_MENU_DOODADS",
    [S_MENU_UNITS] = "WESTRING_MENU_UNITS",
    [S_MENU_PATHING] = "WESTRING_MENU_PATHING",
    [S_MENU_REGIONS] = "WESTRING_MENU_REGIONS",
    [S_TOOLBAR_OPEN] = "WESTRING_TOOLBAR_OPEN",
    [S_TOOLBAR_SAVE] = "WESTRING_TOOLBAR_SAVE",
    [S_TOOLBAR_UNDO] = "WESTRING_TOOLBAR_UNDO",
    [S_TOOLBAR_REDO] = "WESTRING_TOOLBAR_REDO",
    [S_TOOLBAR_TESTMAP] = "WESTRING_TOOLBAR_TESTMAP",
    [S_OK] = "WESTRING_OK",
    [S_CANCEL] = "WESTRING_CANCEL",
    [S_YES] = "WESTRING_YES",
    [S_NO] = "WESTRING_NO",
    [S_FILTER] = "WESTRING_FILTER",
    [S_SAVECHANGES] = "WESTRING_SAVECHANGES",
    [S_DOODADS] = "WESTRING_DOODADS",
    [S_UNITS] = "WESTRING_UNITS",
    [S_HOTKEY_CTRL] = "WESTRING_HOTKEY_MOD_CONTROL",
    [S_HOTKEY_DELETE] = "WESTRING_HOTKEY_DELETE",
    [S_ERROR_CANTOPEN] = "WESTRING_ERROR_CANTOPEN",
    [S_ERROR_CANTLOAD] = "WESTRING_ERROR_CANTLOAD",
    [S_ERROR_CANTSAVE] = "WESTRING_ERROR_CANTSAVE",
    [S_ERROR_CANTEXECUTE] = "WESTRING_ERROR_CANTEXECUTE",
    [S_ERROR_SYSTEM] = "WESTRING_ERROR_SYSTEMERROR",
};

/* The WorldEditLayout.txt keys the shell reads, one row per section; "x,y" pairs are two list elements. */
static slkField_t const ed_layout_schema[] = {
    { "", offsetof(edLayout_t, name), STB_SLK_STR },
    { "Dlg_Size", offsetof(edLayout_t, dlg[0]), STB_SLK_INT, .list = 1 },
    { "Dlg_Size", offsetof(edLayout_t, dlg[1]), STB_SLK_INT, .list = 2 },
    { "Msg_Pos", offsetof(edLayout_t, msg_pos[0]), STB_SLK_INT, .list = 1 },
    { "Msg_Pos", offsetof(edLayout_t, msg_pos[1]), STB_SLK_INT, .list = 2 },
    { "Msg_Size", offsetof(edLayout_t, msg_size[0]), STB_SLK_INT, .list = 1 },
    { "Msg_Size", offsetof(edLayout_t, msg_size[1]), STB_SLK_INT, .list = 2 },
    { "Edit_Pos", offsetof(edLayout_t, edit_pos[0]), STB_SLK_INT, .list = 1 },
    { "Edit_Pos", offsetof(edLayout_t, edit_pos[1]), STB_SLK_INT, .list = 2 },
    { "Edit_Size", offsetof(edLayout_t, edit_size[0]), STB_SLK_INT, .list = 1 },
    { "Edit_Size", offsetof(edLayout_t, edit_size[1]), STB_SLK_INT, .list = 2 },
    { "MsgIncrement", offsetof(edLayout_t, msg_inc), STB_SLK_INT },
    { "OKC_Size", offsetof(edLayout_t, okc[0]), STB_SLK_INT, .list = 1 },
    { "OKC_Size", offsetof(edLayout_t, okc[1]), STB_SLK_INT, .list = 2 },
    { "Left_Pos", offsetof(edLayout_t, left[0]), STB_SLK_INT, .list = 1 },
    { "Left_Pos", offsetof(edLayout_t, left[1]), STB_SLK_INT, .list = 2 },
    { "Right_Pos", offsetof(edLayout_t, right[0]), STB_SLK_INT, .list = 1 },
    { "Right_Pos", offsetof(edLayout_t, right[1]), STB_SLK_INT, .list = 2 },
    { "Height", offsetof(edLayout_t, height), STB_SLK_INT },
    { NULL, 0, 0 },
};

/* The sections the shell needs and the keys it reads from each. */
static struct {
    cstring_t name;
    cstring_t keys[ED_SECTION_KEYS];
} const ed_sections[LAY_COUNT] = {
    [LAY_BUTTONS] = { "OKCancelButtons", { "OKC_Size", "Left_Pos", "Right_Pos" } },
    [LAY_LABEL] = { "StandardLabel", { "Height" } },
    [LAY_STRING] = { "StringDialog", { "Dlg_Size", "Msg_Pos", "Msg_Size", "Edit_Pos", "Edit_Size", "MsgIncrement" } },
};

/* A text file of the data as one string, the INI parser's input; NULL, logged, when the data has no such file. */
static char *Ed_ReadText(cstring_t name) {
    void *buf;
    int const size = ed.ei.FS_ReadFile(name, &buf);
    char *text = size >= 0 ? malloc((size_t)size + 1) : NULL;
    if (size < 0) fprintf(stderr, "editor: %s is not in the game data\n", name);
    if (text) memcpy(text, buf, (size_t)size), text[size] = '\0';
    if (size >= 0) ed.ei.FS_FreeFile(buf);
    return text;
}

/* One string as World Editor shows it: a value naming another key is that key's value, quotes around it go, and so do
 * the & marks of menu mnemonics (&& is an &). A key the file lacks shows as itself. */
static void Ed_SetText(stbIniCache_t const *ini, edString_t s) {
    cstring_t const key = ed_string_keys[s];
    cstring_t value = ini ? Stb_IniCacheFind(ini, "WorldEditStrings", key) : NULL, next;
    for (int i = 0; value && i < ED_STRING_DEPTH && !strncmp(value, "WESTRING_", 9); i++) {
        if (!(next = Stb_IniCacheFind(ini, "WorldEditStrings", value))) break;
        value = next;
    }
    if (!value && ini) fprintf(stderr, "editor: UI\\WorldEditStrings.txt has no %s; the editor shows the key\n", key);
    if (!value) value = key;
    size_t len = strlen(value), n = 0;
    if (len >= 2 && value[0] == '"' && value[len - 1] == '"') value++, len -= 2;
    for (size_t i = 0; i < len && n + 1 < ED_MAX_STRING; i++) {
        if (value[i] == '&' && ++i >= len) break;
        ed.text[s][n++] = value[i];
    }
    ed.text[s][n] = '\0';
}

static void Ed_LoadStrings(void) {
    char *text = Ed_ReadText("UI\\WorldEditStrings.txt");
    stbIniCache_t ini = { 0 };
    bool const ok = text && Stb_IniCacheLoadBuffer(&ini, text);
    if (text && !ok) fprintf(stderr, "editor: UI\\WorldEditStrings.txt does not parse\n");
    FOR_LOOP(s, S_COUNT) Ed_SetText(ok ? &ini : NULL, (edString_t)s);
    Stb_IniCacheFree(&ini);
    free(text);
}

/* The sections the shell places its dialogs with, through ed_layout_schema; each key it reads and the file lacks is
 * logged and stays 0. */
static void Ed_LoadLayout(void) {
    char *text = Ed_ReadText("UI\\WorldEditLayout.txt");
    stbIniCache_t ini = { 0 };
    edLayout_t *rows = NULL;
    bool const ok = text && Stb_IniCacheLoadBuffer(&ini, text);
    uint32_t const count = ok ? Stb_IniDecode(&ini, ed_layout_schema, (void **)&rows, sizeof(*rows)) : 0;
    if (text && !ok) fprintf(stderr, "editor: UI\\WorldEditLayout.txt does not parse\n");
    memset(ed.lay, 0, sizeof(ed.lay));
    FOR_LOOP(s, LAY_COUNT) {
        cstring_t const name = ed_sections[s].name;
        FOR_LOOP(i, count) if (rows[i].name && !strcmp(rows[i].name, name)) ed.lay[s] = rows[i];
        ed.lay[s].name = name;
        for (cstring_t const *key = ed_sections[s].keys; ok && *key; key++)
            if (!Stb_IniCacheFind(&ini, name, *key))
                fprintf(stderr, "editor: UI\\WorldEditLayout.txt has no %s in [%s]\n", *key, name);
    }
    FS_SLKFreeRows(ed_layout_schema, rows, count, sizeof(*rows));
    Stb_IniCacheFree(&ini);
    free(text);
}

void Ed_LoadWorldEdit(void) {
    Ed_LoadStrings();
    Ed_LoadLayout();
}

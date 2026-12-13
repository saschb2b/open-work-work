/*
 * test_editor_script.c - the map editor's script window, its check and ScriptErrorDialog (games/warcraft-3/editor/
 * ed_script.c, docs/editor/script.md), with test_editor.h's hand, and jass_check itself (games/warcraft-3/jass/
 * jcheck.c). The editor checks against Scripts\common.j and Blizzard.j of the editor-data archives
 * (resources-src/EditorData/War3/Scripts): cut to what the fixture maps call, with War3x.mpq's common.j adding
 * FrozenThroneFixtureNative, so a script calling it passes in The Frozen Throne only. The strings (War3Local and
 * War3xLocal) end in -R or -X; [ScriptErrorDialog] has numbers no retail file has, and differs per edition.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/jass/jass_api.h"

#define TSC_TEXTS 4      // edition texts TSC_T keeps at once: a step names at most this many
#define TSC_ERRORS 8     // errors a jass_check test keeps; none finds more
#define TSC_SAVED "Maps\\Script\\Edited.w3m" /* where the edited Launch-direct is saved */
#define TSC_BAD "Maps\\Script\\Bad.w3m"      /* the name a script with errors is not saved under */
#define TSC_SAME "Maps\\Script\\Same.w3m"    /* where the map is saved again after its edits are undone */

/* The edition a test runs in: its fs_expansion, the letter its strings end in, the Codec map with GUI triggers, and
 * [ScriptErrorDialog]'s gap between the map's name and the error count (InfoLabel_Pos less NameLabel_Pos). */
static struct {
    cstring_t expansion;
    char tag;
    cstring_t codec;
    float info;
} const tsc_editions[] = {
    { "0", 'R', "Maps\\Codec\\RoC.w3m", 18 },
    { "1", 'X', "Maps\\Codec\\TFT.w3x", 20 },
};

/* What the script test types into Launch-direct's script: tools/wc3fixturegen.py's SCRIPT_TRIGGER at its start, then
 * SCRIPT_CALL before main()'s endfunction. Maps\Launch-script.w3m is the same edit saved by maptool -script; the
 * saved map matching it byte for byte proves the two agree. */
static cstring_t const tsc_trigger =
    "function ScriptGold takes nothing returns nothing\n"
    "call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 3217)\n"
    "endfunction\n"
    "function ScriptInit takes nothing returns nothing\n"
    "local trigger t = CreateTrigger()\n"
    "call TriggerRegisterTimerEvent(t, 0.5, false)\n"
    "call TriggerAddAction(t, function ScriptGold)\n"
    "endfunction\n";
static cstring_t const tsc_call = "call ScriptInit()\n";

/* Lines 1-4 of the broken script: FrozenThroneFixtureNative is declared in The Frozen Throne only, Missing nowhere. */
static cstring_t const tsc_broken =
    "function Broken takes nothing returns nothing\n"
    "call FrozenThroneFixtureNative()\n"
    "call Missing()\n"
    "endfunction\n";

static handle_t TSC_Alloc(long size) { return calloc(1, (size_t)size); }

static uint32_t tsc_ed;       /* the edition of the running test */
static cstring_t tsc_typing;  /* what is left to type */

/* A fixture text of the running edition: text with each # the edition's letter. */
static cstring_t TSC_T(cstring_t text) {
    static char out[TSC_TEXTS][ED_MAX_STRING];
    static uint32_t next;
    char *s = out[next++ % TSC_TEXTS], *at = s;
    snprintf(s, ED_MAX_STRING, "%s", text);
    while ((at = strchr(at, '#'))) *at = tsc_editions[tsc_ed].tag;
    return s;
}

/* Types the rest of *text a step at a time, a line's end with the Enter key, as the script window's tests paste a
 * script: call it once a step; true once all of it is typed. */
bool TE_TypeLines(cstring_t *text) {
    char chunk[TE_TYPE_CHUNK + 1];
    size_t const n = MIN(strcspn(*text, "\n"), (size_t)TE_TYPE_CHUNK);
    if (!**text) return true;
    if (!n) return TE_Key(SDLK_RETURN, 0), (*text)++, false;
    memcpy(chunk, *text, n), chunk[n] = '\0';
    TE_Type(chunk), *text += n;
    return false;
}

static bool TSC_Typed(void) { return TE_TypeLines(&tsc_typing); }

/* The open map's war3map.j. */
static blobFile_t const *TSC_Script(void) {
    w3MapFile_t const *file = W3Map_Find(&ed.doc.map, "war3map.j");
    return file ? file->data : NULL;
}

/* The script holds text at byte at. */
static bool TSC_At(uint32_t at, cstring_t text) {
    blobFile_t const *b = TSC_Script();
    size_t const n = strlen(text);
    return b && at + n <= ARRAY_COUNT(b->bytes) && !memcmp(b->bytes + at, text, n);
}

/* The script's line (from 1) starts with text. */
static bool TSC_Line(uint32_t line, cstring_t text) {
    blobFile_t const *b = TSC_Script();
    uint32_t at = 0;
    for (uint32_t l = 1; b && l < line && at < ARRAY_COUNT(b->bytes); at++) l += b->bytes[at] == '\n';
    return TSC_At(at, text);
}

/* The script window is up: its label drawn, and the script's first line, which a click on its left end puts the
 * caret before. */
static bool TSC_ClickFirstLine(cstring_t first) {
    teText_t const *t = TE_Find(first);
    if (!TE_Find(TSC_T("Eigener Skript-Code-#:")) || !t) return false;
    TE_Down(t->rect.x + 1, t->rect.y + t->rect.h / 2), te.release = true;
    return true;
}

/* By keyboard and mouse: F4 (or Module > Trigger Editor) shows the script, a click and Home put the caret at its
 * start, and the trigger is typed there: one edit for the run. A click on main()'s endfunction ends the run, the call
 * is typed before it, a second edit. Undo and Redo, by the Edit menu's item named Modify Trigger and by Ctrl+Y,
 * take that run back and bring it again, the window's text following. Validate finds nothing; Ctrl+S asks for a name
 * (the map is in an archive) and writes what maptool -script wrote into Maps\Launch-script.w3m, byte for byte. */
static void TSC_StepType(void) {
    teText_t const *t;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !TE_Drawn("Maps\\Launch-direct.w3m")) break;
        if (tsc_ed) TE_Key(SDLK_F4, 0), te.stage += 2;
        else if (TE_Click(TSC_T("Modul-#"))) te.stage++;
        break;
    case 1:
        T_ASSERT(TE_Find("F4") != NULL); /* the item's key */
        if (TE_Click(TSC_T("Auslöser-Editor-#"))) te.stage++;
        break;
    case 2:
        if (!TSC_ClickFirstLine("function config takes nothing returns nothing")) break;
        T_ASSERT(TE_Find(TSC_T("Auslöser-Editor-#")) != NULL && TE_Find("21") != NULL); /* the title; 20 lines and */
        T_ASSERT(TE_Find("22") == NULL); /* the empty one after the last line's end */
        te.stage++;
        break;
    case 3: TE_Key(SDLK_HOME, 0), tsc_typing = tsc_trigger, te.stage++; break;
    case 4:
        if (!TSC_Typed()) break;
        te.stage++;
        break;
    case 5:
        if (!TE_Find("29")) break; /* the gutter numbers the new lines */
        T_ASSERT(TSC_At(0, tsc_trigger) && TSC_Line(9, "function config"));
        T_EQ(ed.doc.count, 1u);
        T_EQ(ed.doc.history[0].kind, CMD_SCRIPT);
        T_ASSERT(Ed_Dirty());
        if (!(t = TE_Find("endfunction"))) break; /* the last drawn: main()'s */
        TE_Down(t->rect.x + 1, t->rect.y + t->rect.h / 2), te.release = true, tsc_typing = tsc_call, te.stage++;
        break;
    case 6:
        if (!TSC_Typed()) break;
        te.stage++;
        break;
    case 7:
        if (!TE_Find("30")) break;
        T_ASSERT(TSC_Line(28, "call ScriptInit()") && TSC_Line(29, "endfunction"));
        T_EQ(ed.doc.count, 2u); /* the click ended the first run */
        if (TE_Click(TSC_T("Bearbeiten-#"))) te.stage++;
        break;
    case 8: if (TE_Click(TSC_T("Rückgängig-#: Auslöser modifizieren-#"))) te.stage++; break;
    case 9:
        if (TE_Find("30")) break;
        T_ASSERT(TSC_Line(28, "endfunction") && TSC_At(0, tsc_trigger));
        T_EQ(ed.doc.done, 1u);
        TE_Key(SDLK_y, KMOD_LCTRL), te.stage++;
        break;
    case 10:
        if (!TE_Find("30") || !TE_Find("call ScriptInit()")) break;
        T_EQ(ed.doc.done, 2u);
        if (TE_Click(TSC_T("Datei-#"))) te.stage++;
        break;
    case 11: if (TE_Click(TSC_T("Kartenauslöser validieren-#"))) te.stage++; break;
    case 12:
        T_EQ(ed.dialog, DLG_NONE); /* the script passes: no dialog */
        TE_Key(SDLK_s, KMOD_LCTRL), te.stage++;
        break;
    case 13: if (TE_Find(TSC_T("Karte speichern unter-#"))) TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 14: TE_Type("Maps\\Script\\"), te.stage++; break;
    case 15: TE_Type("Edited.w3m"), te.stage++; break;
    case 16: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 17:
        if (ed.dialog != DLG_NONE || strcmp(ed.doc.path, TSC_SAVED)) break;
        T_ASSERT(TE_SameAs(TSC_SAVED, "Maps\\Launch-script.w3m"));
        T_ASSERT(!Ed_Dirty());
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, script_is_typed_undone_and_saved_as_maptool_saves_it) {
    FOR_LOOP(e, 2) {
        TE_Begin(TSC_StepType);
        Cvar_Set("fs_expansion", tsc_editions[e].expansion);
        tsc_ed = e;
        TE_Run("Maps\\Launch-direct.w3m");
        T_EQ(te.stage, 18u);
        TE_RemoveSaved(TSC_SAVED);
    }
    Cvar_Set("fs_expansion", "0");
}

/* The check by the File menu, on a broken function typed at the script's start: ScriptErrorDialog as
 * [ScriptErrorDialog] places it, World Editor's message for each error and the chosen one's line (the first, 2, in
 * Reign of Chaos, where FrozenThroneFixtureNative is not declared; a click on the second row shows 3). OK goes to the
 * line: what is typed next lands at its start. Test Map (Ctrl+F9) and Save As do nothing but show the errors again,
 * with World Editor's message in the status bar. Undone, the map saves again byte for byte as it was. */
static void TSC_StepErrors(void) {
    teText_t const *a, *b;
    uint32_t const line = tsc_ed ? 3 : 2;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !TE_Drawn("Maps\\Launch-direct.w3m")) break;
        TE_Key(SDLK_F4, 0), te.stage++;
        break;
    case 1: if (TSC_ClickFirstLine("function config takes nothing returns nothing")) te.stage++; break;
    case 2: TE_Key(SDLK_HOME, 0), tsc_typing = tsc_broken, te.stage++; break;
    case 3:
        if (!TSC_Typed()) break;
        te.stage++;
        break;
    case 4: if (TE_Find("25") && TE_Click(TSC_T("Datei-#"))) te.stage++; break;
    case 5: if (TE_Click(TSC_T("Kartenauslöser validieren-#"))) te.stage++; break;
    case 6:
        if (!TE_Find(TSC_T("Skript-Fehler-#"))) break; /* the dialog's title */
        T_EQ(ed.dialog, DLG_SCRIPT_ERRORS);
        T_ASSERT(TE_Find(tsc_ed ? "1 Fehler beim Kompilieren-X" : "2 Fehler beim Kompilieren (mehrere)-R") != NULL);
        a = TE_Find("Maps\\Launch-direct.w3m"), b = TE_Find(tsc_ed ? "1 Fehler beim Kompilieren-X"
                                                                  : "2 Fehler beim Kompilieren (mehrere)-R");
        T_ASSERT(a && b && b->rect.y - a->rect.y == tsc_editions[tsc_ed].info && b->rect.x == a->rect.x);
        a = TE_Find(TSC_T("Zeile-#:")), b = TE_Find(line == 2 ? "2" : "3");
        T_ASSERT(a && b && b->rect.x > a->rect.x && fabsf(b->rect.y - a->rect.y) <= 2);
        /* the row names the symbol after World Editor's message (ed_script.c); Reign of Chaos also lacks the native */
        T_ASSERT(TE_Find(TSC_T("Symbol nicht deklariert-#: Missing")) != NULL);
        T_ASSERT(tsc_ed || TE_Find("Symbol nicht deklariert-R: FrozenThroneFixtureNative") != NULL);
        T_ASSERT(TE_Find(line == 2 ? "call FrozenThroneFixtureNative()" : "call Missing()") != NULL);
        if (tsc_ed) te.stage += 2;
        else if (TE_Click("Symbol nicht deklariert-R: Missing")) te.stage++; /* the last row: Missing's */
        break;
    case 7:
        a = TE_Find("Zeile-R:"), b = TE_Find("3");
        if (!a || !b || fabsf(b->rect.y - a->rect.y) > 2) break;
        te.stage++;
        break;
    case 8: if (TE_Click(TSC_T("OK-#"))) te.stage++; break;
    case 9:
        if (ed.dialog != DLG_NONE) break;
        TE_Type("X"), te.stage++;
        break;
    case 10:
        if (!TSC_Line(3, "Xcall Missing()")) break;
        T_EQ(ed.doc.count, 2u); /* OK ended the first run */
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 11:
        if (!TSC_Line(3, "call Missing()")) break;
        TE_Key(SDLK_F9, KMOD_LCTRL), te.stage++;
        break;
    case 12:
        if (ed.dialog != DLG_SCRIPT_ERRORS) break;
        T_EQ(te.starts, 0u);
        T_STREQ(ed.status, TSC_T("Kartentest wegen Skript-Fehlern abgebrochen-# (Maps\\Launch-direct.w3m)"));
        if (TE_Click(TSC_T("OK-#"))) te.stage++;
        break;
    case 13: if (ed.dialog == DLG_NONE) TE_Key(SDLK_s, KMOD_LCTRL), te.stage++; break;
    case 14: if (TE_Find(TSC_T("Karte speichern unter-#"))) TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 15: TE_Type("Maps\\Script\\"), te.stage++; break;
    case 16: TE_Type("Bad.w3m"), te.stage++; break;
    case 17: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 18: {
        uint32_t size = 0;
        uint8_t *bad;
        if (ed.dialog != DLG_SCRIPT_ERRORS) break;
        T_STREQ(ed.status, TSC_T("Datei kann nicht gespeichert werden-# (Maps\\Launch-direct.w3m)"));
        T_ASSERT((bad = TE_ReadSaved(TSC_BAD, &size)) == NULL);
        free(bad);
        if (TE_Click(TSC_T("OK-#"))) te.stage++;
        break;
    }
    case 19:
        if (ed.dialog != DLG_NONE) break;
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 20:
        if (TE_Find("25")) break;
        T_EQ(ed.doc.done, 0u);
        TE_Key(SDLK_s, KMOD_LCTRL), te.stage++;
        break;
    case 21: if (TE_Find(TSC_T("Karte speichern unter-#"))) TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 22: TE_Type("Maps\\Script\\"), te.stage++; break;
    case 23: TE_Type("Same.w3m"), te.stage++; break;
    case 24: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 25:
        if (ed.dialog != DLG_NONE || strcmp(ed.doc.path, TSC_SAME)) break;
        T_ASSERT(TE_SameAs(TSC_SAME, "Maps\\Launch-direct.w3m"));
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, script_errors_show_at_their_line_and_block_saving) {
    FOR_LOOP(e, 2) {
        TE_Begin(TSC_StepErrors);
        Cvar_Set("fs_expansion", tsc_editions[e].expansion);
        tsc_ed = e;
        TE_Run("Maps\\Launch-direct.w3m");
        T_EQ(te.stage, 26u);
        TE_RemoveSaved(TSC_BAD), TE_RemoveSaved(TSC_SAME);
    }
    Cvar_Set("fs_expansion", "0");
}

/* The open map's file name has the bytes the original archive's has. */
static bool TSC_KeptFile(cstring_t original, cstring_t name) {
    void *orig;
    char err[160] = "";
    int const len = FS_ReadFileQ3(original, &orig);
    w3MapDoc_t doc = { 0 };
    bool const open = len > 0 && W3Map_Open(&doc, orig, (uint32_t)len, err, sizeof(err));
    w3MapFile_t const *a = open ? W3Map_Find(&doc, name) : NULL, *b = W3Map_Find(&ed.doc.map, name);
    bool const same = a && b && ARRAY_COUNT(a->bytes) == ARRAY_COUNT(b->bytes)
                      && !memcmp(a->bytes, b->bytes, ARRAY_COUNT(a->bytes));
    if (open) W3Map_Free(&doc);
    if (len > 0) FS_FreeFile(orig);
    return same;
}

/* A map with GUI triggers (war3map.wtg and war3map.wct, as the Codec maps have them): the first change to its script
 * warns, once, that World Editor would write the script again from them; saved, the map keeps both as they were. */
static void TSC_StepGui(void) {
    cstring_t const codec = tsc_editions[tsc_ed].codec;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !TE_Drawn(codec)) break;
        TE_Key(SDLK_F4, 0), te.stage++;
        break;
    case 1:
        if (!TE_Find(TSC_T("Eigener Skript-Code-#:")) || !TE_Find("1")) break;
        TE_Down(200, 160), te.release = true, te.stage++; /* into the text */
        break;
    case 2: TE_Key(SDLK_HOME, 0), te.stage++; break;
    case 3: TE_Type("// a"), te.stage++; break;
    case 4:
        /* the warning's last word too: its box was once a few lines short and cut the text after "again" */
        if (ed.dialog != DLG_SCRIPT_GUI || !TE_Drawn("This map's triggers were made") || !TE_Drawn("edits.")) break;
        if (TE_Click(TSC_T("OK-#"))) te.stage++;
        break;
    case 5: if (ed.dialog == DLG_NONE) TE_Type(" b"), te.stage++; break;
    case 6: TE_Key(SDLK_RETURN, 0), te.stage++; break; /* the comment on a line of its own */
    case 7:
        if (!TSC_At(0, "// a b\n")) break;
        T_EQ(ed.dialog, DLG_NONE); /* once only */
        TE_Key(SDLK_s, KMOD_LCTRL), te.stage++;
        break;
    case 8: if (TE_Find(TSC_T("Karte speichern unter-#"))) TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 9: TE_Type(tsc_ed ? "Maps\\Gui.w3x" : "Maps\\Gui.w3m"), te.stage++; break;
    case 10: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 11:
        if (ed.dialog != DLG_NONE || strncmp(ed.doc.path, "Maps\\Gui.", 9)) break;
        T_ASSERT(TSC_KeptFile(codec, "war3map.wtg") && TSC_KeptFile(codec, "war3map.wct"));
        T_ASSERT(!TSC_KeptFile(codec, "war3map.j"));
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, script_of_a_map_with_gui_triggers_warns_once) {
    FOR_LOOP(e, 2) {
        TE_Begin(TSC_StepGui);
        Cvar_Set("fs_expansion", tsc_editions[e].expansion);
        tsc_ed = e;
        TE_Run(tsc_editions[e].codec);
        T_EQ(te.stage, 12u);
        TE_RemoveSaved(e ? "Maps\\Gui.w3x" : "Maps\\Gui.w3m");
    }
    Cvar_Set("fs_expansion", "0");
}

/* World Editor's strings for the window, the dialog and each code, per edition; [ScriptErrorDialog]'s numbers. */
TEST(editor, script_strings_and_layout_follow_the_edition) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    FOR_LOOP(e, 2) {
        tsc_ed = e;
        Cvar_Set("fs_expansion", tsc_editions[e].expansion);
        T_ASSERT(ex.Init(NULL));
        T_STREQ(Ed_Text(S_MENU_MODULE), TSC_T("Modul-#"));
        T_STREQ(Ed_Text(S_MENU_MODULE_SCRIPTS), TSC_T("Auslöser-Editor-#"));
        T_STREQ(Ed_Text(S_MENU_CLOSEMODULE), TSC_T("Modul schließen-#"));
        T_STREQ(Ed_Text(S_MENU_VALIDATE), TSC_T("Kartenauslöser validieren-#"));
        T_STREQ(Ed_Text(S_UNDO_MODIFY_TRIGGER), TSC_T("Auslöser modifizieren-#"));
        T_STREQ(Ed_Text(S_ERROR_TESTABORTED), TSC_T("Kartentest wegen Skript-Fehlern abgebrochen-#"));
        ex.Shutdown();
    }
    Cvar_Set("fs_expansion", "0");
}

/* jass_check on its own: each source against those before it, an error's source and line from 1. A parse error
 * stops its source there; a name declared twice, a call to an undeclared name and a call with too many arguments are
 * World Editor's REDEFINITION, UNDECLARED_IDENTIFIER and ARG_COUNT. */
TEST(editor, jass_check_finds_world_editors_errors_at_their_lines) {
    static cstring_t const base = "type unit extends handle\nnative Kill takes unit u returns nothing\n";
    static struct {
        cstring_t script;
        uint32_t count;
        jassCheckCode_t code;
        uint32_t source, line;
        cstring_t name;
    } const cases[] = {
        { "function A takes nothing returns nothing\nendfunction\n", 0 },
        { "function A takes nothing returns nothing\nif true\nendif\nendfunction\n", 1, JASS_ERR_EXP_THEN, 1, 2 },
        { "\nfunction A takes nothing returns nothing\ncall B()\nendfunction\n", 1, JASS_ERR_UNDECLARED, 1, 3, "B" },
        { "native Kill takes unit u returns nothing\n", 1, JASS_ERR_REDEFINITION, 1, 1, "Kill" },
        { "function A takes unit u returns nothing\ncall Kill(u, u)\nendfunction\n", 1, JASS_ERR_ARG_COUNT, 1, 2,
          "Kill" },
    };
    jass_sethost(&(jassHost_t){ .MemAlloc = TSC_Alloc, .MemFree = free });
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        jassSource_t const src[2] = { { base, (uint32_t)strlen(base) },
                                      { cases[i].script, (uint32_t)strlen(cases[i].script) } };
        jassCheckError_t errors[TSC_ERRORS];
        uint32_t const n = jass_check(src, 2, errors, TSC_ERRORS);
        T_EQ(n, cases[i].count);
        if (!n || n != cases[i].count) continue;
        T_EQ(errors[0].code, cases[i].code);
        T_EQ(errors[0].source, cases[i].source);
        T_EQ(errors[0].line, cases[i].line);
        if (cases[i].name) T_STREQ(errors[0].name, cases[i].name);
    }
    T_STREQ(jass_checkname(JASS_ERR_UNDECLARED), "UNDECLARED_IDENTIFIER");
    T_ASSERT(jass_checkname(JASS_ERR_COUNT) == NULL);
}

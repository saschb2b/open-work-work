/*
 * test_editor_triggers.c - the map editor's Trigger Editor (games/warcraft-3/editor/ed_trigger.c and ed_trigger_ui.c,
 * docs/editor/triggers.md), with test_editor.h's hand, on Maps\Launch-generated.w3m and .w3x: the new map of the
 * fixture data with World Editor's default triggers ([DefaultTriggers] of the fixture's UI\TriggerData.txt: one
 * category and one trigger in Reign of Chaos, two and two in The Frozen Throne) and the script the editor generated
 * from them. The window's strings (War3Local and War3xLocal's WorldEditStrings.txt) end in -R or -X, the functions'
 * words are UI\TriggerStrings.txt's of the same archives, the icons [WorldEditArt]'s of UI\WorldEditData.txt:
 * values no retail file has. WESTRING_TOOLBAR_SE_NEWTRIGCOM and SEIcon_TriggerComment are left out of the fixtures.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_trigger_local.h"

#define TT_TEXTS 6   // edition texts TT_T keeps at once: a step names at most this many
#define TT_STATE 512 // bytes of ed_state's Trigger Editor part; its longest here is under 120
#define TT_EDITS 6   // edits the edit test makes: rename, disable, initially off, new category, move, delete

/* The edition a test runs in: its fs_expansion, the letter its strings end in, the map with default triggers and a
 * generated script, where the test saves it, and the triggers' counts in that map. */
static struct {
    cstring_t expansion;
    char tag;
    cstring_t map, saved;
    uint32_t cats, trigs;
} const tt_editions[] = {
    { "0", 'R', "Maps\\Launch-generated.w3m", "Maps\\Triggers\\Edited.w3m", 1, 1 },
    { "1", 'X', "Maps\\Launch-generated.w3x", "Maps\\Triggers\\Edited.w3x", 2, 2 },
};

static uint32_t tt_ed;      /* the edition of the running test */
static w3Bytes_t tt_wtg;    /* war3map.wtg as the map was opened */
static cstring_t tt_typing; /* what is left to type */

/* A fixture text of the running edition: text with each # the edition's letter. */
static cstring_t TT_T(cstring_t text) {
    static char out[TT_TEXTS][ED_MAX_STRING];
    static uint32_t next;
    char *s = out[next++ % TT_TEXTS], *at = s;
    snprintf(s, ED_MAX_STRING, "%s", text);
    while ((at = strchr(at, '#'))) *at = tt_editions[tt_ed].tag;
    return s;
}

/* A map file's bytes in the open document. */
static uint8_t const *TT_File(w3MapDoc_t *map, cstring_t name, uint32_t *n) {
    w3MapFile_t const *f = W3Map_Find(map, name);
    blobFile_t const *b = f ? f->data : NULL;
    *n = b ? ARRAY_COUNT(b->bytes) : f ? ARRAY_COUNT(f->bytes) : 0;
    return b ? b->bytes : f ? f->bytes : NULL;
}

/* The open map's war3map.wtg has the bytes it was opened with. */
static bool TT_Unchanged(void) {
    uint32_t n;
    uint8_t const *now = TT_File(&ed.doc.map, "war3map.wtg", &n);
    return now && n == ARRAY_COUNT(tt_wtg.bytes) && !memcmp(now, tt_wtg.bytes, n);
}

static void TT_Keep(void) {
    uint32_t n;
    uint8_t const *now = TT_File(&ed.doc.map, "war3map.wtg", &n);
    free(tt_wtg.bytes), tt_wtg.bytes = now ? malloc(n) : NULL, ARRAY_COUNT(tt_wtg.bytes) = tt_wtg.bytes ? n : 0;
    if (tt_wtg.bytes) memcpy(tt_wtg.bytes, now, n);
}

/* A press of button on the middle of the text drawn as label, let go after the next frame. */
static bool TT_Press(cstring_t label, uint8_t button) {
    teText_t const *t = TE_Find(label);
    if (!t) return false;
    TE_Press(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2, button, 1), te.release = true;
    return true;
}

/* ed_state's Trigger Editor part holds part. */
static bool TT_State(cstring_t part) {
    char state[TT_STATE];
    Ed_TrigState(state, sizeof(state));
    if (!strstr(state, part)) fprintf(stderr, "ed_state lacks '%s': %s\n", part, state);
    return strstr(state, part) != NULL;
}

/* An icon of the fixture's [WorldEditArt] is drawn: the file's name without the edition's letter and extension. */
static bool TT_Icon(cstring_t name) {
    char file[ED_MAX_STRING];
    float x, y;
    snprintf(file, sizeof(file), "%s-%c.blp", name, tt_editions[tt_ed].tag);
    return TE_Icon(file, &x, &y) != 0;
}

/* F4 on a map whose script World Editor's form is shows the Trigger Editor: the map, its categories open with their
 * triggers under them, each with [WorldEditArt]'s icon; nothing is changed. A click on the default trigger shows its
 * switches, its comment and, under World Editor's three heads, its event and actions in UI\TriggerStrings.txt's
 * words; DoNothing, which has none there, by its name; MeleeStartingAI with its function category's icon. A string
 * and an icon the data lacks are the key and no icon. */
static void TT_StepShow(void) {
    char count[ED_MAX_STRING];
    switch (te.stage) {
    case 0: if (ed.doc.open && TE_Drawn(tt_editions[tt_ed].map)) TT_Keep(), TE_Key(SDLK_F4, 0), te.stage++; break;
    case 1:
        if (!TE_Find(TT_T("Nahkampf-Initialisierung-#"))) break;
        T_ASSERT(Ed_TrigShown() && !Ed_Dirty() && !Ed_CanUndo());
        T_ASSERT(TE_Find(TT_T("Auslöser-Editor-#")) && TE_Find(TT_T("Initialisierung-#")) && TE_Find(strrchr(tt_editions[tt_ed].map, '\\') + 1));
        T_ASSERT(TT_Icon("Test-CategoryOpen") && TT_Icon("Test-Trigger") && !TT_Icon("Test-Category"));
        T_ASSERT(TT_Icon("Test-Variables") && TT_Icon("Test-NewCategory") && TT_Icon("Test-NewTrigger"));
        T_ASSERT(!TE_Find(TT_T("Ereignisse-#"))); /* the map's row is chosen: no trigger's functions */
        snprintf(count, sizeof(count), "te=map te_categories=%u te_triggers=%u te_variables=0 te_name=\"\"", tt_editions[tt_ed].cats, tt_editions[tt_ed].trigs);
        T_ASSERT(TT_State(count));
        T_STREQ(edt.text[TS_TIP_COMMENT], "WESTRING_TOOLBAR_SE_NEWTRIGCOM");
        T_ASSERT(!edt.art[TI_COMMENT][0] && !edt.icons[TI_COMMENT]);
        te.stage += TE_Click(TT_T("Nahkampf-Initialisierung-#"));
        break;
    case 2:
        if (!TE_Find(TT_T("Beim Kartenstart-#"))) break;
        T_ASSERT(TE_Find(TT_T("Ereignisse-#")) && TE_Find(TT_T("Bedingungen-#")) && TE_Find(TT_T("Aktionen-#")));
        T_ASSERT(TE_Find(TT_T("Computergegner starten-#")) && TE_Find(TT_T("Siegbedingungen pruefen-#")));
        T_ASSERT((TE_Find("DoNothing") != NULL) == (tt_ed == 1)); /* The Frozen Throne's default trigger has it */
        T_ASSERT(TT_Icon("Test-Event") && TT_Icon("Test-Condition") && TT_Icon("Test-Action") && TT_Icon("Test-Actions"));
        T_ASSERT(TE_Find(TT_T("An-#")) && TE_Find(TT_T("Zu Beginn an-#")) && !TE_Find(TT_T("Bei Kartenstart-#")));
        T_ASSERT(TE_Find(TT_T("Trigger-Kommentar-#")) && TE_Find(TT_T("Standard-Nahkampf-Initialisierung-#")));
        snprintf(count, sizeof(count), "te=trigger te_categories=%u", tt_editions[tt_ed].cats);
        T_ASSERT(TT_State(count) && TT_State(TT_T("te_name=\"Nahkampf-Initialisierung-#\"")));
        T_ASSERT(!Ed_Dirty() && !Ed_CanUndo() && TT_Unchanged());
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, triggers_show_the_tree_and_a_trigger_in_words) {
    FOR_LOOP(e, 2) {
        tt_ed = e;
        TE_Begin(TT_StepShow);
        Cvar_Set("fs_expansion", tt_editions[e].expansion);
        TE_Run(tt_editions[e].map);
        T_EQ(te.stage, 3u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* The default trigger, wherever the edits put it. */
static wtgTrigger_t const *TT_Trigger(cstring_t name) {
    FOR_EACH_ARRAY(wtgTrigger_t, g, edt.t.triggers) if (!strcmp(g->name, name)) return g;
    return NULL;
}

/* By keys and the mouse: the default trigger is renamed with F2 (a name of spaces is refused with World Editor's
 * warning), disabled and set initially off by its checkboxes; the tree's menu makes a category, the trigger is
 * dragged onto it and Delete deletes it. Each is one edit under World Editor's name in the Edit menu; Ctrl+Z six
 * times gives the file as it was opened, Ctrl+Y brings the edits back, and Save As writes the map the game's reader
 * reads the triggers from. */
static void TT_StepEdit(void) {
    wtgTrigger_t const *g;
    teText_t const *t;
    uint32_t const cats = tt_editions[tt_ed].cats, trigs = tt_editions[tt_ed].trigs;
    switch (te.stage) {
    case 0: if (ed.doc.open && TE_Drawn(tt_editions[tt_ed].map)) TT_Keep(), TE_Key(SDLK_F4, 0), te.stage++; break;
    case 1: if (TE_Click(TT_T("Nahkampf-Initialisierung-#"))) te.stage++; break;
    case 2: if (TE_Find(TT_T("Beim Kartenstart-#"))) TE_Key(SDLK_F2, 0), te.stage++; break;
    case 3: TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 4: TE_Type("   "), te.stage++; break;
    case 5: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 6:
        T_STREQ(ed.status, TT_T("Nur Leerzeichen-#")); /* refused: the field stays, nothing is an edit */
        T_ASSERT(TT_Trigger(TT_T("Nahkampf-Initialisierung-#")) && ed.doc.count == 0);
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 7: TE_Type("Umbenannt"), te.stage++; break;
    case 8: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 9:
        if (!TE_Find("Umbenannt")) break;
        T_ASSERT(TT_Trigger("Umbenannt") && !TT_Trigger(TT_T("Nahkampf-Initialisierung-#")) && Ed_Dirty());
        T_EQ(ed.doc.count, 1u);
        T_EQ(ed.doc.history[0].kind, CMD_TRIGGERS);
        te.stage += TE_Click(TT_T("An-#"));
        break;
    case 10:
        if (ed.doc.count != 2) break;
        T_ASSERT((g = TT_Trigger("Umbenannt")) && !g->enabled);
        T_ASSERT(TE_Grey("Umbenannt"));
        T_ASSERT(TT_Icon("Test-TriggerDisabled"));
        te.stage += TE_Click(TT_T("Zu Beginn an-#"));
        break;
    case 11:
        if (ed.doc.count != 3) break;
        T_ASSERT((g = TT_Trigger("Umbenannt")) && g->off == 1);
        te.stage += TT_Press("Umbenannt", SDL_BUTTON_RIGHT);
        break;
    case 12: if (TE_Click(TT_T("Neue Kategorie-#"))) te.stage++; break;
    case 13:
        if (ed.doc.count != 4 || !TE_Find(TT_T("Namenlose Kategorie-# 001")) || !(t = TE_Find("Umbenannt"))) break;
        T_EQ(ARRAY_COUNT(edt.t.categories), cats + 1);
        T_ASSERT(TT_State(TT_T("te=category")) && TT_State(TT_T("te_name=\"Namenlose Kategorie-# 001\"")));
        TE_Down(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2), te.stage++;
        break;
    case 14:
        if (!(t = TE_Find(TT_T("Namenlose Kategorie-# 001")))) break;
        TE_Move(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2), te.stage++;
        break;
    case 15: TE_Up(), te.stage++; break;
    case 16:
        if (ed.doc.count != 5) break;
        T_ASSERT((g = TT_Trigger("Umbenannt")) && g->category == edt.t.categories[cats].id && g == &edt.t.triggers[trigs - 1]);
        T_ASSERT(Ed_TrigSel() == g); /* the moved trigger stays chosen */
        TE_Key(SDLK_DELETE, 0), te.stage++;
        break;
    case 17:
        if (ed.doc.count != TT_EDITS) break;
        T_ASSERT(!TT_Trigger("Umbenannt") && !TE_Find("Umbenannt") && TT_State("te=map"));
        T_EQ(ARRAY_COUNT(edt.t.triggers), trigs - 1);
        te.stage += TE_Click(TT_T("Bearbeiten-#"));
        break;
    case 18: if (TE_Click(TT_T("Rückgängig-#: Trigger weg-#"))) te.stage++; break;
    case 19:
        if (ed.doc.done != TT_EDITS - 1 || !TE_Find("Umbenannt")) break;
        te.stage += TE_Click(TT_T("Bearbeiten-#"));
        break;
    case 20: if (TE_Click(TT_T("Rückgängig-#: Trigger verschoben-#"))) te.stage++; break;
    case 21: case 22: case 23: case 24: TE_Key(SDLK_z, KMOD_LCTRL), te.stage++; break;
    case 25:
        if (ed.doc.done) break;
        T_ASSERT(TT_Unchanged() && TT_Trigger(TT_T("Nahkampf-Initialisierung-#")) && !TE_Find("Umbenannt"));
        T_EQ(ARRAY_COUNT(edt.t.categories), cats);
        te.stage += TE_Click(TT_T("Bearbeiten-#"));
        break;
    case 26: if (TE_Click(TT_T("Wiederholen-#: Auslöser modifizieren-#"))) te.stage++; break;
    case 27: case 28: case 29: case 30: case 31: TE_Key(SDLK_y, KMOD_LCTRL), te.stage++; break;
    case 32:
        if (ed.doc.done != TT_EDITS) break;
        T_ASSERT(!TT_Trigger("Umbenannt") && ARRAY_COUNT(edt.t.categories) == cats + 1);
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++; /* the trigger back, to save it */
        break;
    case 33: if (TT_Trigger("Umbenannt")) TE_Key(SDLK_s, KMOD_LCTRL | KMOD_LSHIFT), te.stage++; break;
    case 34: if (TE_Find(TT_T("Karte speichern unter-#"))) TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 35: TE_Type("Maps\\Triggers\\"), te.stage++; break;
    case 36: TE_Type(strrchr(tt_editions[tt_ed].saved, '\\') + 1), te.stage++; break;
    case 37: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 38:
        if (ed.dialog != DLG_NONE || strcmp(ed.doc.path, tt_editions[tt_ed].saved)) break;
        T_ASSERT(!Ed_Dirty());
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

/* The saved map's triggers through the game's reader, and its script: the disabled trigger has no functions in it,
 * only its global, which World Editor declares for a disabled trigger too. */
static void TT_CheckSaved(void) {
    w3MapDoc_t map;
    w3Triggers_t t = { 0 };
    uint32_t size = 0, n, m;
    char err[160] = "";
    uint8_t *saved = TE_ReadSaved(tt_editions[tt_ed].saved, &size);
    T_ASSERT(saved && W3Map_Open(&map, saved, size, err, sizeof(err)));
    if (!saved || err[0]) return free(saved);
    uint8_t const *wtg = TT_File(&map, "war3map.wtg", &n), *wct = TT_File(&map, "war3map.wct", &m);
    w3Bytes_t a = { .bytes = (uint8_t *)wtg }, b = { .bytes = (uint8_t *)wct };
    ARRAY_COUNT(a.bytes) = n, ARRAY_COUNT(b.bytes) = m;
    T_ASSERT(W3_ReadTriggers(a, b, &edt.data, &t, err, sizeof(err)));
    T_EQ(ARRAY_COUNT(t.categories), tt_editions[tt_ed].cats + 1);
    T_EQ(ARRAY_COUNT(t.triggers), tt_editions[tt_ed].trigs);
    wtgTrigger_t const *g = ARRAY_COUNT(t.triggers) ? &t.triggers[ARRAY_COUNT(t.triggers) - 1] : NULL;
    T_ASSERT(g && !strcmp(g->name, "Umbenannt") && !g->enabled && g->off && g->category == t.categories[ARRAY_COUNT(t.categories) - 1].id);
    T_STREQ(t.categories[ARRAY_COUNT(t.categories) - 1].name, TT_T("Namenlose Kategorie-# 001"));
    uint8_t const *j = TT_File(&map, "war3map.j", &n);
    char *script = j ? calloc(1, n + 1) : NULL;
    T_ASSERT(script != NULL);
    if (script) {
        memcpy(script, j, n);
        T_ASSERT(strstr(script, "function InitCustomTriggers") && !strstr(script, "Trig_Umbenannt") && !strstr(script, "Trig_Nahkampf"));
        T_ASSERT(strstr(script, "    trigger                 gg_trg_Umbenannt           = null\r\n") != NULL);
    }
    free(script), W3_FreeTriggers(&t), W3Map_Free(&map), free(saved);
}

TEST(editor, triggers_are_renamed_switched_moved_and_deleted_as_edits) {
    FOR_LOOP(e, 2) {
        tt_ed = e;
        TE_Begin(TT_StepEdit);
        Cvar_Set("fs_expansion", tt_editions[e].expansion);
        TE_RemoveSaved(tt_editions[e].saved);
        TE_Run(tt_editions[e].map);
        T_EQ(te.stage, 39u);
        TT_CheckSaved();
        TE_RemoveSaved(tt_editions[e].saved);
    }
    free(tt_wtg.bytes), tt_wtg = (w3Bytes_t){ 0 };
    Cvar_Set("fs_expansion", "0");
}

/* Three variables put into the triggers as one edit, as the Variables dialog's editing will: an integer without a
 * value, a timer without one and an integer array of 3 starting at 5. */
static void TT_AddVars(void) {
    static struct { cstring_t name, type; uint32_t array, size, init; cstring_t value; } const vars[] = {
        { "Zahl", "integer", 0, 1, 0, "" },
        { "Uhr", "timer", 0, 1, 0, "" },
        { "Feld", "integer", 1, 3, 1, "5" },
    };
    wtgVar_t *list = calloc(sizeof(vars) / sizeof(*vars), sizeof(*list));
    T_ASSERT(list && !ARRAY_COUNT(edt.t.vars));
    if (!list) return;
    FOR_LOOP(i, sizeof(vars) / sizeof(*vars))
        list[i] = (wtgVar_t){ strdup(vars[i].name), strdup(vars[i].type), 1, vars[i].array, vars[i].size, vars[i].init, strdup(vars[i].value) };
    free(edt.t.vars), edt.t.vars = list, ARRAY_COUNT(edt.t.vars) = sizeof(vars) / sizeof(*vars);
    T_ASSERT(Ed_TrigCommit(TS_UNDO_MODIFY_TRIGGER, false));
}

/* The toolbar's first button shows the Variables dialog, [VariablesDialog]'s size: each variable's name, its type
 * by [TriggerTypes]'s string and its value, or the type's default of [TriggerTypeDefaults] marked as the default
 * (the mark's leading space, as 1.29.2's file has it, is not part of the value the data reader gives). In
 * The Frozen Throne the map's row holds the custom script code: a line typed into it is one edit. Ctrl+S, Save As:
 * the saved script declares and sets the variables as World Editor does and holds the code. */
static void TT_StepVars(void) {
    teText_t const *t;
    float x, y;
    char icon[ED_MAX_STRING];
    switch (te.stage) {
    case 0: if (ed.doc.open && TE_Drawn(tt_editions[tt_ed].map)) TE_Key(SDLK_F4, 0), te.stage++; break;
    case 1:
        if (!TE_Find(TT_T("Nahkampf-Initialisierung-#"))) break;
        T_ASSERT((TE_Find(TT_T("Eigener Skript-Code-#:")) != NULL) == (tt_ed == 1)); /* war3map.wct's version 1 */
        TT_AddVars();
        snprintf(icon, sizeof(icon), "Test-Variables-%c.blp", tt_editions[tt_ed].tag);
        if (TE_Icon(icon, &x, &y)) TE_Down(x, y), te.release = true, te.stage++;
        break;
    case 2:
        if (ed.dialog != DLG_TRIGGER || !(t = TE_Find(TT_T("Variablenfenster-#")))) break;
        T_ASSERT(TE_Find(TT_T("Name der Variable-#")) && TE_Find(TT_T("Typ der Variable-#")) && TE_Find(TT_T("Anfangswert-#")));
        T_ASSERT(TE_Find("Zahl") && TE_Find(TT_T("Ganzzahl-#")) && TE_Find(TT_T("7(Standard)-#")));
        T_ASSERT(TE_Find("Uhr") && TE_Find(TT_T("Zeitgeber-#")) && TE_Drawn(TT_T("Neuer Zeitgeber-#(Standard)")));
        T_ASSERT(TE_Find("Feld") && TE_Find(TT_T("Ganzzahl-# Feld-# (3)")) && TE_Find("5"));
        T_ASSERT(TT_State("te_variables=3"));
        te.stage += TE_Click(TT_T("OK-#"));
        break;
    case 3:
        if (ed.dialog != DLG_NONE) break;
        if (!tt_ed) te.stage += 3; /* a Reign of Chaos map has no custom script code */
        else if ((t = TE_Find(TT_T("Eigener Skript-Code-#:")))) TE_Down(t->rect.x + TE_WINDOW_W / 4, t->rect.y + t->rect.h + 40), te.release = true, te.stage++;
        break;
    case 4: tt_typing = "function Eigenes takes nothing returns nothing\nendfunction\n", te.stage++; break;
    case 5: if (TE_TypeLines(&tt_typing)) te.stage++; break;
    case 6:
        T_EQ(ed.doc.count, tt_ed ? 2u : 1u); /* the variables, and the run of typing */
        TE_Key(SDLK_s, KMOD_LCTRL | KMOD_LSHIFT), te.stage++;
        break;
    case 7: if (TE_Find(TT_T("Karte speichern unter-#"))) TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 8: TE_Type("Maps\\Triggers\\"), te.stage++; break;
    case 9: TE_Type(strrchr(tt_editions[tt_ed].saved, '\\') + 1), te.stage++; break;
    case 10: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 11:
        if (ed.dialog != DLG_NONE || strcmp(ed.doc.path, tt_editions[tt_ed].saved)) break;
        T_ASSERT(!Ed_Dirty() && !Ed_TrigStale());
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, triggers_variables_and_custom_script_code_go_into_the_saved_script) {
    FOR_LOOP(e, 2) {
        w3MapDoc_t map;
        uint32_t size = 0, n = 0;
        char err[160] = "";
        tt_ed = e;
        TE_Begin(TT_StepVars);
        Cvar_Set("fs_expansion", tt_editions[e].expansion);
        TE_RemoveSaved(tt_editions[e].saved);
        TE_Run(tt_editions[e].map);
        T_EQ(te.stage, 12u);
        uint8_t *saved = TE_ReadSaved(tt_editions[e].saved, &size);
        T_ASSERT(saved && W3Map_Open(&map, saved, size, err, sizeof(err)));
        uint8_t const *j = saved && !err[0] ? TT_File(&map, "war3map.j", &n) : NULL;
        char *s = j ? calloc(1, n + 1) : NULL;
        T_ASSERT(s != NULL);
        if (s) {
            memcpy(s, j, n);
            /* the fixture's default of an integer is 7, a timer's a call, which InitGlobals makes */
            T_ASSERT(strstr(s, "    integer                 udg_Zahl                   = 7"));
            T_ASSERT(strstr(s, "    timer                   udg_Uhr                    = null"));
            T_ASSERT(strstr(s, "    integer array           udg_Feld"));
            T_ASSERT(strstr(s, "function InitGlobals takes nothing returns nothing") && strstr(s, "    local integer i = 0"));
            T_ASSERT(strstr(s, "    set udg_Zahl = 7") && strstr(s, "    set udg_Uhr = CreateTimer()"));
            /* war3map.wtg's version 4 holds no size: World Editor 1.29.2 writes such an array to 1 */
            T_ASSERT(strstr(s, e ? "        exitwhen (i > 3)" : "        exitwhen (i > 1)") && strstr(s, "        set udg_Feld[i] = 5"));
            T_ASSERT((strstr(s, "function Eigenes takes nothing returns nothing") != NULL) == (e == 1));
        }
        free(s);
        if (saved && !err[0]) W3Map_Free(&map);
        free(saved), TE_RemoveSaved(tt_editions[e].saved);
    }
    Cvar_Set("fs_expansion", "0");
}

/* A map whose war3map.j is not World Editor's own keeps the script window: its triggers are not what the script was
 * written from, and a save must not write it again from them. */
static void TT_StepOwn(void) {
    switch (te.stage) {
    case 0: if (ed.doc.open && TE_Drawn("Maps\\Launch-direct.w3m")) TE_Key(SDLK_F4, 0), te.stage++; break;
    case 1:
        if (!TE_Find(TT_T("Eigener Skript-Code-#:")) || !TE_Find("function config takes nothing returns nothing")) break;
        T_ASSERT(!Ed_TrigShown() && Ed_ScriptShown() && !Ed_TrigStale() && TT_State("") && !TE_Find(TT_T("Ereignisse-#")));
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, trigger_editor_leaves_a_script_of_another_form_as_text) {
    FOR_LOOP(e, 2) {
        char state[TT_STATE] = "x";
        tt_ed = e;
        TE_Begin(TT_StepOwn);
        Cvar_Set("fs_expansion", tt_editions[e].expansion);
        TE_Run("Maps\\Launch-direct.w3m");
        T_EQ(te.stage, 2u);
        Ed_TrigState(state, sizeof(state));
        T_STREQ(state, "");
    }
    Cvar_Set("fs_expansion", "0");
}

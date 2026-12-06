/*
 * test_editor_melee.c - war3map.w3i's melee flag as World Editor keeps it (games/warcraft-3/editor/ed_melee.c,
 * games/warcraft-3/common/w3_melee.c, docs/editor/melee.md). The editor test drives File > New Map, Scenario > Force
 * Properties and the saves through command files alone, as an agent does (docs/editor/scripted-control.md): pixels
 * come from what the last frame drew. The fixture data (resources-src/EditorData) gives each edition default triggers
 * of its own (UI\TriggerData.txt: one trigger of three functions in Reign of Chaos, two categories and two triggers in
 * The Frozen Throne, the functions those the map script's tests call, docs/editor/map-script.md) and tags the
 * strings with the edition (-R, -X); Reign of Chaos has no string for the game interface's reason.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_control.h"
#include "games/warcraft-3/editor/ed_melee.h"
#include "games/warcraft-3/common/w3_melee.h"
#include "games/warcraft-3/common/w3_units.h"
#include "common/mapinfo.h"

#define TM_SCRIPT 1024 // bytes; one stage's command file
#define TM_WTG 1024    // bytes; a war3map.wtg the rule test builds: the fixtures' default triggers take about 250

/* An edition: its fs_expansion, the letter its strings end in, where the new map is saved while it is a melee map and
 * after it stopped being one, its pathing map and where that is saved. */
static struct {
    cstring_t expansion;
    char tag;
    cstring_t kept, custom, map, saved;
} const tm_editions[] = {
    { "0", 'R', "Maps\\Melee\\Kept.w3m", "Maps\\Melee\\Custom.w3m", TE_PATHING, "Maps\\Melee\\Path.w3m" },
    { "1", 'X', "Maps\\Melee\\Kept.w3x", "Maps\\Melee\\Custom.w3x", TE_PATHING_TFT, "Maps\\Melee\\Path.w3x" },
};

static uint32_t tm_ed;    /* the edition of the running test */
static PATHSTR tm_cmdfile;

/* A fixture text of the running edition: text with each # the edition's letter. */
static cstring_t TM_T(cstring_t text) {
    static char out[4][2 * ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tm_editions[tm_ed].tag, out[next++ & 3], sizeof(out[0]));
}

/* The next stage's command file, written under another name and renamed as Com_RunCommandFile asks: its lines, then
 * te_done set to the stage it finishes. */
static void TM_Script(cstring_t fmt, ...) {
    char text[TM_SCRIPT];
    PATHSTR tmp;
    va_list args;
    va_start(args, fmt);
    int const n = vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    T_ASSERT(n > 0 && n < (int)sizeof(text) - 32);
    snprintf(text + n, sizeof(text) - (size_t)n, "\nset te_done %u\n", ++te.stage);
    T_ASSERT(snprintf(tmp, sizeof(tmp), "%s.tmp", tm_cmdfile) < (int)sizeof(tmp));
    FILE *f = fopen(tmp, "wb");
    T_NOT_NULL(f);
    if (!f) return;
    T_EQ(fwrite(text, 1, strlen(text), f), strlen(text));
    fclose(f);
    T_EQ(rename(tmp, tm_cmdfile), 0);
}

/* A click on the middle of a text of the last frame, as a script's line; a second text for a second click. */
static void TM_ClickScript(cstring_t first, cstring_t then) {
    teText_t const *a = TE_Find(first), *b = then ? TE_Find(then) : NULL;
    T_ASSERT(a && (!then || b));
    if (!a || (then && !b)) return;
    int const ax = (int)(a->rect.x + a->rect.w / 2), ay = (int)(a->rect.y + a->rect.h / 2);
    if (!b) TM_Script("ed_click %d %d", ax, ay);
    else TM_Script("ed_click %d %d\ned_click %d %d", ax, ay, (int)(b->rect.x + b->rect.w / 2), (int)(b->rect.y + b->rect.h / 2));
}

/* war3map.w3i of the map saved at a user map path, read through the map-file codecs the game reads it with: its
 * flags and game data set; false when the map or the file does not read. */
static bool TM_Saved(cstring_t path, uint32_t *flags, uint32_t *dataset) {
    uint32_t size = 0;
    char err[160] = "";
    w3MapDoc_t doc = { 0 };
    uint8_t *data = TE_ReadSaved(path, &size);
    bool ok = data && W3Map_Open(&doc, data, size, err, sizeof(err));
    if (ok) W3Map_Decode(&doc);
    w3MapFile_t const *file = ok ? W3Map_Find(&doc, "war3map.w3i") : NULL;
    w3iFile_t const *w = file ? file->data : NULL;
    if (w) *flags = w->flags, *dataset = w->dataset;
    if (ok) W3Map_Free(&doc);
    free(data);
    return w != NULL;
}

/* The reproduction (kgs-td's docs/editor-build.md, gap 2) by command files alone: New Map, saved while nothing else
 * was done, keeps the melee flag; Scenario > Force Properties > Use Custom Forces, OK takes it away in the same edit,
 * with World Editor's warning and reason on the status bar and "No" beside the status bar's melee word; Undo and Redo
 * carry the flag with the edit; the map saved then has no melee flag, custom forces and the default game data set. */
static void TM_StepForces(void) {
    char state[1024], warning[2 * ED_MAX_STRING], told[3 * ED_MAX_STRING];
    uint32_t flags = 0, dataset = 99;
    w3iFile_t const *w = ed.doc.w3i;
    if (Cvar_Integer("te_done", 0) != (int)te.stage) return; /* the last stage's script is still running */
    snprintf(warning, sizeof(warning), "%s %s", TM_T("Diese Karte wird nicht mehr als Nahkampf-Karte behandelt. Grund-#:"), TM_T("Eigene Streitkräfte wurden eingerichtet-# ..."));
    /* the saved map has the script the save wrote, whose config OK rewrites with the forces: the status bar says so
     * before the warning (docs/editor/map-script.md) */
    snprintf(told, sizeof(told), "%s   %s", TM_T("Eigener Skript-Code-# (war3map.j: config)"), warning);
    switch (te.stage) {
    case 0: if (!ed.doc.open && ed.dialog == DLG_NONE) TM_Script("ed_key ctrl+n"); break;
    case 1: if (TE_Find(TM_T("Neue Karte erzeugen-#"))) TM_ClickScript(TM_T("OK-#"), NULL); break;
    case 2:
        if (!ed.doc.open || ed.dialog != DLG_NONE) break;
        T_ASSERT(w && w->flags & melee_map && !(w->flags & use_custom_forces));
        T_ASSERT(TE_Drawn(TM_T("Nahkampf-Karte-#: Ja-#")));
        TE_RemoveSaved(tm_editions[tm_ed].kept), TE_RemoveSaved(tm_editions[tm_ed].custom);
        TM_Script("ed_key ctrl+s\ned_key ctrl+a\ned_type %s\ned_key Return", tm_editions[tm_ed].kept);
        break;
    case 3:
        T_ASSERT(TM_Saved(tm_editions[tm_ed].kept, &flags, &dataset) && flags & melee_map); /* left melee, it stays */
        T_ASSERT(ed.doc.count == 0 && w->flags & melee_map && !ed.status[0]);
        TM_ClickScript(TM_T("Szenario-#"), NULL);
        break;
    case 4: TM_ClickScript(TM_T("Streitmacht-Eigenschaften-# ..."), NULL); break;
    case 5:
        T_EQ(ed.dialog, DLG_SCENARIO);
        TM_ClickScript(TM_T("Eigene Streitmächte verwenden-#"), TM_T("OK-#"));
        break;
    case 6: {
        edCmd_t const *cmd = Ed_UndoCmd();
        T_EQ(ed.dialog, DLG_NONE);
        T_ASSERT(ed.doc.count == 1 && cmd && cmd->kind == CMD_PROPS && cmd->melee); /* one edit, the flag with it */
        T_ASSERT(w->flags & use_custom_forces && !(w->flags & melee_map));
        T_STREQ(ed.status, told);
        char seen[80]; /* the notice and the warning's first words: the status bar cuts the text at its width */
        snprintf(seen, sizeof(seen), "%.*s", (int)sizeof(seen) - 1, told); /* a cut on purpose: precision says so */
        T_ASSERT(TE_Drawn(TM_T("Nahkampf-Karte-#: Nein-#")) && TE_Drawn(seen));
        Ed_StateLine(state, sizeof(state));
        T_ASSERT(strstr(state, warning) != NULL);
        TM_Script("ed_key ctrl+z");
        break;
    }
    case 7:
        T_ASSERT(ed.doc.done == 0 && w->flags & melee_map && !(w->flags & use_custom_forces));
        T_ASSERT(TE_Drawn(TM_T("Nahkampf-Karte-#: Ja-#")));
        TM_Script("ed_key ctrl+y");
        break;
    case 8:
        T_ASSERT(ed.doc.done == 1 && w->flags & use_custom_forces && !(w->flags & melee_map));
        TM_ClickScript(TM_T("Datei-#"), NULL);
        break;
    case 9: TM_ClickScript(TM_T("Karte speichern unter-# ..."), NULL); break;
    case 10:
        T_EQ(ed.dialog, DLG_SAVE_AS);
        TM_Script("ed_key ctrl+a\ned_type %s\ned_key Return", tm_editions[tm_ed].custom);
        break;
    case 11:
        T_STREQ(ed.doc.path, tm_editions[tm_ed].custom);
        T_ASSERT(TM_Saved(tm_editions[tm_ed].custom, &flags, &dataset));
        /* What the game takes a custom map by: no melee flag, so the lobby gives the default teams by the map's
         * forces (GameSetup_DefaultTeamForSlot) and the default game data set (0) is Custom (G_MapGameDataSet). */
        T_ASSERT(!(flags & melee_map) && flags & use_custom_forces);
        T_EQ(dataset, 0u);
        T_ASSERT(TM_Saved(tm_editions[tm_ed].kept, &flags, &dataset) && flags & melee_map); /* the first save stays */
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor, melee_flag_goes_with_custom_forces_by_script) {
    snprintf(tm_cmdfile, sizeof(tm_cmdfile), "%s", Test_TempPath("editor-melee.cmd"));
    FOR_LOOP(e, sizeof(tm_editions) / sizeof(*tm_editions)) {
        tm_ed = e;
        TE_Begin(TM_StepForces);
        Cvar_Set("fs_expansion", tm_editions[e].expansion);
        Cvar_Set("te_done", "0");
        Cvar_Set("com_cmdfile", tm_cmdfile);
        TE_Run(NULL);
        T_EQ(te.stage, 12u);
    }
    Cvar_Set("com_cmdfile", "");
    Cvar_Set("fs_expansion", "0");
}

/* The pathing map carries the melee flag though it has players' units, a script of its own and no triggers: a map
 * World Editor's rule does not predict. Opened and saved with nothing done it keeps its bytes. Its first edit (a
 * doodad deleted) takes the flag away as part of that edit; Undo gives it back, and the save is the map again; Redo
 * and a save write the map without the flag. */
static void TM_StepKeeps(void) {
    uint32_t flags = 0, dataset = 0;
    w3iFile_t const *w = ed.doc.w3i;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        T_ASSERT(w && w->flags & melee_map);
        T_ASSERT(Ed_SaveAs(tm_editions[tm_ed].saved) && TE_SameAs(tm_editions[tm_ed].saved, tm_editions[tm_ed].map));
        T_ASSERT(w->flags & melee_map && !ed.status[0]);
        Ed_Delete(LAYER_DOODADS, 0);
        T_ASSERT(!(w->flags & melee_map) && Ed_UndoCmd()->melee && ed.status[0]);
        T_ASSERT(strstr(ed.status, TM_T("Grund-#: ")) != NULL);
        Ed_Undo();
        T_ASSERT(w->flags & melee_map);
        T_ASSERT(Ed_Save() && TE_SameAs(tm_editions[tm_ed].saved, tm_editions[tm_ed].map));
        Ed_Redo();
        T_ASSERT(!(w->flags & melee_map));
        T_ASSERT(Ed_Save() && TM_Saved(tm_editions[tm_ed].saved, &flags, &dataset) && !(flags & melee_map));
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor, melee_flag_changes_with_an_edit_and_its_undo) {
    FOR_LOOP(e, sizeof(tm_editions) / sizeof(*tm_editions)) {
        tm_ed = e;
        TE_Begin(TM_StepKeeps);
        Cvar_Set("fs_expansion", tm_editions[e].expansion);
        TE_Run(tm_editions[e].map);
        T_EQ(te.stage, 1u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* ------------------------------------------------------------------------------------------------ the rule */

typedef struct { uint8_t bytes[TM_WTG]; uint32_t size; } tmWtg_t;

static void TM_Int(tmWtg_t *w, uint32_t v) { memcpy(w->bytes + w->size, &v, 4), w->size += 4; }
static void TM_Str(tmWtg_t *w, cstring_t s) { memcpy(w->bytes + w->size, s, strlen(s) + 1), w->size += (uint32_t)strlen(s) + 1; }

/* A war3map.wtg of a version (4 or 7) holding the default triggers as the 1.29.2 melee maps hold theirs, each trigger
 * named name; extra is one more action after the last trigger's, off whether the first trigger is disabled. */
static tmWtg_t TM_Wtg(uint32_t ver, w3DefTriggers_t const *def, cstring_t name, cstring_t extra, bool off) {
    tmWtg_t w = { .size = 0 };
    memcpy(w.bytes, "WTG!", 4), w.size = 4;
    TM_Int(&w, ver), TM_Int(&w, def->categories);
    FOR_LOOP(i, def->categories) {
        TM_Int(&w, i), TM_Str(&w, "Category");
        if (ver == 7) TM_Int(&w, 0);
    }
    TM_Int(&w, ver == 7 ? 2 : 1), TM_Int(&w, 0), TM_Int(&w, def->num);
    FOR_LOOP(t, def->num) {
        w3DefTrigger_t const *trig = &def->triggers[t];
        bool const more = extra && t + 1 == def->num;
        TM_Str(&w, name), TM_Str(&w, "A comment");
        if (ver == 7) TM_Int(&w, 0);
        TM_Int(&w, !(off && !t)), TM_Int(&w, 0), TM_Int(&w, 0), TM_Int(&w, 0), TM_Int(&w, trig->category);
        TM_Int(&w, trig->num + more);
        FOR_LOOP(f, trig->num + more) {
            TM_Int(&w, f < trig->num ? trig->funcs[f].kind : 2), TM_Str(&w, f < trig->num ? trig->funcs[f].name : extra);
            TM_Int(&w, 1);
            if (ver == 7) TM_Int(&w, 0);
        }
    }
    return w;
}

/* Each edition's UI\TriggerData.txt as the fixture archives hold it, read as the editor reads it. */
static bool TM_Defaults(w3DefTriggers_t *def) {
    void *buf;
    int const size = FS_ReadFileQ3("UI\\TriggerData.txt", &buf);
    char *text = size >= 0 ? calloc(1, (size_t)size + 1) : NULL;
    stbIniCache_t ini = { 0 };
    if (text) memcpy(text, buf, (size_t)size);
    if (size >= 0) FS_FreeFile(buf);
    bool const ok = text && Stb_IniCacheLoadBuffer(&ini, text) && W3_LoadDefaultTriggers(&ini, def);
    Stb_IniCacheFree(&ini), free(text);
    return ok;
}

static w3DefTriggers_t tm_defs[2]; /* each edition's default triggers, read while its editor runs */

static void TM_StepDefaults(void) {
    if (te.stage) return;
    T_ASSERT(TM_Defaults(&tm_defs[tm_ed]));
    TE_Close(), te.stage++;
}

/* The default triggers follow the edition's UI\TriggerData.txt, and a war3map.wtg is the default one only with
 * exactly those triggers: in either version, whatever the triggers are called, but not with one more action, a
 * disabled trigger, a byte more or less, or the other edition's functions. A file without [DefaultTriggers] is
 * refused (logged). */
TEST(editor, melee_default_triggers_follow_the_edition) {
    w3DefTriggers_t const *defs = tm_defs;
    w3DefTriggers_t none;
    stbIniCache_t empty = { 0 };
    char text[] = "[DefaultTriggerCategories]\nNumCategories=1\n";
    FOR_LOOP(e, 2) {
        tm_ed = e;
        TE_Begin(TM_StepDefaults);
        Cvar_Set("fs_expansion", tm_editions[e].expansion);
        TE_Run(NULL);
        T_EQ(te.stage, 1u);
    }
    Cvar_Set("fs_expansion", "0");
    T_ASSERT(defs[0].categories == 1 && defs[0].num == 1 && defs[0].triggers[0].num == 3);
    T_STREQ(defs[0].triggers[0].funcs[0].name, "MapInitializationEvent");
    T_STREQ(defs[0].triggers[0].funcs[2].name, "TestVictory");
    T_ASSERT(defs[0].triggers[0].funcs[0].kind == 0 && defs[0].triggers[0].funcs[2].kind == 2);
    T_ASSERT(defs[1].categories == 2 && defs[1].num == 2 && defs[1].triggers[0].num == 4 && defs[1].triggers[1].num == 1);
    T_ASSERT(defs[1].triggers[0].funcs[1].kind == 2 && defs[1].triggers[1].category == 1);
    T_STREQ(defs[1].triggers[0].funcs[1].name, "TestVictory");
    T_STREQ(defs[1].triggers[1].funcs[0].name, "DoNothing");
    FOR_LOOP(e, 2) FOR_LOOP(v, 2) {
        uint32_t const ver = v ? 7 : 4;
        tmWtg_t w = TM_Wtg(ver, &defs[e], "Melee Initialization", NULL, false);
        T_ASSERT(W3_IsDefaultWtg(w.bytes, w.size, &defs[e]));
        T_ASSERT(!W3_IsDefaultWtg(w.bytes, w.size, &defs[!e]));
        T_ASSERT(!W3_IsDefaultWtg(w.bytes, w.size - 1, &defs[e]) && !W3_IsDefaultWtg(w.bytes, w.size + 1, &defs[e]));
        w = TM_Wtg(ver, &defs[e], "Nahkampf-Initialisierung", NULL, false);
        T_ASSERT(W3_IsDefaultWtg(w.bytes, w.size, &defs[e]));
        w = TM_Wtg(ver, &defs[e], "Melee Initialization", "CreateNUnitsAtLoc", false);
        T_ASSERT(!W3_IsDefaultWtg(w.bytes, w.size, &defs[e]));
        w = TM_Wtg(ver, &defs[e], "Melee Initialization", NULL, true);
        T_ASSERT(!W3_IsDefaultWtg(w.bytes, w.size, &defs[e]));
        w = TM_Wtg(5, &defs[e], "Melee Initialization", NULL, false);
        T_ASSERT(!W3_IsDefaultWtg(w.bytes, w.size, &defs[e]));
    }
    T_ASSERT(Stb_IniCacheLoadBuffer(&empty, text) && !W3_LoadDefaultTriggers(&empty, &none));
    Stb_IniCacheFree(&empty);
    /* a default trigger with a condition, which the fixtures' triggers do not hold (the script generator has no form
     * for one, docs/editor/map-script.md): read as its kind, and part of what makes a war3map.wtg the default one */
    w3DefTriggers_t cond;
    stbIniCache_t held = { 0 };
    char with[] = "[DefaultTriggerCategories]\nNumCategories=1\n[DefaultTriggers]\nNumTriggers=1\nTrigger01Category=1\n"
                  "Trigger01Events=1\nTrigger01Event01=FixtureEvent\nTrigger01Conditions=1\n"
                  "Trigger01Condition01=FixtureCondition\nTrigger01Actions=1\nTrigger01Action01=FixtureAction\n";
    T_ASSERT(Stb_IniCacheLoadBuffer(&held, with) && W3_LoadDefaultTriggers(&held, &cond));
    T_ASSERT(cond.triggers[0].num == 3 && cond.triggers[0].funcs[1].kind == 1);
    T_STREQ(cond.triggers[0].funcs[1].name, "FixtureCondition");
    tmWtg_t w = TM_Wtg(7, &cond, "Melee Initialization", NULL, false);
    T_ASSERT(W3_IsDefaultWtg(w.bytes, w.size, &cond) && !W3_IsDefaultWtg(w.bytes, w.size, &defs[0]));
    cond.triggers[0].funcs[1].kind = 2; /* the same function as an action is another trigger */
    T_ASSERT(!W3_IsDefaultWtg(w.bytes, w.size, &cond));
    Stb_IniCacheFree(&held);
}

/* A raw file of the open map: bytes for the rule to find. */
static bool TM_AddRaw(cstring_t name, uint8_t const *bytes, uint32_t size) {
    char err[160];
    w3MapFile_t file = { .name = (char *)name, .kind = W3F_RAW, .bytes = malloc(size) };
    if (!file.bytes) return false;
    memcpy(file.bytes, bytes, size), ARRAY_COUNT(file.bytes) = size;
    return W3Map_Add(&ed.doc.map, &file, err, sizeof(err));
}

/* Each reason of World Editor's list on the map New Map makes, which holds none: every war3map.w3i flag and field the
 * rule reads, a player's unit (a start location and a neutral's unit are none), a fixed start location, a
 * war3map.wtg that is the default one or not, a script without triggers (the script window's empty one is none), an
 * object and gameplay constants. */
static void TM_StepReasons(void) {
    static uint32_t const flags[][2] = {
        { use_custom_forces, W3_NM_FORCES }, { use_custom_techtree, W3_NM_TECHTREE }, { use_custom_abilities, W3_NM_TECHTREE },
        { use_custom_upgrades, W3_NM_UPGRADES }, { hide_minimap_in_preview_screens, W3_NM_MINIMAP },
        { masked_area_are_partially_visible, W3_NM_DARKMASK },
    };
    w3DefTriggers_t def;
    teText_t const *t;
    w3iFile_t *w = ed.doc.w3i;
    switch (te.stage) {
    case 0: if (!ed.doc.open && ed.dialog == DLG_NONE) TE_Key(SDLK_n, KMOD_LCTRL), te.stage++; break;
    case 1: if (TE_Find(TM_T("Neue Karte erzeugen-#")) && TE_Click(TM_T("OK-#"))) te.stage++; break;
    case 2: {
        if (!ed.doc.open || ed.dialog != DLG_NONE) break;
        unitsFile_t *units = ed.doc.place[LAYER_UNITS];
        T_ASSERT(TM_Defaults(&def) && w && units && ARRAY_COUNT(w->playerList) == 1);
        T_EQ(W3_NotMelee(&ed.doc.map, &def), 0u);
        FOR_LOOP(i, sizeof(flags) / sizeof(*flags)) {
            w->flags ^= flags[i][0];
            T_EQ(W3_NotMelee(&ed.doc.map, &def), 1u << flags[i][1]);
            w->flags ^= flags[i][0];
        }
        w->dataset = 1;
        T_EQ(W3_NotMelee(&ed.doc.map, &def), 1u << W3_NM_DATASET);
        w->dataset = UINT32_MAX;
        T_EQ(W3_NotMelee(&ed.doc.map, &def), 0u);
        w->dataset = 0, w->playerList[0].flags |= fixed_start_position;
        T_EQ(W3_NotMelee(&ed.doc.map, &def), 1u << W3_NM_FIXEDSTART);
        w->playerList[0].flags = 0;
        dooUnit_t unit = { .id = MAKEFOURCC('s', 'l', 'o', 'c'), .player = 0, .scale = { 1, 1, 1 } };
        T_ASSERT(Ed_Place(LAYER_UNITS, &unit));
        T_EQ(W3_NotMelee(&ed.doc.map, &def), 0u);
        unit.id = MAKEFOURCC('h', 'f', 'o', 'o'), unit.player = W3_NeutralSlot(w) + 3;
        T_ASSERT(Ed_Place(LAYER_UNITS, &unit));
        T_EQ(W3_NotMelee(&ed.doc.map, &def), 0u); /* Neutral Passive's */
        T_ASSERT(w->flags & melee_map && !Ed_UndoCmd()->melee);
        unit.player = 0;
        T_ASSERT(Ed_Place(LAYER_UNITS, &unit));
        T_EQ(W3_NotMelee(&ed.doc.map, &def), 1u << W3_NM_PLAYERUNITS);
        T_ASSERT(!(w->flags & melee_map) && Ed_UndoCmd()->melee); /* the placement took the flag */
        Ed_Undo();
        T_ASSERT(w->flags & melee_map);
        T_EQ(W3_NotMelee(&ed.doc.map, &def), 0u);
        /* New Map's own war3map.wtg is the default one (w3_triggers.c wrote it); then one built here in its place */
        T_ASSERT(W3Map_Find(&ed.doc.map, "war3map.wtg") != NULL);
        W3Map_Remove(&ed.doc.map, W3Map_Find(&ed.doc.map, "war3map.wtg"));
        tmWtg_t wtg = TM_Wtg(tm_ed ? 7 : 4, &def, "Melee Initialization", NULL, false);
        T_ASSERT(TM_AddRaw("war3map.wtg", wtg.bytes, wtg.size));
        T_EQ(W3_NotMelee(&ed.doc.map, &def), 0u);
        T_EQ(W3_NotMelee(&ed.doc.map, NULL), 0u);
        W3Map_Remove(&ed.doc.map, W3Map_Find(&ed.doc.map, "war3map.wtg"));
        wtg = TM_Wtg(tm_ed ? 7 : 4, &def, "Melee Initialization", "CreateNUnitsAtLoc", false);
        T_ASSERT(TM_AddRaw("war3map.wtg", wtg.bytes, wtg.size));
        T_EQ(W3_NotMelee(&ed.doc.map, &def), 1u << W3_NM_TRIGGERS);
        T_EQ(W3_NotMelee(&ed.doc.map, NULL), 0u); /* without the default triggers it cannot be judged */
        W3Map_Remove(&ed.doc.map, W3Map_Find(&ed.doc.map, "war3map.wtg"));
        T_ASSERT(TM_AddRaw("war3mapMisc.txt", (uint8_t const *)"[Misc]", 6));
        T_EQ(W3_NotMelee(&ed.doc.map, &def), 1u << W3_NM_MISC);
        W3Map_Remove(&ed.doc.map, W3Map_Find(&ed.doc.map, "war3mapMisc.txt"));
        T_ASSERT(TM_AddRaw("war3mapSkin.txt", (uint8_t const *)"[CustomSkin]", 12));
        T_EQ(W3_NotMelee(&ed.doc.map, &def), 1u << W3_NM_SKIN);
        W3Map_Remove(&ed.doc.map, W3Map_Find(&ed.doc.map, "war3mapSkin.txt"));
        TE_Key(SDLK_F4, 0), te.stage++; /* the script window gives the map an empty war3map.j */
        break;
    }
    case 3:
        if (!Ed_ScriptShown() || !TM_Defaults(&def)) break;
        T_ASSERT(W3Map_Find(&ed.doc.map, "war3map.j") && Ed_ScriptMissing());
        T_EQ(W3_NotMelee(&ed.doc.map, &def), 0u);
        T_ASSERT(w->flags & melee_map);
        if (!(t = TE_Find(TM_T("Eigener Skript-Code-#:")))) break;
        TE_Down(t->rect.x + TE_WINDOW_W / 4, t->rect.y + t->rect.h + 40), te.release = true, te.stage++; /* the text */
        break;
    case 4: TE_Type("x"), te.stage++; break;
    case 5:
        if (Ed_ScriptMissing() || !TM_Defaults(&def)) break;
        T_EQ(W3_NotMelee(&ed.doc.map, &def), 1u << W3_NM_TRIGGERS);
        /* the run's first byte, which came after its edit joined the history, took the flag as part of that edit */
        T_ASSERT(!(w->flags & melee_map) && Ed_UndoCmd()->kind == CMD_SCRIPT && Ed_UndoCmd()->melee);
        T_ASSERT(strstr(ed.status, TM_T("Eigene Auslöser wurden eingerichtet-# ...")) != NULL);
        Ed_Undo();
        T_ASSERT(w->flags & melee_map && Ed_ScriptMissing());
        Ed_Redo();
        T_ASSERT(!(w->flags & melee_map) && !Ed_ScriptMissing());
        Ed_Undo(); /* nothing done is left: the map is saved as the melee map it was made, and quitting asks nothing */
        T_ASSERT(Ed_SaveAs(tm_editions[tm_ed].kept) && !Ed_Dirty());
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor, melee_rule_reads_each_reason_off_the_map) {
    FOR_LOOP(e, sizeof(tm_editions) / sizeof(*tm_editions)) {
        tm_ed = e;
        TE_Begin(TM_StepReasons);
        Cvar_Set("fs_expansion", tm_editions[e].expansion);
        TE_Run(NULL);
        T_EQ(te.stage, 6u);
    }
    Cvar_Set("fs_expansion", "0");
}

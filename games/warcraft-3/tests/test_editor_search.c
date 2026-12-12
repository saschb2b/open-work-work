/*
 * test_editor_search.c - Ctrl+K's search everywhere (games/warcraft-3/editor/ed_search.c, editor/edp_cmd.c,
 * docs/editor/search.md), with test_editor.h's hand on Maps\Launch-generated.w3m and .w3x: the fixture data's new map
 * with World Editor's default triggers (Nahkampf-Initialisierung-R or -X). The Object Editor's names are the fixture's
 * (Kaserne-R, Ritter-X, Ring-R): values no retail file has, so no name copied into C can pass. Before ed_search.c the
 * palette matched commands and placed units by raw label ("hXbl (P1)") and found none of them.
 */
#include <string.h>

#include "test_editor.h"
#include "editor/edp.h"
#include "games/warcraft-3/editor/ed_object.h"
#include "games/warcraft-3/editor/ed_trigger_local.h"

#define TS_TEXTS 6     // edition texts TS_T keeps at once: a step names at most this many
#define TS_ROW_SLOP 6.0f // pixels; how far a row's kind chip may sit from its label vertically (the badge's insets)
#define TS_MANY 1000   // hits the platform test's provider makes: far past the list's EDP_PALETTE_MAX_HITS
#define TS_HXBL MAKEFOURCC('h', 'X', 'b', 'l') /* the fixture's Barracks, Kaserne-R / -X */

static struct { cstring_t expansion; char tag; cstring_t map; } const ts_editions[] = {
    { "0", 'R', "Maps\\Launch-generated.w3m" },
    { "1", 'X', "Maps\\Launch-generated.w3x" },
};

static uint32_t ts_ed; /* the edition of the running test */

static cstring_t TS_T(cstring_t text) {
    static char out[TS_TEXTS][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, ts_editions[ts_ed].tag, out[next++ % TS_TEXTS], ED_MAX_STRING);
}

/* Whether a row of the palette shows a label holding part beside the kind chip kind: the list reads at a glance. */
static bool TS_Row(cstring_t part, cstring_t kind) {
    FOR_LOOP(i, te.num_texts) {
        if (!strstr(te.texts[i].text, part)) continue;
        FOR_LOOP(k, te.num_texts)
            if (!strcmp(te.texts[k].text, kind) && fabsf(te.texts[k].rect.y - te.texts[i].rect.y) < TS_ROW_SLOP)
                return true;
    }
    fprintf(stderr, "no palette row of '%s' with the kind '%s'\n", part, kind);
    return false;
}

static uint32_t TS_SelObj(void) { return edoe.sel >= 0 && edoe.sel < (int32_t)ARRAY_COUNT(edoe.objs) ? edoe.objs[edoe.sel].id : 0; }

static int32_t TS_Trigger(cstring_t name) {
    FOR_LOOP(i, ARRAY_COUNT(edt.t.triggers))
        if (edt.t.triggers[i].name && !strcmp(edt.t.triggers[i].name, name)) return (int32_t)i;
    return -1;
}

/* Ctrl+K, then a query, then Enter on the best hit; each search starts with the palette closed. */
static void TS_StepSearch(void) {
    char why[160] = "";
    switch (te.stage) {
    case 0: {
        if (!ed.doc.open) break;
        dooUnit_t const u = { .id = TS_HXBL, .player = 0, .scale = { 1, 1, 1 } };
        T_ASSERT(Ed_Place(LAYER_UNITS, &u));
        T_ASSERT(Ed_TrigSetVar("GoldBonus", "integer", 0, "", why, sizeof(why)));
        TE_Key(SDLK_k, KMOD_LCTRL), te.stage++;
        break;
    }
    case 1:
        T_ASSERT(Edp_PaletteIsOpen());
        TE_Type("kaserne"), te.stage++;
        break;
    case 2:
        /* the Object Editor's unit by its name and the placed one by the same: the type ranks first */
        T_ASSERT(TS_Row(TS_T("Kaserne-#"), "Unit type"));
        T_ASSERT(TS_Row(TS_T("Kaserne-#"), "Placed"));
        TE_Key(SDLK_RETURN, 0), te.stage++;
        break;
    case 3:
        T_ASSERT(!Edp_PaletteIsOpen());
        T_ASSERT(edoe.open && edoe.tab == W3O_UNITS);
        T_EQ(TS_SelObj(), TS_HXBL);
        Ed_ObjClose();
        TE_Key(SDLK_k, KMOD_LCTRL), te.stage++;
        break;
    case 4: TE_Type("ring"), te.stage++; break;
    case 5: /* an item, on the Object Editor's second tab */
        T_ASSERT(TS_Row(TS_T("Ring-#"), "Item type"));
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 6: TE_Key(SDLK_k, KMOD_LCTRL), te.stage++; break;
    case 7: TE_Type("nahkampf init"), te.stage++; break;
    case 8:
        T_ASSERT(TS_Row(TS_T("Nahkampf-Initialisierung-#"), "Trigger"));
        TE_Key(SDLK_RETURN, 0), te.stage++;
        break;
    case 9: /* the Trigger Editor up on the trigger */
        T_ASSERT(Ed_TrigShown());
        T_ASSERT(edt.sel >= 0 && edt.sel == TS_Trigger(TS_T("Nahkampf-Initialisierung-#")));
        Ed_CmdCloseModule();
        TE_Key(SDLK_k, KMOD_LCTRL), te.stage++;
        break;
    case 10: TE_Type("goldbonus"), te.stage++; break;
    case 11:
        T_ASSERT(TS_Row("GoldBonus", "Variable"));
        TE_Key(SDLK_RETURN, 0), te.stage++;
        break;
    case 12: /* the Variables dialog over the Trigger Editor */
        T_ASSERT(Ed_TrigShown() && ed.dialog == DLG_TRIGGER);
        ed.dialog = DLG_NONE, Ed_CmdCloseModule();
        TE_Key(SDLK_k, KMOD_LCTRL), te.stage++;
        break;
    case 13: TE_Type("save as"), te.stage++; break;
    case 14: /* World Editor's File > Save As, which the palette lacked */
        T_ASSERT(TS_Row("Save Map As", "Command"));
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 15: /* and its key, Ctrl+Shift+S */
        T_ASSERT(!Edp_PaletteIsOpen());
        TE_Key(SDLK_s, KMOD_LCTRL | KMOD_LSHIFT), te.stage++;
        break;
    case 16:
        T_EQ(ed.dialog, DLG_SAVE_AS);
        ed.dialog = DLG_NONE;
        TE_Key(SDLK_k, KMOD_LCTRL), te.stage++;
        break;
    case 17: TE_Type("pathing view"), te.stage++; break;
    case 18:
        T_ASSERT(!ed.layers[LAYER_PATHING]);
        TE_Key(SDLK_RETURN, 0), te.stage++;
        break;
    case 19:
        T_ASSERT(ed.layers[LAYER_PATHING]);
        ed.layers[LAYER_PATHING] = false;
        while (Ed_CanUndo()) Ed_Undo(); /* the placement and the variable: the map closes without asking to save */
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_search, ctrl_k_finds_object_types_placed_units_triggers_variables_and_commands_by_name) {
    FOR_LOOP(e, 2) {
        TE_Begin(TS_StepSearch);
        Cvar_Set("fs_expansion", ts_editions[e].expansion);
        ts_ed = e;
        TE_Run(ts_editions[e].map);
        T_EQ(te.stage, 20u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* ------------------------------------------------------------------------------------------------ the platform */

static void TS_Many(cstring_t query, edpPaletteHit_t *out, uint32_t *count, uint32_t max, void *user) {
    (void)user;
    FOR_LOOP(i, TS_MANY) {
        edpPaletteHit_t h = { .category = "Many" };
        snprintf(h.label, sizeof(h.label), i == TS_MANY - 1 ? "Gold Mine" : "Gold Mine Outpost %u", i);
        if ((h.score = Edp_FuzzyScore(query, h.label)) >= 0) Edp_PaletteAddHit(out, count, max, &h);
    }
}

TEST(edplatform_search, palette_keeps_the_best_hits_of_any_number_and_word_starts_win) {
    uint32_t n = 0;
    /* the word start: "Arch" in Paladin Archer, not a-r-c-h scattered through Parachute */
    T_ASSERT(Edp_FuzzyScore("arch", "Paladin Archer") > Edp_FuzzyScore("arch", "Parachute"));
    T_ASSERT(Edp_FuzzyScore("gold mine", "Gold Mine") > Edp_FuzzyScore("gold mine", "Goblin Land Mine"));
    T_ASSERT(Edp_FuzzyScore("footman", "Footman") > Edp_FuzzyScore("footman", "Footman's Barracks"));
    T_ASSERT(Edp_FuzzyScore("xyz", "Gold Mine") < 0);
    /* a provider with far more hits than the list holds: the best, made last, still comes first */
    Edp_CmdInit();
    T_ASSERT(Edp_PaletteRegisterProvider(&(edpPaletteProvider_t){ .name = "Many", .search = TS_Many }));
    Edp_PaletteOpen();
    Edp_PaletteSetQuery("gold mine");
    edpPaletteHit_t const *hits = Edp_PaletteHits(&n);
    T_ASSERT(n > 0 && n <= EDP_PALETTE_MAX_HITS);
    T_STREQ(hits[0].label, "Gold Mine");
    T_EQ(Edp_PaletteTotal(), (uint32_t)TS_MANY);
    Edp_PaletteClose();
    Edp_CmdShutdown();
}

/*
 * test_editor_iconcat.c - the icon picker's categories (games/warcraft-3/editor/ed_object_pickcat.c,
 * docs/editor/asset-picker.md), in each edition on the pathing map. The categories are Any, the Object Editor's tabs
 * whose metadata has a field of type icon, by their tab names, and Other, all from the fixture's World Editor strings;
 * a category holds the game icons its tab's standard objects name in the edition's profile files: the Footman's, item
 * iXpm's, ability AXhb's, buff BXhb's and upgrade RXhw's second level (tools/wc3fixturegen.py pathtex generates
 * those files for both editions), and Other the rest, World Editor's [ExtraIcons] among them. In the dialog the
 * drop-down over the game data's list narrows it, and the Imported tab has none.
 */
#include <stdio.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_object.h"
#include "games/warcraft-3/editor/ed_object_pick.h"
#include "games/warcraft-3/editor/ed_object_pickcat.h"

#define TI_TEXTS 8                                      /* texts of the running edition one assertion holds at once */
#define TI_HXFT MAKEFOURCC('h', 'X', 'f', 't')          /* the fixture's Footman */
#define TI_UICO MAKEFOURCC('u', 'i', 'c', 'o')          /* a unit's icon, type icon */
#define TI_BTN "ReplaceableTextures\\CommandButtons\\"  /* where the fixture's command buttons lie */

static struct {
    cstring_t expansion;
    char tag, other; /* the edition's letter in the fixture's texts and paths, and the other edition's */
    cstring_t map;
} const ti_editions[] = {
    { "0", 'R', 'X', TE_PATHING },
    { "1", 'X', 'R', TE_PATHING_TFT },
};

/* The categories in order, by their fixture strings ('#' the edition's letter). */
static cstring_t const ti_cats[] = {
    "Beliebig-#", "Einheiten-Typ-#", "Gegenstände-Typ-#", "Fähigkeiten-Typ-#", "Zauber-Typ-#", "Ausbaustufen-Typ-#",
    "Sonstiges-#",
};
enum { TI_ANY, TI_UNITS, TI_ITEMS, TI_ABILS, TI_BUFFS, TI_UPGRADES, TI_OTHER, TI_CATS };

static uint32_t ti_ed;

static cstring_t TI_T(cstring_t text) {
    static char out[TI_TEXTS][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, ti_editions[ti_ed].tag, out[next++ % TI_TEXTS], ED_MAX_STRING);
}

/* A fixture command button's path, its name's '#' the edition's letter and '%' the other edition's. */
static cstring_t TI_Btn(cstring_t name) {
    static char out[TI_TEXTS][MAX_PATHLEN];
    static uint32_t next;
    char *p = out[next++ % TI_TEXTS];
    snprintf(p, MAX_PATHLEN, TI_BTN "BTNTest%s.blp", name);
    for (char *c = p; *c; c++) *c = *c == '#' ? ti_editions[ti_ed].tag : *c == '%' ? ti_editions[ti_ed].other : *c;
    return p;
}

/* Whether the game data's icons under category c hold path. */
static bool TI_Holds(uint32_t c, cstring_t path) {
    Ed_PickCatSet(c);
    FOR_LOOP(i, Ed_PickList("icon", false, "")) if (!strcmp(Ed_PickPath(i), path)) return true;
    return false;
}

TEST(editor_iconcat, the_categories_are_the_icon_tabs_and_hold_their_objects_icons) {
    FOR_LOOP(e, sizeof(ti_editions) / sizeof(*ti_editions)) {
        char extra[MAX_PATHLEN];
        TE_Begin(NULL);
        Cvar_Set("fs_expansion", ti_editions[e].expansion);
        ti_ed = e;
        editorExport_t const ex = GetEditorAPI(&te_import);
        T_ASSERT(ex.Init(ti_editions[e].map));
        T_EQ(Ed_PickCats(), (uint32_t)TI_CATS); /* destructables and doodads have no icon field */
        FOR_LOOP(c, TI_CATS) T_STREQ(Ed_PickCatName(c), TI_T(ti_cats[c]));
        T_EQ(Ed_PickCat(), 0u);
        snprintf(extra, sizeof(extra), "ReplaceableTextures\\WorldEditUI\\TestStart-%c.blp", ti_editions[e].tag);
        T_ASSERT(TI_Holds(TI_ANY, TI_Btn("hXft-#")) && TI_Holds(TI_ANY, TI_Btn("Knight")) && TI_Holds(TI_ANY, extra));
        /* the edition's own profile names the Footman's icon; the other edition's file is no unit's */
        T_ASSERT(TI_Holds(TI_UNITS, TI_Btn("hXft-#")));
        T_ASSERT(!TI_Holds(TI_UNITS, TI_Btn("hXft-%")) && !TI_Holds(TI_UNITS, TI_Btn("Knight")) && !TI_Holds(TI_UNITS, extra));
        T_ASSERT(TI_Holds(TI_ITEMS, TI_Btn("iXpm-#")) && !TI_Holds(TI_ITEMS, TI_Btn("hXft-#")));
        T_ASSERT(TI_Holds(TI_UPGRADES, TI_Btn("RXhw2-#")) && !TI_Holds(TI_UPGRADES, TI_Btn("iXpm-#")));
        if (ti_editions[e].tag == 'R') { /* only Reign of Chaos' tables list AXhb and BXhb */
            T_ASSERT(TI_Holds(TI_ABILS, TI_Btn("AXhb-R")) && !TI_Holds(TI_ABILS, TI_Btn("BXhb-R")));
            T_ASSERT(TI_Holds(TI_BUFFS, TI_Btn("BXhb-R")) && !TI_Holds(TI_BUFFS, TI_Btn("AXhb-R")));
        }
        /* Other: what no object names, World Editor's own extras among them */
        T_ASSERT(TI_Holds(TI_OTHER, TI_Btn("Knight")) && TI_Holds(TI_OTHER, extra) && TI_Holds(TI_OTHER, TI_Btn("hXft-%")));
        T_ASSERT(!TI_Holds(TI_OTHER, TI_Btn("hXft-#")) && !TI_Holds(TI_OTHER, TI_Btn("RXhw2-#")));
        /* the map's imports are not filtered by the game data's categories */
        Ed_PickCatSet(TI_UNITS);
        T_EQ(Ed_PickList("icon", true, ""), 0u);
        Ed_PickCatSet(TI_CATS);
        T_EQ(Ed_PickCat(), 0u); /* past the last is Any */
        ex.Shutdown();
    }
    Cvar_Set("fs_expansion", "0");
}

static void TI_Step(void) {
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        Ed_ObjOpen(), te.wait = 1, te.stage++;
        break;
    case 1:
        FOR_LOOP(i, ARRAY_COUNT(edoe.objs)) if (!edoe.objs[i].custom && edoe.objs[i].id == TI_HXFT) Ed_ObjSelect((int32_t)i);
        T_ASSERT(edoe.sel >= 0);
        T_ASSERT(Ed_ObjEditField(TI_UICO, 0));
        te.wait = 1, te.stage++;
        break;
    case 2: /* it opens on Any: every icon */
        if (!TE_Find(TI_T("Symbol wählen-#"))) break;
        T_ASSERT(TE_Find("BTNTestKnight") && TE_Find(TI_T("BTNTesthXft-#")) && TE_Find(TI_T("Startposition-#")));
        if (TE_Click(TI_T("Beliebig-#"))) te.wait = 1, te.stage++;
        break;
    case 3:
        if (TE_Click(TI_T("Einheiten-Typ-#"))) te.wait = 1, te.stage++;
        break;
    case 4: /* Units: the Footman's icon alone of the fixture's */
        T_EQ(Ed_PickCat(), (uint32_t)TI_UNITS);
        T_ASSERT(TE_Find(TI_T("BTNTesthXft-#")));
        T_NULL(TE_Find("BTNTestKnight"));
        T_NULL(TE_Find(TI_T("Startposition-#")));
        T_NULL(TE_Find(TI_T("BTNTestiXpm-#")));
        if (TE_Click(TI_T("Einheiten-Typ-#"))) te.wait = 1, te.stage++;
        break;
    case 5:
        if (TE_Click(TI_T("Sonstiges-#"))) te.wait = 1, te.stage++;
        break;
    case 6: /* Other: World Editor's extras and the buttons no object names */
        T_ASSERT(TE_Find("BTNTestKnight") && TE_Find("BTNTestArcher") && TE_Find(TI_T("Startposition-#")));
        T_NULL(TE_Find(TI_T("BTNTesthXft-#")));
        if (TE_Click(TI_T("Geholte-#"))) te.wait = 1, te.stage++;
        break;
    case 7: /* the map's imports have no categories, so no drop-down */
        T_NULL(TE_Find(TI_T("Sonstiges-#")));
        if (TE_Click(TI_T("Abbrechen-#"))) te.wait = 1, te.stage++;
        break;
    case 8:
        T_EQ(ed.dialog, DLG_NONE);
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_iconcat, the_drop_down_narrows_the_game_datas_icons) {
    FOR_LOOP(e, sizeof(ti_editions) / sizeof(*ti_editions)) {
        TE_Begin(TI_Step);
        Cvar_Set("fs_expansion", ti_editions[e].expansion);
        ti_ed = e;
        TE_Run(ti_editions[e].map);
        T_EQ(te.stage, 9u);
    }
    Cvar_Set("fs_expansion", "0");
}

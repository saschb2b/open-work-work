/*
 * test_editor_inspector_names.c - the Inspector speaks names (games/warcraft-3/editor/ed_inspect_unit.c, ed_names.c,
 * docs/editor/inspector.md) with test_editor.h's hand, in each edition, on the pathing maps: war3map.w3i players 0, 2
 * and 4; war3mapUnits.doo's hfoo (player 0, life and mana W3_UNIT_OWN) and ngol (player 15, 12500 gold), and a hero
 * HXhe the test places (222 mana, TFT 333). Reign of Chaos numbers the neutrals from 12, so the gold mine is Neutral
 * Passive's; The Frozen Throne's map is saved by 1.29's World Editor and numbers them from 24, so 15 is Player 16, whom
 * the map does not list. Either way the owner reads as the properties dialog names it, never as a raw number; Hit
 * Points and Mana show the unit's own value with a Default toggle, never -1; Gold Amount shows for the gold mine alone;
 * the header names the type and its Edit button opens the Object Editor on it. Each edit is one undo step.
 */
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_object.h"
#include "games/warcraft-3/editor/ed_objprops.h"
#include "games/warcraft-3/editor/ed_workspace.h"

#define TN_FOOTMAN 1 // hfoo's index in the pathing maps' war3mapUnits.doo
#define TN_MINE 4    // ngol's
#define TN_HERO 6    // the HXhe the test places after the map's six

/* An edition: its fs_expansion, its pathing map, its strings' letter, the owner menu's entry for war3map.w3i's player
 * 2, the gold mine's owner as the properties dialog names it and HXhe's mana. */
static struct {
    cstring_t expansion, map;
    char tag;
    cstring_t player2, mine_owner, mana;
} const tn_editions[] = {
    { "0", TE_PATHING, 'R', "Spieler 3-R", "Spieler NP-R", "222" },
    { "1", TE_PATHING_TFT, 'X', "WESTRING_PLAYER_02", "WESTRING_PLAYER_15", "333" },
};

static uint32_t tn_ed;   /* the edition of the running test */
static uint32_t tn_done; /* ed.doc.done before an Inspector edit */

static cstring_t TN_T(cstring_t text) {
    static char out[4][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tn_editions[tn_ed].tag, out[next++ % 4], ED_MAX_STRING);
}

static dooUnit_t const *TN_Unit(uint32_t i) { return &((dooUnit_t const *)Ed_List(LAYER_UNITS)->recs)[i]; }

/* The Unit palette's name of a placed unit's type: the Inspector's header. */
static cstring_t TN_UnitName(uint32_t i) {
    FOR_EACH_ARRAY(edUnitObj_t, o, edu.objects) if (o->b.value == TN_Unit(i)->id) return o->b.text;
    return "";
}

/* How many texts of the last frame read text. */
static uint32_t TN_Count(cstring_t text) {
    uint32_t n = 0;
    FOR_LOOP(i, te.num_texts) n += !strcmp(te.texts[i].text, text);
    return n;
}

static void TN_Select(edLayer_t layer, uint32_t index) {
    ed.sel = (edPick_t){ layer, (int32_t)index };
    Ed_WorkspaceShowInspector();
}

/* The Edit button of the header: World Editor's "Edit %s" with the type's name. A name too long for the text fails
 * the test instead of clicking a cut text (MinGW's -O2 -Werror=format-truncation sees the name's array size). */
static cstring_t TN_Edit(cstring_t name) {
    static char out[ED_MAX_STRING];
    char key[ED_MAX_STRING];
    int const len = snprintf(key, sizeof(key), "%s bearbeiten-#", name);
    T_ASSERT(len >= 0 && len < (int)sizeof(key));
    return len >= 0 && len < (int)sizeof(key) ? TE_Tagged(key, tn_editions[tn_ed].tag, out, sizeof(out)) : "";
}

static void TN_Step(void) {
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        FOR_EACH_ARRAY(edUnitObj_t, o, edu.objects)
            if (o->b.value == FS_SLKKey("HXhe")) edu.object = (int32_t)(o - edu.objects), edu.owner = 0;
        T_ASSERT(edu.object >= 0 && Ed_UnitPlaceAt(-150, -200));
        edu.object = -1;
        TN_Select(LAYER_UNITS, TN_MINE), te.stage++;
        break;
    case 1:
        /* the gold mine: its owner by name, its gold, and no -1 anywhere */
        if (!TE_Find(TN_UnitName(TN_MINE))) break;
        T_ASSERT(Edp_PanelIsActive(Ed_WorkspaceDock(), "wc3.inspector"));
        T_ASSERT(TE_Find(tn_editions[tn_ed].mine_owner) != NULL);
        T_ASSERT(TE_Find(TN_T("Menge Gold-#")) && TE_Find("12500"));
        T_ASSERT(!TE_Find("-1"));
        Ed_CmdObjectProps(), te.stage++;
        break;
    case 2:
        /* the properties dialog names the owner as the Inspector does */
        if (ed.dialog != DLG_OBJPROPS || TN_Count(tn_editions[tn_ed].mine_owner) < 2) break;
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 3:
        if (ed.dialog != DLG_NONE) break;
        TN_Select(LAYER_UNITS, TN_FOOTMAN), te.stage++;
        break;
    case 4:
        /* the footman: no gold, no mana (UnitBalance.slk gives it none), full life as Default */
        if (!TE_Find(TN_UnitName(TN_FOOTMAN))) break;
        T_ASSERT(!TE_Find(TN_T("Menge Gold-#")) && !TE_Find(TN_T("Manapunkte-#")));
        T_ASSERT(TE_Find(TN_T("Trefferpunkte %-#")) && TE_Find(TN_T("Vorgabe-#")) && TE_Find("100"));
        T_ASSERT(!TE_Find("-1"));
        tn_done = ed.doc.done;
        if (TE_Click(TN_T("Spieler 1-#"))) te.stage++; /* the owner drop-down */
        break;
    case 5: if (TE_Click(tn_editions[tn_ed].player2)) te.stage++; break;
    case 6:
        if (TN_Unit(TN_FOOTMAN)->player != 2) break;
        T_EQ(ed.doc.done, tn_done + 1); /* one edit */
        if (TE_Click(TN_T("Vorgabe-#"))) te.stage++; /* Hit Points' Default off: the value is the unit's own */
        break;
    case 7:
        if (TN_Unit(TN_FOOTMAN)->life == W3_UNIT_OWN) break;
        T_EQ(TN_Unit(TN_FOOTMAN)->life, W3_UNIT_FULL);
        T_EQ(ed.doc.done, tn_done + 2);
        Ed_Undo(), Ed_Undo();
        T_EQ(TN_Unit(TN_FOOTMAN)->player, 0u);
        T_EQ(TN_Unit(TN_FOOTMAN)->life, W3_UNIT_OWN);
        TN_Select(LAYER_UNITS, TN_HERO), te.stage++;
        break;
    case 8:
        /* the hero: level, mana of UnitBalance.slk's with its own Default, and the Edit button */
        if (!TE_Find(TN_T("Stufe-#"))) break;
        T_ASSERT(TE_Find(TN_T("Manapunkte-#")) && TE_Find(tn_editions[tn_ed].mana));
        T_EQ(TN_Count(TN_T("Vorgabe-#")), 2u);
        T_ASSERT(!TE_Find("-1"));
        if (TE_Click(TN_Edit(TN_UnitName(TN_HERO)))) te.stage++;
        break;
    case 9:
        if (!edoe.open) break;
        T_EQ(edoe.tab, W3O_UNITS);
        T_ASSERT(edoe.sel >= 0 && edoe.objs[edoe.sel].id == FS_SLKKey("HXhe"));
        Ed_ObjClose();
        TN_Select(LAYER_DOODADS, 0), te.stage++;
        break;
    case 10: {
        /* a doodad: its palette name heads the Inspector, with its Edit button */
        uint32_t const id = ((dooDoodad_t const *)Ed_List(LAYER_DOODADS)->recs)[0].id;
        cstring_t name = "";
        FOR_EACH_ARRAY(edObject_t, o, edd.objects) if (o->row->id == id) name = o->name;
        if (!TE_Find(name)) break;
        T_ASSERT(TE_Find(TN_Edit(name)) != NULL);
        Ed_Undo(); /* the hero */
        T_ASSERT(!Ed_Dirty());
        TE_Close(), te.stage++;
        break;
    }
    }
}

TEST(editor, the_inspector_names_owner_type_and_defaults) {
    FOR_LOOP(e, sizeof(tn_editions) / sizeof(*tn_editions)) {
        tn_ed = e;
        TE_Begin(TN_Step);
        Cvar_Set("fs_expansion", tn_editions[e].expansion);
        TE_Run(tn_editions[e].map);
        T_EQ(te.stage, 11u);
    }
    Cvar_Set("fs_expansion", "0");
}

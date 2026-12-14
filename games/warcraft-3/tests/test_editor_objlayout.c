/*
 * test_editor_objlayout.c - where Unit Properties puts its name area and a hero's attributes
 * (games/warcraft-3/editor/ed_objprops.c, docs/editor/object-properties.md), in each edition, on the pathing maps.
 * World Editor's [UnitPropertiesDialog] puts the tabs at Tabs_Pos, below a band the name area (NameAreaH) fills, and
 * the attributes at AttArea_Pos from a page that starts with the owner, beside the facing and the hit points; the
 * editor drew the name area as the page's first area, leaving the band empty and the attributes' checkbox under the
 * owner menu (issues #1464, #1465). The fixture layout moves every number off retail's (by 2 in Reign of Chaos, 4 in
 * The Frozen Throne), and its HXhe is a hero whose attributes a subversion 11 map (The Frozen Throne) shows.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_objprops.h"
#include "games/warcraft-3/editor/ed_select.h"
#include "games/warcraft-3/editor/ed_unit.h"

#define OL_ROW 3.0f // pixels; how far two texts of one row may lie apart vertically (their labels' offsets)

static struct { cstring_t expansion, map; char tag; } const ol_editions[] = {
    { "0", TE_PATHING, 'R' },
    { "1", TE_PATHING_TFT, 'X' },
};

static uint32_t ol_ed;
static char ol_name[ED_MAX_STRING]; /* the hero's name as the Unit palette shows it */

static teText_t const *OL_Find(cstring_t text) {
    char tagged[ED_MAX_STRING];
    return TE_Find(TE_Tagged(text, ol_editions[ol_ed].tag, tagged, sizeof(tagged)));
}

/* The name over the tabs: below the title, its bottom above the first tab's top. */
static void OL_NameOverTabs(void) {
    teText_t const *name = TE_Find(ol_name), *tab = OL_Find("Allgemein-#");
    T_NOT_NULL(name);
    T_NOT_NULL(tab);
    if (name && tab) T_ASSERT(name->rect.y + name->rect.h <= tab->rect.y);
}

static void OL_Step(void) {
    switch (te.stage) {
    case 0: {
        if (!ed.doc.open) break;
        FOR_EACH_ARRAY(edUnitObj_t, o, edu.objects) {
            if (o->b.value != FS_SLKKey("HXhe")) continue;
            edu.object = (int32_t)(o - edu.objects), edu.owner = 0;
            snprintf(ol_name, sizeof(ol_name), "%s", o->b.text);
        }
        T_ASSERT(edu.object >= 0 && Ed_UnitPlaceAt(-150, -200));
        edu.object = -1;
        Ed_SelNone(), Ed_SelAdd((edPick_t){ LAYER_UNITS, (int32_t)ARRAY_COUNT(Ed_List(LAYER_UNITS)->recs) - 1 });
        Ed_CmdObjectProps();
        te.stage++;
        break;
    }
    case 1: {
        teText_t const *owner = OL_Find("Besitzer-#"), *facing = OL_Find("Ausrichtung (Grad)-#");
        teText_t const *atts = OL_Find("Vorgabe-Attribute verwenden-#");
        if (ed.dialog != DLG_OBJPROPS || !owner || !facing) break;
        OL_NameOverTabs();
        T_ASSERT(!ol_ed == !atts); /* the attributes are subversion 11's */
        if (atts) T_ASSERT(atts->rect.y > owner->rect.y + OL_ROW && fabsf(atts->rect.y - facing->rect.y) <= OL_ROW);
        T_ASSERT(TE_Click(TE_Tagged("Inventar-#", ol_editions[ol_ed].tag, (char[ED_MAX_STRING]){ 0 }, ED_MAX_STRING)));
        te.stage++;
        break;
    }
    case 2: /* every page keeps the name over the tabs */
        if (OL_Find("Besitzer-#")) break;
        OL_NameOverTabs();
        T_ASSERT(TE_Click(TE_Tagged("Abbrechen-#", ol_editions[ol_ed].tag, (char[ED_MAX_STRING]){ 0 }, ED_MAX_STRING)));
        te.stage++;
        break;
    case 3: /* the hero taken back, so the map closes unchanged */
        if (ed.dialog != DLG_NONE) break;
        Ed_Undo(), TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_objlayout, the_name_area_sits_over_the_tabs_and_the_attributes_beside_the_facing) {
    FOR_LOOP(e, sizeof(ol_editions) / sizeof(*ol_editions)) {
        ol_ed = e;
        TE_Begin(OL_Step);
        Cvar_Set("fs_expansion", ol_editions[e].expansion);
        TE_Run(ol_editions[e].map);
        T_EQ(te.stage, 4u);
    }
    Cvar_Set("fs_expansion", "0");
}

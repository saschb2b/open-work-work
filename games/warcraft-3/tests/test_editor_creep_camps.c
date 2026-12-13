/*
 * test_editor_creep_camps.c - creep camps in the Outliner and the viewport and a unit's drops in the Inspector
 * (games/warcraft-3/editor/ed_camps.c, ed_drops.c, ed_outliner.c, docs/editor/creep-camps.md,
 * docs/editor/inspector.md#items-dropped) with test_editor.h's hand, in each edition, on the pathing maps. The test
 * places Neutral Hostile nXcr creeps, whose UnitBalance.slk level (3, TFT 4), Units\MiscData.txt
 * CreepCampPathingCellDistance (10, TFT 12) and UI\MiscData.txt camp thresholds and colours are the fixture's own,
 * values no retail file has. One creep is a weak camp; a second 100 apart joins it, and the sum of their levels makes
 * it a middle one; drops of a random item of level 5 and a Ring (ItemData.slk Level 2) give it "drops level 5". The
 * camp's row holds its label, its creeps follow it, a click on it selects both; the Inspector lists the drops by name.
 * In Reign of Chaos the map's own nfod and nmrl of player 12, Neutral Hostile there, are a camp of their own.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_camps.h"
#include "games/warcraft-3/editor/ed_drops.h"
#include "games/warcraft-3/editor/ed_outliner.h"
#include "games/warcraft-3/editor/ed_select.h"
#include "games/warcraft-3/editor/ed_unit.h"
#include "games/warcraft-3/editor/ed_workspace.h"

#define TC_X -330.0f // world units; the first creep's x, on the map's dry ground far from its own units
#define TC_Y -330.0f // world units
#define TC_GAP 100.0f // world units; the second creep's distance east of the first, within every edition's link

/* An edition: its fs_expansion, its pathing map, its strings' letter, nXcr's level, the camp colours (weak, middle)
 * and the camps of the map's own units. */
static struct {
    cstring_t expansion, map;
    char tag;
    int32_t level;
    uint8_t weak[3], middle[3];
    uint32_t own;
} const tc_editions[] = {
    { "0", TE_PATHING, 'R', 3, { 10, 190, 20 }, { 240, 130, 10 }, 1 },
    { "1", TE_PATHING_TFT, 'X', 4, { 20, 180, 30 }, { 230, 120, 20 }, 0 },
};

static uint32_t tc_ed;    /* the edition of the running test */
static uint32_t tc_first; /* the first placed creep's unit index */

static cstring_t TC_T(cstring_t text) {
    static char out[8][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tc_editions[tc_ed].tag, out[next++ % 8], ED_MAX_STRING);
}

static uint32_t TC_Units(void) { return ARRAY_COUNT(Ed_List(LAYER_UNITS)->recs); }

/* The camp of the placed creeps: the last one, numbered after the map's own. */
static edCamp_t const *TC_Camp(void) {
    edCamps_t const *cs = Ed_Camps();
    return ARRAY_COUNT(cs->camps) == tc_editions[tc_ed].own + 1 ? &cs->camps[tc_editions[tc_ed].own] : NULL;
}

static bool TC_Color(edCamp_t const *c, uint8_t const rgb[3]) {
    struct nk_color const k = Ed_CampColor(c);
    return k.r == rgb[0] && k.g == rgb[1] && k.b == rgb[2];
}

/* An nXcr of Neutral Hostile at x, y, through the Unit palette. */
static bool TC_Place(float x, float y) {
    edu.object = -1;
    FOR_EACH_ARRAY(edUnitObj_t, o, edu.objects) if (o->b.value == FS_SLKKey("nXcr")) edu.object = (int32_t)(o - edu.objects);
    FOR_LOOP(i, edu.num_owners) if (edu.owners[i].value == W3_NeutralSlot(ed.doc.w3i)) edu.owner = i;
    bool const ok = edu.object >= 0 && Ed_UnitPlaceAt(x, y);
    edu.object = -1;
    return ok;
}

/* The first creep's drops, one edit: one set of a random item of any class and level 5 and a Ring, half each. */
static void TC_Drops(void) {
    dooUnit_t copy;
    dooDropSet_t *set = calloc(1, sizeof(*set));
    dooDrop_t *items = calloc(2, sizeof(*items));
    T_ASSERT(set && items);
    T_ASSERT(W3_CopyRecord(W3F_UNITS, ed.doc.place[LAYER_UNITS], &((dooUnit_t const *)Ed_List(LAYER_UNITS)->recs)[tc_first], &copy));
    items[0] = (dooDrop_t){ FS_SLKKey("YYI5"), 50 }, items[1] = (dooDrop_t){ FS_SLKKey("iXpm"), 50 };
    set->items = items, ARRAY_COUNT(set->items) = 2;
    copy.drops = set, ARRAY_COUNT(copy.drops) = 1;
    Ed_Modify(LAYER_UNITS, tc_first, &copy);
}

/* The camp's Outliner row: its label as the list cuts it at the dock's edge, so not the viewport's whole label. */
static teText_t const *TC_Row(cstring_t label) {
    FOR_LOOP(i, te.num_texts) {
        size_t const n = strlen(te.texts[i].text);
        if (n >= 8 && n < strlen(label) && !strncmp(te.texts[i].text, label, n)) return &te.texts[i];
    }
    return NULL;
}

/* A text of the frame that holds text: a line of a wrapped name. */
static bool TC_Has(cstring_t text) {
    FOR_LOOP(i, te.num_texts) if (strstr(te.texts[i].text, text)) return true;
    return false;
}

static void TC_Step(void) {
    edCamp_t const *c = TC_Camp();
    char want[ED_MAX_STRING], name[ED_MAX_STRING];
    int32_t const lvl = tc_editions[tc_ed].level;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        T_EQ(ARRAY_COUNT(Ed_Camps()->camps), tc_editions[tc_ed].own);
        tc_first = TC_Units();
        T_ASSERT(TC_Place(TC_X, TC_Y));
        te.stage++;
        break;
    case 1:
        /* one creep: a weak camp of its level */
        T_ASSERT(c && c->count == 1 && c->level == lvl && c->drops == -1);
        T_ASSERT(c && TC_Color(c, tc_editions[tc_ed].weak));
        T_ASSERT(TC_Place(TC_X + TC_GAP, TC_Y));
        te.stage++;
        break;
    case 2:
        /* a second within the link: one camp, the sum of the levels a middle one */
        T_ASSERT(c && c->count == 2 && c->level == 2 * lvl);
        T_ASSERT(c && TC_Color(c, tc_editions[tc_ed].middle));
        T_EQ(Ed_Camps()->of[tc_first], Ed_Camps()->of[tc_first + 1]);
        TC_Drops(), te.stage++;
        break;
    case 3: {
        /* the camp's row heads its creeps, its label in World Editor's words, the list's count its records */
        snprintf(want, sizeof(want), "%s %d \xC2\xB7 %s: %s 5", TC_T("Stufe-#"), 2 * lvl, TC_T("Abgelegte Gegenst\xC3\xA4nde-#"), TC_T("Stufe-#"));
        if (!TE_Find(want)) break;
        T_ASSERT(c && c->drops == 5);
        edPick_t row;
        uint32_t at = 0, records = 0;
        while (Ed_OutlinerRow(at, &row) && !(row.layer == ED_LAYER_CAMP && row.index == (int32_t)tc_editions[tc_ed].own)) at++;
        T_ASSERT(Ed_OutlinerRow(at + 1, &row) && row.layer == LAYER_UNITS && row.index == (int32_t)tc_first);
        T_ASSERT(Ed_OutlinerRow(at + 2, &row) && row.layer == LAYER_UNITS && row.index == (int32_t)tc_first + 1);
        FOR_LOOP(l, LAYER_COUNT) records += ed.layers[l] && Ed_List(l) ? ARRAY_COUNT(Ed_List(l)->recs) : 0;
        char count[32];
        snprintf(count, sizeof(count), "%u items", records);
        T_ASSERT(TE_Find(count) != NULL);
        T_EQ(Ed_OutlinerCount(), records + ARRAY_COUNT(Ed_Camps()->camps));
        teText_t const *t = TC_Row(want);
        T_NOT_NULL(t);
        if (t) TE_Down(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2), te.release = true, te.stage++;
        break;
    }
    case 4:
        /* the click selected the camp's creeps, the first the Inspector's */
        if (Ed_SelCount() != 2) break;
        T_ASSERT(Ed_Selected(LAYER_UNITS, tc_first) && Ed_Selected(LAYER_UNITS, tc_first + 1));
        T_EQ(ed.sel.layer, LAYER_UNITS);
        T_EQ(ed.sel.index, (int32_t)tc_first);
        T_ASSERT(Edp_PanelIsActive(Ed_WorkspaceDock(), "wc3.inspector"));
        te.stage++;
        break;
    case 5:
        /* the Inspector's Items Dropped: the set, each item by name with its chance, a long name wrapped */
        snprintf(want, sizeof(want), "%s (%s 5, %s)", TC_T("Zufallsgegenstand-#"), TC_T("Stufe-#"), TC_T("Beliebige Klasse-#"));
        Ed_DropName(FS_SLKKey("YYI5"), name);
        T_STREQ(name, want);
        if (!TC_Has(TC_T("Zufallsgegenstand-#")) || !TC_Has(TC_T("Klasse-#)"))) break;
        T_ASSERT(TE_Find(TC_T("Gegenst\xC3\xA4nde-Set-# 1")) && TE_Find(TC_T("Ring-#")) && TE_Find("50%"));
        Ed_Undo(), Ed_Undo(), Ed_Undo();
        T_EQ(ARRAY_COUNT(Ed_Camps()->camps), tc_editions[tc_ed].own);
        T_ASSERT(!Ed_Dirty());
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor, the_creep_camps_group_label_and_drop) {
    FOR_LOOP(e, sizeof(tc_editions) / sizeof(*tc_editions)) {
        tc_ed = e;
        TE_Begin(TC_Step);
        Cvar_Set("fs_expansion", tc_editions[e].expansion);
        TE_Run(tc_editions[e].map);
        T_EQ(te.stage, 6u);
    }
    Cvar_Set("fs_expansion", "0");
}

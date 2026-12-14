/*
 * test_editor_creeplevels.c - the Unit palette's creep levels (games/warcraft-3/editor/ed_creeplevel.c,
 * docs/editor/creep-levels.md) with test_editor.h's hand, in each edition, on the pathing maps. The fixture tables
 * (resources-src/EditorData) give the Neutral Hostile creep nXcr UnitBalance.slk level 3 in Reign of Chaos and 4 in
 * The Frozen Throne, whose Naga nXng is level 7; the items keep their own levels (iXpm 2) and show no badge.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_unit.h"

static struct {
    cstring_t expansion, map;
    char tag;
    uint32_t level; /* nXcr's */
} const tl_editions[] = {
    { "0", TE_PATHING, 'R', 3 },
    { "1", TE_PATHING_TFT, 'X', 4 },
};

static uint32_t tl_ed;

static cstring_t TL_T(cstring_t text) {
    static char out[4][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tl_editions[tl_ed].tag, out[next++ % 4], ED_MAX_STRING);
}

/* The level menu's entry of a level, "Stufe-R 3". */
static cstring_t TL_Level(uint32_t level) {
    static char out[ED_MAX_STRING];
    snprintf(out, sizeof(out), "%s %u", TL_T("Stufe-#"), level);
    return out;
}

static cstring_t TL_Icon(cstring_t id) {
    static char out[2][ED_MAX_STRING];
    static uint32_t next;
    char name[ED_MAX_STRING];
    snprintf(name, sizeof(name), "BTNTest%s-#.blp", id);
    return TE_Tagged(name, tl_editions[tl_ed].tag, out[next++ % 2], ED_MAX_STRING);
}

/* Whether the icon of an object is drawn with the text of a level on it. */
static bool TL_Badge(cstring_t id, uint32_t level) {
    char text[16];
    float x, y;
    if (!TE_Icon(TL_Icon(id), &x, &y)) return false;
    snprintf(text, sizeof(text), "%u", level);
    FOR_LOOP(i, te.num_texts) {
        struct nk_rect const *r = &te.texts[i].rect;
        if (!strcmp(te.texts[i].text, text) && fabsf(r->x + r->w / 2 - x) < ed.button / 2.0f &&
            fabsf(r->y + r->h / 2 - y) < ed.button / 2.0f)
            return true;
    }
    return false;
}

/* Neutral Hostile shows the level menu and nXcr's level on its icon; its level keeps it, the level under hides it;
 * another race puts the menu back on any; the items keep their own level menu and no badge; The Frozen Throne's Naga
 * show theirs. */
static void TL_Step(void) {
    float x, y;
    uint32_t const lv = tl_editions[tl_ed].level;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !te.renders) break;
        T_ASSERT(Ed_UnitChoose(FS_SLKKey("nXcr"), edu.num_owners - 2));
        edu.object = -1, te.wait = 1, te.stage++;
        break;
    case 1:
        if (!TE_Icon(TL_Icon("nXcr"), &x, &y)) break;
        T_ASSERT(TE_Find(TL_T("Beliebige Stufe-#")) != NULL);
        T_ASSERT(TL_Badge("nXcr", lv));
        if (TE_Click(TL_T("Beliebige Stufe-#"))) te.stage++;
        break;
    case 2: if (TE_Click(TL_Level(lv))) te.stage++; break;
    case 3:
        if (edu.level != lv + 1) break;
        T_ASSERT(TE_Icon(TL_Icon("nXcr"), &x, &y) > 0);
        if (TE_Click(TL_Level(lv))) te.stage++;
        break;
    case 4: if (TE_Click(TL_Level(lv - 1))) te.stage++; break;
    case 5:
        if (edu.level != lv) break;
        T_EQ(TE_Icon(TL_Icon("nXcr"), &x, &y), 0);
        if (TE_Click(TL_T("Neutral feindlich-#"))) te.stage++;
        break;
    case 6: if (TE_Click(TL_T("Gegenstände-#"))) te.stage++; break;
    case 7:
        if (edu.race != RACE_ITEMS || !TE_Icon(TL_Icon("iXpm"), &x, &y)) break;
        T_EQ(edu.level, 0u);
        T_ASSERT(!TL_Badge("iXpm", 2));
        if (TE_Click(TL_T("Gegenstände-#"))) te.stage++;
        break;
    case 8: if (TE_Click(TL_T("Neutral - Naga-#"))) te.stage++; break;
    case 9:
        if (edu.race != RACE_NAGA) break;
        if (tl_ed) T_ASSERT(TL_Badge("nXng", 7));
        else T_EQ(TE_Icon(TL_Icon("nXng"), &x, &y), 0); /* Reign of Chaos has no Naga */
        T_ASSERT(TE_Find(TL_T("Beliebige Stufe-#")) != NULL);
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_creeplevels, the_unit_palette_shows_and_filters_creep_levels) {
    FOR_LOOP(e, sizeof(tl_editions) / sizeof(*tl_editions)) {
        tl_ed = e;
        TE_Begin(TL_Step);
        Cvar_Set("fs_expansion", tl_editions[e].expansion);
        TE_Run(tl_editions[e].map);
        T_EQ(te.stage, 10u);
    }
    Cvar_Set("fs_expansion", "0");
}

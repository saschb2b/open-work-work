/*
 * test_editor_startloc.c - where start locations go without the maker placing them (docs/editor/start-locations.md),
 * with test_editor.h's hand, in each edition: File > New Map gives player 1 a start location at its start, and each
 * player the Scenario dialog turns on gets one on a spot of its own inside the camera bounds, a start location's
 * footprint from every other.
 */
#include <math.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_scen.h"
#include "games/warcraft-3/editor/ed_unit.h"

static struct {
    cstring_t expansion, new_map, scenario, players, name, none, computer, ok, no;
} const tl_editions[] = {
    { "0", "Neue Karte erzeugen-R", "Szenario-R", "Spieler-Eigenschaften-R ...", "Spieler-Name-R", "Nichts-R", "Computer-R", "OK-R", "Nein-R" },
    { "1", "Neue Karte erzeugen-X", "Szenario-X", "Spieler-Eigenschaften-X ...", "Spieler-Name-X", "Nichts-X", "Computer-X", "OK-X", "Nein-X" },
};

static uint32_t tl_ed; /* the edition of the running test */

/* The first text of the frame that is text: the first empty slot's controller. */
static bool TL_ClickFirst(cstring_t text) {
    FOR_LOOP(i, te.num_texts) {
        struct nk_rect const r = te.texts[i].rect;
        if (strcmp(te.texts[i].text, text)) continue;
        TE_Down(r.x + r.w / 2, r.y + r.h / 2), te.release = true;
        return true;
    }
    return false;
}

/* The player's start location among the open map's placements, NULL when none stands; more counts them. */
static dooUnit_t const *TL_Start(uint32_t player, uint32_t *more) {
    unitsFile_t const *units = ed.doc.place[LAYER_UNITS];
    dooUnit_t const *start = NULL;
    FOR_EACH_ARRAY(dooUnit_t, u, units->units) {
        if (u->id != (uint32_t)W3_START_LOCATION || u->player != player) continue;
        start = u, *more += 1;
    }
    return start;
}

/* Each of the map's first n players has one start location, where war3map.w3i starts the player, inside the camera
 * bounds, and no two closer than a start location is wide. */
static void TL_CheckStarts(uint32_t n) {
    w3iFile_t const *w = ed.doc.w3i;
    float const wide = edu.tables.start ? (float)edu.tables.start->width * W3_PATH_CELL : 0;
    T_ASSERT(wide > 0);
    T_EQ(ARRAY_COUNT(w->playerList), n);
    FOR_LOOP(i, MIN(n, ARRAY_COUNT(w->playerList))) {
        uint32_t count = 0;
        w3iPlayer_t const *p = &w->playerList[i];
        dooUnit_t const *a = TL_Start(p->number, &count);
        T_EQ(count, 1u);
        if (!a) continue;
        T_ASSERT(p->start[0] == a->pos[0] && p->start[1] == a->pos[1]);
        T_ASSERT(a->pos[0] >= w->camera[0] && a->pos[0] <= w->camera[2] && a->pos[1] >= w->camera[1] && a->pos[1] <= w->camera[3]);
        FOR_LOOP(j, i) {
            dooUnit_t const *b = TL_Start(w->playerList[j].number, &count);
            T_ASSERT(b && (fabsf(a->pos[0] - b->pos[0]) >= wide || fabsf(a->pos[1] - b->pos[1]) >= wide));
        }
    }
}

static void TL_Step(void) {
    w3iFile_t const *w = ed_sc.work.w3i;
    switch (te.stage) {
    case 0: if (!ed.doc.open && ed.dialog == DLG_NONE) TE_Key(SDLK_n, KMOD_LCTRL), te.stage++; break;
    case 1: if (TE_Find(tl_editions[tl_ed].new_map) && TE_Click(tl_editions[tl_ed].ok)) te.stage++; break;
    case 2:
        if (!ed.doc.open || ed.dialog != DLG_NONE) break;
        TL_CheckStarts(1);
        T_EQ(ed.doc.count, 0u); /* the new map's own, not an edit of it */
        if (TE_Click(tl_editions[tl_ed].scenario)) te.stage++;
        break;
    case 3: if (TE_Click(tl_editions[tl_ed].players)) te.stage++; break;
    case 4: /* three more players, each the first empty slot turned into a computer's */
    case 6:
    case 8:
        if (!TE_Find(tl_editions[tl_ed].name) || !w || ARRAY_COUNT(w->playerList) != 1 + (te.stage - 4) / 2) break;
        if (TL_ClickFirst(tl_editions[tl_ed].none)) te.stage++;
        break;
    case 5:
    case 7:
    case 9: if (TE_Click(tl_editions[tl_ed].computer)) te.stage++; break;
    case 10: if (w && ARRAY_COUNT(w->playerList) == 4 && TE_Click(tl_editions[tl_ed].ok)) te.stage++; break;
    case 11:
        if (ed.dialog != DLG_NONE) break;
        TL_CheckStarts(4);
        T_EQ(ed.doc.count, 1u);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    case 12: if (TE_Click(tl_editions[tl_ed].no)) te.stage++; break; /* the players are not saved */
    }
}

TEST(editor, start_locations_stand_apart_without_the_maker_placing_them) {
    FOR_LOOP(e, sizeof(tl_editions) / sizeof(*tl_editions)) {
        tl_ed = e;
        TE_Begin(TL_Step);
        Cvar_Set("fs_expansion", tl_editions[e].expansion);
        TE_Run(NULL);
        T_EQ(te.stage, 13u);
    }
    Cvar_Set("fs_expansion", "0");
}

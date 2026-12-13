/*
 * test_editor_outliner_rows.c - the Scene Outliner's rows (games/warcraft-3/editor/ed_outliner.c, ed_names.c,
 * docs/editor/outliner.md) with test_editor.h's hand, on the pathing maps (war3map.w3i players 0, 2 and 4;
 * war3mapUnits.doo's Hpal and hfoo of player 0, nfod and nmrl of player 12, ngol of player 15, the start location of
 * player 1): every record has a row however many there are (1.29.2's (2)EchoIsles holds 2588, past the 2048 the list
 * once stopped at without a word); a unit's badge reads as its owner, as World Editor names the player, not "U16"; a
 * click on a row selects it and brings the Inspector forward; Ctrl adds or takes out a row, Shift selects a range,
 * as the viewport's selection set holds it. In Reign of Chaos player 12 is Neutral Hostile, so nfod and nmrl are a
 * creep camp whose row and the two follow the other units (ed_camps.c): a Shift range runs over the rows as listed.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_camps.h"
#include "games/warcraft-3/editor/ed_group.h"
#include "games/warcraft-3/editor/ed_outliner.h"
#include "games/warcraft-3/editor/ed_select.h"
#include "games/warcraft-3/editor/ed_unit.h"
#include "games/warcraft-3/editor/ed_workspace.h"

#define TR_MANY 2100     // doodads the first test adds: with the map's own, past the 2048 rows the list once held
#define TR_FOOTMAN 1     // hfoo's index in the pathing maps' war3mapUnits.doo
#define TR_CREEP 2       // nfod's
#define TR_MURLOC 3      // nmrl's
#define TR_MINE 4        // ngol's
#define TR_START 5       // sloc's

/* An edition: its fs_expansion, its pathing map, the badge and the name of player 0, the badge of the gold mine's
 * owner (Neutral Passive's in Reign of Chaos; Player 16's in The Frozen Throne's 1.29 numbering, whose name the
 * fixture's strings lack, so World Editor's key shows) and the unit a Shift range from nfod to ngol takes with them:
 * the start location listed between them where nfod's camp follows the other units, else nmrl. */
static struct {
    cstring_t expansion, map;
    cstring_t badge0, player0, mine_badge;
    uint32_t between;
} const tr_editions[] = {
    { "0", TE_PATHING, "S1", "Spieler 1-R", "SN", TR_START },
    { "1", TE_PATHING_TFT, "S1", "Spieler 1-X", "WE", TR_MURLOC },
};

static uint32_t tr_ed; /* the edition of the running test */

static uint32_t TR_Records(edLayer_t layer) { return Ed_List(layer) ? ARRAY_COUNT(Ed_List(layer)->recs) : 0; }

/* A unit's row as the Outliner writes it: the Unit palette's name of its type and the type id. */
static cstring_t TR_Label(uint32_t i) {
    static char out[4][96];
    static uint32_t next;
    uint32_t const id = ((dooUnit_t const *)Ed_List(LAYER_UNITS)->recs)[i].id;
    char *s = out[next++ % 4];
    s[0] = '\0';
    FOR_EACH_ARRAY(edUnitObj_t, o, edu.objects)
        if (o->b.value == id) snprintf(s, 96, "%.80s (%.4s)", o->b.text, (char const *)&id);
    return s;
}

/* Copies of the first doodad, TR_MANY of them, as one edit. */
static void TR_AddMany(void) {
    edCmd_t *cmds = calloc(TR_MANY, sizeof(*cmds));
    uint32_t const n = TR_Records(LAYER_DOODADS);
    dooDoodad_t const *first = (dooDoodad_t const *)Ed_List(LAYER_DOODADS)->recs;
    T_NOT_NULL(cmds);
    FOR_LOOP(i, TR_MANY) {
        cmds[i] = (edCmd_t){ .kind = CMD_PLACE, .layer = LAYER_DOODADS, .index = n + i };
        T_ASSERT(W3_CopyRecord(W3F_DOO, ed.doc.place[LAYER_DOODADS], first, &cmds[i].rec));
        cmds[i].rec.doodad.editorId = 1000 + i;
    }
    T_ASSERT(Ed_GroupRun(cmds, TR_MANY, S_COUNT));
    free(cmds);
}

static void TR_StepMany(void) {
    static uint32_t total;
    edPick_t pick;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        TR_AddMany();
        Ed_OutlinerSetFilter(-1), Ed_OutlinerSetQuery("");
        FOR_LOOP(l, LAYER_COUNT) total += TR_Records(l);
        T_ASSERT(total > 2048);
        total += ARRAY_COUNT(Ed_Camps()->camps); /* a camp's row besides its creeps' (Reign of Chaos's nfod, nmrl) */
        te.stage++;
        break;
    case 1: {
        char hdr[64];
        if (Ed_OutlinerCount() != total) break;
        /* the last row is the last doodad: the list runs to the end */
        T_ASSERT(Ed_OutlinerRow(total - 1, &pick));
        T_EQ(pick.layer, LAYER_DOODADS);
        T_EQ(pick.index, (int32_t)TR_Records(LAYER_DOODADS) - 1);
        T_ASSERT(!Ed_OutlinerRow(total, &pick));
        snprintf(hdr, sizeof(hdr), "%u items", total - ARRAY_COUNT(Ed_Camps()->camps)); /* the records */
        T_ASSERT(TE_Find(hdr) != NULL);
        total -= ARRAY_COUNT(Ed_Camps()->camps);
        Ed_OutlinerSetQuery("no such object"), te.stage++;
        break;
    }
    case 2: {
        char hdr[64];
        snprintf(hdr, sizeof(hdr), "0 of %u", total);
        if (!TE_Find(hdr)) break;
        T_EQ(Ed_OutlinerCount(), 0u);
        Ed_OutlinerSetQuery("");
        Ed_Undo();
        T_ASSERT(!Ed_Dirty());
        TE_Close(), te.stage++;
        break;
    }
    }
}

TEST(editor, the_outliner_lists_every_record) {
    TE_Begin(TR_StepMany);
    TE_Run(TE_PATHING);
    T_EQ(te.stage, 3u);
}

static void TR_Step(void) {
    teText_t const *t;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        Ed_OutlinerSetFilter(LAYER_UNITS);
        Edp_PanelActivate(Ed_WorkspaceDock(), "wc3.palette");
        te.stage++;
        break;
    case 1:
        /* badges read as owners: World Editor's player names, not the record's number */
        if (!TE_Find(TR_Label(TR_MINE))) break;
        T_ASSERT(TE_Find(tr_editions[tr_ed].badge0) && TE_Find(tr_editions[tr_ed].mine_badge));
        T_ASSERT(!TE_Find("U1") && !TE_Find("U16") && !TE_Find("U13"));
        if (!(t = TE_Find(tr_editions[tr_ed].badge0))) break;
        TE_Move(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2), te.wait = 1, te.stage++;
        break;
    case 2:
        /* the badge's tooltip is the owner's whole name */
        if (!TE_Find(tr_editions[tr_ed].player0)) break;
        if (TE_Click(TR_Label(TR_FOOTMAN))) te.stage++;
        break;
    case 3:
        /* a click selects the row and shows the Inspector */
        if (ed.sel.layer != LAYER_UNITS || ed.sel.index != TR_FOOTMAN) break;
        T_ASSERT(Edp_PanelIsActive(Ed_WorkspaceDock(), "wc3.inspector"));
        T_EQ(Ed_SelCount(), 1u);
        Edp_PanelActivate(Ed_WorkspaceDock(), "wc3.palette");
        SDL_SetModState(KMOD_LCTRL);
        if (TE_Click(TR_Label(TR_CREEP))) te.stage++;
        break;
    case 4:
        /* Ctrl adds the row to the set */
        if (Ed_SelCount() != 2) break;
        T_ASSERT(Ed_Selected(LAYER_UNITS, TR_FOOTMAN) && Ed_Selected(LAYER_UNITS, TR_CREEP));
        SDL_SetModState(KMOD_LSHIFT);
        if (TE_Click(TR_Label(TR_MINE))) te.stage++;
        break;
    case 5:
        /* Shift selects the rows from the last one clicked to this one */
        if (Ed_SelCount() != 3) break;
        T_ASSERT(!Ed_Selected(LAYER_UNITS, TR_FOOTMAN));
        T_ASSERT(Ed_Selected(LAYER_UNITS, TR_CREEP) && Ed_Selected(LAYER_UNITS, tr_editions[tr_ed].between));
        T_ASSERT(Ed_Selected(LAYER_UNITS, TR_MINE));
        SDL_SetModState(KMOD_LCTRL);
        if (TE_Click(TR_Label(tr_editions[tr_ed].between))) te.stage++;
        break;
    case 6:
        /* Ctrl on a selected row takes it out; the viewport shows the same set */
        if (Ed_SelCount() != 2) break;
        SDL_SetModState(KMOD_NONE);
        T_ASSERT(!Ed_Selected(LAYER_UNITS, tr_editions[tr_ed].between));
        T_ASSERT(TE_Selected(LAYER_UNITS, TR_CREEP) && TE_Selected(LAYER_UNITS, TR_MINE));
        T_ASSERT(!Ed_Dirty());
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor, the_outliner_badges_owners_and_selects_by_click) {
    FOR_LOOP(e, sizeof(tr_editions) / sizeof(*tr_editions)) {
        tr_ed = e;
        TE_Begin(TR_Step);
        Cvar_Set("fs_expansion", tr_editions[e].expansion);
        TE_Run(tr_editions[e].map);
        T_EQ(te.stage, 7u);
    }
    SDL_SetModState(KMOD_NONE);
    Cvar_Set("fs_expansion", "0");
}

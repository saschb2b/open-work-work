/*
 * test_editor_owner.c - the Unit palette's chosen object across its menus (games/warcraft-3/editor/ed_unit.c,
 * docs/editor/units-and-items.md) with test_editor.h's hand, in each edition, on the pathing maps (war3map.w3i players
 * 0, 2 and 4): another player chosen in the owner menu keeps the chosen building, and the next click on the map places
 * it for that player; a menu choice whose list no longer has the object (another race, a neutral for the start
 * location) puts it down.
 */
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_unit.h"

/* An edition: its fs_expansion, its pathing map, its strings' letter and its owner menu's entry for player 2. */
static struct {
    cstring_t expansion, map;
    char tag;
    cstring_t player2;
} const tw_editions[] = {
    { "0", TE_PATHING, 'R', "Spieler 3-R" },
    { "1", TE_PATHING_TFT, 'X', "WESTRING_PLAYER_02" },
};

static uint32_t tw_ed;    /* the edition of the running test */
static uint32_t tw_count; /* the map's units before the placement */

static cstring_t TW_T(cstring_t text) {
    static char out[4][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tw_editions[tw_ed].tag, out[next++ % 4], ED_MAX_STRING);
}

static uint32_t TW_Units(void) { return ARRAY_COUNT(Ed_List(LAYER_UNITS)->recs); }
static uint32_t TW_Chosen(void) { return edu.object < 0 ? 0 : edu.objects[edu.object].b.value; }

/* The building chosen for player 1, then player 2 picked in the owner menu: the building is still chosen and a click
 * on the map places it for player 2 (the click placed nothing: the owner menu put the object down). The Orc race, whose
 * list lacks it, puts it down; back on Human the start location is chosen and stays across players, and Neutral
 * Hostile, who has none, puts it down. */
static void TW_Step(void) {
    struct nk_vec2 p;
    float x, y;
    switch (te.stage) {
    case 0: if (ed.doc.open) TE_Key(SDLK_u, 0), te.stage++; break;
    case 1:
        if (!TE_Icon(TW_T("BTNTesthXbl-#.blp"), &x, &y)) break;
        tw_count = TW_Units();
        TE_Down(x, y), te.release = true, te.stage++;
        break;
    case 2: if (edu.object >= 0 && TE_Click(TW_T("Spieler 1-#"))) te.stage++; break;
    case 3: if (TE_Click(tw_editions[tw_ed].player2)) te.stage++; break;
    case 4:
        if (edu.owner != 1 || !Ed_Project(-250, -300, 0, &p)) break;
        T_EQ(TW_Chosen(), FS_SLKKey("hXbl")); /* the owner menu kept it */
        SDL_SetModState(KMOD_LSHIFT); /* the spot is on the barrel XBar, which refuses a building (ed_ghost.c) */
        TE_Down(p.x, p.y), te.release = true, te.stage++;
        break;
    case 5: {
        SDL_SetModState(KMOD_NONE);
        T_EQ(TW_Units(), tw_count + 1);
        dooUnit_t const *u = &((dooUnit_t const *)Ed_List(LAYER_UNITS)->recs)[tw_count];
        T_ASSERT(u->id == FS_SLKKey("hXbl") && u->player == 2);
        if (TE_Click(TW_T("Mensch-#"))) te.stage++;
        break;
    }
    case 6: if (TE_Click(TW_T("Orc-#"))) te.stage++; break;
    case 7:
        if (edu.race != RACE_ORC) break;
        T_EQ(edu.object, -1); /* the Orc list has no hXbl */
        if (TE_Click(TW_T("Orc-#"))) te.stage++;
        break;
    case 8: if (TE_Click(TW_T("Mensch-#"))) te.stage++; break;
    case 9:
        if (edu.race != RACE_HUMAN || !TE_Icon(TW_T("TestStart-#.blp"), &x, &y)) break;
        TE_Down(x, y), te.release = true, te.stage++;
        break;
    case 10: if (edu.object >= 0 && TE_Click(tw_editions[tw_ed].player2)) te.stage++; break;
    case 11: if (TE_Click(TW_T("Spieler 1-#"))) te.stage++; break;
    case 12:
        if (edu.owner != 0) break;
        T_EQ(TW_Chosen(), (uint32_t)W3_START_LOCATION); /* every player has the start location */
        if (TE_Click(TW_T("Spieler 1-#"))) te.stage++;
        break;
    case 13: if (TE_Click(TW_T("Spieler NF-#"))) te.stage++; break;
    case 14:
        if (edu.owner + 2 != edu.num_owners) break;
        T_EQ(edu.object, -1); /* a neutral has no start location */
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 15: if (!Ed_Dirty()) TE_Close(), te.stage++; break;
    }
}

TEST(editor, the_unit_palettes_owner_menu_keeps_the_chosen_object) {
    FOR_LOOP(e, sizeof(tw_editions) / sizeof(*tw_editions)) {
        tw_ed = e;
        TE_Begin(TW_Step);
        Cvar_Set("fs_expansion", tw_editions[e].expansion);
        TE_Run(tw_editions[e].map);
        T_EQ(te.stage, 16u);
    }
    Cvar_Set("fs_expansion", "0");
}

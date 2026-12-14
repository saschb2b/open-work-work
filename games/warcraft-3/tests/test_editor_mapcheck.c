/*
 * test_editor_mapcheck.c - Advanced > Map Check (docs/editor/map-check.md, games/warcraft-3/editor/ed_mapcheck.c). On
 * the pathing maps of both editions (war3map.w3i players 0, 2 and 4; a gold mine at 100, 140), the test places start
 * locations of players 0 and 4 and a gold mine, and writes into war3map.wpm a wall down the middle and unbuildable
 * cells under player 0's start location. Map Check then lists in the Console: player 2 without a start location,
 * player 0's start where a town hall cannot be built, player 4's nearest gold mine farther than player 0's, player 4
 * cut off from player 0, and both gold mines without a mirrored counterpart, with the count; a click on a row centres
 * the view on its object and selects it. With the wall and the cells taken back, player 2's start location placed and
 * the mines mirrored, the Command Palette's Map Check finds nothing. With player 2's start location off the mirror and
 * no war3map.wpm it notes both and still counts no problem.
 */
#include <math.h>
#include <stdarg.h>
#include <stdlib.h>

#include "test_editor.h"
#include "editor/edp_cmd.h"
#include "games/warcraft-3/common/terrain.h"
#include "games/warcraft-3/common/w3_models.h"
#include "games/warcraft-3/common/w3_pathing.h"
#include "games/warcraft-3/editor/ed_console.h"
#include "games/warcraft-3/editor/ed_mapcheck.h"
#include "games/warcraft-3/editor/ed_select.h"
#include "games/warcraft-3/editor/ed_unit.h"

#define TM_START 5  // the pathing map's start location (player 1's, no war3map.w3i player), copied for the test's
#define TM_MINE 4   // its gold mine, at 100, 140
#define TM_WALL 16  // war3map.wpm column of the test's wall: world x 0 to 32, between the two start locations

static struct {
    uint32_t ran;     /* ed_ commands given; the tm_done cvar says which finished */
    uint32_t placed;  /* placements the test made, for the Undo that closes the map as it opened */
    uint32_t next;    /* the next placement's editorId */
} tm;

static dooUnit_t const *TM_Unit(uint32_t i) { return &((dooUnit_t const *)Ed_List(LAYER_UNITS)->recs)[i]; }

static void TM_Run(cstring_t cmds) {
    char text[256];
    T_ASSERT(snprintf(text, sizeof(text), "%s\nset tm_done %u\n", cmds, ++tm.ran) < (int)sizeof(text));
    Cbuf_AddText(text);
}
static bool TM_Done(void) { return Cvar_Integer("tm_done", 0) == (int)tm.ran; }

/* A copy of the map's record from at x, y owned by player. */
static void TM_Place(uint32_t from, uint32_t player, float x, float y) {
    dooUnit_t u;
    T_ASSERT(W3_CopyRecord(W3F_UNITS, ed.doc.place[LAYER_UNITS], TM_Unit(from), &u));
    u.player = player, u.pos[0] = x, u.pos[1] = y, u.editorId = tm.next++;
    T_ASSERT(Ed_Place(LAYER_UNITS, &u));
    tm.placed++;
}

/* The Unit palette's name of a war3map.w3i player, as the rows name it. */
static cstring_t TM_Name(uint32_t player) {
    FOR_LOOP(i, edu.num_owners) if (edu.owners[i].value == player) return edu.owners[i].text;
    return "";
}

static uint8_t *TM_Cell(int32_t x, int32_t y) { return &ed.doc.wpm->cells[(uint32_t)y * ed.doc.wpm->width + (uint32_t)x]; }

/* The test's wall and player 0's unbuildable cells into war3map.wpm (set), or taken back to the map's TE_UNSET. */
static void TM_Pathing(bool set) {
    float const at[2] = { -256, -256 };
    w3CellRect_t const r = W3_FootRect(ed.doc.w3e, edu.tables.start, at, 0);
    FOR_LOOP(y, ed.doc.wpm->height) *TM_Cell(TM_WALL, (int32_t)y) = set ? WC3_PATH_UNWALKABLE : TE_UNSET;
    for (int32_t y = r.y; y < r.y + r.h; y++) for (int32_t x = r.x; x < r.x + r.w; x++) *TM_Cell(x, y) = set ? WC3_PATH_UNBUILDABLE : TE_UNSET;
}

/* Whether the Console has a row of the text built from fmt (the drawer shows the newest few). The text stays in
 * tm_row for a click. */
static char tm_row[256];
static bool TM_Row(cstring_t fmt, ...) {
    va_list ap;
    va_start(ap, fmt), vsnprintf(tm_row, sizeof(tm_row), fmt, ap), va_end(ap);
    for (uint32_t i = 0; Ed_ConsoleText(i); i++) if (!strcmp(Ed_ConsoleText(i), tm_row)) return true;
    return false;
}

/* How many drawn texts are text. */
static uint32_t TM_Times(cstring_t text) {
    uint32_t n = 0;
    FOR_LOOP(i, te.num_texts) n += !strcmp(te.texts[i].text, text);
    return n;
}

static void TM_Step(void) {
    if (!ed.doc.open || !TM_Done()) return;
    switch (te.stage) {
    case 0:
        T_EQ(TM_Unit(TM_START)->id, (uint32_t)W3_START_LOCATION);
        T_ASSERT(ed.doc.wpm && edu.tables.start);
        TM_Place(TM_START, 0, -256, -256), TM_Place(TM_START, 4, 256, -256), TM_Place(TM_MINE, 15, -256, 0);
        TM_Pathing(true);
        Ed_ConsoleClear();
        TM_Run("ed_mapcheck"), te.stage++;
        break;
    case 1: /* the problems, newest on top, and the count */
        T_ASSERT(TM_Row("%s has no start location.", TM_Name(2)));
        T_ASSERT(TM_Row("%s: a town hall cannot be built on the start location.", TM_Name(0)));
        T_ASSERT(TM_Row("%s: the nearest gold mine is 426 away, 170 farther than at the closest start.", TM_Name(4)));
        T_ASSERT(TM_Row("%s cannot reach %s on foot.", TM_Name(4), TM_Name(0)));
        T_EQ(TM_Times("Gold mine with no mirrored counterpart."), 2u);
        T_ASSERT(TE_Find("Map Check: 6 problems."));
        Ed_SelNone(), ed.cam.pos = (vec2_t){ 0, 0 };
        TM_Row("%s cannot reach %s on foot.", TM_Name(4), TM_Name(0));
        T_ASSERT(TE_Click(tm_row)); /* among the newest rows, which the drawer shows */
        te.stage++;
        break;
    case 2: /* the row's start location, player 4's, centred and selected */
        T_EQ(Ed_SelCount(), 1u);
        T_ASSERT(ed.sel.layer == LAYER_UNITS && ed.sel.index >= 0 && TM_Unit((uint32_t)ed.sel.index)->player == 4);
        T_ASSERT(fabsf(ed.cam.pos.x - 256) < 0.01f && fabsf(ed.cam.pos.y + 256) < 0.01f);
        TM_Pathing(false);
        TM_Place(TM_START, 2, 0, -100), TM_Place(TM_MINE, 15, 256, 0), TM_Place(TM_MINE, 15, -100, 140);
        Ed_ConsoleClear();
        T_ASSERT(Edp_CmdRun("mapcheck.run"));
        te.stage++;
        break;
    case 3:
        T_ASSERT(TE_Find("Map Check: no problems."));
        T_EQ(TM_Times("Gold mine with no mirrored counterpart."), 0u);
        TM_Run("ed_undo 3"), tm.placed -= 3, te.stage++; /* player 2's start location and the two mines */
        break;
    case 4: { /* player 2's start location off the mirror and a map without pathing: two notes, no problem */
        wpmFile_t *wpm = ed.doc.wpm;
        char undo[32];
        TM_Place(TM_START, 2, 100, -100), TM_Place(TM_MINE, 15, 256, 0), TM_Place(TM_MINE, 15, -100, 140);
        ed.doc.wpm = NULL, Ed_ConsoleClear();
        T_EQ(Ed_MapCheck(), 0u);
        ed.doc.wpm = wpm;
        T_ASSERT(TM_Row("The map has no pathing (war3map.wpm): buildable ground and paths are not checked."));
        T_ASSERT(TM_Row("The start locations are not symmetric, so gold mines are not compared."));
        T_ASSERT(TM_Row("Map Check: no problems."));
        snprintf(undo, sizeof(undo), "ed_undo %u", tm.placed);
        TM_Run(undo), te.stage++;
        break;
    }
    case 5:
        T_EQ(ed.doc.done, 0u);
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_mapcheck, lists_a_melee_maps_problems_and_jumps_to_them) {
    static struct { cstring_t expansion, map; } const editions[] = {
        { "0", TE_PATHING },
        { "1", TE_PATHING_TFT },
    };
    FOR_LOOP(e, sizeof(editions) / sizeof(*editions)) {
        memset(&tm, 0, sizeof(tm));
        tm.next = 300;
        TE_Begin(TM_Step);
        Cvar_Set("fs_expansion", editions[e].expansion);
        Cvar_Set("tm_done", "0");
        TE_Run(editions[e].map);
        T_EQ(te.stage, 6u);
    }
    Cvar_Set("fs_expansion", "0");
}

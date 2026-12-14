/*
 * ed_mapcheck.c - Map Check (docs/editor/map-check.md): World Editor 1.29.2 says whether a map is a melee map
 * (ed_melee.c), not whether it is a fair or playable one. Map Check reads the open map as a melee maker would before
 * shipping it and lists each problem as a Console row that centres the view on its object and selects it:
 *
 *   - a war3map.w3i player without a start location;
 *   - a start location a town hall cannot be built on: a cell of its pathing texture (WorldEditData.txt's
 *     StartLocPathingTexture, 1.29.2's 16x16Simple, a town hall's footprint) off the map, unwalkable or unbuildable
 *     in war3map.wpm;
 *   - a start location whose nearest gold mine is more than ED_MC_GOLD farther than the closest start's;
 *   - a start location the first one cannot walk to (war3map.wpm's walkable cells, side by side);
 *   - a gold mine with no counterpart across the map's symmetry: of the mirrors and turns about the start locations'
 *     centre that put every start location on one, the one that leaves the fewest mines alone.
 *
 * The rows are notes, never a refusal: nothing stops a save or a test. The texts are the editor's own
 * (UI\OpenWorkWorkEditStrings.txt), as World Editor has none for any of this.
 */
#include "ed_mapcheck.h"
#include "ed_ai.h"
#include "ed_console.h"
#include "ed_control.h"
#include "ed_objprops.h"
#include "ed_ownstr.h"
#include "ed_select.h"
#include "ed_unit.h"
#include "ed_workspace.h"
#include "editor/edp_cmd.h"
#include "editor/edp_ui.h"
#include "games/warcraft-3/common/terrain.h"
#include "games/warcraft-3/common/w3_models.h"
#include "games/warcraft-3/common/w3_pathing.h"
#include <float.h>
#include <math.h>
#include <stdarg.h>
#include <stdlib.h>

#define ED_MC_GOLD 128.0f // world units, one tile: how much farther a start's nearest gold mine may be than the
                          // closest start's. Every trip of every worker walks it twice, so a tile is already felt
                          // (docs/editor/map-check.md)
#define ED_MC_NEAR 64.0f  // world units, half a tile: how far a mirrored start location or gold mine may stand from
                          // its counterpart. Both snap to the placement grid, so a true mirror image lands closer
#define ED_MC_MINES 256   // gold mines the mirror check compares; a map with more has its first ones compared (logged)
#define ED_MC_BLOCK (WC3_PATH_UNWALKABLE | WC3_PATH_UNBUILDABLE) // war3map.wpm flags under a start location's
                                                                 // footprint that keep a town hall off it

/* The texts, keys of UI\OpenWorkWorkEditStrings.txt. */
typedef enum {
    MC_MENU, MC_NOSTART, MC_BLOCKED, MC_NOGOLD, MC_GOLD, MC_APART, MC_MIRROR, MC_ASYM, MC_NOPATH, MC_CLEAN, MC_DONE,
    MC_COUNT
} edMcString_t;

static cstring_t const ed_mc_keys[MC_COUNT] = {
    [MC_MENU] = "OWWSTRING_MAPCHECK",
    [MC_NOSTART] = "OWWSTRING_MAPCHECK_NOSTART",
    [MC_BLOCKED] = "OWWSTRING_MAPCHECK_BLOCKED",
    [MC_NOGOLD] = "OWWSTRING_MAPCHECK_NOGOLD",
    [MC_GOLD] = "OWWSTRING_MAPCHECK_GOLD",
    [MC_APART] = "OWWSTRING_MAPCHECK_APART",
    [MC_MIRROR] = "OWWSTRING_MAPCHECK_MIRROR",
    [MC_ASYM] = "OWWSTRING_MAPCHECK_ASYM",
    [MC_NOPATH] = "OWWSTRING_MAPCHECK_NOPATH",
    [MC_CLEAN] = "OWWSTRING_MAPCHECK_CLEAN",
    [MC_DONE] = "OWWSTRING_MAPCHECK_DONE",
};

/* The symmetries a melee map is built with, as 2x2 matrices (x' = m0 x + m1 y, y' = m2 x + m3 y) about a centre: a
 * half turn, the mirrors left | right and top | bottom, a quarter turn, the two diagonal mirrors. */
static float const ed_mc_syms[][4] = {
    { -1, 0, 0, -1 },
    { -1, 0, 0, 1 },
    { 1, 0, 0, -1 },
    { 0, -1, 1, 0 },
    { 0, 1, 1, 0 },
    { 0, -1, -1, 0 },
};
#define ED_MC_SYMS (sizeof(ed_mc_syms) / sizeof(*ed_mc_syms))

/* One check's findings: the players with a start location (their names, the Unit palette's, and their start
 * locations' indices in war3mapUnits.doo), the gold mines' indices, and the problems listed so far. */
static struct {
    char text[MC_COUNT][ED_MAX_STRING];
    bool read;
    cstring_t names[ED_MAX_OWNERS];
    uint32_t starts[ED_MAX_OWNERS], count;
    uint32_t mines[ED_MC_MINES], nmines;
    uint32_t problems;
} edmc;

static dooUnit_t const *Ed_McUnit(uint32_t i) { return &((dooUnit_t const *)Ed_List(LAYER_UNITS)->recs)[i]; }
static uint32_t Ed_McUnits(void) { return ARRAY_COUNT(Ed_List(LAYER_UNITS)->recs); }
static float const *Ed_McPos(uint32_t i) { return Ed_McUnit(i)->pos; }

static void Ed_McRead(void) {
    if (!edmc.read) Ed_OwnStrings(ed_mc_keys, MC_COUNT, edmc.text), edmc.read = true;
}

/* A row's click: the placement whose editorId is id centred and selected alone; false when an edit took it away. The
 * row keeps the id, not the index, so it still finds its object after edits moved the list. */
static bool Ed_McJump(int32_t id, int32_t unused) {
    (void)unused;
    FOR_LOOP(i, Ed_McUnits()) {
        if (Ed_McUnit(i)->editorId != (uint32_t)id) continue;
        Ed_SetCamera(Ed_McPos(i)[0], Ed_McPos(i)[1], ed.cam.dist), Ed_SelNone();
        Ed_SelAdd((edPick_t){ LAYER_UNITS, (int32_t)i });
        return true;
    }
    return false;
}

/* A Console row from text s and its arguments, at placement unit (-1: nowhere to go); a warning is a problem. */
static void Ed_McSay(edpToastKind_t kind, int32_t unit, edMcString_t s, ...) {
    char row[ED_CONSOLE_LINE];
    va_list ap;
    va_start(ap, s), vsnprintf(row, sizeof(row), edmc.text[s], ap), va_end(ap);
    int32_t const id = unit >= 0 ? (int32_t)Ed_McUnit((uint32_t)unit)->editorId : 0;
    Ed_ConsoleLogAt(kind, row, unit >= 0 ? Ed_McJump : NULL, id, 0);
    edmc.problems += kind == EDP_TOAST_WARNING;
}

/* The gold mines (UnitAbilities.slk's abilList with Agld), and each war3map.w3i player's start location (the first
 * one it owns): a player without one is the first problem. The players are the Unit palette's owners before its two
 * neutrals, in war3map.w3i's order. A start location of a player the map does not list never plays and is left out. */
static void Ed_McCollect(void) {
    edmc.count = edmc.nmines = 0;
    FOR_LOOP(i, Ed_McUnits()) {
        w3UnitRow_t const *row = W3_UnitRow(&edu.tables, Ed_McUnit(i)->id);
        if (!row || !W3_UnitHas(row, ED_ABIL_GOLD)) continue;
        if (edmc.nmines == ED_MC_MINES) {
            fprintf(stderr, "editor: Map Check compares the map's first %d gold mines, not the rest\n", ED_MC_MINES);
            break;
        }
        edmc.mines[edmc.nmines++] = i;
    }
    for (uint32_t k = 0; k + 2 < edu.num_owners; k++) {
        int32_t unit = -1;
        FOR_LOOP(i, Ed_McUnits()) {
            dooUnit_t const *u = Ed_McUnit(i);
            if (unit < 0 && u->id == (uint32_t)W3_START_LOCATION && u->player == edu.owners[k].value) unit = (int32_t)i;
        }
        if (unit < 0) Ed_McSay(EDP_TOAST_WARNING, -1, MC_NOSTART, edu.owners[k].text);
        else edmc.names[edmc.count] = edu.owners[k].text, edmc.starts[edmc.count++] = (uint32_t)unit;
    }
}

/* Whether a town hall can stand on start location u: every cell its pathing texture marks is on the map and has none
 * of ED_MC_BLOCK in war3map.wpm. */
static bool Ed_McBuildable(dooUnit_t const *u) {
    wpmFile_t const *wpm = ed.doc.wpm;
    w3Footprint_t const *foot = edu.tables.start;
    uint32_t const turns = W3_FootTurns(u->angle);
    w3CellRect_t const r = W3_FootRect(ed.doc.w3e, foot, u->pos, turns);
    for (int32_t y = 0; y < r.h; y++) FOR_LOOP(x, (uint32_t)r.w) {
        int32_t const cx = r.x + (int32_t)x, cy = r.y + y;
        if (!W3_FootCell(foot, turns, (int32_t)x, y)) continue;
        if (cx < 0 || cy < 0 || cx >= (int32_t)wpm->width || cy >= (int32_t)wpm->height) return false;
        if (wpm->cells[(uint32_t)cy * wpm->width + (uint32_t)cx] & ED_MC_BLOCK) return false;
    }
    return true;
}

/* The war3map.wpm cell under a world point; -1 off the map. */
static int32_t Ed_McCell(float const pos[2]) {
    wpmFile_t const *wpm = ed.doc.wpm;
    int32_t const x = (int32_t)floorf((pos[0] - ed.doc.w3e->center[0]) / W3_PATH_CELL);
    int32_t const y = (int32_t)floorf((pos[1] - ed.doc.w3e->center[1]) / W3_PATH_CELL);
    return x < 0 || y < 0 || x >= (int32_t)wpm->width || y >= (int32_t)wpm->height ? -1 : y * (int32_t)wpm->width + x;
}

/* The cells a walker reaches from the cell under pos through cells without WC3_PATH_UNWALKABLE, side by side (a byte
 * each, malloc'ed). The cell it starts on counts whatever its flags: a blocked start is Ed_McBuildable's to name. */
static uint8_t *Ed_McFlood(float const pos[2]) {
    wpmFile_t const *wpm = ed.doc.wpm;
    uint32_t const w = wpm->width, n = w * wpm->height;
    uint8_t *seen = calloc(n, 1);
    uint32_t *queue = malloc(n * sizeof(*queue)), head = 0, tail = 0;
    int32_t const at = Ed_McCell(pos);
    if (at >= 0) seen[at] = 1, queue[tail++] = (uint32_t)at;
    while (head < tail) {
        uint32_t const i = queue[head++], x = i % w, y = i / w;
        uint32_t const next[4] = { x ? i - 1 : i, x + 1 < w ? i + 1 : i, y ? i - w : i, y + 1 < wpm->height ? i + w : i };
        FOR_LOOP(k, 4) if (!seen[next[k]] && !(wpm->cells[next[k]] & WC3_PATH_UNWALKABLE)) seen[next[k]] = 1, queue[tail++] = next[k];
    }
    free(queue);
    return seen;
}

/* Each start location's nearest gold mine against the closest start's: farther by more than ED_MC_GOLD is a problem,
 * no gold mine at all one problem for the map. */
static void Ed_McGold(void) {
    float near[ED_MAX_OWNERS], best = FLT_MAX;
    if (!edmc.count) return;
    if (!edmc.nmines) return Ed_McSay(EDP_TOAST_WARNING, -1, MC_NOGOLD);
    FOR_LOOP(s, edmc.count) {
        float const *at = Ed_McPos(edmc.starts[s]);
        near[s] = FLT_MAX;
        FOR_LOOP(m, edmc.nmines) near[s] = MIN(near[s], hypotf(Ed_McPos(edmc.mines[m])[0] - at[0], Ed_McPos(edmc.mines[m])[1] - at[1]));
        best = MIN(best, near[s]);
    }
    FOR_LOOP(s, edmc.count) {
        if (near[s] <= best + ED_MC_GOLD) continue;
        Ed_McSay(EDP_TOAST_WARNING, (int32_t)edmc.starts[s], MC_GOLD, edmc.names[s], (unsigned)lroundf(near[s]), (unsigned)lroundf(near[s] - best));
    }
}

/* Every start location the first one cannot walk to. */
static void Ed_McReach(void) {
    if (edmc.count < 2) return;
    uint8_t *seen = Ed_McFlood(Ed_McPos(edmc.starts[0]));
    for (uint32_t s = 1; s < edmc.count; s++) {
        int32_t const at = Ed_McCell(Ed_McPos(edmc.starts[s]));
        if (at < 0 || !seen[at]) Ed_McSay(EDP_TOAST_WARNING, (int32_t)edmc.starts[s], MC_APART, edmc.names[s], edmc.names[0]);
    }
    free(seen);
}

/* p turned by symmetry k about c. */
static void Ed_McTurn(uint32_t k, float const c[2], float const p[2], float out[2]) {
    float const *m = ed_mc_syms[k], dx = p[0] - c[0], dy = p[1] - c[1];
    out[0] = c[0] + m[0] * dx + m[1] * dy, out[1] = c[1] + m[2] * dx + m[3] * dy;
}

/* Whether one of the placements list names stands within ED_MC_NEAR of p. */
static bool Ed_McNear(uint32_t const *list, uint32_t count, float const p[2]) {
    FOR_LOOP(i, count) if (hypotf(Ed_McPos(list[i])[0] - p[0], Ed_McPos(list[i])[1] - p[1]) <= ED_MC_NEAR) return true;
    return false;
}

/* How many of list's placements symmetry k about c puts where none of them stands. */
static uint32_t Ed_McAlone(uint32_t k, float const c[2], uint32_t const *list, uint32_t count) {
    uint32_t alone = 0;
    float to[2];
    FOR_LOOP(i, count) Ed_McTurn(k, c, Ed_McPos(list[i]), to), alone += !Ed_McNear(list, count, to);
    return alone;
}

/* The gold mines with no counterpart across the map's symmetry: of the symmetries about the start locations' centre
 * that leave no start location alone, the one that leaves the fewest mines alone (the first of ed_mc_syms on a tie)
 * names them. With none, the start locations are not symmetric and the mines are not compared (a note). */
static void Ed_McMirror(void) {
    float c[2] = { 0, 0 }, to[2];
    uint32_t best = UINT32_MAX, pick = 0;
    if (edmc.count < 2) return;
    FOR_LOOP(s, edmc.count) FOR_LOOP(a, 2) c[a] += Ed_McPos(edmc.starts[s])[a] / (float)edmc.count;
    FOR_LOOP(k, ED_MC_SYMS) {
        if (Ed_McAlone(k, c, edmc.starts, edmc.count)) continue;
        uint32_t const alone = Ed_McAlone(k, c, edmc.mines, edmc.nmines);
        if (alone < best) best = alone, pick = k;
    }
    if (best == UINT32_MAX) return Ed_McSay(EDP_TOAST_INFO, -1, MC_ASYM);
    FOR_LOOP(m, edmc.nmines) {
        Ed_McTurn(pick, c, Ed_McPos(edmc.mines[m]), to);
        if (!Ed_McNear(edmc.mines, edmc.nmines, to)) Ed_McSay(EDP_TOAST_WARNING, (int32_t)edmc.mines[m], MC_MIRROR);
    }
}

uint32_t Ed_MapCheck(void) {
    if (!ed.doc.open) return 0;
    Ed_McRead();
    edmc.problems = 0;
    Ed_McCollect();
    bool const path = ed.doc.wpm && W3_PathingFits(ed.doc.w3e, ed.doc.wpm);
    if (!path) Ed_McSay(EDP_TOAST_INFO, -1, MC_NOPATH);
    if (!edu.tables.start) fprintf(stderr, "editor: Map Check: no StartLocPathingTexture, start locations are not checked for a town hall\n");
    FOR_LOOP(s, edmc.count) {
        if (path && edu.tables.start && !Ed_McBuildable(Ed_McUnit(edmc.starts[s])))
            Ed_McSay(EDP_TOAST_WARNING, (int32_t)edmc.starts[s], MC_BLOCKED, edmc.names[s]);
    }
    Ed_McGold();
    if (path) Ed_McReach();
    Ed_McMirror();
    uint32_t const problems = edmc.problems;
    char done[ED_CONSOLE_LINE];
    snprintf(done, sizeof(done), edmc.text[problems ? MC_DONE : MC_CLEAN], problems);
    Ed_McSay(problems ? EDP_TOAST_WARNING : EDP_TOAST_SUCCESS, -1, problems ? MC_DONE : MC_CLEAN, problems);
    Edp_Toast(problems ? EDP_TOAST_WARNING : EDP_TOAST_SUCCESS, done);
    Ed_WorkspaceActivatePanel("wc3.console");
    return problems;
}

void Ed_MapCheckMenu(void) {
    Ed_McRead();
    if (Ed_MenuRow(edmc.text[MC_MENU], "", ed.doc.open)) Ed_MapCheck();
    Ed_AssetCheckMenu();
}

static void Ed_McCmdRun(void *user) { (void)user, Ed_MapCheck(); }
static bool Ed_McCmdCan(void *user) { (void)user; return ed.doc.open; }

/* ed_mapcheck: the checks run, the Console's rows as from the menu; the reply counts the problems. */
static void Ed_MapCheck_f(void) {
    if (Ed_AINeedMap("ed_mapcheck")) Ed_Reply("mapcheck problems=%u", Ed_MapCheck());
}

void Ed_MapCheckInit(void) {
    edpCmd_t cmd = { .id = "mapcheck.run", .category = "Map", .run = Ed_McCmdRun, .can = Ed_McCmdCan };
    Ed_McRead();
    snprintf(cmd.label, sizeof(cmd.label), "%.*s", (int)sizeof(cmd.label) - 1, edmc.text[MC_MENU]);
    Edp_CmdRegister(&cmd);
    ed.ei.AddCommand("ed_mapcheck", Ed_MapCheck_f);
    Ed_AssetCheckInit();
}

void Ed_MapCheckShutdown(void) { ed.ei.RemoveCommand("ed_mapcheck"), Ed_AssetCheckShutdown(); }

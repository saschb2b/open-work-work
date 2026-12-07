/*
 * ed_nudge.c - World Editor's Edit > Nudge Selection (docs/editor/nudge.md): the selected doodad or unit moved in
 * one of eight directions, turned left or right, or scaled up or down on every axis, on x and y or on z, one step a
 * key press or menu click, each step one edit in the history. The rows' texts are WorldEditStrings.txt's
 * WESTRING_MENU_NUDGE_*, their keys' names its WESTRING_HOTKEY_NUMPAD_*.
 * TODO: the steps and the keys are World Editor 1.29.2's code (its accelerator table), not its data; the strings only
 * name the number pad. Measure them there (nudge once, save, compare the two files) and replace these.
 */
#include "ed_nudge.h"
#include "ed_control.h"
#include "ed_unit.h"
#include <math.h>

#define ED_NUDGE_MOVE 16.0f  // world units; a move's step for an object on no grid: half a pathing cell (32), so two
                             // steps cross one; an object with a pathing texture steps its own grid (W3_PLACE_GRID)
#define ED_NUDGE_TURN 15.0f  // degrees; a turn's step: 24 to a full turn, 6 to the quarter a pathing texture turns by
#define ED_NUDGE_SCALE 0.1f  // scale; a scale's step: 10 of the percent the properties dialogs show
#define ED_NUDGE_SMALL 0.1f  // scale; the smallest a nudge leaves an axis: a step below it would reach 0 or turn
                             // the model inside out

typedef enum { NUDGE_MOVE, NUDGE_ROTATE, NUDGE_SCALE } edNudgeKind_t;

/* A nudge: its menu text's key and its key's name's key in UI\WorldEditStrings.txt, the key (0: none), what it does
 * and by how many steps: a move's x and y, a turn's direction (counter-clockwise positive), a scale's direction and
 * the axes it takes (bit 0 x, 1 y, 2 z). */
typedef struct {
    cstring_t text, name;
    SDL_Keycode key;
    edNudgeKind_t kind;
    float x, y;
    uint32_t axes;
} edNudgeDef_t;

#define ED_NUDGE_TEXT(name) "WESTRING_MENU_NUDGE_" #name
#define ED_NUDGE_KEY(name) "WESTRING_HOTKEY_NUMPAD_" #name
static edNudgeDef_t const ed_nudges[ED_NUDGES] = {
    [NUDGE_MOVE_L] = { ED_NUDGE_TEXT(MOVE_L), ED_NUDGE_KEY(4), SDLK_KP_4, NUDGE_MOVE, -1, 0 },
    [NUDGE_MOVE_R] = { ED_NUDGE_TEXT(MOVE_R), ED_NUDGE_KEY(6), SDLK_KP_6, NUDGE_MOVE, 1, 0 },
    [NUDGE_MOVE_U] = { ED_NUDGE_TEXT(MOVE_U), ED_NUDGE_KEY(8), SDLK_KP_8, NUDGE_MOVE, 0, 1 },
    [NUDGE_MOVE_D] = { ED_NUDGE_TEXT(MOVE_D), ED_NUDGE_KEY(2), SDLK_KP_2, NUDGE_MOVE, 0, -1 },
    [NUDGE_MOVE_LU] = { ED_NUDGE_TEXT(MOVE_LU), ED_NUDGE_KEY(7), SDLK_KP_7, NUDGE_MOVE, -1, 1 },
    [NUDGE_MOVE_LD] = { ED_NUDGE_TEXT(MOVE_LD), ED_NUDGE_KEY(1), SDLK_KP_1, NUDGE_MOVE, -1, -1 },
    [NUDGE_MOVE_RU] = { ED_NUDGE_TEXT(MOVE_RU), ED_NUDGE_KEY(9), SDLK_KP_9, NUDGE_MOVE, 1, 1 },
    [NUDGE_MOVE_RD] = { ED_NUDGE_TEXT(MOVE_RD), ED_NUDGE_KEY(3), SDLK_KP_3, NUDGE_MOVE, 1, -1 },
    [NUDGE_ROTATE_L] = { ED_NUDGE_TEXT(ROTATE_L), ED_NUDGE_KEY(DIVIDE), SDLK_KP_DIVIDE, NUDGE_ROTATE, 1 },
    [NUDGE_ROTATE_R] = { ED_NUDGE_TEXT(ROTATE_R), ED_NUDGE_KEY(MULTIPLY), SDLK_KP_MULTIPLY, NUDGE_ROTATE, -1 },
    [NUDGE_SCALE_U] = { ED_NUDGE_TEXT(SCALE_U), ED_NUDGE_KEY(PLUS), SDLK_KP_PLUS, NUDGE_SCALE, 1, 0, 7 },
    [NUDGE_SCALE_D] = { ED_NUDGE_TEXT(SCALE_D), ED_NUDGE_KEY(MINUS), SDLK_KP_MINUS, NUDGE_SCALE, -1, 0, 7 },
    [NUDGE_SCALE_UXY] = { ED_NUDGE_TEXT(SCALE_UXY), NULL, 0, NUDGE_SCALE, 1, 0, 3 },
    [NUDGE_SCALE_DXY] = { ED_NUDGE_TEXT(SCALE_DXY), NULL, 0, NUDGE_SCALE, -1, 0, 3 },
    [NUDGE_SCALE_UZ] = { ED_NUDGE_TEXT(SCALE_UZ), NULL, 0, NUDGE_SCALE, 1, 0, 4 },
    [NUDGE_SCALE_DZ] = { ED_NUDGE_TEXT(SCALE_DZ), NULL, 0, NUDGE_SCALE, -1, 0, 4 },
};

/* The texts as shown: the heading, each row and its key's name (empty for a nudge without a key). */
static struct {
    char title[ED_MAX_STRING], text[ED_NUDGES][ED_MAX_STRING], keys[ED_NUDGES][ED_MAX_STRING];
} ed_nudge;

void Ed_LoadNudge(stbIniCache_t const *strings) {
    memset(&ed_nudge, 0, sizeof(ed_nudge));
    Ed_Resolve(strings, "WESTRING_MENU_NUDGE", ed_nudge.title);
    FOR_LOOP(i, ED_NUDGES) {
        Ed_Resolve(strings, ed_nudges[i].text, ed_nudge.text[i]);
        if (ed_nudges[i].name) Ed_Resolve(strings, ed_nudges[i].name, ed_nudge.keys[i]);
    }
}

bool Ed_NudgeCan(void) {
    return ed.doc.open && ed.sel.index >= 0 && (ed.sel.layer == LAYER_DOODADS || ed.sel.layer == LAYER_UNITS);
}

/* The pathing texture that puts the selected object on World Editor's grid: a doodad's or destructable's, a
 * building's, a start location's; NULL for an object that stands on none. */
static w3Footprint_t const *Ed_NudgeFoot(uint32_t id) {
    w3UnitSite_t site = { 0 };
    if (ed.sel.layer == LAYER_DOODADS) return W3_PathTexture(Ed_PathTables(), id);
    return W3_UnitSiteOf(&edu.tables, id, &site) ? site.foot : NULL;
}

/* A turn or a scale: a copy of the record changed and put in its place as one edit (Ed_Modify, which rebuilds the
 * pathing under a doodad as it was and as it is). Both records begin alike up to their scale. A turned object with a
 * pathing texture goes back on its grid, as the texture turns with it by quarters. */
static bool Ed_NudgeModify(edNudgeDef_t const *g, w3Footprint_t const *foot) {
    edLayer_t const layer = ed.sel.layer;
    uint32_t const index = (uint32_t)ed.sel.index;
    union { dooDoodad_t doodad; dooUnit_t unit; } rec;
    void const *old = Ed_List(layer)->recs + index * ed_places[layer].size;
    FOR_LOOP(a, g->kind == NUDGE_SCALE ? 3 : 0) {
        float const s = ((dooDoodad_t const *)old)->scale[a] + g->x * ED_NUDGE_SCALE;
        if ((g->axes & (1u << a)) && s < ED_NUDGE_SMALL - W3_PLACE_EPSILON) return false;
    }
    if (!W3_CopyRecord(ed_places[layer].kind, ed.doc.place[layer], old, &rec))
        return Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "the record does not copy"), false;
    dooDoodad_t *d = &rec.doodad;
    if (g->kind == NUDGE_ROTATE) {
        float const full = 2 * (float)M_PI, a = d->angle + g->x * (float)DEG2RAD(ED_NUDGE_TURN);
        d->angle = a - full * floorf(a / full);
        if (foot) W3_PutOnGrid(ed.doc.w3e, foot, d->angle, d->pos);
    }
    FOR_LOOP(a, g->kind == NUDGE_SCALE ? 3 : 0) if (g->axes & (1u << a)) d->scale[a] += g->x * ED_NUDGE_SCALE;
    Ed_Modify(layer, index, &rec);
    return true;
}

bool Ed_Nudge(edNudge_t nudge) {
    edNudgeDef_t const *g = &ed_nudges[nudge];
    if (!Ed_NudgeCan()) return false;
    float const *pos = Ed_Pos(ed.sel.layer, (uint32_t)ed.sel.index);
    uint8_t const *rec = Ed_List(ed.sel.layer)->recs + (uint32_t)ed.sel.index * ed_places[ed.sel.layer].size;
    w3Footprint_t const *foot = Ed_NudgeFoot(*(uint32_t const *)rec); /* both records begin with the id */
    if (g->kind != NUDGE_MOVE) return Ed_NudgeModify(g, foot);
    float const step = foot ? W3_PLACE_GRID : ED_NUDGE_MOVE, to[2] = { pos[0] + g->x * step, pos[1] + g->y * step };
    float map[4];
    Ed_MapRect(map);
    if (to[0] < map[0] || to[1] < map[1] || to[0] > map[2] || to[1] > map[3]) return false; /* stays on the map */
    Ed_Move(ed.sel.layer, (uint32_t)ed.sel.index, pos, to);
    return true;
}

void Ed_NudgeMenu(void) {
    bool const can = Ed_NudgeCan();
    Ed_MenuRow(ed_nudge.title, "", false);
    FOR_LOOP(i, ED_NUDGES) if (Ed_MenuRow(ed_nudge.text[i], ed_nudge.keys[i], can)) Ed_Nudge((edNudge_t)i);
}

/* The number pad's keys, without Ctrl, Shift or Alt; not while the script window takes the typing. */
bool Ed_NudgeShortcut(SDL_Event const *e) {
    if ((e->key.keysym.mod & (KMOD_CTRL | KMOD_SHIFT | KMOD_ALT)) || Ed_ScriptTyping()) return false;
    FOR_LOOP(i, ED_NUDGES) if (ed_nudges[i].key && ed_nudges[i].key == e->key.keysym.sym) {
        Ed_Nudge((edNudge_t)i);
        return true;
    }
    return false;
}

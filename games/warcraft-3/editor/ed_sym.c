/*
 * ed_sym.c - the Symmetry tool (docs/editor/symmetry.md): a melee map's fairness is its symmetry, and World Editor
 * 1.29.2 only mirrors a pasted selection. A mode is chosen (the Advanced menu, the Command Palette, ed_symmetry), the
 * part of the map a click would copy is tinted under the pointer, and the click copies that half or quarter over the
 * rest, mirrored or turned about the centre of war3map.w3e's vertices or a vertex picked with the eyedropper
 * (ed_symcentre.c): the vertices as they are (heights, tiles,
 * cliffs, water, flags), the doodads and units, each copy facing the mirrored or turned way but a building, item or
 * start location, which keeps BuildingAngle's facing (Ed_SymKeepsFacing), and the regions and cameras, each copy
 * named "<name> N" (Ed_SymMark). What stood in the rest is removed, but a region or camera the triggers name, which
 * stays and is counted on the status bar. A copy of a player's unit is owned by the player whose start location the
 * copy of the first player's start location lands nearest, else by the first player of war3map.w3i (then of the 24)
 * that has none. Everything is one edit (ed_batch.c), named World Editor's WESTRING_UNDO_TERRAIN_FLIP or _ROTATE.
 *
 * A vertex is a point (dx, dy) from the centre in half vertices, so the centre column of an odd side is 0 and every
 * transform maps vertices onto vertices. The part copied is the one holding the clicked point; each mode's test
 * (Ed_SymIn) keeps it apart from its copies, so no copy writes over the part or over another copy. About a picked
 * centre a copy can run past the map's edge: what lands off it is left out, and what stands where no copy lands
 * (Ed_SymCovered) stays.
 */
#include "ed_sym.h"
#include "ed_ai.h"
#include "ed_batch.h"
#include "ed_clip.h"
#include "ed_doodad.h"
#include "ed_group.h"
#include "ed_region.h"
#include "ed_trigrefs.h"
#include "ed_unit.h"
#include "editor/edp_cmd.h"
#include "editor/edp_ui.h"
#include "games/warcraft-3/common/w3_jassgen_local.h" /* W3_VarName: a region's gg_rct_ global as the script names it */
#include "games/warcraft-3/common/w3_models.h"
#include "games/warcraft-3/common/w3_placing.h"
#include <math.h>
#include <stdlib.h>

#define ED_SYM_MAX 3       // copies a mode makes of the part: the four quarters' other three
#define ED_SYM_SLOTS 24    // player numbers a copy's owner can take: 1.29.2's 24 players, the neutrals after them
#define ED_SYM_STARTS 64   // start locations outside the part one symmetry pairs up; more than 24 players have
#define ED_SYM_SAME 1.0f   // world units; a copy this near the original (on the axis) or an earlier copy is not made
#define ED_SYM_TINT 64     // alpha of 255; the part a click copies, in the palettes' chosen colour, see-through
#define ED_SYM_LAYERS 4    // the layers copied (ed_sym_layers): doodads, units, regions and cameras
#define ED_SYM_VAR 128     // bytes; a region's or camera's generated global, gg_rct_ or gg_cam_ and its name
#define ED_SYM_NAME 192    // bytes; a copy's name: the original's and " N"
#define ED_SYM_NEAR 1.0f   // world units before the camera (clip space w) where the tinted part is cut: what lies behind
                           // has no place on the screen
#define ED_SYM_GUARD 2.0f  // the tint is cut this many half windows from the centre: past the window, and well inside
                           // the shorts Nuklear keeps a polygon's points in
#define ED_SYM_CLIP 9      // points a cut quad can have: four and one more for each of the five cuts
#define ED_SYM_AXIS 160    // alpha of 255; an axis line through the centre, more solid than the part's tint
#define ED_SYM_LINE 16.0f  // world units; an axis line's width, an eighth of a cell: thin, still seen from far
#define ED_SYM_EDGE 0.5f   // world units; how far past the map's last vertex a copy still counts as on the map

/* The cuts of the tinted part in clip space, a x + b y + c w + d >= 0 kept: the near one, then the guard band's four. */
static float const ed_sym_cuts[5][4] = {
    { 0, 0, 1, -ED_SYM_NEAR },
    { 1, 0, ED_SYM_GUARD, 0 },
    { -1, 0, ED_SYM_GUARD, 0 },
    { 0, 1, ED_SYM_GUARD, 0 },
    { 0, -1, ED_SYM_GUARD, 0 },
};

/* The layers a symmetry copies, in the order their edits run. */
static edLayer_t const ed_sym_layers[ED_SYM_LAYERS] = { LAYER_DOODADS, LAYER_UNITS, LAYER_REGIONS, LAYER_CAMERAS };

/* A mode: World Editor's undo name for it, ed_symmetry's word, what the menu says after the undo name, its copies'
 * transforms of (dx, dy) as (m0 dx + m1 dy, m2 dx + m3 dy), and whether it needs a square map. */
static struct {
    edString_t undo;
    cstring_t word, what;
    uint32_t count;
    int8_t m[ED_SYM_MAX][4];
    bool square;
} const ed_sym_modes[SYM_COUNT] = {
    [SYM_MIRROR_X] = { S_UNDO_TERRAIN_FLIP, "mirror_x", "left | right", 1, { { -1, 0, 0, 1 } } },
    [SYM_MIRROR_Y] = { S_UNDO_TERRAIN_FLIP, "mirror_y", "top | bottom", 1, { { 1, 0, 0, -1 } } },
    [SYM_MIRROR_4] = { S_UNDO_TERRAIN_FLIP, "mirror_4", "4 quarters", 3,
                       { { -1, 0, 0, 1 }, { 1, 0, 0, -1 }, { -1, 0, 0, -1 } } },
    [SYM_POINT] = { S_UNDO_TERRAIN_ROTATE, "point", "180", 1, { { -1, 0, 0, -1 } } },
    [SYM_ROTATE_4] = { S_UNDO_TERRAIN_ROTATE, "rotate_4", "90, 4 quarters", 3,
                       { { 0, -1, 1, 0 }, { -1, 0, 0, -1 }, { 0, 1, -1, 0 } }, true },
};

/* A symmetry under way: its mode, the centre in world units and in half vertices from the first vertex, and which way
 * the copied part lies from it (+1: the side below the centre, -1: above), along x and y. */
typedef struct {
    edSymMode_t mode;
    float c[2];
    float s[2];
    int32_t h[2];
} edSymPart_t;

/* The armed mode, the menu's and the palette's labels, and what the last symmetry removed, placed and kept outside
 * the part (regions and cameras the triggers name). */
static struct {
    edSymMode_t armed;
    uint32_t removed, placed, kept;
    char labels[SYM_COUNT][EDP_CMD_TEXT_MAX]; /* the palette's label size, which the menu shows too */
} edsym;

/* Whether a point (dx, dy) from the centre, in any unit, is in the part copied. A mirror's part takes its axis, whose
 * copies are the points themselves; a turn's leaves out the centre and, for the half turn, the half axis it maps on. */
static bool Ed_SymIn(edSymPart_t const *p, float dx, float dy) {
    float const u = p->s[0] * dx, v = p->s[1] * dy;
    switch (p->mode) {
    case SYM_MIRROR_X: return u <= 0;
    case SYM_MIRROR_Y: return v <= 0;
    case SYM_MIRROR_4: return u <= 0 && v <= 0;
    case SYM_POINT: return u < 0 || (u == 0 && v < 0);
    default: return u < 0 && v <= 0;
    }
}

/* The part holding world point x, y, about the centre (Ed_SymCentreHalf: the picked vertex or the map's middle). */
static edSymPart_t Ed_SymPartAt(edSymMode_t mode, float x, float y) {
    w3eFile_t const *w3e = ed.doc.w3e;
    edSymPart_t p = { mode };
    Ed_SymCentreHalf(p.h);
    FOR_LOOP(i, 2) p.c[i] = w3e->center[i] + (float)p.h[i] * TILE_SIZE / 2;
    p.s[0] = x > p.c[0] ? -1 : 1, p.s[1] = y > p.c[1] ? -1 : 1;
    return p;
}

/* Whether a world point lies on the map: within war3map.w3e's vertices. */
static bool Ed_SymOnMap(float const pos[2]) {
    w3eFile_t const *w3e = ed.doc.w3e;
    float const hi[2] = { w3e->center[0] + (w3e->width - 1) * TILE_SIZE, w3e->center[1] + (w3e->height - 1) * TILE_SIZE };
    FOR_LOOP(i, 2) if (pos[i] < w3e->center[i] - ED_SYM_EDGE || pos[i] > hi[i] + ED_SYM_EDGE) return false;
    return true;
}

/* Copy k of a world point, and of a facing in radians, within [0, 2 pi). */
static void Ed_SymPoint(edSymPart_t const *p, uint32_t k, float const in[2], float out[2]) {
    int8_t const *m = ed_sym_modes[p->mode].m[k];
    float const dx = in[0] - p->c[0], dy = in[1] - p->c[1];
    out[0] = p->c[0] + m[0] * dx + m[1] * dy, out[1] = p->c[1] + m[2] * dx + m[3] * dy;
}
static float Ed_SymFacing(edSymPart_t const *p, uint32_t k, float a) {
    int8_t const *m = ed_sym_modes[p->mode].m[k];
    float const t = atan2f(m[2] * cosf(a) + m[3] * sinf(a), m[0] * cosf(a) + m[1] * sinf(a));
    return t < 0 ? t + 2 * (float)M_PI : t;
}

/* Whether a copy lands on a point outside the part: one of the part's points on the map that a copy takes there (the
 * inverse of a mode's transform is its transpose). About the map's centre every point is; about a picked one the
 * far side can reach past the part's mirror image. */
static bool Ed_SymCovered(edSymPart_t const *p, float const pos[2]) {
    float const dx = pos[0] - p->c[0], dy = pos[1] - p->c[1];
    FOR_LOOP(k, ed_sym_modes[p->mode].count) {
        int8_t const *m = ed_sym_modes[p->mode].m[k];
        float const from[2] = { p->c[0] + m[0] * dx + m[2] * dy, p->c[1] + m[1] * dx + m[3] * dy };
        if (Ed_SymOnMap(from) && Ed_SymIn(p, from[0] - p->c[0], from[1] - p->c[1])) return true;
    }
    return false;
}

/* Whether an object stays: in the part, on a turn's centre, which every copy maps onto itself, or where no copy
 * lands. */
static bool Ed_SymKeeps(edSymPart_t const *p, float const pos[2]) {
    float const dx = pos[0] - p->c[0], dy = pos[1] - p->c[1];
    return Ed_SymIn(p, dx, dy) || hypotf(dx, dy) < ED_SYM_SAME || !Ed_SymCovered(p, pos);
}

/* Whether copy k of a point stands where the point or an earlier copy stands: a mirror's axis, a turn's centre. */
static bool Ed_SymRepeats(edSymPart_t const *p, uint32_t k, float const pos[2]) {
    float to[2], at[2];
    Ed_SymPoint(p, k, pos, to);
    if (hypotf(to[0] - pos[0], to[1] - pos[1]) < ED_SYM_SAME) return true;
    FOR_LOOP(j, k) {
        Ed_SymPoint(p, j, pos, at);
        if (hypotf(to[0] - at[0], to[1] - at[1]) < ED_SYM_SAME) return true;
    }
    return false;
}

/* The vertices of the part copied onto each copy's that is on the map, as one terrain edit (ed_terrain.c's, with its
 * lifts and pathing). The vertices are read from the copy taken before, so no write is read again. */
static void Ed_SymTerrain(edSymPart_t const *p) {
    int32_t const w = (int32_t)ed.doc.w3e->width, h = (int32_t)ed.doc.w3e->height;
    uint8_t *before = malloc(Ed_VertBytes());
    if (!before) return (void)Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for the symmetry's terrain");
    memcpy(before, Ed_Verts(), Ed_VertBytes());
    FOR_LOOP(y, h) FOR_LOOP(x, w) {
        int32_t const dx = 2 * x - p->h[0], dy = 2 * y - p->h[1];
        if (!Ed_SymIn(p, (float)dx, (float)dy)) continue;
        FOR_LOOP(k, ed_sym_modes[p->mode].count) {
            int8_t const *m = ed_sym_modes[p->mode].m[k];
            int32_t const tx = (m[0] * dx + m[1] * dy + p->h[0]) / 2, ty = (m[2] * dx + m[3] * dy + p->h[1]) / 2;
            if (tx < 0 || tx >= w || ty < 0 || ty >= h) continue; /* off the map: a picked centre's far side */
            memcpy(Ed_Vert(Ed_Verts(), (uint32_t)tx, (uint32_t)ty), Ed_Vert(before, (uint32_t)x, (uint32_t)y), Ed_VertSize());
        }
    }
    Ed_TerrainPush(&(edCmd_t){ .kind = CMD_TERRAIN }, before);
    Ed_Redraw();
}

/* A player for a copy that lands on no start location: the first of war3map.w3i's players, then of the 24, that has
 * no start location left and owns no other copy's; -1 when all of them have. */
static int32_t Ed_SymFree(bool used[ED_SYM_SLOTS]) {
    for (uint32_t i = 0; ed.doc.w3i && i < ARRAY_COUNT(ed.doc.w3i->playerList); i++) {
        uint32_t const n = ed.doc.w3i->playerList[i].number;
        if (n < ED_SYM_SLOTS && !used[n]) return used[n] = true, (int32_t)n;
    }
    FOR_LOOP(n, ED_SYM_SLOTS) if (!used[n]) return used[n] = true, (int32_t)n;
    return -1;
}

/* Each copy's owner for each player of the part with a start location there: the player of the start location
 * removed nearest where the copy of the first one lands, each taken once; then a free player (Ed_SymFree). -1 for
 * the others: their copies keep their owner. */
static void Ed_SymOwners(edSymPart_t const *p, int32_t owners[ED_SYM_MAX][ED_SYM_SLOTS]) {
    edList_t const *list = Ed_List(LAYER_UNITS);
    dooUnit_t const *u = (dooUnit_t const *)list->recs;
    uint32_t const count = ed_sym_modes[p->mode].count;
    uint32_t away[ED_SYM_STARTS], n = 0;
    bool used[ED_SYM_SLOTS] = { false }, taken[ED_SYM_STARTS] = { false };
    FOR_LOOP(k, ED_SYM_MAX) FOR_LOOP(i, ED_SYM_SLOTS) owners[k][i] = -1;
    FOR_LOOP(i, ARRAY_COUNT(list->recs)) {
        if (u[i].id != (uint32_t)W3_START_LOCATION || u[i].player >= ED_SYM_SLOTS) continue;
        if (Ed_SymKeeps(p, u[i].pos)) used[u[i].player] = true;
        else if (n < ED_SYM_STARTS) away[n++] = i;
        else fprintf(stderr, "editor: symmetry pairs up %d start locations; player %u's is left unpaired\n", ED_SYM_STARTS, u[i].player);
    }
    for (int pass = 0; pass < 2; pass++) FOR_LOOP(k, count) FOR_LOOP(i, ARRAY_COUNT(list->recs)) {
        float to[2], near = 0;
        int32_t best = -1;
        if (u[i].id != (uint32_t)W3_START_LOCATION || u[i].player >= ED_SYM_SLOTS || owners[k][u[i].player] >= 0) continue;
        if (!Ed_SymIn(p, u[i].pos[0] - p->c[0], u[i].pos[1] - p->c[1]) || Ed_SymRepeats(p, k, u[i].pos)) continue;
        if (pass) {
            owners[k][u[i].player] = Ed_SymFree(used);
            continue;
        }
        Ed_SymPoint(p, k, u[i].pos, to);
        FOR_LOOP(j, n) {
            float const d = hypotf(u[away[j]].pos[0] - to[0], u[away[j]].pos[1] - to[1]);
            if (!taken[j] && (best < 0 || d < near))
                best = (int32_t)j, near = d;
        }
        if (best < 0 || used[u[away[best]].player]) continue;
        taken[best] = true, used[u[away[best]].player] = true;
        owners[k][u[i].player] = (int32_t)u[away[best]].player;
    }
}

/* Whether a unit record's copies keep its facing: a building, item or start location, as the Unit palette knows the
 * id (a custom object by its base), faces BuildingAngle in World Editor and the game draws a building at it, so a
 * mirrored or turned facing (270 made 90) gave a copy a facing no placement has. An id the palette lacks turns. */
static bool Ed_SymKeepsFacing(uint32_t id) {
    FOR_EACH_ARRAY(edUnitObj_t, o, edu.objects) if (o->b.value == id) return W3_FixedFacing(o->kind);
    return false;
}

/* Copy k of record i of a layer as a placement at index of its list, numbered number: where and how it faces, and a
 * unit's owner. False, logged, for a start location whose player found no other to become, which would be a second
 * start of its player. */
static bool Ed_SymCopy(edSymPart_t const *p, uint32_t k, edLayer_t l, uint32_t i, int32_t const *owners, edCmd_t *c) {
    void const *src = Ed_List(l)->recs + i * ed_places[l].size;
    dooUnit_t const *su = l == LAYER_UNITS ? src : NULL;
    float const *pos = Ed_Pos(l, i);
    float *at = (float *)((uint8_t *)&c->rec + ed_places[l].pos);
    if (su && su->id == (uint32_t)W3_START_LOCATION && su->player < ED_SYM_SLOTS && owners[su->player] < 0)
        return fprintf(stderr, "editor: symmetry leaves out a copy of player %u's start location: no player is free\n", su->player), false;
    if (!W3_CopyRecord(ed_places[l].kind, ed.doc.place[l], src, &c->rec)) return false;
    Ed_SymPoint(p, k, pos, at);
    at[2] = W3_GroundZ(ed.doc.w3e, NULL, at) + pos[2] - W3_GroundZ(ed.doc.w3e, NULL, pos);
    if (l == LAYER_DOODADS) return c->rec.doodad.angle = Ed_SymFacing(p, k, c->rec.doodad.angle), true;
    dooUnit_t *u = &c->rec.unit;
    int32_t const to = u->player < ED_SYM_SLOTS ? owners[u->player] : -1;
    if (to >= 0 && u->color == u->player) u->color = (uint32_t)to; /* a unit in its player's colour takes the new one */
    if (to >= 0) u->player = (uint32_t)to;
    if (!Ed_SymKeepsFacing(u->id)) u->angle = Ed_SymFacing(p, k, u->angle);
    return true;
}

/* A record's creation number: a doodad's or unit's editor id, a region's index; NULL for a camera, which has none. */
static uint32_t *Ed_SymNumber(edLayer_t l, void *rec) {
    switch (l) {
    case LAYER_DOODADS: return &((dooDoodad_t *)rec)->editorId;
    case LAYER_UNITS: return &((dooUnit_t *)rec)->editorId;
    case LAYER_REGIONS: return &((w3rRegion_t *)rec)->index;
    default: return NULL;
    }
}

static uint32_t Ed_SymCount(edLayer_t l) { return Ed_List(l) ? ARRAY_COUNT(Ed_List(l)->recs) : 0; }
static void *Ed_SymRec(edLayer_t l, uint32_t i) { return Ed_List(l)->recs + i * ed_places[l].size; }
static char **Ed_SymName(edLayer_t l, void *rec) {
    return l == LAYER_REGIONS ? &((w3rRegion_t *)rec)->name : &((w3cCamera_t *)rec)->name;
}

/* Where a record stands for the symmetry: a region at its centre, the others at their place (a camera's target). */
static void Ed_SymAt(edLayer_t l, uint32_t i, float at[2]) {
    float const *r = Ed_Pos(l, i);
    at[0] = l == LAYER_REGIONS ? (r[0] + r[2]) / 2 : r[0], at[1] = l == LAYER_REGIONS ? (r[1] + r[3]) / 2 : r[1];
}

/* Whether the triggers name region or camera i as its generated global (gg_rct_, gg_cam_): one outside the part then
 * stays, as removing it would leave the script naming a region the map no longer has. */
static bool Ed_SymUsed(edLayer_t l, uint32_t i) {
    char var[ED_SYM_VAR];
    if (l != LAYER_REGIONS && l != LAYER_CAMERAS) return false;
    W3_VarName(l == LAYER_REGIONS ? "gg_rct_" : "gg_cam_", *Ed_SymName(l, Ed_SymRec(l, i)), var, sizeof(var));
    return Ed_TrigRefsCollect(var, NULL, 0) > 0;
}

/* Whether a region's (camera's) name is another's: one of the layer's that the n edits before do not remove, or of a
 * copy they place. A removed one's name is free, so a symmetry made again names its copies as the last one did. */
static bool Ed_SymTaken(edLayer_t l, cstring_t name, edCmd_t *cmds, uint32_t n) {
    FOR_LOOP(i, Ed_SymCount(l)) {
        char const *s = *Ed_SymName(l, Ed_SymRec(l, i));
        bool gone = false;
        FOR_LOOP(j, n) gone = gone || (cmds[j].kind == CMD_DELETE && cmds[j].layer == l && cmds[j].index == i);
        if (s && !gone && !strcmp(s, name)) return true;
    }
    FOR_LOOP(j, n) if (cmds[j].kind == CMD_PLACE && cmds[j].layer == l && !strcmp(*Ed_SymName(l, &cmds[j].rec), name)) return true;
    return false;
}

/* Copy k of region or camera i into c, the n edits before it in cmds: a region's corners mirrored or turned (a quarter
 * turn swaps its width and height), a camera's target and rotation; named "<name> 2", or the first number on no
 * other region (camera) or copy, as the generated global must be unique. False, logged, when memory runs out. */
static bool Ed_SymMark(edSymPart_t const *p, uint32_t k, uint32_t i, edCmd_t *cmds, uint32_t n) {
    edCmd_t *c = &cmds[n];
    edLayer_t const l = c->layer;
    char name[ED_SYM_NAME], **to = Ed_SymName(l, &c->rec);
    void const *src = Ed_SymRec(l, i);
    bool const ok = l == LAYER_REGIONS ? W3_CopyRegion(src, &c->rec.region) : W3_CopyCamera(src, &c->rec.camera);
    if (!ok) return Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for a symmetry's copy of %s", *Ed_SymName(l, (void *)src)), false;
    if (l == LAYER_REGIONS) {
        float *r = c->rec.region.rect, a[2], b[2];
        Ed_SymPoint(p, k, r, a), Ed_SymPoint(p, k, r + 2, b);
        w3eFile_t const *w3e = ed.doc.w3e; /* about a picked centre a copy can run past the edge: cut there */
        float const hi[2] = { w3e->center[0] + (w3e->width - 1) * TILE_SIZE, w3e->center[1] + (w3e->height - 1) * TILE_SIZE };
        r[0] = MAX(MIN(a[0], b[0]), w3e->center[0]), r[1] = MAX(MIN(a[1], b[1]), w3e->center[1]);
        r[2] = MIN(MAX(a[0], b[0]), hi[0]), r[3] = MIN(MAX(a[1], b[1]), hi[1]);
    } else {
        w3cCamera_t *cam = &c->rec.camera;
        Ed_SymPoint(p, k, cam->target, cam->target);
        cam->rotation = Ed_SymFacing(p, k, cam->rotation * (float)M_PI / 180) * 180 / (float)M_PI;
    }
    for (uint32_t s = 2; snprintf(name, sizeof(name), "%s %u", *to ? *to : "", s), Ed_SymTaken(l, name, cmds, n); s++)
        ;
    free(*to);
    if ((*to = W3_StrDup(name))) return true;
    W3_ReleaseRecord(ed_places[l].kind, &c->rec);
    return Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for a symmetry copy's name"), false;
}

/* The doodads, units, regions and cameras: those outside the part removed (from the highest index of a layer down, so
 * no removal moves a record a later one names), but a region or camera the triggers name; then each copy of those in
 * it placed at the ends of the lists with the next creation numbers, as one group. Counts what it removed, placed and
 * kept. */
static void Ed_SymObjects(edSymPart_t const *p, uint32_t *removed, uint32_t *placed, uint32_t *kept) {
    int32_t owners[ED_SYM_MAX][ED_SYM_SLOTS];
    uint32_t total = 0, n = 0, next[LAYER_COUNT] = { 0 }, tail[LAYER_COUNT] = { 0 };
    float at[2];
    FOR_LOOP(j, ED_SYM_LAYERS) total += Ed_SymCount(ed_sym_layers[j]);
    edCmd_t *cmds = total ? calloc(total * (1 + ED_SYM_MAX), sizeof(*cmds)) : NULL;
    if (!total || !cmds) {
        if (total) Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for the symmetry of %u objects", total);
        return;
    }
    Ed_SymOwners(p, owners);
    FOR_LOOP(j, ED_SYM_LAYERS) {
        edLayer_t const l = ed_sym_layers[j];
        uint32_t const count = Ed_SymCount(l);
        tail[l] = count;
        FOR_LOOP(i, count) {
            uint32_t const *num = Ed_SymNumber(l, Ed_SymRec(l, i));
            if (num) next[l] = MAX(next[l], *num + 1);
        }
        for (uint32_t i = count; i-- > 0;) {
            Ed_SymAt(l, i, at);
            if (Ed_SymKeeps(p, at)) continue;
            if (Ed_SymUsed(l, i)) {
                (*kept)++;
                continue;
            }
            cmds[n++] = (edCmd_t){ .kind = CMD_DELETE, .layer = l, .index = i }, tail[l]--;
        }
    }
    *removed = n;
    FOR_LOOP(j, ED_SYM_LAYERS) FOR_LOOP(i, Ed_SymCount(ed_sym_layers[j])) {
        edLayer_t const l = ed_sym_layers[j];
        Ed_SymAt(l, i, at);
        if (!Ed_SymIn(p, at[0] - p->c[0], at[1] - p->c[1])) continue;
        FOR_LOOP(k, ed_sym_modes[p->mode].count) {
            edCmd_t *c = &cmds[n];
            float to[2];
            Ed_SymPoint(p, k, at, to);
            if (Ed_SymRepeats(p, k, at) || !Ed_SymOnMap(to)) continue;
            *c = (edCmd_t){ .kind = CMD_PLACE, .layer = l, .index = tail[l] };
            if (!(l >= LAYER_REGIONS ? Ed_SymMark(p, k, i, cmds, n) : Ed_SymCopy(p, k, l, i, owners[k], c))) continue;
            uint32_t *num = Ed_SymNumber(l, &c->rec);
            if (num) *num = next[l]++;
            tail[l]++, n++;
        }
    }
    *placed = n - *removed;
    if (n) Ed_GroupRun(cmds, n, S_COUNT);
    free(cmds);
}

bool Ed_SymCan(edSymMode_t mode) {
    if (mode <= SYM_NONE || mode >= SYM_COUNT || !ed.doc.open || !ed.doc.w3e || Ed_ScriptShown()) return false;
    return !ed_sym_modes[mode].square || ed.doc.w3e->width == ed.doc.w3e->height;
}

bool Ed_SymApply(edSymMode_t mode, float x, float y) {
    edsym.removed = edsym.placed = edsym.kept = 0;
    if (!Ed_SymCan(mode)) return false;
    edSymPart_t const p = Ed_SymPartAt(mode, x, y);
    Ed_EndDrag();
    Ed_BatchBegin();
    Ed_BatchName(ed_sym_modes[mode].undo);
    Ed_SymTerrain(&p);
    Ed_SymObjects(&p, &edsym.removed, &edsym.placed, &edsym.kept);
    Ed_BatchClose();
    fprintf(stderr, "editor: %s %s from %.0f %.0f: %u objects removed, %u copies placed, %u kept for the triggers\n",
            Ed_Text(ed_sym_modes[mode].undo), ed_sym_modes[mode].what, x, y, edsym.removed, edsym.placed, edsym.kept);
    if (edsym.kept) /* what stays outside the part is said, not left to be found: the tool otherwise clears it */
        snprintf(ed.status, sizeof(ed.status), "Symmetry kept %u regions and cameras outside the part: the triggers use them", edsym.kept);
    return true;
}

bool Ed_SymOthers(void) { return ed.brush.tool >= 0 || edd.object >= 0 || edu.object >= 0 || edr.add || Ed_ClipPasting(); }

void Ed_SymTakePointer(void) {
    Ed_EndDrag(), Ed_ClipCancel();
    ed.brush.tool = -1, edd.object = edu.object = -1, edr.add = false;
}

/* Armed while no other tool took the pointer since. */
bool Ed_SymArmed(void) {
    if (!ed.doc.open || Ed_SymOthers()) edsym.armed = SYM_NONE;
    return edsym.armed != SYM_NONE && Ed_SymCan(edsym.armed);
}

/* The pointer picks the part to copy, with no other tool in its way (the eyedropper put away). */
void Ed_SymArm(edSymMode_t mode) {
    if (!Ed_SymCan(mode)) return;
    Ed_SymTakePointer(), Ed_SymCentreCancel();
    edsym.armed = mode;
    Edp_Toast(EDP_TOAST_INFO, "Click the part of the map to copy; Esc cancels");
}

bool Ed_SymPress(SDL_Event const *e) {
    vec3_t hit;
    if (Ed_SymCentrePress(e)) return true; /* the eyedropper first: it keeps the armed mode for the press after */
    if (e->button.button != SDL_BUTTON_LEFT || !Ed_SymArmed()) return false;
    edSymMode_t const mode = edsym.armed;
    if (!Ed_Trace(e->button.x, e->button.y, &hit)) return true;
    edsym.armed = SYM_NONE;
    Ed_SymApply(mode, hit.x, hit.y);
    return true;
}

bool Ed_SymKey(SDL_Event const *e) {
    if (e->key.keysym.sym == SDLK_ESCAPE) edsym.armed = SYM_NONE, Ed_SymCentreCancel();
    return false;
}

/* A rectangle on the ground (left, bottom, right, top) as one tinted polygon, cut in clip space where it passes behind
 * the camera and past the guard band: half a map has a corner behind the camera at almost any view, which
 * Ed_GroundQuad does not draw, and quads side by side show their anti-aliased seams. */
static void Ed_SymFill(struct nk_command_buffer *out, float const rect[4], struct nk_color color) {
    static int const corner[4][2] = { { 0, 1 }, { 2, 1 }, { 2, 3 }, { 0, 3 } };
    mat4_t const *m = &ed.view.viewProjectionMatrix;
    float poly[2][ED_SYM_CLIP][3], pts[2 * ED_SYM_CLIP]; /* x, y and w in clip space, cut back and forth */
    uint32_t n = 4;
    FOR_LOOP(i, 4) {
        float const x = rect[corner[i][0]], y = rect[corner[i][1]], z = ed.re->GetHeightAtPoint(x, y);
        poly[0][i][0] = m->v[0] * x + m->v[4] * y + m->v[8] * z + m->v[12];
        poly[0][i][1] = m->v[1] * x + m->v[5] * y + m->v[9] * z + m->v[13];
        poly[0][i][2] = m->v[3] * x + m->v[7] * y + m->v[11] * z + m->v[15];
    }
    FOR_LOOP(c, 5) {
        float const *k = ed_sym_cuts[c];
        float (*in)[3] = poly[c & 1], (*to)[3] = poly[!(c & 1)];
        uint32_t kept = 0;
        FOR_LOOP(i, n) {
            float const *a = in[i], *b = in[(i + 1) % n];
            float const da = k[0] * a[0] + k[1] * a[1] + k[2] * a[2] + k[3], db = k[0] * b[0] + k[1] * b[1] + k[2] * b[2] + k[3];
            if (da >= 0) memcpy(to[kept++], a, sizeof(*to));
            if ((da >= 0) == (db >= 0)) continue;
            FOR_LOOP(j, 3) to[kept][j] = a[j] + (b[j] - a[j]) * da / (da - db);
            kept++;
        }
        n = kept;
    }
    FOR_LOOP(i, n) {
        float const *v = poly[1][i]; /* five cuts: the last one wrote poly[1] */
        pts[i * 2] = (v[0] / v[2] + 1) * 0.5f * ed.window.width, pts[i * 2 + 1] = (1 - v[1] / v[2]) * 0.5f * ed.window.height;
    }
    if (n >= 3) nk_fill_polygon(out, pts, (int)n, color);
}

/* The axes through centre c, across the map: the vertical one but for Mirror top | bottom, the horizontal one but for
 * Mirror left | right; both cross at a turn's point (and while picking with no mode armed). */
static void Ed_SymAxes(struct nk_command_buffer *out, edSymMode_t mode, float const c[2], float const lo[2], float const hi[2]) {
    struct nk_color const color = nk_rgba(ed.picked.r, ed.picked.g, ed.picked.b, ED_SYM_AXIS);
    float const w = ED_SYM_LINE / 2;
    if (mode != SYM_MIRROR_Y) Ed_SymFill(out, (float[]){ c[0] - w, lo[1], c[0] + w, hi[1] }, color);
    if (mode != SYM_MIRROR_X) Ed_SymFill(out, (float[]){ lo[0], c[1] - w, hi[0], c[1] + w }, color);
}

/* The part a click would copy, tinted on the ground (the half or the quarter the pointer is over), and the axes it is
 * copied about; while picking the centre, the axes through the vertex under the pointer, where a press puts them. */
void Ed_DrawSymmetry(struct nk_command_buffer *out) {
    vec3_t hit;
    int32_t vert[2];
    bool const picking = Ed_SymPicking();
    if ((!picking && !Ed_SymArmed()) || !ed.over_map || ed.drag != DRAG_NONE || !Ed_Trace(ed.pointer.x, ed.pointer.y, &hit))
        return;
    w3eFile_t const *w3e = ed.doc.w3e;
    float const lo[2] = { w3e->center[0], w3e->center[1] };
    float const hi[2] = { lo[0] + (w3e->width - 1) * TILE_SIZE, lo[1] + (w3e->height - 1) * TILE_SIZE };
    if (picking) {
        if (Ed_SymSnap(hit.x, hit.y, vert))
            Ed_SymAxes(out, edsym.armed, (float[]){ lo[0] + vert[0] * TILE_SIZE, lo[1] + vert[1] * TILE_SIZE }, lo, hi);
        return;
    }
    edSymPart_t const p = Ed_SymPartAt(edsym.armed, hit.x, hit.y);
    bool const xs = p.mode != SYM_MIRROR_Y, ys = p.mode != SYM_MIRROR_X && p.mode != SYM_POINT;
    float const rect[4] = { xs && p.s[0] < 0 ? p.c[0] : lo[0], ys && p.s[1] < 0 ? p.c[1] : lo[1],
                            xs && p.s[0] > 0 ? p.c[0] : hi[0], ys && p.s[1] > 0 ? p.c[1] : hi[1] };
    Ed_SymFill(out, rect, nk_rgba(ed.picked.r, ed.picked.g, ed.picked.b, ED_SYM_TINT));
    Ed_SymAxes(out, p.mode, p.c, lo, hi);
}

void Ed_SymMenu(void) {
    for (int m = SYM_NONE + 1; m < SYM_COUNT; m++) {
        if (Ed_MenuRow(edsym.labels[m], "", Ed_SymCan((edSymMode_t)m))) Ed_SymArm((edSymMode_t)m);
    }
    Ed_SymCentreMenu();
}

static void Ed_SymCmdArm(void *user) { Ed_SymArm((edSymMode_t)(intptr_t)user); }
static bool Ed_SymCmdCan(void *user) { return Ed_SymCan((edSymMode_t)(intptr_t)user); }

/* ed_symmetry centre <x y | reset>: the centre at the vertex nearest world point x, y, or back at the map's. */
static void Ed_SymCentre_f(void) {
    int const argc = ed.ei.Argc();
    float x = 0, y = 0;
    int32_t half[2];
    if (argc == 3 && !strcmp(ed.ei.Argv(2), "reset")) Ed_SymCentreReset();
    else if (argc != 4 || !Ed_AIFloat(ed.ei.Argv(2), &x) || !Ed_AIFloat(ed.ei.Argv(3), &y))
        return Ed_ReplyError("usage: ed_symmetry centre <x y | reset>");
    else if (!Ed_SymCentre(x, y)) return Ed_ReplyError("ed_symmetry centre: %.0f %.0f is off the map", x, y);
    bool const picked = Ed_SymCentreHalf(half);
    Ed_Reply("symmetry centre %.0f %.0f%s", ed.doc.w3e->center[0] + half[0] * TILE_SIZE / 2,
             ed.doc.w3e->center[1] + half[1] * TILE_SIZE / 2, picked ? "" : " (the map's)");
}

/* ed_symmetry <mode> [x y]: the mode applied with the part holding world point x, y; without a point the pointer
 * picks it, as from the menu. */
static void Ed_Symmetry_f(void) {
    int const argc = ed.ei.Argc();
    float x = 0, y = 0;
    edSymMode_t mode = SYM_NONE;
    if (!Ed_AINeedMap("ed_symmetry")) return;
    if (argc > 1 && !strcmp(ed.ei.Argv(1), "centre")) return Ed_SymCentre_f();
    for (int m = SYM_NONE + 1; m < SYM_COUNT && argc > 1; m++) mode = strcmp(ed.ei.Argv(1), ed_sym_modes[m].word) ? mode : m;
    bool const point = argc == 4 && Ed_AIFloat(ed.ei.Argv(2), &x) && Ed_AIFloat(ed.ei.Argv(3), &y);
    if (!mode || (argc != 2 && !point))
        return Ed_ReplyError("usage: ed_symmetry <mirror_x | mirror_y | mirror_4 | point | rotate_4> [x y] | centre <x y | reset>");
    if (!Ed_SymCan(mode)) return Ed_ReplyError("ed_symmetry: %s needs a square map", ed_sym_modes[mode].word);
    if (argc == 2) return Ed_SymArm(mode), Ed_Reply("symmetry armed %s", ed_sym_modes[mode].word);
    Ed_SymApply(mode, x, y);
    Ed_Reply("symmetry %s removed=%u placed=%u kept=%u history=%u/%u", ed_sym_modes[mode].word, edsym.removed,
             edsym.placed, edsym.kept, ed.doc.done, ed.doc.count);
}

/* The labels from World Editor's undo names, which have loaded (Ed_LoadWorldEdit runs before ed_control.c's init),
 * and the command and its Command Palette entries. */
void Ed_SymInit(void) {
    memset(&edsym, 0, sizeof(edsym));
    for (int m = SYM_NONE + 1; m < SYM_COUNT; m++) {
        edpCmd_t cmd = { .run = Ed_SymCmdArm, .can = Ed_SymCmdCan, .user = (void *)(intptr_t)m };
        snprintf(edsym.labels[m], sizeof(edsym.labels[m]), "%.96s (%s)", Ed_Text(ed_sym_modes[m].undo), ed_sym_modes[m].what);
        snprintf(cmd.id, sizeof(cmd.id), "sym.%s", ed_sym_modes[m].word);
        snprintf(cmd.category, sizeof(cmd.category), "Symmetry");
        snprintf(cmd.label, sizeof(cmd.label), "%s", edsym.labels[m]);
        Edp_CmdRegister(&cmd);
    }
    Ed_SymCentreInit();
    ed.ei.AddCommand("ed_symmetry", Ed_Symmetry_f);
}

void Ed_SymShutdown(void) { ed.ei.RemoveCommand("ed_symmetry"); }

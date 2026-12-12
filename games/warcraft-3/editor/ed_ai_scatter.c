/*
 * ed_ai_scatter.c - ed_scatter, the AI bridge's brush for nature (docs/editor/ai-scatter.md): a mix of doodads and
 * destructables strewn at random over a circle or a rectangle, each as a click of the Doodad palette places it
 * (W3_NewPlacement: its variation, facing and scale drawn at random within its row's), where the ground takes it. A
 * point is passed over on a cliff's edge, on the map's boundary, too near another doodad, and on water for an object
 * that stands on the ground; one that floats on water (Doodads.slk floats: lily pads) goes on water only. Only the
 * editor knows where its water and cliffs are: a script that strewed trees with ed_doodad put them into its ponds.
 * The placements are one edit, inside a request's batch or alone (ed_batch.c).
 */
#include "ed_ai.h"
#include "ed_batch.h"
#include "ed_doodad.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define ED_SCATTER_IDS 16          // objects; a mix of at most this many in one ed_scatter
#define ED_SCATTER_MAX 4096        // placements; one call's most, a forest of a 256x256 map's border
#define ED_SCATTER_TRIES 30        // points drawn per placement asked for before a crowded shape gives up
#define ED_SCATTER_SPACING 96.0f   // world units; kept to every other doodad when no spacing is given: a tree's
                                   // pathing texture is 128 wide, so trees this far apart still read as a forest

/* Why a point drawn was passed over, counted for the reply. */
typedef enum { SC_WATER, SC_DRY, SC_CLIFF, SC_EDGE, SC_CROWD, SC_COUNT } edScatterSkip_t;

static cstring_t const ed_scatter_skips[SC_COUNT] = { "water", "dry", "cliff", "edge", "crowd" };

/* One ed_scatter: its objects, its shape (circle: x0, y0 the centre, x1 the radius), how many and how far apart. */
typedef struct {
    w3Site_t sites[ED_SCATTER_IDS];
    uint32_t ids, count, skips[SC_COUNT], seed;
    bool circle;
    float x0, y0, x1, y1, spacing;
} edScatter_t;

/* The objects of a comma list ("LTlt,LRrk"), each a row of Doodads.slk or DestructableData.slk. */
static bool Ed_ScatterIds(cstring_t list, edScatter_t *s) {
    char buf[ED_SCATTER_IDS * 5 + 1];
    if (snprintf(buf, sizeof(buf), "%s", list) >= (int)sizeof(buf))
        return Ed_ReplyError("ed_scatter: at most %d objects", ED_SCATTER_IDS), false;
    for (char *tok = strtok(buf, ","); tok; tok = strtok(NULL, ",")) {
        uint32_t id = 0;
        if (s->ids == ED_SCATTER_IDS || !Ed_AIId(tok, &id) || !Ed_DoodadSite(id, &s->sites[s->ids]))
            return Ed_ReplyError("ed_scatter: unknown doodad/destructable %s", tok), false;
        s->ids++;
    }
    return s->ids > 0;
}

/* Why the ground at pos does not take an object that floats or stands, or SC_COUNT when it does: the four corners of
 * its cell inside the map and its boundary, on one cliff layer, all under water for a floating one and all dry for
 * another. */
static edScatterSkip_t Ed_ScatterGround(float const pos[2], bool floats) {
    w3eFile_t const *w3e = ed.doc.w3e;
    int32_t const cx = (int32_t)floorf((pos[0] - w3e->center[0]) / TILE_SIZE);
    int32_t const cy = (int32_t)floorf((pos[1] - w3e->center[1]) / TILE_SIZE);
    uint32_t wet = 0;
    if (cx < 0 || cy < 0 || cx + 1 >= (int32_t)w3e->width || cy + 1 >= (int32_t)w3e->height) return SC_EDGE;
    war3mapVertex_t const first = Ed_Vertex((uint32_t)cx, (uint32_t)cy);
    FOR_LOOP(i, 4) {
        war3mapVertex_t const v = Ed_Vertex((uint32_t)cx + (i & 1), (uint32_t)cy + (i >> 1));
        if (v.boundary) return SC_EDGE;
        if (v.level != first.level) return SC_CLIFF;
        wet += v.water != 0;
    }
    return floats ? (wet == 4 ? SC_COUNT : SC_DRY) : (wet ? SC_WATER : SC_COUNT);
}

/* Whether a doodad of the map stands within the scatter's spacing of pos. */
static bool Ed_ScatterCrowded(edScatter_t const *s, float const pos[2]) {
    edList_t const *list = Ed_List(LAYER_DOODADS);
    dooDoodad_t const *recs = (dooDoodad_t const *)list->recs;
    float const d2 = s->spacing * s->spacing;
    FOR_LOOP(i, ARRAY_COUNT(list->recs)) {
        float const dx = recs[i].pos[0] - pos[0], dy = recs[i].pos[1] - pos[1];
        if (dx * dx + dy * dy < d2) return true;
    }
    return false;
}

/* A point of the shape, uniform over its area. */
static void Ed_ScatterPoint(edScatter_t *s, float pos[2]) {
    if (!s->circle) {
        pos[0] = s->x0 + (s->x1 - s->x0) * W3_Fraction(&s->seed, false);
        pos[1] = s->y0 + (s->y1 - s->y0) * W3_Fraction(&s->seed, false);
        return;
    }
    float const r = s->x1 * sqrtf(W3_Fraction(&s->seed, false)), a = 2.0f * (float)M_PI * W3_Fraction(&s->seed, false);
    pos[0] = s->x0 + r * cosf(a), pos[1] = s->y0 + r * sinf(a);
}

/* The placements, the objects taken in turn: each where a click would put it on a point drawn, unless the ground or
 * another doodad turns it away. The number placed. */
static uint32_t Ed_ScatterPlace(edScatter_t *s) {
    edList_t const *list = Ed_List(LAYER_DOODADS);
    dooDoodad_t const *recs = (dooDoodad_t const *)list->recs;
    uint32_t placed = 0, next = 0;
    FOR_LOOP(i, ARRAY_COUNT(list->recs)) next = MAX(next, recs[i].editorId + 1);
    for (uint32_t tries = 0; placed < s->count && tries < s->count * ED_SCATTER_TRIES; tries++) {
        w3Site_t const *site = &s->sites[placed % s->ids];
        float pos[2];
        Ed_ScatterPoint(s, pos);
        dooDoodad_t d = W3_NewPlacement(site, pos, &s->seed);
        edScatterSkip_t why = Ed_ScatterGround(d.pos, site->table == W3_PLACE_DOODADS && site->row->floats);
        if (why == SC_COUNT && Ed_ScatterCrowded(s, d.pos)) why = SC_CROWD;
        if (why != SC_COUNT) {
            s->skips[why]++;
            continue;
        }
        d.editorId = next++;
        if (!Ed_Place(LAYER_DOODADS, &d)) break; /* Ed_Fail said why */
        placed++;
    }
    return placed;
}

/* ed_scatter <id4cc[,id4cc...]> <circle cx cy r | rect x0 y0 x1 y1> <count> [spacing] [seed]: count objects strewn
 * over the shape as one edit; spacing in world units (0: none), seed for the same scatter again (else the palette's
 * generator, a new one each call). */
static void Ed_Scatter_f(void) {
    edScatter_t s = { .spacing = ED_SCATTER_SPACING, .seed = edd.rng };
    int const argc = ed.ei.Argc();
    int32_t count = 0, seed = 0;
    if (!Ed_AINeedMap("ed_scatter")) return;
    s.circle = argc > 2 && !strcmp(ed.ei.Argv(2), "circle");
    int const at = s.circle ? 6 : 7; /* the count's argument */
    if (argc < at + 1 || argc > at + 3 || (!s.circle && strcmp(ed.ei.Argv(2), "rect")) ||
        !Ed_AIFloat(ed.ei.Argv(3), &s.x0) || !Ed_AIFloat(ed.ei.Argv(4), &s.y0) || !Ed_AIFloat(ed.ei.Argv(5), &s.x1) ||
        (!s.circle && !Ed_AIFloat(ed.ei.Argv(6), &s.y1)) || !Ed_AIInt(ed.ei.Argv(at), &count) || count < 1 ||
        count > ED_SCATTER_MAX || (argc > at + 1 && (!Ed_AIFloat(ed.ei.Argv(at + 1), &s.spacing) || s.spacing < 0)) ||
        (argc > at + 2 && !Ed_AIInt(ed.ei.Argv(at + 2), &seed)) || (s.circle && s.x1 <= 0))
        return Ed_ReplyError("usage: ed_scatter <id4cc[,id4cc...]> <circle cx cy r | rect x0 y0 x1 y1> <count 1..%d> "
                             "[spacing] [seed]", ED_SCATTER_MAX);
    if (!Ed_ScatterIds(ed.ei.Argv(1), &s)) return;
    if (argc > at + 2) s.seed = (uint32_t)seed;
    s.count = (uint32_t)count;
    Ed_BatchBegin();
    uint32_t const placed = Ed_ScatterPlace(&s);
    Ed_BatchClose();
    if (argc <= at + 2) edd.rng = s.seed; /* the next call without a seed strews anew */
    char why[128] = "";
    FOR_LOOP(i, SC_COUNT) {
        size_t const len = strlen(why);
        if (s.skips[i]) snprintf(why + len, sizeof(why) - len, " %s=%u", ed_scatter_skips[i], s.skips[i]);
    }
    Ed_Reply("scatter placed=%u of %u skipped:%s", placed, s.count, *why ? why : " none");
}

void Ed_AIScatterInit(void) { ed.ei.AddCommand("ed_scatter", Ed_Scatter_f); }
void Ed_AIScatterShutdown(void) { ed.ei.RemoveCommand("ed_scatter"); }

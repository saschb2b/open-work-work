#include "ai/bot_route.h"

/* Computer players make a short route estimate before committing a worker (#1296, #1513).
 * A clear square is one step, however much ground it covers. Obstacles split it in quarters.
 * The worker's eventual movement and the checks on the order itself are separate. */
#define BR_LEVELS 4 // sizes of clear squares, 64, 128, 256 and 512 world units
#define BR_TILE (1 << (BR_LEVELS - 1)) // cells in the largest square
#define BR_SIDE (10 * BR_TILE) // cells, covers the 25-cell site radius plus a full tile on each side
#define BR_WOOD 32 // queue pops per tree, including stale entries
#define BR_BUILD 15 // queue pops per site, enough to reach fbAy1's diagonal but not fbA's
#define BR_OPEN (1 + BR_WOOD * 4 * (BR_TILE + 1)) // start plus at most four full edges and four corners per pop
#define BR_COST 24 // units per cell for comparing routes before rounding the chosen path to half-cells

/* One square. Its first point of entry stays put even if a shorter route reaches another point. */
typedef struct {
    point2_t at;
    int32_t side, cost, length;
    uint32_t visit;
} brNode_t;

/* Queue entries keep the cost they had on insertion so a later improvement supersedes them. */
typedef struct {
    brNode_t *node;
    int32_t cost, rank;
} brEntry_t;

/* One word per 8x8 tile. All four square sizes can be tested with one mask. */
typedef struct { uint64_t bits[BR_SIDE / BR_TILE][BR_SIDE / BR_TILE]; } brGrid_t;

/* An edge of a square. An occupied neighbour can expose several shorter entrances on that edge. */
typedef struct {
    point2_t at;
    int32_t level;
    bool vertical;
} brEdge_t;

/* The route grid in use and the complete footprints restored as the wood search advances. */
struct botRoutes_s {
    vec2_t base;
    point2_t center;
    brGrid_t grid, full;
    brNode_t nodes[BR_SIDE][BR_SIDE], *goal, *from;
    brEntry_t open[BR_OPEN];
    uint32_t count, visit;
    int32_t width;
};

static point2_t br_cell(botRoutes_t const *r, vec2_t p) {
    return MAKE(point2_t, (int)floorf((p.x - r->base.x) / WC3_BUILD_GRID),
                (int)floorf((p.y - r->base.y) / WC3_BUILD_GRID));
}

static bool br_inside(point2_t p) { return (unsigned)p.x < BR_SIDE && (unsigned)p.y < BR_SIDE; }

static uint64_t *br_tile(brGrid_t *grid, point2_t p) { return &grid->bits[p.y / BR_TILE][p.x / BR_TILE]; }

static int32_t br_bit(point2_t p) { return (p.y % BR_TILE) * BR_TILE + p.x % BR_TILE; }

/* A single occupied cell splits every larger square containing it. */
static bool br_blocked(botRoutes_t *r, point2_t p, int32_t level) {
    static uint64_t const mask[BR_LEVELS] = {1, 0x303, 0x0f0f0f0f, UINT64_MAX};
    int32_t const align = -(1 << level);
    if (!br_inside(p)) return true;
    point2_t const low = {p.x & align, p.y & align};
    return *br_tile(&r->grid, p) & (mask[level] << br_bit(low));
}

/* Read the walking core. The blue building margin keeps other structures away but admits a worker. */
static void br_stamp(botRoutes_t *r, brGrid_t *grid, edict_t const *ent) {
    pathTex_t const *tex = ent->pathtex;
    if (!tex) return;
    pathTexTransform_t const rot = CM_GetPathTexTransform(ent);
    vec2_t const half = {rot.width * 16.0f, rot.height * 16.0f};
    vec2_t const p = ent->s.origin2;
    if (p.x + half.x < r->base.x || p.x - half.x >= r->base.x + BR_SIDE * WC3_BUILD_GRID ||
        p.y + half.y < r->base.y || p.y - half.y >= r->base.y + BR_SIDE * WC3_BUILD_GRID) return;
    FOR_LOOP(y, tex->height) FOR_LOOP(x, tex->width) {
        if (!tex->map[y * tex->width + x].b) continue;
        int32_t u = x, v = y;
        if (rot.turn & 1) u = y, v = x;
        if (rot.turn == 1 || rot.turn == 2) u = rot.width - 1 - u;
        if (rot.turn >= 2) v = rot.height - 1 - v;
        vec2_t const at = {p.x - half.x + (u + 0.5f) * WC3_BUILD_CELL, p.y - half.y + (v + 0.5f) * WC3_BUILD_CELL};
        point2_t const cell = br_cell(r, at);
        if (br_inside(cell)) *br_tile(grid, cell) |= UINT64_C(1) << br_bit(cell);
    }
}

/* #1296. Both endpoint rectangles include their far edge. Removing only the tree's solid
 * pixels left an adjacent tree on that edge and sent slots four and eight the wrong way. */
static void br_endpoint(botRoutes_t *r, edict_t const *ent, bool restore) {
    if (!ent || !ent->pathtex) return;
    pathTexTransform_t const rot = CM_GetPathTexTransform(ent);
    vec2_t const half = {rot.width * 16.0f, rot.height * 16.0f};
    point2_t const lo = br_cell(r, Vector2_sub(&ent->s.origin2, &half));
    point2_t const hi = br_cell(r, Vector2_add(&ent->s.origin2, &half));
    for (int32_t y = MAX(0, lo.y); y <= MIN(hi.y, BR_SIDE - 1); y++) {
        for (int32_t x = MAX(0, lo.x); x <= MIN(hi.x, BR_SIDE - 1); x++) {
            point2_t const p = {x, y};
            uint64_t const mask = UINT64_C(1) << br_bit(p);
            uint64_t *dst = br_tile(&r->grid, p);
            if (restore) *dst |= mask & *br_tile(&r->full, p);
            else *dst &= ~mask;
        }
    }
}

/* Align to the map before cropping around the town. Moving the crop must not move any square boundaries. */
static float br_base(float v, float min) {
    float const tile = BR_TILE * WC3_BUILD_GRID;
    return min + (floorf((v - min) / tile) - BR_SIDE / (2 * BR_TILE)) * tile;
}

botRoutes_t *G_BotRoutes(vec2_t center, botTown_t const *town) {
    botRoutes_t *r = gi.MemAlloc(sizeof(*r));
    box2_t const bounds = CM_GetWorldBounds();
    bool const opening = town && level.framenum <= 1;
    memset(r, 0, sizeof(*r));
    r->width = town ? 1 : 2;
    r->base = MAKE(vec2_t, br_base(center.x, bounds.min.x), br_base(center.y, bounds.min.y));
    r->center = br_cell(r, center);
    FOR_LOOP(y, BR_SIDE * 2) FOR_LOOP(x, BR_SIDE * 2) {
        vec2_t const p = {r->base.x + (x + 0.5f) * WC3_BUILD_CELL, r->base.y + (y + 0.5f) * WC3_BUILD_CELL};
        uint8_t flags;
        if (!CM_GetTerrainPathingFlagsAt(&p, &flags) || (flags & CM_PATHING_UNWALKABLE)) {
            point2_t const cell = {x / 2, y / 2};
            *br_tile(&r->grid, cell) |= UINT64_C(1) << br_bit(cell);
        }
    }
    /* At map start both placed and scripted trees join the grid as the search restores each
     * footprint. Even a tree created in the same call as a later pass is present from the start. */
    FILTER_EDICTS(ent, ent->inuse && ent->pathtex && !M_IsDead(ent)) {
        br_stamp(r, opening && ent->targtype == TARG_TREE ? &r->full : &r->grid, ent);
    }
    if (town) {
        br_endpoint(r, town->hall, false);
        FOR_LOOP(y, BR_SIDE / BR_TILE) FOR_LOOP(x, BR_SIDE / BR_TILE) r->full.bits[y][x] |= r->grid.bits[y][x];
    }
    return r;
}

/* Equal estimates rise on insertion. On removal the right child wins a tie between children. */
static void br_push(botRoutes_t *r, brEntry_t entry) {
    uint32_t i = r->count++;
    assert(i < BR_OPEN);
    while (i && r->open[(i - 1) / 2].rank >= entry.rank) {
        r->open[i] = r->open[(i - 1) / 2];
        i = (i - 1) / 2;
    }
    r->open[i] = entry;
}

static brEntry_t br_pop(botRoutes_t *r) {
    brEntry_t const first = r->open[0], last = r->open[--r->count];
    uint32_t i = 0;
    while (2 * i + 1 < r->count) {
        uint32_t child = 2 * i + 1;
        if (child + 1 < r->count && r->open[child + 1].rank <= r->open[child].rank) child++;
        if (last.rank <= r->open[child].rank) break;
        r->open[i] = r->open[child];
        i = child;
    }
    r->open[i] = last;
    return first;
}

/* Find the largest clear square containing this point. Only the lower left cell owns a node. */
static brNode_t *br_node(botRoutes_t *r, point2_t p) {
    if (br_blocked(r, p, 0)) return NULL;
    int32_t level = 1;
    while (level < BR_LEVELS && !br_blocked(r, p, level)) level++;
    int32_t const side = 1 << (level - 1);
    brNode_t *n = &r->nodes[p.y & -side][p.x & -side];
    if (n->visit != r->visit) *n = MAKE(brNode_t, .at = p, .side = side, .cost = INT32_MAX, .visit = r->visit);
    return n;
}

static int32_t br_dist(point2_t a, point2_t b, int32_t scale) {
    int32_t const x = (a.x - b.x) * scale, y = (a.y - b.y) * scale;
    return (int32_t)sqrtf((float)(x * x + y * y));
}

/* A construction search needs room for a two-cell mover at the entrance. */
static bool br_enter(botRoutes_t *r, point2_t p) {
    brNode_t *n = br_node(r, p), *from = r->from;
    if (!n) return false;
    if (r->width == 2 && (br_blocked(r, MAKE(point2_t, p.x+1, p.y), 0) ||
        br_blocked(r, MAKE(point2_t, p.x, p.y+1), 0) || br_blocked(r, MAKE(point2_t, p.x+1, p.y+1), 0))) return false;
    int32_t const cost = from->cost + br_dist(from->at, n->at, BR_COST);
    if (cost < n->cost) {
        n->cost = cost;
        n->length = from->length + br_dist(from->at, n->at, 2);
        br_push(r, MAKE(brEntry_t, n, cost, cost + br_dist(n->at, r->goal->at, BR_COST)));
    }
    return true;
}

/* Bits 0 and 1 report whether the low and high ends respectively allow cutting the corner. */
static uint32_t br_entrances(botRoutes_t *r, brEdge_t e) {
    int32_t const k = e.level;
    if (!br_inside(e.at)) return 0;
    if (!k || !br_blocked(r, e.at, k))
        return br_enter(r, e.at) && (k || r->from->side == 1) ? 3 : 0;
    e.level--;
    brEdge_t high = e;
    int32_t const t = e.vertical ? e.at.y : e.at.x, half = 1 << e.level, mid = ((t >> k) << k) + half;
    int32_t const low = t < mid ? t : mid - MIN(r->width, half);
    if (e.vertical) e.at.y = low, high.at.y = MAX(t, mid);
    else e.at.x = low, high.at.x = MAX(t, mid);
    uint32_t const first = br_entrances(r, e);
    return (first & 1) | (br_entrances(r, high) & 2);
}

/* Visit the four edges from south counterclockwise, then the open corners in the same order. */
static void br_expand(botRoutes_t *r) {
    brNode_t const *n = r->from;
    int32_t const d = n->side, x = n->at.x & -d, y = n->at.y & -d;
    int32_t const u = MIN(n->at.x, x + MAX(d - r->width, 0)), v = MIN(n->at.y, y + MAX(d - r->width, 0));
    int32_t k = 0;
    while ((1 << k) < d) k++;
    uint32_t const south = br_entrances(r, MAKE(brEdge_t, {u,y-1}, k, false));
    uint32_t const east = br_entrances(r, MAKE(brEdge_t, {x+d,v}, k, true));
    uint32_t const north = br_entrances(r, MAKE(brEdge_t, {u,y+d}, k, false));
    uint32_t const west = br_entrances(r, MAKE(brEdge_t, {x-1,v}, k, true));
    if ((south & 2) && (east & 1)) br_enter(r, MAKE(point2_t, x+d, y-1));
    if ((east & 2) && (north & 2)) br_enter(r, MAKE(point2_t, x+d, y+d));
    if ((north & 1) && (west & 2)) br_enter(r, MAKE(point2_t, x-1, y+d));
    if ((west & 1) && (south & 1)) br_enter(r, MAKE(point2_t, x-1, y-1));
}

/* Each probe has its own queue and entry points. A ShiftTownSpot inside a building
 * leaves no free start square, so the first clear site in walk order keeps its priority. */
static int32_t br_search(botRoutes_t *r, point2_t a, point2_t b) {
    uint32_t const limit = r->width == 2 ? BR_BUILD : BR_WOOD;
    r->visit++;
    r->count = 0;
    brNode_t *start = br_node(r, a);
    r->goal = br_node(r, b);
    if (!start || start == r->goal) return br_dist(a, b, 2);
    if (!r->goal) return -1;
    start->cost = 0;
    br_push(r, MAKE(brEntry_t, .node = start));
    for (uint32_t i = 0; i < limit && r->count; i++) {
        brEntry_t const entry = br_pop(r);
        if (entry.cost != entry.node->cost) continue;
        if (entry.node == r->goal) return entry.node->length;
        r->from = entry.node;
        br_expand(r);
    }
    return -1;
}

bool G_BotSiteRoute(botRoutes_t *r, vec2_t site) {
    return br_search(r, r->center, br_cell(r, site)) >= 0;
}

/* The hall is already absent from this search. Only the other trees obstruct a trip home. */
int32_t G_BotTreeRoute(botRoutes_t *r, edict_t const *tree) {
    br_endpoint(r, tree, false);
    int32_t const length = br_search(r, br_cell(r, tree->s.origin2), r->center);
    br_endpoint(r, tree, true);
    return length;
}

#include "ai/bot_route.h"

/* Computer players make a short route estimate before committing a worker (#1296, #1513), and a long one to learn how far
 * on foot an enemy is (#2139).
 * A clear square is one step, however much ground it covers. Obstacles split it in quarters.
 * The worker's eventual movement and the checks on the order itself are separate. */
#define BR_LEVELS 4 // sizes of clear squares, 64, 128, 256 and 512 world units
#define BR_TILE (1 << (BR_LEVELS - 1)) // cells in the largest square
#define BR_SIDE (10 * BR_TILE) // cells, covers the 25-cell site radius plus a full tile on each side
#define BR_WOOD 32 // queue pops per tree, including stale entries
#define BR_BUILD 15 // queue pops per site, enough to reach fbAy1's diagonal but not fbA's
#define BR_PUSHES (4 * (BR_TILE + 1)) // entries one pop can add to the queue, four full edges and four corners
#define BR_SPARE 100 // queue pops the next way of a question gets beyond what this one took (1.29.2, 0xac22d4)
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

/* An edge of a square. An occupied neighbour can expose several shorter entrances on that edge. */
typedef struct {
    point2_t at;
    int32_t level;
    bool vertical;
} brEdge_t;

/* A route grid, a town's window or the whole map, and the complete footprints it is mended from: a town's return as the
 * wood search advances. In both one word holds an 8x8 tile, so all four square sizes can be tested with one mask. */
struct botRoutes_s {
    vec2_t base;
    point2_t center, size; /* cells; the size is in whole tiles */
    brNode_t *nodes, *goal, *from; /* `nodes` has one for each cell */
    brEntry_t *open;
    uint32_t count, visit;
    uint32_t limit, used; /* queue pops a search may take, and those the last one took */
    int32_t width;
    bool *known; /* the whole map's: which tiles have been read; NULL for a town's window, read as a whole */
    uint64_t *full, grid[];
};

/* The whole map's grid and the CM_GetPathRevision its tiles were read at. Process-local: G_BotShutdown drops it. */
static botRoutes_t *br_map;
static uint32_t br_revision;

/* One block, for the caller to free as a whole. */
static botRoutes_t *br_new(point2_t size, uint32_t limit) {
    size_t const cells = (size_t)size.x * size.y, tiles = cells / (BR_TILE * BR_TILE);
    size_t const clear = sizeof(botRoutes_t) + 2 * tiles * sizeof(uint64_t) + cells * sizeof(brNode_t);
    size_t const open = (1 + limit * BR_PUSHES) * sizeof(brEntry_t);
    botRoutes_t *r = gi.MemAlloc(clear + open + tiles * sizeof(bool));
    memset(r, 0, clear);
    r->size = size;
    r->limit = limit;
    r->full = r->grid + tiles;
    r->nodes = (brNode_t *)(r->full + tiles);
    r->open = (brEntry_t *)(r->nodes + cells);
    return r;
}

static point2_t br_cell(botRoutes_t const *r, vec2_t p) {
    return MAKE(point2_t, (int)floorf((p.x - r->base.x) / WC3_BUILD_GRID),
                (int)floorf((p.y - r->base.y) / WC3_BUILD_GRID));
}

static bool br_inside(botRoutes_t const *r, point2_t p) {
    return (unsigned)p.x < (unsigned)r->size.x && (unsigned)p.y < (unsigned)r->size.y;
}

/* One tile of the whole map from the static path cells, which hold the ground and all that stands on it. */
static void br_read(botRoutes_t *r, uint32_t tile) {
    uint32_t const wide = r->size.x / BR_TILE;
    vec2_t const low = {r->base.x + tile % wide * BR_TILE * WC3_BUILD_GRID, r->base.y + tile / wide * BR_TILE * WC3_BUILD_GRID};
    uint64_t word = 0;
    FOR_LOOP(y, BR_TILE * 2) FOR_LOOP(x, BR_TILE * 2) {
        vec2_t const p = {low.x + (x + 0.5f) * WC3_BUILD_CELL, low.y + (y + 0.5f) * WC3_BUILD_CELL};
        uint8_t flags;
        if (!CM_GetPathingFlagsAt(&p, &flags) || (flags & CM_PATHING_UNWALKABLE))
            word |= UINT64_C(1) << (y / 2 * BR_TILE + x / 2);
    }
    r->grid[tile] = r->full[tile] = word;
    r->known[tile] = true;
}

/* The word of `grid`, the route grid or the complete one, that holds this cell. */
static uint64_t *br_tile(botRoutes_t *r, uint64_t *grid, point2_t p) {
    uint32_t const tile = p.y / BR_TILE * (r->size.x / BR_TILE) + p.x / BR_TILE;
    if (r->known && !r->known[tile]) br_read(r, tile);
    return grid + tile;
}

static int32_t br_bit(point2_t p) { return (p.y % BR_TILE) * BR_TILE + p.x % BR_TILE; }

/* A single occupied cell splits every larger square containing it. */
static bool br_blocked(botRoutes_t *r, point2_t p, int32_t level) {
    static uint64_t const mask[BR_LEVELS] = {1, 0x303, 0x0f0f0f0f, UINT64_MAX};
    int32_t const align = -(1 << level);
    if (!br_inside(r, p)) return true;
    point2_t const low = {p.x & align, p.y & align};
    return *br_tile(r, r->grid, p) & (mask[level] << br_bit(low));
}

/* Read the walking core. The blue building margin keeps other structures away but admits a worker. */
static void br_stamp(botRoutes_t *r, uint64_t *grid, edict_t const *ent) {
    pathTex_t const *tex = ent->pathtex;
    if (!tex) return;
    pathTexTransform_t const rot = CM_GetPathTexTransform(ent);
    vec2_t const half = {rot.width * 16.0f, rot.height * 16.0f};
    vec2_t const p = ent->s.origin2;
    if (p.x + half.x < r->base.x || p.x - half.x >= r->base.x + r->size.x * WC3_BUILD_GRID ||
        p.y + half.y < r->base.y || p.y - half.y >= r->base.y + r->size.y * WC3_BUILD_GRID) return;
    FOR_LOOP(y, tex->height) FOR_LOOP(x, tex->width) {
        if (!tex->map[y * tex->width + x].b) continue;
        int32_t u = x, v = y;
        if (rot.turn & 1) u = y, v = x;
        if (rot.turn == 1 || rot.turn == 2) u = rot.width - 1 - u;
        if (rot.turn >= 2) v = rot.height - 1 - v;
        vec2_t const at = {p.x - half.x + (u + 0.5f) * WC3_BUILD_CELL, p.y - half.y + (v + 0.5f) * WC3_BUILD_CELL};
        point2_t const cell = br_cell(r, at);
        if (br_inside(r, cell)) *br_tile(r, grid, cell) |= UINT64_C(1) << br_bit(cell);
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
    for (int32_t y = MAX(0, lo.y); y <= MIN(hi.y, r->size.y - 1); y++) {
        for (int32_t x = MAX(0, lo.x); x <= MIN(hi.x, r->size.x - 1); x++) {
            point2_t const p = {x, y};
            uint64_t const mask = UINT64_C(1) << br_bit(p);
            uint64_t *dst = br_tile(r, r->grid, p);
            if (restore) *dst |= mask & *br_tile(r, r->full, p);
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
    botRoutes_t *r = br_new(MAKE(point2_t, BR_SIDE, BR_SIDE), town ? BR_WOOD : BR_BUILD);
    box2_t const bounds = CM_GetWorldBounds();
    bool const opening = town && level.framenum <= 1;
    r->width = town ? 1 : 2;
    r->base = MAKE(vec2_t, br_base(center.x, bounds.min.x), br_base(center.y, bounds.min.y));
    r->center = br_cell(r, center);
    FOR_LOOP(y, BR_SIDE * 2) FOR_LOOP(x, BR_SIDE * 2) {
        vec2_t const p = {r->base.x + (x + 0.5f) * WC3_BUILD_CELL, r->base.y + (y + 0.5f) * WC3_BUILD_CELL};
        uint8_t flags;
        if (!CM_GetTerrainPathingFlagsAt(&p, &flags) || (flags & CM_PATHING_UNWALKABLE)) {
            point2_t const cell = {x / 2, y / 2};
            *br_tile(r, r->grid, cell) |= UINT64_C(1) << br_bit(cell);
        }
    }
    /* At map start both placed and scripted trees join the grid as the search restores each
     * footprint. Even a tree created in the same call as a later pass is present from the start. */
    FILTER_EDICTS(ent, ent->inuse && ent->pathtex && !M_IsDead(ent)) {
        br_stamp(r, opening && ent->targtype == TARG_TREE ? r->full : r->grid, ent);
    }
    if (town) {
        br_endpoint(r, town->hall, false);
        FOR_LOOP(tile, (BR_SIDE / BR_TILE) * (BR_SIDE / BR_TILE)) r->full[tile] |= r->grid[tile];
    }
    return r;
}

/* Equal estimates rise on insertion. On removal the right child wins a tie between children. */
static void br_push(botRoutes_t *r, brEntry_t entry) {
    uint32_t i = r->count++;
    assert(i <= r->limit * BR_PUSHES);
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
    brNode_t *n = &r->nodes[(p.y & -side) * r->size.x + (p.x & -side)];
    if (n->visit != r->visit) *n = MAKE(brNode_t, .at = p, .side = side, .cost = INT32_MAX, .visit = r->visit);
    return n;
}

/* 1.29.2 takes the whole root of a whole square, which a float no longer holds across a map. */
static int32_t br_dist(point2_t a, point2_t b, int32_t scale) {
    double const x = (a.x - b.x) * scale, y = (a.y - b.y) * scale;
    return (int32_t)sqrt(x * x + y * y);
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
    if (!br_inside(r, e.at)) return 0;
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
    r->visit++;
    r->count = r->used = 0;
    brNode_t *start = br_node(r, a);
    r->goal = br_node(r, b);
    if (!start || start == r->goal) return br_dist(a, b, 2);
    if (!r->goal) return -1;
    start->cost = 0;
    br_push(r, MAKE(brEntry_t, .node = start));
    while (r->count && r->used++ < r->limit) {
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

void G_BotForgetWalks(void) {
    if (br_map) gi.MemFree(br_map);
    br_map = NULL;
}

/* The whole map's grid, all of it to be read again once a building or a tree has come or gone. */
static botRoutes_t *br_world(void) {
    float const tile = BR_TILE * WC3_BUILD_GRID;
    box2_t const box = CM_GetWorldBounds();
    point2_t const size = {(int)ceilf((box.max.x - box.min.x) / tile) * BR_TILE,
                           (int)ceilf((box.max.y - box.min.y) / tile) * BR_TILE};
    if (br_map && (br_map->size.x != size.x || br_map->size.y != size.y)) G_BotForgetWalks();
    bool const fresh = !br_map;
    if (fresh) br_map = br_new(size, BOT_WALK_POPS), br_map->known = (bool *)(br_map->open + 1 + BOT_WALK_POPS * BR_PUSHES);
    if (fresh || br_revision != CM_GetPathRevision() || br_map->base.x != box.min.x || br_map->base.y != box.min.y)
        memset(br_map->known, 0, size.x / BR_TILE * (size.y / BR_TILE) * sizeof(bool));
    br_revision = CM_GetPathRevision();
    br_map->base = box.min;
    br_map->width = 1;
    return br_map;
}

/* How far `walk` is on foot, in half cells of 32 world units, or -1 with no way found within its limit. What stands at
 * either end does not bar it. A unit on ground nobody can walk on, a flyer over trees, is as far as it is straight. */
int32_t G_BotWalk(botWalk_t *walk) {
    botRoutes_t *r = br_world();
    r->limit = walk->limit;
    br_endpoint(r, walk->to, false);
    br_endpoint(r, walk->hall, false);
    int32_t const length = br_search(r, br_cell(r, walk->to->s.origin2),
                                     br_cell(r, walk->hall ? walk->hall->s.origin2 : walk->from));
    br_endpoint(r, walk->hall, true);
    br_endpoint(r, walk->to, true);
    walk->limit = MIN(walk->limit, r->used + BR_SPARE);
    return length;
}

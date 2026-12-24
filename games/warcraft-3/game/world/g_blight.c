#include "g_local.h"
#include "g_destructable.h"
#include "skills/s_hit_clock.h"
#include "skills/s_skills.h"

#define WC3_BLIGHT_PATH_CELL 32.0f // world units; authoritative Blight cell width; used by simulation and network mask
#define WC3_BLIGHT_TERRAIN_CELL 128.0f // world units; authored terrain-corner spacing; used by Blight rasterization
#define WC3_BLIGHT_TILE_CELLS 4 // cells; 32-unit cells along a 128-unit tile; a grid corner's cell is a multiple of it
#define WC3_BLIGHT_MAX_CIRCLE 1024 // corners; widest SetBlight circle walked, 131072 units: past any map's side
#define WC3_BLIGHT_LAID 0x01 // cell bit; what the cell tells: blighted, shown so or dirt; the bit the clients get
#define WC3_BLIGHT_SEEN 0x02 // cell bit, only on a corner's own cell; it showed Blight when the ground last turned
#define WC3_BLIGHT_TILE 0x04 // cell bit, only on a tile's south-west cell; the tile counts for its corners (G_DrawBlight)
#define WC3_DIRT_REACH 2 // corners; how far from a new blighted corner others turn to dirt too (blight-ground.j)

/* The corners a SetBlight radius takes: a centre corner of the grid and a circle of n corners round it. Built by
 * G_BlightCircle, walked row by row with G_BlightCircleSpan by SetBlight and Blight dispel. */
typedef struct {
    int32_t cx, cy, n;
} blightCircle_t;

/* Grid tiles x0 to x1 by y0 to y1, both ends taken. A tile has the number of its south-west corner. */
typedef struct {
    int32_t x0, y0, x1, y1;
} blightTiles_t;

/* One Blight change, from SetBlight, a dispel or the map's own Blight: add or remove, the clients whose rows it
 * dirties, and the circles of the living sources whose tiles a dispel keeps (none but for a dispel). G_PaintBlight
 * counts in changed the cells that read otherwise now, and widens corners to those that may show otherwise, up to but
 * not x1 and y1. */
typedef struct {
    bool add;
    uint32_t mask;
    blightCircle_t const *keep;
    uint32_t kept, changed;
    blightTiles_t corners;
} blightPaint_t;

/* The chances of one Dirt Chance Table, by the steps along each axis from the newly blighted corner. */
typedef struct {
    uint32_t percent[WC3_DIRT_REACH + 1][WC3_DIRT_REACH + 1];
} dirtOdds_t;

/* UI\MiscData.txt's keys of it, in [Blight]. The corner itself always turns. */
static cstring_t const dirt_keys[WC3_DIRT_REACH + 1][WC3_DIRT_REACH + 1] = {
    { NULL, "DCT_s1", "DCT_s2" },
    { "DCT_s1", "DCT_d1", "DCT_sd" },
    { "DCT_s2", "DCT_sd", "DCT_d2" },
};

static uint32_t G_BlightCellCount(void) { return level.blight.width * level.blight.height; }

static uint32_t G_BlightConnectedMask(void) {
    uint32_t mask = 0;
    FOR_LOOP(i, game.max_clients) {
        uint32_t const player = game.clients[i].ps.number;
        if (game.clients[i].connected && player < MAX_PLAYERS) mask |= 1u << player;
    }
    return mask;
}

/* 1.29.2 rounds to corners in the world, the one numbered i at 128 i; this is the same corner of the grid, which starts
 * at minimum: on every map a multiple of 128. */
static int32_t G_BlightGridCorner(int32_t i, float minimum) {
    return (int32_t)floorf(((float)i * WC3_BLIGHT_TERRAIN_CELL - minimum) / WC3_BLIGHT_TERRAIN_CELL);
}

/* The corner of the grid nearest a point, halves away from zero. */
static int32_t G_NearestBlightCorner(float at, float minimum) {
    return G_BlightGridCorner((int32_t)roundf(at / WC3_BLIGHT_TERRAIN_CELL), minimum);
}

static vec2_t G_BlightCornerPoint(int32_t cx, int32_t cy) {
    return MAKE(vec2_t, level.blight.bounds.min.x + (float)cx * WC3_BLIGHT_TERRAIN_CELL,
                level.blight.bounds.min.y + (float)cy * WC3_BLIGHT_TERRAIN_CELL);
}

/* Which corners SetBlight takes, measured in 1.29.2 (tools/parity/probes/blight-grid.j, #932): round the corner
 * nearest the point, halves away from zero, a filled midpoint circle of n = round(radius / 128) corners, corner for
 * corner for n = 3 to 9. Radii under 192 take the centre alone, and n = 2 the corners within two of the centre but
 * the one two to the east. */
static blightCircle_t G_BlightCircle(vec2_t const *point, float radius) {
    int32_t const n = (int32_t)(radius / WC3_BLIGHT_TERRAIN_CELL + 0.5f);
    if (n > WC3_BLIGHT_MAX_CIRCLE)
        fprintf(stderr, "G_BlightCircle: radius %.0f walked as %d corners\n", radius, WC3_BLIGHT_MAX_CIRCLE);
    return MAKE(blightCircle_t, .cx = G_NearestBlightCorner(point->x, level.blight.bounds.min.x),
                .cy = G_NearestBlightCorner(point->y, level.blight.bounds.min.y), .n = MIN(n, WC3_BLIGHT_MAX_CIRCLE));
}

/* Row j's corners lo..hi in a circle; false when the row has none. The midpoint walk gives each row its half-width:
 * row y takes the widest x of its points, row x the y of its one point. */
static bool G_BlightCircleSpan(blightCircle_t const *c, int32_t j, int32_t *lo, int32_t *hi) {
    int32_t const dy = abs(j - c->cy);
    int32_t w = -1, x = 0, y = c->n, d = 1 - c->n;
    if (dy > c->n || (c->n < 2 && dy)) return false;
    if (c->n < 3)
        w = c->n < 2 ? 0 : 2 - dy;
    else for (; x <= y; x++) {
        if (y == dy) w = x;
        if (x == dy) w = MAX(w, y);
        if (d < 0) d += 2 * x + 3;
        else d += 2 * (x - y) + 5, y--;
    }
    *lo = c->cx - w; *hi = c->cx + w - (c->n == 2 && !dy);
    return true;
}

/* The last row a change of the circle walks. Fix (#2726): clearing one of three corners or more leaves its northernmost
 * row, by SetBlight and by a dispel alike, where painting it and clearing a smaller one take every row
 * (blight-growth-death.j); a Farm's hole reached 128 farther north than in 1.29.2. */
static int32_t G_BlightTopRow(blightCircle_t const *c, bool add) { return c->cy + c->n - (!add && c->n >= 3); }

/* Whether one of the keepers' circles takes corner i, j. */
static bool G_BlightCornerKept(blightCircle_t const *keepers, uint32_t count, int32_t i, int32_t j) {
    int32_t lo, hi;
    FOR_LOOP(k, count)
        if (G_BlightCircleSpan(&keepers[k], j, &lo, &hi) && i >= lo && i <= hi) return true;
    return false;
}

static bool G_SetBlightCell(int32_t x, int32_t y, bool add, uint32_t mask) {
    uint8_t *cell;
    if (x < 0 || y < 0 || x >= (int32_t)level.blight.width || y >= (int32_t)level.blight.height) return false;
    cell = &level.blight.cells[(uint32_t)x + (uint32_t)y * level.blight.width];
    if (((*cell & WC3_BLIGHT_LAID) != 0) == add) return false;
    *cell ^= WC3_BLIGHT_LAID;
    if (level.blight.dirty_rows) level.blight.dirty_rows[y] |= mask;
    return true;
}

/* The cell on corner cx, cy, which is also the south-west one of the tile of that number. NULL off the grid. */
static uint8_t *G_BlightCornerCell(int32_t cx, int32_t cy) {
    int32_t const n = WC3_BLIGHT_TILE_CELLS;
    if (cx < 0 || cy < 0 || cx * n >= (int32_t)level.blight.width || cy * n >= (int32_t)level.blight.height) return NULL;
    return &level.blight.cells[(uint32_t)(cx * n) + (uint32_t)(cy * n) * level.blight.width];
}

static bool G_BlightCornerHas(int32_t cx, int32_t cy, uint8_t bit) {
    uint8_t const *cell = G_BlightCornerCell(cx, cy);
    return cell && (*cell & bit);
}

/* Whether corner cx, cy can show Blight and turn to dirt: 1.29.2 leaves out a corner whose ground tile cannot be built
 * on and one under water or at a cliff (0x732260, blight-refused.j), though a point there reads blighted. */
static bool G_CornerTakesBlight(int32_t cx, int32_t cy) {
    vec2_t const at = G_BlightCornerPoint(cx, cy);
    TerrainData_t const *ground = G_TerrainData(CM_W3GroundTypeAtPoint(&at));
    return (!ground->id || ground->buildable) && CM_W3CornerTakesBlight(&at);
}

static dirtOdds_t G_DirtOdds(void) {
    static bool told; // a table without a key says so once
    dirtOdds_t odds = { 0 };
    FOR_LOOP(j, WC3_DIRT_REACH + 1) FOR_LOOP(i, WC3_DIRT_REACH + 1) {
        cstring_t const key = dirt_keys[j][i], value = key ? Stb_IniCacheFind(&game.config.misc, "Blight", key) : NULL;
        if (value) odds.percent[j][i] = (uint32_t)MAX(0, atoi(value));
        else if (key && !told)
            fprintf(stderr, "WC3 Blight: UI\\MiscData.txt has no [Blight] %s: no such corner turns to dirt\n", key);
    }
    told = true;
    return odds;
}

/* Corner cx, cy turns to dirt, and by chance those round it that show no Blight and could (0x732060). The dirt's bit is
 * the cell on the north-east corner of the tile the corner is the south-west one of (WC3_IsDirtCorner). */
static void G_TurnGroundCorner(int32_t cx, int32_t cy, dirtOdds_t const *odds, uint32_t mask) {
    int32_t const n = WC3_BLIGHT_TILE_CELLS;
    G_SetBlightCell(cx * n + n - 1, cy * n + n - 1, true, mask);
    for (int32_t j = -WC3_DIRT_REACH; j <= WC3_DIRT_REACH; j++)
        for (int32_t i = -WC3_DIRT_REACH; i <= WC3_DIRT_REACH; i++)
            if (!G_BlightCornerHas(cx + i, cy + j, WC3_BLIGHT_LAID) && G_CornerTakesBlight(cx + i, cy + j) &&
                (uint32_t)G_Rand() % 100 < odds->percent[abs(j)][abs(i)])
                G_SetBlightCell((cx + i) * n + n - 1, (cy + j) * n + n - 1, true, mask);
}

/* Fix (#3092): the ground under Blight turns to dirt for good; it kept its old tile, so cleared Blight showed the grass
 * again. 1.29.2 turns it with its next update: in SetBlight's own moment GetTerrainType still reads the old tile, and
 * Blight cleared and laid again within one turns nothing more (blight-terrain-type.j, blight-ground.j). So every change
 * of the Blight, question for the ground and message to a client first turns what an earlier moment laid. */
static void G_TurnBlightedGround(void) {
    if (!level.blight.turn_to || level.blight.turn_time == S_CastTime()) return;
    uint32_t const mask = G_BlightConnectedMask();
    dirtOdds_t const odds = G_DirtOdds();
    for (int32_t cy = (int32_t)level.blight.turn_from; cy < (int32_t)level.blight.turn_to; cy++)
        for (int32_t cx = 0; cx * WC3_BLIGHT_TILE_CELLS < (int32_t)level.blight.width; cx++) {
            uint8_t *corner = G_BlightCornerCell(cx, cy);
            bool const laid = (*corner & WC3_BLIGHT_LAID) != 0;
            if (laid == ((*corner & WC3_BLIGHT_SEEN) != 0)) continue;
            *corner ^= WC3_BLIGHT_SEEN;
            if (laid) G_TurnGroundCorner(cx, cy, &odds, mask);
        }
    level.blight.turn_from = level.blight.turn_to = 0;
}

/* Fix (#3092): which corners show Blight. 1.29.2 keeps the tiles the texture goes by apart from the cells a point reads
 * and shows a corner blighted while all four tiles round it count (0x733830) and it can (G_CornerTakesBlight). Here the
 * corners painted showed it, so a cleared circle left its northernmost row black, a hole was a corner wide instead of
 * three, and Blight lay on water. The map's outermost corners keep what the map gave them, in both. */
static void G_DrawBlight(blightPaint_t const *p) {
    int32_t const n = WC3_BLIGHT_TILE_CELLS;
    for (int32_t cy = MAX(p->corners.y0, 1); cy < p->corners.y1; cy++)
        for (int32_t cx = MAX(p->corners.x0, 1); cx < p->corners.x1; cx++) {
            bool on = true;
            FOR_LOOP(k, 4)
                on = on && G_BlightCornerHas(cx - (int32_t)(k & 1), cy - (int32_t)(k >> 1), WC3_BLIGHT_TILE);
            if (on == G_BlightCornerHas(cx, cy, WC3_BLIGHT_LAID) || (on && !G_CornerTakesBlight(cx, cy)) ||
                !G_SetBlightCell(cx * n, cy * n, on, p->mask)) continue;
            level.blight.turn_from = level.blight.turn_to ? MIN(level.blight.turn_from, (uint32_t)cy) : (uint32_t)cy;
            level.blight.turn_to = MAX(level.blight.turn_to, (uint32_t)cy + 1);
            level.blight.turn_time = S_CastTime();
        }
}

/* Whether a dispel leaves a tile alone: a living source paints a corner of it. */
static bool G_BlightTileKept(blightPaint_t const *p, int32_t tx, int32_t ty) {
    FOR_LOOP(k, 4)
        if (G_BlightCornerKept(p->keep, p->kept, tx + (int32_t)(k & 1), ty + (int32_t)(k >> 1))) return true;
    return false;
}

/* A tile's read: each of its cells but the one on its south-west corner, which tells what that corner shows, and the
 * one on its north-east corner, which holds that corner's dirt (WC3_IsBlightedAt). */
static uint32_t G_SetBlightTile(int32_t tx, int32_t ty, blightPaint_t const *p) {
    int32_t const n = WC3_BLIGHT_TILE_CELLS;
    uint32_t changed = 0;
    for (int32_t k = 1; k < n * n - 1; k++)
        changed += G_SetBlightCell(tx * n + k % n, ty * n + k / n, p->add, p->mask);
    return changed;
}

/* The tiles read blight or clear for IsPointBlighted and placement, and the tiles shown count, or no longer, for the
 * corners round them: 1.29.2 gives the two rasters different boxes for a lone point, a rectangle and a circle of two
 * corners. G_DrawBlight comes after the last box. Fix (#1029): clearing takes a tile whole, though a corner of it stays
 * blighted, as in 1.29.2 (create-dispel-grid.j). A point read blighted while a corner of its tile was, so a corner
 * removed inside a disc left no hole. */
static void G_PaintBlight(blightTiles_t read, blightTiles_t shown, blightPaint_t *p) {
    blightTiles_t *c = &p->corners;
    for (int32_t ty = read.y0; ty <= read.y1; ty++)
        for (int32_t tx = read.x0; tx <= read.x1; tx++)
            if (!G_BlightTileKept(p, tx, ty)) p->changed += G_SetBlightTile(tx, ty, p);
    for (int32_t ty = shown.y0; ty <= shown.y1; ty++)
        for (int32_t tx = shown.x0; tx <= shown.x1; tx++) {
            uint8_t *tile = G_BlightCornerCell(tx, ty);
            if (!tile || ((*tile & WC3_BLIGHT_TILE) != 0) == p->add || G_BlightTileKept(p, tx, ty)) continue;
            *tile ^= WC3_BLIGHT_TILE;
            c->x0 = c->x1 ? MIN(c->x0, tx) : tx, c->y0 = c->y1 ? MIN(c->y0, ty) : ty;
            c->x1 = MAX(c->x1, tx + 2), c->y1 = MAX(c->y1, ty + 2);
        }
}

/* Row cy of a circle, the four tiles round each of its corners. For the corners shown a circle of two is whole: the one
 * two to the east counts there too (0x6da510). */
static void G_PaintBlightRow(blightCircle_t const *c, int32_t cy, blightPaint_t *p) {
    int32_t lo, hi;
    if (!G_BlightCircleSpan(c, cy, &lo, &hi)) return;
    G_PaintBlight(MAKE(blightTiles_t, lo - 1, cy - 1, hi, cy),
                  MAKE(blightTiles_t, lo - 1, cy - 1, hi + (c->n == 2 && cy == c->cy), cy), p);
}

/* A destructable reached by Blight, or by an Undead worker's chop, turns dead for good: 1.29.2 never takes the mark back
 * (0x6d2cd0). */
void G_BlightMarkDestructable(edict_t *ent) {
    destructable_t *dstr = G_GetDestructable(ent);
    if (!ent || !G_IsDestructable(ent) || dstr->blighted) return;
    dstr->blighted = true;
    G_SetDestructableBlightImage(ent);
}

/* Fix (#3142): 1.29.2 asks at the new destructable's own point (0x6d0d6b); every cell it blocks had to be blighted. */
void G_BlightInitializeDestructable(edict_t *ent) {
    if (G_IsPointBlighted(&ent->s.origin2)) G_BlightMarkDestructable(ent);
}

/* The destructables Blight reaches as it spreads. Fix (#3142): 1.29.2 takes those whose own point is in the area itself,
 * within n corners of a circle's middle (0x6d98d0), in the four tiles round a lone corner (0x6d9ab0) or between a
 * rectangle's corners (0x6d9cf0). A tree beside a circle stays green though its ground turns black. */
static void G_BlightMarkCircle(vec2_t const *middle, float radius) {
    FILTER_EDICTS(ent, ent->inuse && G_IsDestructable(ent) && Vector2_distance(middle, &ent->s.origin2) <= radius)
        G_BlightMarkDestructable(ent);
}

static void G_BlightMarkBox(box2_t const *box) {
    FILTER_EDICTS(ent, ent->inuse && G_IsDestructable(ent) && Box2_containsPoint(box, &ent->s.origin2))
        G_BlightMarkDestructable(ent);
}

void G_BlightShutdown(void) {
    SAFE_DELETE(level.blight.cells, gi.MemFree);
    SAFE_DELETE(level.blight.dirty_rows, gi.MemFree);
    memset(&level.blight, 0, sizeof(level.blight));
}

void G_BlightInit(void) {
    blightPaint_t paint = { .add = true };
    uint32_t cells;
    uint32_t unavailable = 0;
    vec2_t sample;

    G_BlightShutdown();
    level.blight.bounds = CM_GetWorldBounds();
    level.blight.width = MAX(1u, (uint32_t)ceilf((level.blight.bounds.max.x - level.blight.bounds.min.x) / WC3_BLIGHT_PATH_CELL));
    level.blight.height = MAX(1u, (uint32_t)ceilf((level.blight.bounds.max.y - level.blight.bounds.min.y) / WC3_BLIGHT_PATH_CELL));
    /* The client refuses grids past TERRAIN_MASK_MAX_CELLS; refuse them here too rather than send chunks it drops.
     * The product is only taken once both sides are at most USHRT_MAX, so it cannot overflow. */
    if (level.blight.width > USHRT_MAX || level.blight.height > USHRT_MAX ||
        level.blight.width * level.blight.height > TERRAIN_MASK_MAX_CELLS) {
        fprintf(stderr, "G_BlightInit: Blight grid %ux%u exceeds datagram dimensions\n",
                (unsigned)level.blight.width, (unsigned)level.blight.height);
        G_BlightShutdown(); return;
    }
    cells = G_BlightCellCount();
    level.blight.cells = gi.MemAlloc(cells);
    if (!level.blight.cells) {
        fprintf(stderr, "G_BlightInit: failed to allocate %u-cell Blight grid\n", (unsigned)cells);
        G_BlightShutdown(); return;
    }
    memset(level.blight.cells, 0, cells);
    level.blight.dirty_rows = gi.MemAlloc(level.blight.height * sizeof(*level.blight.dirty_rows));
    if (!level.blight.dirty_rows) {
        fprintf(stderr, "G_BlightInit: failed to allocate %u Blight dirty rows\n", (unsigned)level.blight.height);
        G_BlightShutdown(); return;
    }
    memset(level.blight.dirty_rows, 0, level.blight.height * sizeof(*level.blight.dirty_rows));
    /* The terrain's Blight, which the pathing holds as each cell's nearest corner's (w3_pathing.c): the cell on a grid
     * corner gives that corner. It shows Blight as the map has it, and World Editor has turned its ground: all 4530
     * blighted corners of 11 campaign maps lie on the map's dirt. A corner between them that now shows Blight too turns
     * with the first update. */
    for (int32_t cy = 0; cy * WC3_BLIGHT_TILE_CELLS < (int32_t)level.blight.height; cy++)
        for (int32_t cx = 0; cx * WC3_BLIGHT_TILE_CELLS < (int32_t)level.blight.width; cx++) {
            blightTiles_t const round = { cx - 1, cy - 1, cx, cy };
            uint8_t flags = 0;
            sample = G_BlightCornerPoint(cx, cy);
            sample.x += 0.5f * WC3_BLIGHT_PATH_CELL, sample.y += 0.5f * WC3_BLIGHT_PATH_CELL;
            if (!CM_GetPathingFlagsAt(&sample, &flags))
                unavailable++;
            else if (flags & WC3_PATH_BLIGHTED) {
                G_PaintBlight(round, round, &paint);
                *G_BlightCornerCell(cx, cy) |= WC3_BLIGHT_LAID | WC3_BLIGHT_SEEN;
            }
        }
    G_DrawBlight(&paint);
    BLIGHT_LOG("grid init dimensions=%ux%u cells=%u unavailable=%u\n",
            (unsigned)level.blight.width, (unsigned)level.blight.height,
            (unsigned)cells, (unsigned)unavailable);
    if (unavailable)
        fprintf(stderr, "G_BlightInit: pathing flags unavailable for %u Blight corners; leaving them clear\n",
                (unsigned)unavailable);
}

static terrainMask_t G_BlightMask(void) {
    return MAKE(terrainMask_t, .width = level.blight.width, .height = level.blight.height,
                .origin = level.blight.bounds.min, .cell_size = WC3_BLIGHT_PATH_CELL, .cells = level.blight.cells);
}

bool G_IsPointBlighted(vec2_t const *point) {
    terrainMask_t const mask = G_BlightMask();
    return point && WC3_IsBlightedAt(&mask, point);
}

static int32_t G_BlightPriority(uint32_t tile) {
    TerrainData_t const *row = G_TerrainData(tile);
    return row->id ? row->blightPri : INT32_MAX;
}

/* The ground tile of the terrain corner nearest a point: the map's own, or the dirt where Blight turned it. */
uint32_t G_GroundTypeAtPoint(vec2_t const *point) {
    uint32_t const *tiles, count = CM_W3GroundTypes(&tiles), dirt = WC3_BlightDirt(tiles, count, G_BlightPriority);
    float const x = (point->x - level.blight.bounds.min.x) / WC3_BLIGHT_TERRAIN_CELL + 0.5f;
    float const y = (point->y - level.blight.bounds.min.y) / WC3_BLIGHT_TERRAIN_CELL + 0.5f;
    terrainMask_t mask;
    G_TurnBlightedGround();
    mask = G_BlightMask();
    return dirt < count && WC3_IsDirtCorner(&mask, (uint32_t)MAX(x, 0.0f), (uint32_t)MAX(y, 0.0f))
        ? tiles[dirt] : CM_W3GroundTypeAtPoint(point);
}

void G_SetBlightPoint(vec2_t const *point, bool add) {
    blightPaint_t paint = { .add = add };
    int32_t i, j;
    if (!point || !level.blight.cells) return;
    G_TurnBlightedGround();
    paint.mask = G_BlightConnectedMask();
    /* Fix (#932): 1.29.2 takes corner (int)(p / 128 + 0.5) on each axis, a C cast, so a point west or south of world 0
     * moves one corner up, even one on a corner (blight-grid.j); this took the corner below the point. */
    i = G_BlightGridCorner((int32_t)(point->x / WC3_BLIGHT_TERRAIN_CELL + 0.5f), level.blight.bounds.min.x);
    j = G_BlightGridCorner((int32_t)(point->y / WC3_BLIGHT_TERRAIN_CELL + 0.5f), level.blight.bounds.min.y);
    /* The four tiles round it read blighted, while nine count for the corners shown: four of them turn black. */
    G_PaintBlight(MAKE(blightTiles_t, i - 1, j - 1, i, j), MAKE(blightTiles_t, i - 1, j - 1, i + 1, j + 1), &paint);
    G_DrawBlight(&paint);
    if (add && paint.changed)
        G_BlightMarkBox(&MAKE(box2_t, .min = G_BlightCornerPoint(i - 1, j - 1), .max = G_BlightCornerPoint(i + 1, j + 1)));
}

void G_SetBlightRadius(vec2_t const *point, float radius, bool add) {
    blightPaint_t paint = { .add = add };
    blightCircle_t c;
    vec2_t middle;
    if (!point || !level.blight.cells || radius < 0.0f) return;
    G_TurnBlightedGround();
    /* Fix (#932): the corners 1.29.2 takes (G_BlightCircle); every corner within the radius of the point took a disc
     * one corner short at 192 and 256 and too wide at 128. */
    paint.mask = G_BlightConnectedMask(); c = G_BlightCircle(point, radius);
    for (int32_t j = c.cy - c.n; j <= G_BlightTopRow(&c, add); j++) G_PaintBlightRow(&c, j, &paint);
    G_DrawBlight(&paint);
    middle = G_BlightCornerPoint(c.cx, c.cy);
    if (add && paint.changed) G_BlightMarkCircle(&middle, (float)c.n * WC3_BLIGHT_TERRAIN_CELL);
}

/* The circles of the living Abli sources that create Blight and reach the area: the corners a dispel there keeps.
 * Gathered once a dispel, as a dispel step walks up to a hundred corners. A unit RemoveUnit took this frame still
 * counts until the frame's deferred frees, as in 1.29.2 (#984). */
static uint32_t G_BlightKeepers(blightCircle_t const *area, blightCircle_t *out) {
    uint32_t count = 0;
    FILTER_EDICTS(source, source->inuse && !M_IsDead(source)) {
        blightGrowth_t const *growth = G_GetBlightGrowth(source);
        blightCircle_t c;
        if (!growth || !growth->ability || growth->radius <= 0.0f ||
            !G_IsUnitAbilityAvailable(source, growth->ability) ||
            /* Retail Bli2 (DataB) selects Creates Blight; Abds/Abdl (DataB=0) must not protect corners. */
            S_SpellData(growth->ability, MAX(1u, G_UnitAbilityLevel(source, growth->ability)), 2) == 0.0f)
            continue;
        c = G_BlightCircle(&source->s.origin2, growth->radius);
        if (abs(c.cx - area->cx) <= c.n + area->n && abs(c.cy - area->cy) <= c.n + area->n) out[count++] = c;
    }
    return count;
}

/* Dispel clears loose Blight over the corners a SetBlight of its radius would take, keeping the tiles round the corners
 * a living Abli source that creates Blight still paints (create-dispel-grid.j's living-kept, #1029): magical dispel,
 * and the steps of Blight Dispel (Abds, Abdl). The raster has no source provenance, so unmaintained pre-placed Blight
 * shares the loose-blight rule; strict Sacrificial Skull-only removal needs authored source tracking. */
void G_DispelBlightRadius(vec2_t const *point, float radius) {
    static blightCircle_t keepers[MAX_ENTITIES]; // one per edict at most; static, as a dispel runs on the game thread
    blightPaint_t paint = { .keep = keepers };
    blightCircle_t c;
    if (!point || !level.blight.cells || !(radius >= 0.0f)) return;
    G_TurnBlightedGround();
    paint.mask = G_BlightConnectedMask(); c = G_BlightCircle(point, radius); paint.kept = G_BlightKeepers(&c, keepers);
    for (int32_t j = c.cy - c.n; j <= G_BlightTopRow(&c, false); j++) G_PaintBlightRow(&c, j, &paint);
    G_DrawBlight(&paint);
}

/* Fix (#3092): 1.29.2 moves each side of a rectangle to the nearest corner, halves away from zero, and turns the tiles
 * between them; the corners shown count one more column to the east and row to the north (0x6d9cf0, blight-rect.j).
 * This took every tile round a corner inside it, one more to the west and south. */
void G_SetBlightRect(box2_t const *rect, bool add) {
    blightPaint_t paint = { .add = add };
    blightTiles_t to;
    if (!rect || !level.blight.cells) return;
    G_TurnBlightedGround();
    paint.mask = G_BlightConnectedMask();
    to.x0 = G_NearestBlightCorner(rect->min.x, level.blight.bounds.min.x);
    to.y0 = G_NearestBlightCorner(rect->min.y, level.blight.bounds.min.y);
    to.x1 = G_NearestBlightCorner(rect->max.x, level.blight.bounds.min.x);
    to.y1 = G_NearestBlightCorner(rect->max.y, level.blight.bounds.min.y);
    G_PaintBlight(MAKE(blightTiles_t, to.x0, to.y0, to.x1 - 1, to.y1 - 1), to, &paint);
    G_DrawBlight(&paint);
    if (add && paint.changed)
        G_BlightMarkBox(&MAKE(box2_t, .min = G_BlightCornerPoint(to.x0, to.y0), .max = G_BlightCornerPoint(to.x1, to.y1)));
}

uint32_t G_GetBlightStateSize(void) { return level.blight.cells ? G_BlightCellCount() : 0; }

bool G_GetBlightState(uint8_t *out, uint32_t size) {
    uint32_t const expected = G_GetBlightStateSize();
    if (size != expected || (size && !out)) return false;
    if (size) memcpy(out, level.blight.cells, size);
    return true;
}

bool G_SetBlightState(uint8_t const *data, uint32_t size) {
    uint32_t const expected = G_GetBlightStateSize();
    uint32_t const mask = G_BlightConnectedMask();
    if (size != expected || (size && !data)) return false;
    if (size) memcpy(level.blight.cells, data, size);
    if (level.blight.dirty_rows) FOR_LOOP(y, level.blight.height) level.blight.dirty_rows[y] |= mask;
    /* Blight laid in the moment of the save has not turned its ground yet: look at every corner once. */
    level.blight.turn_from = level.blight.turn_time = 0;
    level.blight.turn_to = (level.blight.height + WC3_BLIGHT_TILE_CELLS - 1) / WC3_BLIGHT_TILE_CELLS;
    return true;
}

void G_BlightMarkClientFull(edict_t *ent) {
    uint32_t player;
    if (!ent || !ent->client || !level.blight.dirty_rows) return;
    player = ent->client->ps.number;
    if (player >= MAX_PLAYERS) return;
    FOR_LOOP(y, level.blight.height) level.blight.dirty_rows[y] |= 1u << player;
    level.blight.sweep_row[player] = 0;
}

static bool G_BlightSweepDue(uint32_t player) {
    (void)player;
    if (!level.blight.width || !level.blight.height) return false;
    if (level.framenum == 0 || level.framenum % BLIGHT_SWEEP_INTERVAL) return false;
    return true;
}

bool G_BlightDatagramPending(edict_t *ent) {
    uint32_t player;
    if (!ent || !ent->client || !level.blight.dirty_rows) return false;
    G_TurnBlightedGround();
    player = ent->client->ps.number;
    if (player >= MAX_PLAYERS) return false;
    FOR_LOOP(y, level.blight.height) if (level.blight.dirty_rows[y] & (1u << player)) return true;
    return G_BlightSweepDue(player);
}

typedef struct { uint32_t first_row, width; } blightPackCtx_t;

static uint8_t G_BlightPackBit(uint32_t index, void *ctx) {
    blightPackCtx_t *c = ctx;
    return level.blight.cells[c->first_row * c->width + index] & WC3_BLIGHT_LAID;
}

/* Select the longest row-aligned payload without retrying compression for each
 * row removed from an oversized dirty/sweep band. We incrementally produce the
 * same RLE bytes as MSG_EncodeRLE and remember the last complete row that
 * leaves room for the pending final run byte. If bitpacking fits more rows,
 * overwrite that tentative RLE with the existing bitpack escape instead.
 * Thus row count and wire bytes match the former shrink-and-retry loop. */
static uint32_t G_BlightPackRows(uint8_t *out, uint32_t capacity, uint32_t first_row,
    uint32_t max_rows, uint32_t *packed_rows) {
    uint32_t used = 0, best_used = 0, best_rows = 0, bitpack_rows;
    uint8_t value = 0, run = 0, best_run = 0;
    bool started = false;

    *packed_rows = 0;
    if (!out || !level.blight.cells || !level.blight.width || !max_rows || capacity < 2) return 0;
    /* Bitpack uses one marker byte followed by LSB-first bits. Calculate in
     * 64 bits so large synthetic maps cannot overflow the row fit limit. */
    bitpack_rows = (uint32_t)MIN((uint64_t)max_rows,
        ((uint64_t)(capacity - 1) * 8) / level.blight.width);

    for (uint32_t row = 0; row < max_rows; row++) {
        uint32_t const row_base = (first_row + row) * level.blight.width;
        FOR_LOOP(x, level.blight.width) {
            uint8_t const bit = level.blight.cells[row_base + x] & WC3_BLIGHT_LAID;
            if (!started) {
                out[used++] = bit;
                value = bit;
                run = 1;
                started = true;
            } else if (bit == value) {
                if (run == 255) {
                    if (used >= capacity) goto select;
                    out[used++] = 255;
                    run = 0;
                }
                run++;
            } else {
                if (used >= capacity) goto select;
                out[used++] = run;
                if (run == 255) {
                    if (used >= capacity) goto select;
                    out[used++] = 0;
                }
                value = bit;
                run = 1;
            }
            /* One more byte is required to terminate the current run. Once
             * that cannot fit, no longer prefix can fit RLE either. */
            if (used >= capacity) goto select;
        }
        best_rows = row + 1;
        best_used = used;
        best_run = run;
    }
select:
    if (best_rows && best_rows >= bitpack_rows) {
        out[best_used] = best_run;
        *packed_rows = best_rows;
        return best_used + 1;
    }
    if (bitpack_rows) {
        blightPackCtx_t c = { first_row, level.blight.width };
        uint32_t const bits = bitpack_rows * level.blight.width;
        uint32_t const n = MSG_EncodeBitpack(out, capacity, bits, G_BlightPackBit, &c);
        if (n) *packed_rows = bitpack_rows;
        return n;
    }
    return 0;
}

uint32_t G_BlightWriteDatagram(edict_t *ent, uint8_t *data, uint32_t size) {
    uint32_t player, first = 0, rows, max_rows, available, payload_bytes;
    terrainMaskChunk_t chunk;
    uint8_t *payload;
    bool sweep = false;

    /* Smallest RLE payload is [init][run]. */
    if (!data || !G_BlightDatagramPending(ent) || size < sizeof(chunk) + 2) return 0;
    player = ent->client->ps.number;
    while (first < level.blight.height && !(level.blight.dirty_rows[first] & (1u << player))) first++;
    if (first < level.blight.height) {
        available = size - sizeof(chunk);
        /* Choose the largest contiguous dirty prefix that fits this packet. */
        max_rows = level.blight.height - first;
        if (!max_rows) return 0;
        rows = 1;
        while (rows < max_rows && (level.blight.dirty_rows[first + rows] & (1u << player))) rows++;
    } else {
        if (!G_BlightSweepDue(player)) return 0;
        first = level.blight.sweep_row[player] % level.blight.height;
        available = MIN(size - sizeof(chunk), BLIGHT_SWEEP_BYTES);
        /* Sweep bands have their own smaller payload reservation. */
        max_rows = level.blight.height - first;
        if (!max_rows) { level.blight.sweep_row[player] = 0; return 0; }
        rows = max_rows;
        sweep = true;
    }
    payload = data + sizeof(chunk);
    /* The chunk encodes a uint16_t payload length. Cap even oversized caller
     * reservations without changing the terrain-mask wire format. */
    available = MIN(available, (uint32_t)UINT16_MAX);
    payload_bytes = G_BlightPackRows(payload, available, first, rows, &rows);
    if (!payload_bytes) return 0;
    chunk = (terrainMaskChunk_t){
        .width = (uint16_t)level.blight.width, .height = (uint16_t)level.blight.height,
        .first_row = (uint16_t)first, .row_count = (uint16_t)rows,
        .payload_bytes = (uint16_t)payload_bytes, .reserved = 0,
        .min_x = level.blight.bounds.min.x, .min_y = level.blight.bounds.min.y,
        .cell_size = WC3_BLIGHT_PATH_CELL,
    };
    memcpy(data, &chunk, sizeof(chunk));
    if (sweep) level.blight.sweep_row[player] = (first + rows) % level.blight.height;
    else FOR_LOOP(y, rows) level.blight.dirty_rows[first + y] &= ~(1u << player);
    BLIGHT_LOG("datagram player=%u rows=%u..%u payload=%u sweep=%u\n",
            (unsigned)player, (unsigned)first, (unsigned)(first + rows - 1),
            (unsigned)payload_bytes, (unsigned)sweep);
    return sizeof(chunk) + payload_bytes;
}

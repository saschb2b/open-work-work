#include "g_local.h"

/*
 * Where a computer builds (#1414), measured in 1.29.2 on a flat map with a Human computer whose script asked only
 * for Farms, Barracks or Altars (docs/games/warcraft-3/ai-build-site.md has the probe and its runs). The search runs
 * outward from the point halfway between the town's hall and its gold mine in square rings of 64-unit build-grid
 * steps, and takes the first site that keeps clear of the hall, the mine and every structure. Open Work Work searched
 * 32-unit rings round the hall and took the first legal footprint, so its Farms stood against the hall in the mine's
 * path ((-320,-320) where 1.29.2 took (-576,64)).
 */

#define BOT_SITE_STEP 64.0f // world units; every site 1.29.2's AI chose lies on the 64-unit build grid
#define BOT_SITE_RINGS 24 // 64-unit rings round the town's centre; 1536 units, twice the 736 of the 12th Farm measured
#define BOT_SITE_HALL 512.0f // world units; Chebyshev distance of a structure's centre from its town hall's: Farms at
                             // 512 to the right and above were taken, 512 to the left and below were not
#define BOT_SITE_MINE 480.0f // world units; the same from the town's gold mine: an Altar 480 above it was taken,
                             // 480 below it was not, and no Farm 448 from it on any side
#define BOT_SITE_GAP 128.0f // world units; footprint gap to every other structure: Farms 128 to the right of and above
                            // another were taken, 128 to its left and below were not
#define BOT_SITE_SIDE (2 * BOT_SITE_RINGS + 2) // grid sites on each side of the searched square
#define BOT_SITE_MAX (BOT_SITE_SIDE * BOT_SITE_SIDE) // grid sites in the searched square
#define BOT_SITE_TIE 0.5f // world units; how far a centre between four grid sites leans toward zero: under the
                          // 32 between two rings, so it only breaks ties between sites at the same distance
#define BOT_SITE_STRUCTURES 256 // structures near a town the clearance is checked against; more are ignored

/* One grid site of the search and its place in the order: ring, then ring side, then position on that side. */
typedef struct {
    vec2_t at;
    float ring, rank;
    int32_t side;
} botSite_t;

/* A structure the search keeps clear of: its centre and half its footprint on each axis. */
typedef struct {
    vec2_t at, half;
} botSiteBlock_t;

/* The ring's sides in 1.29.2's order: the left column, the bottom row, the top row and the right column. A row runs
 * left to right and owns the corners at its left end, the right column owns both of its corners, and a column runs
 * outward from the middle. Measured on four mine directions: Farms went to the
 * bottom row before the top one (mine east), to the left column before the right one (mine south). */
static void bsite_rank(botSite_t *site, vec2_t const *center) {
    float const dx = site->at.x - center->x, dy = site->at.y - center->y;
    float const half = BOT_SITE_STEP * 0.5f;
    /* #1513: the nearest pair in a column straddling a half step starts toward world zero.
     * Always taking the upper site put fbA's eastern Farm at y=320 instead of 256. */
    float const column = fabsf(dy) * 2.0f + (fabsf(dy) == half ? dy * center->y > 0 : dy < 0);
    site->ring = MAX(fabsf(dx), fabsf(dy));
    /* A free centre between two sites follows the same rule before the usual ring sides begin. */
    if (site->ring == half && (!dx || !dy)) site->side = 0, site->rank = dx * center->x + dy * center->y;
    else if (dx > 0 && dx == site->ring) site->side = 3, site->rank = column;
    else if (fabsf(dy) == site->ring) site->side = dy < 0 ? 1 : 2, site->rank = dx;
    else site->side = 0, site->rank = column;
}

static int bsite_compare(void const *pa, void const *pb) {
    botSite_t const *a = pa, *b = pb;
    if (a->ring != b->ring) return a->ring < b->ring ? -1 : 1;
    if (a->side != b->side) return a->side - b->side;
    return a->rank < b->rank ? -1 : a->rank > b->rank;
}

/* Whether A is at least TX or TY from B on some axis. 1.29.2 lets a site touch the limit on its right and top only:
 * on the left and below it must pass it, as one half-open footprint test does. */
static bool bsite_apart(vec2_t const *a, vec2_t const *b, float tx, float ty) {
    return a->x - b->x >= tx || b->x - a->x > tx || a->y - b->y >= ty || b->y - a->y > ty;
}

/* Half a path texture's footprint on each axis, in world units (a texel is a 32-unit pathing cell). */
static vec2_t bsite_half(pathTex_t const *tex) { return MAKE(vec2_t, tex->width * 16.0f, tex->height * 16.0f); }

/* Between four sites the centre leans toward world zero. The hall used to decide the sign, but translating
 * the hall to y=-1024 left the first site toward zero at y=-960. Leaning on just one axis would swap fbB's
 * outer rows, so those ties stay local to bsite_rank. */
static vec2_t bsite_center(botSiteQuery_t const *query) {
    vec2_t c = query->center;
    if (query->hall && fmodf(c.x, BOT_SITE_STEP) && fmodf(c.y, BOT_SITE_STEP)) {
        c.x -= copysignf(BOT_SITE_TIE, c.x);
        c.y -= copysignf(BOT_SITE_TIE, c.y);
    }
    return c;
}

/* The live structures within reach of the town other than its hall and mine, which keep their own distances. */
static uint32_t bsite_blocks(botSiteQuery_t const *query, botSiteBlock_t *out) {
    vec2_t const *center = &query->center;
    float const reach = (BOT_SITE_RINGS + 8) * BOT_SITE_STEP;
    uint32_t count = 0;
    FILTER_EDICTS(ent, ent->inuse && ent->pathtex && !M_IsDead(ent) && G_UnitIsBuilding(ent->class_id) &&
        ent != query->hall && ent != query->mine &&
        fabsf(ent->s.origin2.x - center->x) < reach && fabsf(ent->s.origin2.y - center->y) < reach) {
        if (count == BOT_SITE_STRUCTURES) {
            fprintf(stderr, "WC3 AI: build site search ignores structures past %d near (%.0f,%.0f)\n",
                    BOT_SITE_STRUCTURES, center->x, center->y);
            break;
        }
        out[count++] = MAKE(botSiteBlock_t, .at = ent->s.origin2, .half = bsite_half(ent->pathtex));
    }
    return count;
}

/* The sites a structure of the query's type may go to, best first. A footprint an odd number of 64-unit steps wide
 * stands 32 off the grid toward the town's centre, as 1.29.2's Altars of Kings did ((-544,32) for a Farm's
 * (-576,64)). Pathing, reach and the build order's own checks are the caller's. */
vec2_t const *G_BotBuildSites(botSiteQuery_t const *query, uint32_t *count) {
    static botSite_t sites[BOT_SITE_MAX];
    static vec2_t out[BOT_SITE_MAX];
    static botSiteBlock_t blocks[BOT_SITE_STRUCTURES];
    vec2_t const center = bsite_center(query), *c = &center;
    float const reach = BOT_SITE_RINGS * BOT_SITE_STEP;
    int32_t const x0 = (int32_t)ceilf((c->x - reach) / BOT_SITE_STEP), y0 = (int32_t)ceilf((c->y - reach) / BOT_SITE_STEP);
    pathTex_t *tex = M_LoadPathTex(G_UnitData(query->class_id)->pathingTexture);
    vec2_t const half = tex ? bsite_half(tex) : MAKE(vec2_t, 0, 0);
    bool const odd_x = tex && ((tex->width / 2) & 1), odd_y = tex && ((tex->height / 2) & 1);
    uint32_t total = 0, nblocks = bsite_blocks(query, blocks);
    if (tex) gi.MemFree(tex);
    FOR_LOOP(i, BOT_SITE_SIDE) FOR_LOOP(j, BOT_SITE_SIDE) {
        botSite_t *site = &sites[total];
        site->at = MAKE(vec2_t, (x0 + (int32_t)i) * BOT_SITE_STEP, (y0 + (int32_t)j) * BOT_SITE_STEP);
        bsite_rank(site, c);
        if (site->ring <= reach) total++;
    }
    qsort(sites, total, sizeof(*sites), bsite_compare);
    *count = 0;
    FOR_LOOP(i, total) {
        vec2_t at = sites[i].at;
        bool clear = true;
        if (odd_x) at.x += c->x > at.x ? 32.0f : -32.0f;
        if (odd_y) at.y += c->y > at.y ? 32.0f : -32.0f;
        if (query->hall && !bsite_apart(&at, &query->hall->s.origin2, BOT_SITE_HALL, BOT_SITE_HALL)) continue;
        if (query->mine && !bsite_apart(&at, &query->mine->s.origin2, BOT_SITE_MINE, BOT_SITE_MINE)) continue;
        FOR_LOOP(k, nblocks) {
            botSiteBlock_t const *b = &blocks[k];
            if (!bsite_apart(&at, &b->at, BOT_SITE_GAP + half.x + b->half.x, BOT_SITE_GAP + half.y + b->half.y)) {
                clear = false;
                break;
            }
        }
        if (clear) out[(*count)++] = at;
    }
    return out;
}

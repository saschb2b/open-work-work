/*
 * g_create_structure.c — where CreateUnit puts a structure, as 1.29.2 does (#684). Measured on a flat map and on
 * (4)LostTemple: docs/games/warcraft-3/create-structure-snap.md. A player's build order snaps its centre the same way
 * (both call WC3_SnapBuildPoint, build_grid.h) but does not walk the rings; this is the script path.
 */
#include "g_local.h"

#define CREATE_GRID WC3_BUILD_GRID // world units, 64; the build grid a created structure's footprint corners stay on
#define CREATE_CELL WC3_BUILD_CELL // world units, 32; one pathing cell, one path-texture texel, half a grid step
#define CREATE_BLOCKERS 4 // entities; bounded broad-phase results, any hit rejects the spot
#define CREATE_RINGS 16 // build grid steps; 1.29.2 reaches a Farm site 1024 away on either axis but not 1088 (#1077)

/* One CreateUnit structure placement: the type's path texture and its preventPlace and requirePlace flags. */
typedef struct {
    pathTex_t *pt;
    uint8_t prevent, require;
    vec2_t centre; // snapped request, kept throughout the ring walk
} createPlace_t;

static box2_t create_footprint; /* the footprint G_CreatedStructureBlocker tests units against */

/* A ground unit whose collision circle reaches into the footprint. Structures block through their baked footprints
 * and flyers do not block: 1.29.2 placed a Farm flush against another Farm and over a Gryphon Rider. */
static bool G_CreatedStructureBlocker(edict_t const *ent) {
    vec2_t const near = { MAX(create_footprint.min.x, MIN(create_footprint.max.x, ent->s.origin2.x)),
                          MAX(create_footprint.min.y, MIN(create_footprint.max.y, ent->s.origin2.y)) };
    if (!(ent->svflags & SVF_MONSTER) || IS_HOLLOW(ent) || ent->collision <= 0.0f || G_UnitIsStructure(ent) ||
        (ent->runtime.flags & UNIT_BALANCE_NO_BUILD_BLOCK) || !M_UnitDynamicPathingFlags(ent, CM_PATHING_UNWALKABLE))
        return false;
    return Vector2_distance(&near, &ent->s.origin2) < ent->collision;
}

/* Whether the footprint of placement CTX fits centred on AT: every used texel's cell (terrain, another structure's
 * stamp and Blight) clear of the type's preventPlace and carrying its requirePlace, and no ground unit in it. Only the
 * data's flags count: unwalkable but buildable ground keeps a Farm ("unbuildable"), and a Ziggurat ("blighted") went to
 * Blight 1000 away in 1.29.2. */
static bool G_CreatedStructureFits(void *ctx, vec2_t const *at) {
    createPlace_t const *place = ctx;
    pathTex_t const *pt = place->pt;
    edict_t *blockers[CREATE_BLOCKERS];
    /* #1077: the unit search's 31 rings sent structures too far. On the last build ring, compare the
     * candidate's grid coordinate truncated toward zero with the snapped request. A site at 1056 is in
     * reach from 32 but not 2080. At negative sites the asymmetry reverses. */
    float const gx = truncf(at->x / CREATE_GRID), gy = truncf(at->y / CREATE_GRID);
    if (fabsf(gx - place->centre.x / CREATE_GRID) > CREATE_RINGS ||
        fabsf(gy - place->centre.y / CREATE_GRID) > CREATE_RINGS)
        return false;
    FOR_LOOP(y, pt->height) FOR_LOOP(x, pt->width) {
        vec2_t const cell = { at->x + ((float)x + 0.5f - (float)pt->width * 0.5f) * CREATE_CELL,
                              at->y + ((float)y + 0.5f - (float)pt->height * 0.5f) * CREATE_CELL };
        uint8_t flags;
        /* Fix (#1787): every texel that stamps anything, as a build order checks (#1646). Reading only .b (the file's
         * red) skipped the blue-only ring and let a created Gold Mine's ring lie on unbuildable ground: 1.29.2 kept it
         * 64 to 256 units farther in. */
        if (!WC3_PathTexelUsed(pt->map[x + y * pt->width])) continue;
        if (!CM_GetPathingFlagsAt(&cell, &flags)) return false;
        flags = G_IsPointBlighted(&cell) ? flags | WC3_PATH_BLIGHTED : flags & ~WC3_PATH_BLIGHTED;
        if (G_PlacementPathingPrevented(flags, place->prevent, false) || !G_PlacementPathingRequired(flags, place->require))
            return false;
    }
    create_footprint = MAKE(box2_t, .min = { at->x - pt->width * CREATE_CELL * 0.5f, at->y - pt->height * CREATE_CELL * 0.5f },
                                    .max = { at->x + pt->width * CREATE_CELL * 0.5f, at->y + pt->height * CREATE_CELL * 0.5f });
    return gi.BoxEdicts(&create_footprint, blockers, CREATE_BLOCKERS, G_CreatedStructureBlocker) == 0;
}

/* CreateUnit's place for a structure with a path texture: the snapped centre, or when its footprint does not fit
 * there, the first spot that fits on rings of grid steps round it, walked as the unit free-spot search walks its
 * cells (G_WalkFreeSpotRings). A structure that fits nowhere keeps the snapped centre and overlaps. */
void G_PlaceCreatedStructure(uint32_t building_id, vec2_t *point) {
    pathTex_t *pt = G_UnitIsBuilding(building_id) ? M_LoadPathTex(G_UnitData(building_id)->pathingTexture) : NULL;
    UnitBalance_t const *balance = G_UnitBalance(building_id);
    UnitUI_t const *ui = G_UnitUI(building_id);
    createPlace_t place = { pt, G_PlacementFlags(balance->preventPlace ? balance->preventPlace : ui->preventPlace),
                            G_PlacementFlags(balance->requirePlace ? balance->requirePlace : ui->requirePlace) };
    if (!pt) return;
    WC3_SnapBuildPoint(point, pt->width, pt->height);
    place.centre = *point;
    if (!G_CreatedStructureFits(&place, point) &&
        !G_WalkFreeSpotRings(&place.centre, CREATE_GRID, CREATE_RINGS, G_CreatedStructureFits, &place, point) &&
        ++level.spawn_overlaps == 1)
        fprintf(stderr, "WC3 CreateUnit: no clear place for structure %.4s near (%.1f, %.1f); placed overlapping, later "
                "ones on this map are not logged\n", (cstring_t)&building_id, point->x, point->y);
    gi.MemFree(pt);
}

/*
 * g_create_structure.c — where CreateUnit puts a structure, as 1.29.2 does (#684). Measured on a flat map and on
 * (4)LostTemple: docs/games/warcraft-3/create-structure-snap.md. A player's build order snaps through
 * G_SnapBuildingPoint instead; this is the script path only.
 */
#include "g_local.h"

#define CREATE_GRID 64.0f // world units; the build grid a created structure's footprint corners stay on
#define CREATE_CELL 32.0f // world units; one pathing cell, one path-texture texel, half a grid step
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
        if (!pt->map[x + y * pt->width].b) continue;
        if (!CM_GetPathingFlagsAt(&cell, &flags)) return false;
        flags = G_IsPointBlighted(&cell) ? flags | WC3_PATH_BLIGHTED : flags & ~WC3_PATH_BLIGHTED;
        if (G_PlacementPathingPrevented(flags, place->prevent, false) || !G_PlacementPathingRequired(flags, place->require))
            return false;
    }
    create_footprint = MAKE(box2_t, .min = { at->x - pt->width * CREATE_CELL * 0.5f, at->y - pt->height * CREATE_CELL * 0.5f },
                                    .max = { at->x + pt->width * CREATE_CELL * 0.5f, at->y + pt->height * CREATE_CELL * 0.5f });
    return gi.BoxEdicts(&create_footprint, blockers, CREATE_BLOCKERS, G_CreatedStructureBlocker) == 0;
}

/* The centre truncated toward zero to the grid, then half a step further from zero on an axis whose footprint is an
 * odd number of grid steps wide, which keeps the corners on the grid: a Farm (4 texels) asked for at -1016 stands at
 * -960, a Ziggurat (6) at -992; 0 counts as positive (a Ziggurat at 0 stands at 32). */
static float G_CreatedStructureSnap(float v, uint32_t texels) {
    return truncf(v / CREATE_GRID) * CREATE_GRID + ((texels / 2) & 1 ? copysignf(CREATE_CELL, v) : 0.0f);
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
    place.centre = MAKE(vec2_t, G_CreatedStructureSnap(point->x, pt->width), G_CreatedStructureSnap(point->y, pt->height));
    *point = place.centre;
    if (!G_CreatedStructureFits(&place, point) &&
        !G_WalkFreeSpotRings(&place.centre, CREATE_GRID, CREATE_RINGS, G_CreatedStructureFits, &place, point) &&
        ++level.spawn_overlaps == 1)
        fprintf(stderr, "WC3 CreateUnit: no clear place for structure %.4s near (%.1f, %.1f); placed overlapping, later "
                "ones on this map are not logged\n", (cstring_t)&building_id, point->x, point->y);
    gi.MemFree(pt);
}

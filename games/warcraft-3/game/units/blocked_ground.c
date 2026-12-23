/* A unit on ground it cannot stand on (#3126): SetUnitX and SetUnitY put it there, or a script closed the ground under
 * it. 1.29.2 leaves it there for good while it has no order. Its next order, a Stop as well, and an enemy it takes on by
 * itself first put it on a free spot nearby, inside the call that gives the order (tools/parity/probes/blocked-setxy.j,
 * blocked-setxy2.j, blocked-setxy3.j; docs/games/warcraft-3/blocked-ground.md). Ours moved every such unit at the next
 * step, up to 31 cells away, and only when its middle was on a closed cell. */
#include "blocked_ground.h"
#include "common/w3_pathing.h"
#include "core/g_footprint.h"
#include "script/region_walk.h"
#include "units/moving_building.h"

#define LEAVE_RINGS 4 // pathing cells; 1.29.2's Footman left the middle of 7 by 7 closed cells, its Paladin that of 5 by 5

typedef struct {
    edict_t *unit;
    int32_t level; /* the cliff level it stands on, which CreateUnit's search keeps to (G_UnitFitsAt) */
} leaveCtx_t;

static bool leave_spot_fits(void *ctx, vec2_t const *spot) {
    leaveCtx_t const *leave = ctx;
    return G_NearestCliffLevel(spot) == leave->level && G_CanRepositionUnitAt(leave->unit, spot);
}

/* The search is CreateUnit's, only shorter. Units in the way count in it too. */
static bool leave_spot(edict_t *ent, vec2_t *spot) {
    leaveCtx_t ctx = { ent, G_NearestCliffLevel(&ent->s.origin2) };
    box2_t const cell = G_FootprintBox(&ent->s.origin2, 0.0f);
    vec2_t const centre = Box2_center(&cell);
    return G_WalkFreeSpotRings(&centre, W3_PATH_CELL, LEAVE_RINGS, leave_spot_fits, &ctx, spot);
}

/* A Human builder works from inside its site, and a Wisp hovers in the tree it gathers. Both walk out by themselves
 * (move_steer_egress, M_StartWispTreeEgress). */
static bool stands_there_for_work(edict_t const *ent) {
    bool const wisp = G_ActorHasSkill(ent, "Awha");
    FILTER_EDICTS(it, it->pathtex && (G_GetConstruction(it) || (wisp && it->targtype == TARG_TREE)))
        if (G_FootprintTouches(it, &ent->s.origin2, ent->collision)) return true;
    return false;
}

/* Beyond the map's edge there is no cell to be closed: a unit out there is no more on blocked ground than on free one. */
static bool stands_on_blocked_ground(edict_t const *ent) {
    box2_t const world = CM_GetWorldBounds();
    if (!(ent->svflags & SVF_MONSTER) || M_IsDead(ent) || (ent->s.renderfx & RF_HIDDEN) || !G_UnitIsWorldActive(ent) ||
        (ent->aiflags & (AI_FLYING | AI_IMMOBILE)) || M_UnitMoveDisabled(ent) || G_BlocksByFootprint(ent) ||
        G_UnitHasFlag(ent, UNIT_FLAG_NO_PATHING) || !Box2_containsPoint(&world, &ent->s.origin2)) return false;
    return !CM_PointIsPathableForRadiusFlags(&ent->s.origin2, ent->collision, M_UnitStaticPathingFlags(ent)) &&
        !stands_there_for_work(ent);
}

/* With no free spot the unit stays: it still shoots and casts from there. */
void G_LeaveBlockedGround(edict_t *ent) {
    vec2_t const old = ent->s.origin2;
    vec2_t spot;
    if (!stands_on_blocked_ground(ent) || !leave_spot(ent, &spot)) return;
    ent->s.origin2 = spot;
    if (ent->movement) ent->movement->last_origin = spot;
    M_CheckGround(ent);
    gi.LinkEntity(ent);
    G_UnitCrossed(ent, &old);
}

/* Whether a walker is so deep in closed ground that it has nowhere to go. 1.29.2's turns to its order's point and stays;
 * its Move is over within half a second, its Patrol goes on, as with a building its own footprint holds. */
bool G_BlockedGroundHolds(edict_t *ent) {
    vec2_t spot;
    return ent->movement && ent->movement->egress_valid && stands_on_blocked_ground(ent) && !leave_spot(ent, &spot);
}

/* The step after a script moved the unit by SetUnitX or SetUnitY. One that was walking on an order leaves blocked ground
 * at once and its order is over; every other unit stays where the script put it. */
void G_SettleRepositionedUnit(edict_t *ent) {
    ent->reposition_pending = false;
    if (!ent->currentmove || !ent->currentmove->travel || !G_GetCurrentOrderId(ent) || !stands_on_blocked_ground(ent)) return;
    G_LeaveBlockedGround(ent);
    order_stop(ent);
}

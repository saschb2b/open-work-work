/*
 * s_move_stand.c — where a unit ordered to a point it cannot stand on walks (issue #685,
 * docs/games/warcraft-3/move-unreachable-goal.md).
 *
 * Measured in 1.29.2 on a flat map: a unit ordered into a closed shape heads for the stand cell nearest the goal's cell,
 * on a tie the one nearer itself, so it keeps the face toward its start, and walks round to that cell however long the
 * walk (one fresh order per map, up to 25 times the straight distance). The order used to snap the point to the first
 * closest cell a ring scan found, whatever the start, so units of one size all went to the same face.
 */

#include "g_local.h"

/* The point a unit ordered to 'point' walks to: the point itself where the unit can stand on it and get there, else
 * the stand point of its own region nearest the point (CM_ClosestReachablePointForRadiusFlags), else (no legal cell
 * round the unit) the closest pathable point, as every order took before. A walker's point in another walkable region
 * (a walled pit) is one it cannot get to and takes the same search; the region labels know walking only, so other
 * movers keep the point.
 * Fix (#685): the search was capped at twice the straight distance, fitted on probe scenes played one after another
 * on one map, where an earlier search changes which face 1.29.2 takes. Played one order per map, 1.29.2 walked round
 * in all 16 scenes up to 25 times the straight distance, the bars the cap was fitted on included; the cap kept the
 * unit on the near face, or still at its start when it stood against that face. */
bool M_MoveStandPoint(edict_t const *ent, vec2_t const *point, vec2_t *out) {
    uint8_t const flags = M_UnitStaticPathingFlags((edict_t *)ent);
    uint32_t const here = flags == CM_PATHING_UNWALKABLE ? CM_StaticRegionForRadius(&ent->s.origin2, ent->collision) : 0;

    *out = *point;
    if (CM_PointIsPathableForRadiusFlags(point, ent->collision, flags) &&
        (!here || CM_StaticRegionForRadius(point, ent->collision) == here))
        return true;
    if (CM_ClosestReachablePointForRadiusFlags(&ent->s.origin2, point, ent->collision, flags, out))
        return true;
    return CM_ClosestPathablePointForRadiusFlags(point, ent->collision, flags, out);
}

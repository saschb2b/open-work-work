/*
 * s_move_stand.c — where a unit ordered to a point it cannot stand on walks (issue #685,
 * docs/games/warcraft-3/move-unreachable-goal.md).
 *
 * Measured in 1.29.2 on a flat map: a unit ordered into a closed shape heads for the stand cell nearest the goal's cell,
 * on a tie the one nearer itself, so it keeps the face toward its start. It walks round to that cell only while the
 * walk is at most twice the straight distance to the goal; past that it stops at the cell nearest the goal its
 * search reached (bars of 8 to 48 cells and every face scene fit a cap of 1.86 to 2.03 times). The order used to
 * snap the point to the first closest cell a ring scan found, whatever the start, so units of one size all went to
 * the same face.
 */

#include "g_local.h"

#define MOVE_STAND_REACH 2.0f // ratio; the capped search's longest walk over the straight distance; 1.86-2.03 fit

/* The point a unit ordered to 'point' walks to: the point itself where the unit can stand on it, else the stand point
 * the capped search toward the cell nearest the point gives (CM_ClosestReachablePointWithinForRadiusFlags), else
 * (no legal cell round the unit) the closest pathable point, as every order took before. MAX(1, ...): an order onto
 * the unit's own spot still caps the search. */
bool M_MoveStandPoint(edict_t const *ent, vec2_t const *point, vec2_t *out) {
    uint8_t const flags = M_UnitStaticPathingFlags((edict_t *)ent);
    float const reach = MAX(1.0f, MOVE_STAND_REACH * Vector2_distance(&ent->s.origin2, point));

    *out = *point;
    if (CM_PointIsPathableForRadiusFlags(point, ent->collision, flags))
        return true;
    if (CM_ClosestReachablePointWithinForRadiusFlags(&ent->s.origin2, point, ent->collision, flags, reach, out))
        return true;
    return CM_ClosestPathablePointForRadiusFlags(point, ent->collision, flags, out);
}

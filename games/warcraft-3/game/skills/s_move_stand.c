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

/* The point a unit ordered to 'point' walks to: the point itself where the unit can stand on it and get there, else
 * the stand point the capped search toward the cell nearest the point gives (CM_ClosestReachablePointWithinForRadius
 * Flags), else (no legal cell round the unit) the closest pathable point, as every order took before. MAX(1, ...): an
 * order onto the unit's own spot still caps the search. A walker's point in another walkable region (a walled pit) is
 * one it cannot get to: it used to keep the point, and the move chased the region's nearest cell on the pit's far side
 * along a partial route that ended at the same corner each time, back and forth for good (#685, route probe s4). The
 * region labels know walking only, so other movers keep the point.
 * Fix (#685): such a point is searched without the cap, so the unit walks round to its own region's cell nearest the
 * point however long the walk, as 1.29.2's Peasant does into LostTemple's pit from the north-east (4100 units, 5.4
 * times the straight distance), the south-east, the south and the west. The capped search stopped it at the near
 * wall. A Peasant alone from the east stops on the way in 1.29.2 (tools/parity/probes/move-into-pit.j): not matched. */
bool M_MoveStandPoint(edict_t const *ent, vec2_t const *point, vec2_t *out) {
    uint8_t const flags = M_UnitStaticPathingFlags((edict_t *)ent);
    float reach = MAX(1.0f, MOVE_STAND_REACH * Vector2_distance(&ent->s.origin2, point));
    uint32_t const here = flags == CM_PATHING_UNWALKABLE ? CM_StaticRegionForRadius(&ent->s.origin2, ent->collision) : 0;

    *out = *point;
    if (CM_PointIsPathableForRadiusFlags(point, ent->collision, flags)) {
        if (!here || CM_StaticRegionForRadius(point, ent->collision) == here)
            return true;
        reach = 0.0f;
    }
    if (CM_ClosestReachablePointWithinForRadiusFlags(&ent->s.origin2, point, ent->collision, flags, reach, out))
        return true;
    return CM_ClosestPathablePointForRadiusFlags(point, ent->collision, flags, out);
}

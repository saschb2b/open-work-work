/*
 * s_move_route.c -- the route fields that walkers go by. Everybody on the way to one goal shares that goal's field
 * (docs/games/warcraft-3/pathfinding.md#flow-field-lifecycle), and a group that is sent to a point shares the point's
 * (docs/games/warcraft-3/formation-movement.md#setting-out).
 *
 * Fields are built one at a time. On a map like (4)LostTemple one takes four frames, and only 16 are kept.
 */
#include "s_skills.h"
#include "../units/point_order.h"

#define MOVE_SHARE_WALK 1024.0f // world units on foot from the group's point to a member's slot; one that is farther off lies behind a wall or below a cliff and has a way of its own. A formation reaches 320 to each side, and the way round a Town Hall is about 800

/* The waypoint at the end of the way that a group goes together, NULL when the slot has none. The ring gives a waypoint
 * to another order after a while. It stands elsewhere then, and the slot remembers where it stood in its own route's
 * origin, which has no other use as long as the slot needs no field itself. */
static edict_t *route_end(edict_t const *slot) {
    edict_t *route = slot->route ? slot->route->shared_goal : NULL;
    return route && route->s.origin2.x == slot->route->origin.x && route->s.origin2.y == slot->route->origin.y ? route : NULL;
}

/* Spawn maps order whole waves to one point every few seconds; private waypoints for each unit wrapped the ring
 * within one wave, and recycled slots sent attack-moving units to another order's destination. A waypoint at the
 * identical spot shares its flow field anyway. Slots within the last quarter before recycling are not reused, so
 * a shared waypoint always has most of the ring's lifetime ahead of it. A group's slot, whose walkers go by the field of
 * `route`, is shared by those alone who are sent there on the same route: a captain orders its group anew every second
 * or so. */
edict_t *Waypoint_addRouted(vec2_t const *spot, edict_t *route) {
    G_InitWaypoints();
    for (uint32_t age = 1; age <= level.waypoints.count * 3 / 4; age++) {
        uint32_t const slot = (level.waypoints.cursor + level.waypoints.count - age) % level.waypoints.count;
        edict_t *waypoint = g_edicts + level.waypoints.base + slot;
        if (waypoint->route && waypoint->route->shared_goal == route && route_end(waypoint) == route && waypoint->route->serial &&
            waypoint->s.origin.x == spot->x && waypoint->s.origin.y == spot->y)
            return waypoint;
    }
    edict_t *waypoint = Waypoint_add(spot);
    waypoint->route->shared_goal = route;
    if (route) waypoint->route->origin = route->s.origin2;
    return waypoint;
}

edict_t *Waypoint_addShared(vec2_t const *spot) { return Waypoint_addRouted(spot, NULL); }

/* The end of the way for a group that is sent to `point`: where `unit`, one of it, can stand nearest to it.
 * Fix (#3397): only a player's Move and right click shared a field. Every soldier of a script's or a computer's group, of
 * a player's attack-move and of a leg behind Shift waited for a field to his own slot, twelve or more of them one after
 * the other. The last of twelve set out 10 s after the order, 1.29.2's after 1.3 (group-route.j), and a computer's army
 * of two dozen, which gets such an order every few seconds and needs more fields than are kept, crawled across the map. */
edict_t *S_GroupRoute(edict_t const *unit, vec2_t const *point) {
    vec2_t at = *point;
    M_MoveStandPoint(unit, point, &at);
    return Waypoint_addShared(&at);
}

static int move_harvest_path_debug_level(void) {
    cstring_t value;
    value = gi.CvarString("wc3_harvest_path_debug", "0");
    return value ? atoi(value) : 0;
}

/* The field to `route` for a mover, 0 while the first one is being built. One from before the last change of the obstacles
 * (CM_FlowIsCurrent) leads on until its successor is there, which this asks for. */
static uint32_t route_field(edict_t const *mover, edict_t *route, float radius) {
    uint8_t const blocked_flags = M_UnitStaticPathingFlags(mover);
    bool radius_matches;
    bool cached = false, current;
    uint32_t generation;

    if (!route->route) route->route = G_AllocRoute();
    radius_matches = fabsf(route->route->radius - radius) < 0.01f;
    if (radius_matches && route->route->field)
        cached = CM_ActivateCachedFlowForFlags(route->route->field, blocked_flags);
    current = cached && CM_FlowIsCurrent(route->route->field);

    /* Fixed waypoints never move, so their field remains valid until the obstacles change. */
    if (current && !(route->svflags & SVF_MONSTER))
        return route->route->field;

    if (current) {
        float const target_movement = Vector2_distance(&route->s.origin2, &route->route->origin);
        float const refresh_distance = mover
            ? Vector2_distance(&mover->s.origin2, &route->s.origin2) * 0.1f
            : 64.0f;
        bool const moved = target_movement > refresh_distance;
        bool const stale = (uint32_t)(level.time - route->route->time) >= 400;
        if (!moved || !stale)
            return route->route->field;
    }

    /* Cache misses are resumable in common/routing.c.  Return the old field for
     * a moving target while its replacement is being built; fixed goals with
     * no field simply wait until a later tick instead of steering straight into
     * the obstacle that caused routing to be needed. */
    generation = CM_RequestHeatmapForMoverFlags((edict_t *)mover, route, radius, blocked_flags);
    if (!generation)
        return cached ? route->route->field : 0;

    route->route->field = generation;
    route->route->origin = route->s.origin2;
    route->route->time = level.time;
    route->route->radius = radius;

    if (move_harvest_path_debug_level() >= 2 && route->targtype == TARG_TREE) {
        fprintf(stderr,
                "WC3_HARVEST_PATH heatmap target=%d reason=ready generation=%u radius=%.1f\n",
                route->s.number, route->route->field, radius);
    }
    return route->route->field;
}

/* Whether the group's field still brings the mover nearer to its slot. It leads to the group's point, so one that has as
 * short a way to the point as its slot has goes on by a way of its own. Fix (#3397): it went on to the point and stopped
 * there, short of a slot out of sight behind a wall or a building. */
static bool route_serves(edict_t const *mover, edict_t const *slot, uint32_t field) {
    float const rest = CM_FlowDistance(field, &slot->s.origin2);
    return rest <= MOVE_SHARE_WALK && (!mover || CM_FlowDistance(field, &mover->s.origin2) > rest);
}

uint32_t M_RefreshHeatmapForMover(edict_t const *mover, edict_t *self, float radius) {
    if (!self) return 0;
    if (self->route && self->route->shared_goal) {
        edict_t *route = route_end(self);
        uint32_t const field = route ? route_field(mover, route, radius) : 0;
        /* A field from before the last change does not settle that the slot lies off the way: it may do so no longer. */
        if (route && (!CM_FlowIsCurrent(field) || route_serves(mover, self, field))) return field;
        self->route->shared_goal = NULL;
    }
    return route_field(mover, self, radius);
}

uint32_t M_RefreshHeatmap(edict_t *self, float radius) {
    return M_RefreshHeatmapForMover(NULL, self, radius);
}

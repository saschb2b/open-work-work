#ifndef BZ_POINT_ORDER_H
#define BZ_POINT_ORDER_H

#include "g_local.h"

typedef struct {
    uint32_t issuer_player;
    bool queue;
    float group_speed;
    uint32_t group_move_id;
    vec2_t const *group_goal;
    uint32_t movement_event_id;
    vec2_t const *point;
    edict_t *shared_route; /* a group's walk: the waypoint whose route field its members go by (S_GroupRoute) */
} pointOrderParams_t;

bool unit_issue_point_order(edict_t *self, cstring_t order, pointOrderParams_t const *params);

/* skills/s_move_route.c */
edict_t *S_GroupRoute(edict_t const *unit, vec2_t const *point);
edict_t *Waypoint_addRouted(vec2_t const *spot, edict_t *route);

#endif

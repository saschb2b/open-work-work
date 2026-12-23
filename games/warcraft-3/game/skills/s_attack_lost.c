/*
 * s_attack_lost.c -- an Attack order whose target dies or is removed before its attacker reaches it (#1737), and one
 * whose target no way leads to (#3160). The measurements are in docs/games/warcraft-3/attack-target-lost.md.
 */
#include "skills/attack_lost.h"
#include "common/w3_pathing.h"
#include "core/g_footprint.h"
#include "skills/s_skills.h"

#define LOST_MARGIN 16.0f // world units; 1.29.2's Footmen stopped 161 to 168 from the body, 152 being in reach of it
#define LOST_FIRST_LOOK 500 // ms; a chase that begins at the end of its way is over at its second look (chase-ends.j)
#define LOST_RETRY 1200 // ms; how long an attack-move, patrol or follow looks for a way before it goes on without
#define LOST_STALE 0.1f // of the distance; a target that moved this far gets a new field (M_RefreshHeatmapForMover)
#define LOST_PLACE_SEEN 160.0f // world units; 1.29.2's Footman turned to another place 144 from the one taken (three)

/* The search for the place nearest an unreachable target; lost_place_is_nearer keeps the best cell so far. */
typedef struct {
    edict_t *unit;
    vec2_t target, best; // cell centres
    uint32_t region; // the ground the chaser walks on (CM_StaticRegionForRadius)
    float gap, way; // from `best` to the target and to the chaser
} lostPlace_t;

/* True ends the walk through the rings: every further cell is farther out than the best one. */
static bool lost_place_is_nearer(void *ctx, vec2_t const *spot) {
    lostPlace_t *place = ctx;
    vec2_t const off = Vector2_sub(spot, &place->target);
    float const gap = Vector2_len(&off), way = Vector2_distance(spot, &place->unit->s.origin2), size = place->unit->collision;
    if (MAX(fabsf(off.x), fabsf(off.y)) > place->gap) return true;
    if (gap > place->gap || (gap == place->gap && way >= place->way)) return false;
    if (!CM_PointIsPathableForRadiusFlags(spot, size, CM_PATHING_UNWALKABLE) ||
        CM_StaticRegionForRadius(spot, size) != place->region || !M_MoveIsValid(place->unit, spot)) return false;
    place->best = *spot, place->gap = gap, place->way = way;
    return false;
}

/* The free cell nearest the target on the chaser's own ground, a tie going to the one nearest the chaser: 1.29.2's three
 * Footmen ended on three sides of the room (chase-ends.j). False for a flyer or a ship, whose ground has no regions. */
bool S_AttackEndPlace(edict_t *ent, vec2_t *out) {
    box2_t const cell = G_FootprintBox(&ent->goalentity->s.origin2, 0);
    lostPlace_t place = { .unit = ent, .target = Box2_center(&cell), .gap = FLT_MAX, .way = FLT_MAX };
    vec2_t past;
    if (M_UnitStaticPathingFlags(ent) != CM_PATHING_UNWALKABLE ||
        !(place.region = CM_StaticRegionForRadius(&ent->s.origin2, ent->collision))) return false;
    int const rings = (int)(Vector2_distance(&ent->s.origin2, &place.target) / W3_PATH_CELL) + 1; /* its own cell at worst */
    G_WalkFreeSpotRings(&place.target, W3_PATH_CELL, rings, lost_place_is_nearer, &place, &past);
    *out = place.best;
    return place.gap < FLT_MAX;
}

/* Whether a way made to `at` still leads to the target. One that walks gets a new one only now and then
 * (M_RefreshHeatmapForMover), and until then the old one ends at a place it has left. */
static bool lost_way_is_current(edict_t const *ent, vec2_t const *at) {
    vec2_t const *to = &ent->goalentity->s.origin2;
    return Vector2_distance(at, to) <= LOST_STALE * Vector2_distance(&ent->s.origin2, to);
}

/* Whether a chaser keeps the place it walks to: its target stands where it did or got this place just now, and nobody
 * else stands there. */
bool S_AttackEndPlaceHolds(edict_t *ent) {
    movement_t const *mv = ent->movement;
    vec2_t const *at = &mv->flow_fallback_approach;
    if (Vector2_distance(&ent->s.origin2, at) <= LOST_PLACE_SEEN && !M_MoveIsValid(ent, at)) return false;
    return lost_way_is_current(ent, &mv->flow_fallback_target) || level.time - mv->flow_fallback_time < LOST_FIRST_LOOK;
}

/* Fix (#3160): a chase ends where its way ends. 1.29.2's Footman walks to the place nearest his target that he can reach,
 * and his order is over as he arrives; one that starts there waits half a second. Ours kept the order and stood there
 * for good. An attack-move, a patrol and a follow have a way of their own to go on with, after LOST_RETRY. A field ends
 * beside a building or a destructable, where its end says nothing about the reach. */
bool S_AttackChaseIsOver(edict_t *ent) {
    unitOrders_t *o = ent->orders;
    edict_t const *target = ent->goalentity;
    movement_t const *mv = ent->movement;
    bool const unit = !G_UnitIsStructure(target) && !G_IsDestructable(target);
    bool const at_place = mv->flow_fallback_state == MOVE_FALLBACK_APPLIED && mv->nav_state == MOVE_NAV_APPROACH_REACHED &&
        lost_way_is_current(ent, &mv->flow_fallback_target);
    bool const at_field_end = mv->flow_goal_reached && unit && target->route && lost_way_is_current(ent, &target->route->origin);
    if (!mv->flow_unreachable && !at_place && !at_field_end) {
        o->chase_unreachable_since = 0;
        return false;
    }
    if (!o->chase_unreachable_since) o->chase_unreachable_since = MAX(level.time, 1);
    if (o->patrol_a || o->attackmove_waypoint || o->follow_target) return level.time - o->chase_unreachable_since >= LOST_RETRY;
    return (int32_t)(level.time - o->react_end) >= LOST_FIRST_LOOK;
}

bool S_AttackWalksOn(edict_t const *ent, edict_t const *target) {
    return target && target->inuse && (target->s.flags & EF_UNIT) && ent->orders->attack_ordered &&
        ent->currentmove && ent->currentmove->proc == CAbilityAttack && ent->goalentity == target &&
        ent->unit_state->attack_target_spawn_time == target->spawn_time && !ent->orders->holding_position &&
        !(ent->aiflags & AI_IMMOBILE) && S_UnitCanTranslate((edict_t *)ent) && S_AttackReachGap(ent, target) > LOST_MARGIN;
}

/* The order used to end where the attacker stood when its target died. 1.29.2's keeps it and walks on until it could
 * have hit the target where that fell, looking at no other enemy on the way; there the order ends as any walk does. */
bool S_AttackWalkOn(edict_t *ent, edict_t const *target) {
    if (!S_AttackWalksOn(ent, target)) return false;
    float const reach = Vector2_distance(&target->s.origin2, &ent->s.origin2) - S_AttackReachGap(ent, target) + LOST_MARGIN;
    edict_t *goal = Waypoint_addShared(&target->s.origin2); /* a crowd on one target must not use up the ring */
    if (goal->collision > 0 && fabsf(goal->collision - reach) > 1) goal = Waypoint_add(&target->s.origin2);
    goal->collision = reach; /* where ai_move_walk ends this walk */
    bool const walking = ent->currentmove->travel && ent->movement;
    vec2_t const last = walking ? ent->movement->last_origin : ent->s.origin2;
    unit_leavecombat(ent);
    ent->orders->explicit_allied_attack = false;
    order_move(ent, goal);
    if (walking) { /* it is under way already: order_move starts a standing unit, with a pause and the stand pose */
        ent->movement->last_origin = last;
        unit_setanimation(ent, "walk");
    }
    return true;
}

/* 1.29.2's Blademaster as his Wind Walk hides him (#2990): a swing under way broke off, the order of one whose blow had
 * landed ended with the backswing, and one on his way walked on and stood 179 from his target, the reach and 16.
 * Another incarnation of the target is what the attack's own checks let go that way (attack_stop_if_target_invalid). */
void S_AttackLetGo(edict_t *unit) {
    edict_t const *target = unit->goalentity;
    if (!target || !unit->currentmove || unit->currentmove->proc != CAbilityAttack || S_AttackWalkOn(unit, target)) return;
    unit->unit_state->attack_target_spawn_time = ~target->spawn_time;
}

void S_AttackTargetRemoved(edict_t const *target) {
    FILTER_EDICTS(unit, unit->inuse && unit->goalentity == target && unit->orders && !M_IsDead(unit) &&
        G_Time() >= unit->unit_state->attack_backswing_end_time) S_AttackWalkOn(unit, target);
}

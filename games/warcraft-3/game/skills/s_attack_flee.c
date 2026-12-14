#include "s_skills.h"

#define FLEE_DISTANCE 300.0f // map units; where the run is aimed; 1.29.2's Footman ended 291 from its start, its Knight 293, whatever the hitter's distance (tools/parity/probes/flee-distance.j, flee-cases.j)

/* A unit with nothing to answer a hit with runs from the enemy that hit it: the hit's retaliation, when T_Damage finds
 * no weapon that can reach the attacker (#1580). Measured in 1.29.2 (tools/parity/probes/flee-distance.j, flee-sight.j,
 * flee-cases.j, flee-order.j): an idle Footman without Aatk was given an Attack order to the point FLEE_DISTANCE
 * straight away from the hitter (one point-order event, 851983, its current order until it stood there), whether the
 * hitter stood 100 or 700 away, and an armed one hit by a Gryphon Rider ran the same; one hit from beyond its sight at
 * night stood, unless a fog modifier showed it the hitter; a unit walking under a move order kept its move, and one on
 * Hold Position stood. UnitData canFlee 0 (Obsidian Statue) never runs. The caller has checked the unit was idle and
 * the attacker an enemy. True when the unit runs. */
bool S_AttackFleeHit(edict_t *unit, edict_t *attacker) {
    vec2_t away = Vector2_sub(&unit->s.origin2, &attacker->s.origin2);
    if (!unit->data.UnitData || !unit->data.UnitData->canFlee || (unit->aiflags & AI_IMMOBILE) ||
        unit->orders->holding_position || S_SpellIsChanneling(unit) || S_SpellIsCasting(unit) ||
        S_UnitIsHiddenFromPlayer(attacker, unit->s.player) || !G_FowPlayerCanHoverEntity(unit->s.player, attacker) ||
        Vector2_len(&away) < 1.0f) return false;
    Vector2_normalize(&away);
    away = Vector2_mad(&unit->s.origin2, FLEE_DISTANCE, &away);
    return G_IssuePointOrderById(unit, G_OrderId("attack"), &away);
}

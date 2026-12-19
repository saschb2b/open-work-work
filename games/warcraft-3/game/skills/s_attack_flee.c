#include "s_skills.h"
#include "ai/bot_spawn_guard.h"

/* A unit with nothing to answer a hit with runs from the enemy that hit it: the hit's retaliation, when T_Damage finds
 * no weapon that can reach the attacker (#1580). Measured in 1.29.2 (tools/parity/probes/flee-distance.j, flee-sight.j,
 * flee-cases.j, flee-order.j): an idle Footman without Aatk was given the Attack order of S_AttackHitBack, to the
 * point 300 straight away from the hitter (one point-order event, 851983, its current order until it stood there), whether the
 * hitter stood 100 or 700 away, and an armed one hit by a Gryphon Rider ran the same; one hit from beyond its sight at
 * night stood, unless a fog modifier showed it the hitter; a unit walking under a move order kept its move, and one on
 * Hold Position stood. UnitData canFlee 0 (Obsidian Statue) never runs. The caller has checked the unit was idle and
 * the attacker an enemy. True when the unit runs. */
bool S_AttackFleeHit(edict_t *unit, edict_t *attacker) {
    if (!unit->data.UnitData || !unit->data.UnitData->canFlee || (unit->aiflags & AI_IMMOBILE) ||
        unit->orders->holding_position || S_SpellIsChanneling(unit) || S_SpellIsCasting(unit) ||
        S_UnitIsHiddenFromPlayer(attacker, unit->s.player) || !G_FowPlayerCanHoverEntity(unit->s.player, attacker))
        return false;
    return G_BotFleeGuard(unit, attacker) || S_AttackHitBack(unit, attacker, G_UnitIsWorker(unit) ? "move" : "attack");
}

/* Fix (#3001): an idle worker fought back. 1.29.2's answers only another worker's hit and runs from any other as an
 * unarmed unit does, but under a Move order (idle-worker-hit.j); from out of sight it is hit and stands. "Worker" is
 * the class, so UnitAddType makes one on either side. On Hold Position it strikes back. */
bool S_WorkerYields(edict_t const *unit, edict_t const *attacker) {
    return G_UnitIsWorker(unit) && !G_UnitIsWorker(attacker) && unit->currentmove && unit->currentmove->think == ai_stand;
}

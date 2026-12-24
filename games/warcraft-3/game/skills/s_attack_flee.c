#include "s_skills.h"
#include "ai/bot_hit.h"
#include "ai/bot_spawn_guard.h"

#define FLEE_RUN 300.0f // world units; 299-300 in tsc5.j/tsc9.j, 300 in flee-distance.j; how far a hit sends a held or unarmed unit of a player's, and anybody's from an attacker without a weapon
#define FLEE_STEP_MARGIN 100.0f // world units beyond the attacker's range; a computer's unit's and a creep's step (#2014, ai-hit-step.j)
#define FLEE_HERO_RUN 1200.0f // world units; how far a computer's Hero or a creep one with little life runs (#868, ai-hit-step.j)
#define FLEE_HERO_LIFE 200.0f // hit points; a Hero under them has little life, whatever his maximum (0xb67e74)

/* The point `way` straight away from the attacker. Fix (#3395): a unit hit from its own spot stood, or was sent to where it
 * was; 1.29.2's runs the way it faces (0xb67dc1, ai-hit-step.j). */
static vec2_t flee_point(edict_t const *unit, edict_t const *attacker, float way) {
    vec2_t away = Vector2_sub(&unit->s.origin2, &attacker->s.origin2);
    float const len = Vector2_len(&away);
    if (!len) away = MAKE(vec2_t, cosf(unit->s.angle), sinf(unit->s.angle));
    return Vector2_mad(&unit->s.origin2, len ? way / len : way, &away);
}

/* How far the unit's weapon for this target reaches, 0 when none is for it (0xb20440). */
float S_AttackRangeOn(edict_t const *unit, edict_t const *target) {
    if (!S_UnitWeaponsOn(unit)) return 0;
    unitAttack_t const *weapon = S_AttackWeapon(unit, target);
    return weapon->targetsAllowed & G_TargetFlagForType(G_UnitTargetType(target)) ? weapon->range : 0;
}

/* A Hero with little life, who runs far when a computer or the creeps have him. An image of one steps as any unit. */
bool S_HeroRunsFar(edict_t const *unit) {
    return G_UnitIsHero(unit) && !(unit->aiflags & AI_ILLUSION) &&
        (unit->health.value < FLEE_HERO_LIFE || unit->health.value < unit->health.max_value * BOT_FLEE_HERO_FRACTION);
}

/* A computer's unit and a creep step out of the attacker's reach, under a Move order to its range and
 * FLEE_STEP_MARGIN straight away from it (guard-flight.j, creep-flee.j, ai-hit-step.j). */
bool S_FleeStep(edict_t *unit, edict_t const *attacker, vec2_t *point) {
    *point = flee_point(unit, attacker, S_HeroRunsFar(unit) ? FLEE_HERO_RUN : !S_UnitWeaponsOn(attacker) ? FLEE_RUN :
        S_AttackRangeOn(attacker, unit) + FLEE_STEP_MARGIN);
    return unit_issueorder(unit, "move", point);
}

/* The order 1.29.2 gives a hit unit that does not retaliate: to the point FLEE_RUN straight away from its attacker, "attack"
 * (a held unit, attack_answer_hit; one that cannot fight back) or a worker's "move". True when the order is taken. */
bool S_AttackHitBack(edict_t *target, edict_t const *attacker, cstring_t order) {
    vec2_t const point = flee_point(target, attacker, FLEE_RUN);
    return unit_issueorder(target, order, &point);
}

/* Fix (#2139): a creep went for an invulnerable enemy, and ran from a Gryphon Rider as a player's unit does. 1.29.2's
 * takes the step and stands at its end for good. */
static bool creep_flee(edict_t *unit, edict_t const *attacker) {
    vec2_t point;
    return unit->s.player == PLAYER_NEUTRAL_AGGRESSIVE && S_FleeStep(unit, attacker, &point);
}

/* Fix (#3395): a unit of a computer whose script runs, a Footman hit by a Gryphon Rider, ran as a player's does. It steps as a
 * creep, unless the script has released it with RemoveGuardPosition (0xb67e43). */
static bool scripted_flee(edict_t *unit, edict_t const *attacker) {
    return level.bots[unit->s.player].vm && !G_BotGuardRemoved(unit) && G_BotFleeStep(unit, attacker);
}

/* Whether a hit can send the unit anywhere (0xb65920). UnitData canFlee 0 (Obsidian Statue) never runs. Fix (#2139): nor does
 * a unit under a net, roots or Purge's pause (net-hit.j); ours took the order and ran on the spot, from the net's own throw as
 * well. Nor one that is stunned, asleep, paused or on Hold Position, nor one that does not see its attacker. */
bool S_HitMovesUnit(edict_t const *unit, edict_t const *attacker) {
    return unit->data.UnitData && unit->data.UnitData->canFlee && S_UnitCanTranslate(unit) &&
        !G_UnitHasFlag(unit, UNIT_FLAG_PAUSED) && !unit->orders->holding_position && S_SpellCasterSees(unit, attacker);
}

/* A unit with nothing to answer a hit with runs from the enemy that hit it: the hit's retaliation, when T_Damage finds
 * no weapon that can reach the attacker (#1580). Measured in 1.29.2 (tools/parity/probes/flee-distance.j, flee-sight.j,
 * flee-cases.j, flee-order.j): an idle Footman without Aatk was given the Attack order of S_AttackHitBack, to the
 * point 300 straight away from the hitter (one point-order event, 851983, its current order until it stood there), whether the
 * hitter stood 100 or 700 away, and an armed one hit by a Gryphon Rider ran the same; one hit from beyond its sight at
 * night stood, unless a fog modifier showed it the hitter; a unit walking under a move order kept its move, and one on
 * Hold Position stood. The caller has checked the unit was idle and the attacker an enemy. True when the unit runs. */
bool S_AttackFleeHit(edict_t *unit, edict_t *attacker) {
    if (!S_HitMovesUnit(unit, attacker) || S_SpellIsChanneling(unit) || S_SpellIsCasting(unit)) return false;
    return G_BotFleeGuard(unit, attacker) || scripted_flee(unit, attacker) || creep_flee(unit, attacker) ||
        S_AttackHitBack(unit, attacker, G_UnitIsWorker(unit) ? "move" : "attack");
}

/* Fix (#3001): an idle worker fought back. 1.29.2's answers only another worker's hit and runs from any other as an
 * unarmed unit does, but under a Move order (idle-worker-hit.j); from out of sight it is hit and stands. "Worker" is
 * the class, so UnitAddType makes one on either side. On Hold Position it strikes back, and so it does while it is held
 * where it is (net-hit.j, #2139). */
bool S_WorkerYields(edict_t const *unit, edict_t const *attacker) {
    return G_UnitIsWorker(unit) && !G_UnitIsWorker(attacker) && unit->currentmove &&
        unit->currentmove->think == ai_stand && !S_UnitIsBound(unit);
}

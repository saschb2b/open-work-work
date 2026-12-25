/*
 * s_ai_crowd.c -- the head count of 1.29.2's computer before an area spell, a figurine or a scroll (0xba8420).
 *
 * It takes every living unit whose edge lies in the circle, leaves Ancients out and tells friends (its own and its allies')
 * from enemies. An enemy that nothing can hurt is no enemy here, and a unit that a script has just removed is gone, though its
 * edict stays until the frame ends.
 */
#include "ai/bot_units.h"
#include "skills/s_ai_crowd.h"
#include "skills/s_skills.h"

#define AI_UNIT_TYPE_ANCIENT 19 // handle value; UNIT_TYPE_ANCIENT, whom no count of the computer's has

aiCrowd_t S_AICrowd(edict_t *unit, vec2_t const *at, float radius, bool immune) {
    aiCrowd_t crowd = { 0 };
    FILTER_BOT_UNITS(ent, ent->inuse && S_SpellIsAliveTarget(ent) && !G_IsDeferredFree(ent) && S_SpellInArea(ent, at, radius) &&
                     !G_UnitHasClassification(ent, AI_UNIT_TYPE_ANCIENT) && (immune || !S_UnitSpellImmune(ent))) {
        if (!S_SpellIsEnemy(unit, ent)) {
            crowd.friends++;
            continue;
        }
        if (S_UnitInvulnerable(ent)) continue;
        crowd.enemies++;
        crowd.ground += G_UnitTargetType(ent) != TARG_AIR;
        crowd.moving += G_UnitIsMoving(ent) && !G_UnitHasFlag(ent, UNIT_FLAG_PAUSED);
        crowd.armed += unit_has_attack(ent) && !G_UnitIsWorker(ent);
        crowd.buildings += G_UnitIsStructure(ent);
        crowd.asleep += G_UnitIsSleeping(ent) || unit_hasstatusstate(ent, WC3_STATUS_STATE_SLEEPING | WC3_STATUS_STATE_STUNNED);
    }
    return crowd;
}

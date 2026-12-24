/*
 * s_damage_point.c - UnitDamagePoint: a script's damage to every unit round a point, at once or after a delay.
 */
#include "s_skills.h"

/* Who UnitDamagePoint hits: 1.29.2 (0x4aeea0 -> 0x6eb640) enumerates with the target mask its "_" default names,
 * 0xfdd1f00e: ground, air and structure units that are alive and vulnerable, of every owner, the source included
 * (self, player, allies, neutral, enemies). Wards, items and destructables are not in it. A unit counts when its
 * collision circle reaches the radius, as for weapon splash. */
static void damage_point_hit(scriptDamage_t const *dmg, vec2_t const *at, float radius) {
    uint32_t const kinds = WC3_TARGET_FLAG_GROUND | WC3_TARGET_FLAG_AIR | WC3_TARGET_FLAG_STRUCTURE;
    FILTER_EDICTS(other, other->inuse && other->unit_state && !M_IsDead(other) && !S_UnitInvulnerable(other) &&
                  (G_TargetFlagForType(G_UnitTargetType(other)) & kinds) &&
                  Vector2_distance(&other->s.origin2, at) - MAX(0.0f, other->collision) <= radius)
        S_ScriptDamageNear(other, dmg);
}

/* A delay above 0 waits as 1.29.2's delayed area damage (0x6ec000) does: the targets are the ones at the point
 * when the delay ends. */
void G_ScriptDamagePoint(scriptDamagePoint_t const *hit) {
    edict_t *ent;
    damagePoint_t *job;
    if (hit->delay <= 0.0f) {
        damage_point_hit(&hit->dmg, &hit->at, hit->radius);
        return;
    }
    /* G_Spawn is NULL with the edict table full (issue #493); G_AddDamagePoint wrote through it. */
    if (!(ent = G_Spawn())) {
        fprintf(stderr, "WC3 UnitDamagePoint: no edict for the %.1f second delay; the hit is dropped\n", hit->delay);
        return;
    }
    job = G_AddDamagePoint(ent);
    *job = (damagePoint_t){ .component = job->component, .fire_ms = level.time + (uint32_t)(hit->delay * 1000.0f),
        .source_spawn_time = hit->dmg.source ? hit->dmg.source->spawn_time : 0, .atk = hit->dmg.atk,
        .dtype = hit->dmg.dtype, .radius = hit->radius, .amount = hit->dmg.amount };
    ent->owner = hit->dmg.source;
    ent->s.origin2 = hit->at;
    ent->svflags |= SVF_NOCLIENT;
    ent->think = damage_point_think;
}

/* The source is the damage's source only while it is the same unit; a reused slot deals it without one. */
void damage_point_think(edict_t *ent) {
    damagePoint_t const *job = G_GetDamagePoint(ent);
    edict_t *src = ent->owner;
    assert(job); /* the thinker is created with its record */
    if (level.time < job->fire_ms) return;
    if (src && (!src->inuse || src->spawn_time != job->source_spawn_time)) src = NULL;
    scriptDamage_t const dmg = { .source = src, .amount = job->amount, .atk = job->atk, .dtype = job->dtype };
    damage_point_hit(&dmg, &ent->s.origin2, job->radius);
    G_FreeEdict(ent);
}

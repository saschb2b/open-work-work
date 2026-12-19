/*
 * g_hm_state.c - PROTOTYPE for issue #2936 (host migration), never to be merged.
 *
 * HM_STATE lines on stderr when a save is written and when one has been read: every unit's place, life, mana, order and
 * progress, every player's resources, every script timer. tools/research/hand.py compares the old host's lines with
 * the next host's, which are written before its first frame.
 */
#include "../g_local.h"

void G_HmState(cstring_t when) {
    uint32_t units = 0, timers = 0;
    if (!getenv("HM_STATE")) return; /* the save timings must not count the dump */
    FOR_LOOP(i, globals.num_edicts) {
        edict_t const *e = &g_edicts[i];
        if (!e->inuse || !e->unit_state) continue;
        edict_t const *target = G_GetIssuedOrderTarget(e);
        construction_t const *c = G_GetConstruction(e);
        research_t const *r = G_GetResearch(e);
        uint32_t const xp = (uint32_t)e->unit_state->hero.xp;
        uint32_t ready = 0;
        FOR_LOOP(k, MAX_UNIT_COOLDOWNS) ready += e->unit_state->cooldowns[k].code ? 1u : 0u;
        fprintf(stderr, "HM_STATE %s unit %u %.4s p=%u x=%.3f y=%.3f z=%.3f a=%.4f hp=%.3f mp=%.3f order=%u target=%d queue=%u "
                "build=%.3f research=%.3f xp=%u cooldowns=%u\n", when, (unsigned)i, (cstring_t)&e->class_id, (unsigned)e->s.player,
                e->s.origin.x, e->s.origin.y, e->s.origin.z, e->s.angle, e->health.value, e->mana.value,
                (unsigned)G_GetCurrentOrderId(e), target ? (int)target->s.number : -1,
                (unsigned)(e->orders ? e->orders->queue.count : 0), c ? c->progress : -1, r ? r->progress : -1,
                (unsigned)xp, (unsigned)ready);
        units++;
    }
    FOR_LOOP(i, MAX_PLAYERS) {
        uint32_t const *s = game.clients[i].ps.stats;
        fprintf(stderr, "HM_STATE %s player %u gold=%u lumber=%u food=%u/%u\n", when, (unsigned)i, (unsigned)s[PLAYERSTATE_RESOURCE_GOLD],
                (unsigned)s[PLAYERSTATE_RESOURCE_LUMBER], (unsigned)s[PLAYERSTATE_RESOURCE_FOOD_USED], (unsigned)s[PLAYERSTATE_RESOURCE_FOOD_CAP]);
    }
    FOR_LOOP(i, level.num_timers) {
        gtimer_t const *t = &level.timers[i];
        if (!t->running) continue;
        fprintf(stderr, "HM_STATE %s timer %u remaining=%llu duration=%llu periodic=%u paused=%u\n", when, (unsigned)i,
                (unsigned long long)t->remaining, (unsigned long long)t->duration, t->periodic, t->paused);
        timers++;
    }
    fprintf(stderr, "HM_STATE %s end t=%u units=%u timers=%u\n", when, (unsigned)level.time, (unsigned)units, (unsigned)timers);
}

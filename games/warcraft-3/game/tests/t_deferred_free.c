/*
 * t_deferred_free.c — a unit RemoveUnit queued for the end of the tick and that another lifecycle path (a thinker in
 * G_RunEntities, a death) frees first leaves the queue without disturbing the other queued removals. Legion TD Mega
 * 3.44 crashed in G_FreeEdict about three minutes in when the freed unit was the last one queued.
 */
#ifdef BZ_TESTS

#include "test.h"
#include "../g_local.h"

/* Helpers defined in t_utils.c */
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);

TEST(wc3_deferred_free, freeing_the_last_queued_unit_keeps_the_others_queued) {
    edict_t *first, *last;

    G_ResetDeferredFrees();
    reset_entities();
    first = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 0, 0);
    last = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 256, 0);
    G_DeferFreeEdict(first);
    G_DeferFreeEdict(last);
    G_FreeEdict(last);
    T_ASSERT(!last->inuse);
    T_ASSERT(G_IsDeferredFree(first));
    G_RunDeferredFrees();
    T_ASSERT(!first->inuse);
}

TEST(wc3_deferred_free, freeing_the_only_queued_unit_empties_the_queue) {
    edict_t *unit, *later;

    G_ResetDeferredFrees();
    reset_entities();
    unit = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 0, 0);
    G_DeferFreeEdict(unit);
    G_FreeEdict(unit);
    T_ASSERT(!unit->inuse);
    later = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 256, 0);
    G_DeferFreeEdict(later);
    T_ASSERT(G_IsDeferredFree(later));
    G_RunDeferredFrees();
    T_ASSERT(!later->inuse);
}

#endif

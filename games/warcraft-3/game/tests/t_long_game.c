/*
 * t_long_game.c - limits that long unit-spawning games (Footmen Frenzy, Line Tower Wars) used to run into:
 * timer and trigger slots, per-unit event registrations, per-unit record pools, the point-order waypoint ring and
 * the area index. docs/games/warcraft-3/performance.md ("Long spawn games").
 */
#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
bool run_test_jass(cstring_t src);

#define FOOTMAN MAKEFOURCC('h','f','o','o')

/* GUI "Wait (game-time)" creates and destroys a timer each time; 5000 of them used to exhaust the 4096 slots. */
TEST(wc3_long_game, destroyed_timers_are_reused) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  local timer t\n"
        "  loop\n"
        "    exitwhen i >= 5000\n"
        "    set t = CreateTimer()\n"
        "    call BJassAssert(t != null, \"CreateTimer must keep working\")\n"
        "    call TimerStart(t, 1.0, false, null)\n"
        "    call DestroyTimer(t)\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "endfunction\n"));
    T_ASSERT(level.num_timers <= MAX_TIMERS);
}

TEST(wc3_long_game, a_timer_is_reused_only_after_a_grace_period) {
    gtimer_t *first, *second, *third;
    uint32_t generation;

    setup_test_world();
    level.time = 1000;
    first = G_AllocJassTimer();
    T_NOT_NULL(first);
    G_TimerDestroy(first);
    generation = first->generation;
    second = G_AllocJassTimer();
    T_ASSERT(second != first); /* destroyed just now: a stale handle may still be in use */
    level.time += 11000;
    third = G_AllocJassTimer();
    T_ASSERT(third == first);
    T_ASSERT(third->generation > generation); /* the old timer's pending callbacks stay invalid */
    T_ASSERT(!third->destroyed && !third->running);
}

TEST(wc3_long_game, destroying_a_timer_retires_its_expiry_registrations) {
    gtimer_t *timer;
    uint32_t live_before = 0, live_after = 0;

    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  timer expiring = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  set expiring = CreateTimer()\n"
        "  call TriggerRegisterTimerExpireEvent(t, expiring)\n"
        "endfunction\n"
        "function destroyIt takes nothing returns nothing\n"
        "  call DestroyTimer(expiring)\n"
        "endfunction\n"));
    FOR_LOOP(i, MAX_EVENTS) live_before += level.events.handlers[i].inuse &&
        level.events.handlers[i].type == EVENT_GAME_TIMER_EXPIRED;
    T_EQ(live_before, 1u);
    timer = NULL;
    FOR_LOOP(i, MAX_EVENTS) if (level.events.handlers[i].inuse &&
        level.events.handlers[i].type == EVENT_GAME_TIMER_EXPIRED) timer = level.events.handlers[i].timer;
    T_NOT_NULL(timer);
    jass_callbyname(level.vm, "destroyIt", false);
    FOR_LOOP(i, MAX_EVENTS) live_after += level.events.handlers[i].inuse &&
        level.events.handlers[i].type == EVENT_GAME_TIMER_EXPIRED;
    T_EQ(live_after, 0u);
    T_ASSERT(timer->destroyed);
}

/* Damage-detection systems create a trigger per unit and destroy it on death. */
TEST(wc3_long_game, destroyed_triggers_are_reused_once_the_table_is_full) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  local trigger t\n"
        "  loop\n"
        "    exitwhen i >= 5000\n"
        "    set t = CreateTrigger()\n"
        "    call BJassAssert(t != null, \"CreateTrigger must keep working\")\n"
        "    call DestroyTrigger(t)\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "endfunction\n"));
    T_ASSERT(level.num_triggers <= MAX_TRIGGERS);
}

TEST(wc3_long_game, a_freed_unit_takes_its_event_registrations_along) {
    edict_t *unit;
    uint32_t live = 0;

    setup_test_world();
    unit = alloc_test_unit(FOOTMAN, 0, 0);
    T_NOT_NULL(unit);
    FOR_LOOP(i, 3) {
        event_t *event = G_MakeEvent(EVENT_UNIT_DAMAGED);
        T_NOT_NULL(event);
        G_SetEventSubject(event, unit);
    }
    FOR_LOOP(i, MAX_EVENTS) live += level.events.handlers[i].inuse && level.events.handlers[i].subject == unit;
    T_EQ(live, 3u);
    G_FreeEdict(unit);
    live = 0;
    FOR_LOOP(i, MAX_EVENTS) live += level.events.handlers[i].inuse && level.events.handlers[i].subject == unit;
    T_EQ(live, 0u);
}

/* Every unit owns a food ledger, every archer a Shadowmeld record; 2048 of either used to abort the game
 * ("WC3 pool food exhausted", "WC3 pool shadowmeld exhausted"). */
TEST(wc3_long_game, per_unit_records_never_run_out_before_edicts) {
    edict_t *units[3000];
    uint32_t made = 0;

    setup_test_world();
    FOR_LOOP(i, 3000) {
        units[i] = G_Spawn();
        if (!units[i]) break;
        T_NOT_NULL(G_AddFood(units[i]));
        T_NOT_NULL(G_AddShadowMeld(units[i])); /* every Night Elf archer has one */
        made++;
    }
    T_EQ(made, 3000u);
    FOR_LOOP(i, made) G_FreeEdict(units[i]);
}

/* A wave ordered to one point holds one waypoint, so the ring is not wrapped within a wave. */
TEST(wc3_long_game, point_orders_to_one_spot_share_a_waypoint) {
    vec2_t const spot = { 512.0f, -256.0f }, other = { 0.0f, 128.0f };
    edict_t *first, *again, *elsewhere;
    uint32_t cursor;

    setup_test_world();
    first = Waypoint_addShared(&spot);
    cursor = level.waypoints.cursor;
    FOR_LOOP(i, 2000) {
        again = Waypoint_addShared(&spot);
        T_ASSERT(again == first);
    }
    T_EQ(level.waypoints.cursor, cursor);
    elsewhere = Waypoint_addShared(&other);
    T_ASSERT(elsewhere != first);
    T_EQ(first->s.origin.x, spot.x);
    T_EQ(first->s.origin.y, spot.y);
}

/* Finished effects are reclaimed near the edict cap, so a stale effect handle can name a slot a unit reuses. */
TEST(wc3_long_game, destroy_effect_never_touches_a_unit) {
    edict_t *unit;

    setup_test_world();
    unit = alloc_test_unit(FOOTMAN, 64, 64);
    T_NOT_NULL(unit);
    G_DestroyEffect(unit);
    T_ASSERT(unit->inuse);
    T_ASSERT(!(unit->svflags & SVF_DEADMONSTER));
}

static uint32_t long_game_rng = 12345;
static float long_game_random(float lo, float hi) {
    long_game_rng = long_game_rng * 1103515245u + 12345u;
    return lo + (hi - lo) * (float)((long_game_rng >> 8) & 0xffff) / 65535.0f;
}

static bool long_game_touches(edict_t const *ent, box2_t const *area) {
    return !(ent->bounds.min.x > area->max.x || ent->bounds.min.y > area->max.y ||
             ent->bounds.max.x < area->min.x || ent->bounds.max.y < area->min.y);
}

/* The loose grid must return exactly what a full scan finds, including entities wider than a cell. */
TEST(wc3_long_game, area_grid_matches_a_full_scan) {
    edict_t *spawned[600], *found[1024];
    uint32_t count = 0;

    setup_test_world();
    FOR_LOOP(i, 600) {
        edict_t *ent = G_Spawn();
        if (!ent) break;
        ent->s.origin.x = long_game_random(-3000.0f, 3000.0f);
        ent->s.origin.y = long_game_random(-3000.0f, 3000.0f);
        ent->collision = i % 50 == 0 ? long_game_random(150.0f, 600.0f) : long_game_random(0.0f, 60.0f);
        gi.LinkEntity(ent);
        spawned[count++] = ent;
    }
    T_EQ(count, 600u);
    FOR_LOOP(q, 200) {
        float const cx = long_game_random(-3500.0f, 3500.0f), cy = long_game_random(-3500.0f, 3500.0f);
        float const r = q % 10 == 0 ? long_game_random(500.0f, 2000.0f) : long_game_random(10.0f, 300.0f);
        box2_t const area = { { cx - r, cy - r }, { cx + r, cy + r } };
        uint32_t const got = gi.BoxEdicts(&area, found, 1024, NULL);
        uint32_t expected = 0;
        FOR_LOOP(i, count) {
            bool listed = false;
            if (!long_game_touches(spawned[i], &area)) continue;
            expected++;
            FOR_LOOP(k, got) listed |= found[k] == spawned[i];
            T_ASSERT(listed);
        }
        FOR_LOOP(k, got) {
            bool ours = false;
            FOR_LOOP(i, count) ours |= found[k] == spawned[i];
            if (ours) expected--; /* pre-existing world edicts may also touch the box */
        }
        T_EQ(expected, 0u);
    }
    FOR_LOOP(i, count) G_FreeEdict(spawned[i]);
}

#endif

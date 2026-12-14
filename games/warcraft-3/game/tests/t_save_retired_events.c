#ifdef BZ_TESTS

/* A load re-runs the map's main() and then takes the saved event table. A registration main() made on a unit, a
 * trigger or a timer that play later retired (G_RetireEvent) is free in the save, and its slot may hold a later
 * registration: the load must accept that (#816; a Lost Temple save 25 s in was refused). A slot main() filled that
 * the save shows free without ever retiring it still means the save is not this main()'s, and is refused. */

#include "../g_local.h"
#include "t_utils.h"
#include "shared/test.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

static cstring_t const retired_events_script =
    "globals\n"
    "  unit doomed = null\n"
    "  trigger watch = null\n"
    "endglobals\n"
    "function main takes nothing returns nothing\n"
    "  set doomed = CreateUnit(Player(0), 'hpea', 0.0, 0.0, 0.0)\n"
    "  set watch = CreateTrigger()\n"
    "  call TriggerRegisterUnitEvent(watch, doomed, EVENT_UNIT_DEATH)\n"
    "  call TriggerRegisterUnitEvent(CreateTrigger(), doomed, EVENT_UNIT_DEATH)\n"
    "endfunction\n"
    "function remove_doomed takes nothing returns nothing\n"
    "  call RemoveUnit(doomed)\n"
    "endfunction\n"
    "function register_later takes nothing returns nothing\n"
    "  call TriggerRegisterTimerEvent(watch, 30.0, false)\n"
    "endfunction\n";

/* main()'s event table, as a map reload builds it again before ReadGame, and the slots of its two death events. */
static event_t *retired_main_events(uint32_t slot[2]) {
    event_t *table = gi.MemAlloc(sizeof(level.events.handlers));
    uint32_t n = 0;
    memcpy(table, level.events.handlers, sizeof(level.events.handlers));
    slot[0] = slot[1] = MAX_EVENTS;
    FOR_LOOP(i, MAX_EVENTS) if (n < 2 && table[i].inuse && table[i].type == EVENT_UNIT_DEATH) slot[n++] = i;
    return table;
}

static bool retired_reload_and_read(event_t *table, cstring_t path) {
    bool ok;
    memcpy(level.events.handlers, table, sizeof(level.events.handlers));
    G_RebuildEventRegistryCache();
    gi.MemFree(table);
    ok = ReadGame(path);
    remove(path);
    return ok;
}

TEST(wc3_save, loads_once_play_retired_a_unit_event_main_registered) {
    cstring_t path = Test_TempPath("wc3-retired-unit-events.sav");
    event_t *table;
    uint32_t slot[2];

    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(retired_events_script));
    table = retired_main_events(slot);
    T_ASSERT(slot[1] < MAX_EVENTS);
    jass_callbyname(level.vm, "remove_doomed", false);
    G_RunDeferredFrees();
    T_ASSERT(!level.events.handlers[slot[0]].inuse);
    T_ASSERT(!level.events.handlers[slot[1]].inuse);
    /* The next registration takes the first free slot, as slot 46 of the pair 46/47 in the Lost Temple save */
    jass_callbyname(level.vm, "register_later", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(level.events.handlers[slot[0]].type, EVENT_GAME_TIMER_EXPIRED);
    T_ASSERT(WriteGame(path));

    T_ASSERT(retired_reload_and_read(table, path));
    T_ASSERT(level.events.handlers[slot[0]].inuse);
    T_EQ(level.events.handlers[slot[0]].type, EVENT_GAME_TIMER_EXPIRED);
    T_ASSERT(!level.events.handlers[slot[1]].inuse);
}

TEST(wc3_save, refuses_a_save_missing_a_main_event_it_never_retired) {
    cstring_t path = Test_TempPath("wc3-unretired-unit-events.sav");
    event_t *table;
    uint32_t slot[2];

    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(retired_events_script));
    table = retired_main_events(slot);
    T_ASSERT(slot[1] < MAX_EVENTS);
    /* A table that lost the registration without G_RetireEvent: not one this main() led to. */
    level.events.handlers[slot[1]].inuse = false;
    G_RebuildEventRegistryCache();
    T_ASSERT(WriteGame(path));

    T_ASSERT(!retired_reload_and_read(table, path));
}

#endif

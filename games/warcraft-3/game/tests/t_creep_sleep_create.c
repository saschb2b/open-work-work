#ifdef BZ_TESTS
/* #1406. In 1.29.2 a Neutral Hostile creep made at night is asleep when CreateUnit returns, and setting the clock to
 * day wakes every sleeping creep inside that same call. Measured with tools/parity/probes/creep-sleep-init.j on
 * (4)LostTemple (docs/games/warcraft-3/creep-sleep.md): at the end of main() at 0:00, 91 of its 101 Neutral Hostile
 * units and a troll made there by CreateUnit sleep. Right after the melee setup's MeleeStartingVisibility sets 8:00,
 * none do, and GetFloatGameState reads 8. Here a creep fell asleep on its first idle think 0.2 s later, and the clock
 * moved only at the next tick. */
#include "test.h"
#include "../skills/s_skills.h"

void reset_entities(void);
void setup_test_world(void);

/* Midnight on an empty map with natural sleep allowed; the fixture's Peasant row is given UnitData.canSleep. */
static void csc_scene(float hour) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[PLAYER_NEUTRAL_AGGRESSIVE].playerType = kPlayerTypeNeutral;
    game.clients[PLAYER_NEUTRAL_AGGRESSIVE].jass.no_creep_sleep = 0;
    ((UnitData_t *)G_UnitData(BZ_WC3_UNIT_PEASANT))->canSleep = true;
    G_SetTimeOfDay(hour);
    G_UpdateTimeOfDay();
}

static edict_t *csc_make(uint32_t player, float x) {
    vec2_t const at = { x, 0 };
    return unit_create(player, BZ_WC3_UNIT_PEASANT, &at, 0);
}

static void csc_restore(void) {
    ((UnitData_t *)G_UnitData(BZ_WC3_UNIT_PEASANT))->canSleep = false;
    G_SetTimeOfDay(12.0f);
    G_UpdateTimeOfDay();
    reset_entities();
    setup_test_world();
}

/* 1.29.2: UnitIsSleeping read 1 for a troll right after CreateUnit at 0:00, and for 91 of Lost Temple's camp units at
 * the end of main(). At noon it reads 0. */
TEST(wc3_creep_sleep_create, a_creep_made_at_night_is_asleep_when_createunit_returns) {
    csc_scene(0.0f);
    edict_t *creep = csc_make(PLAYER_NEUTRAL_AGGRESSIVE, 0);
    T_NOT_NULL(creep);
    T_ASSERT(creep && G_UnitIsSleeping(creep));
    csc_scene(12.0f);
    creep = csc_make(PLAYER_NEUTRAL_AGGRESSIVE, 0);
    T_ASSERT(creep && !G_UnitIsSleeping(creep));
    csc_restore();
}

/* 1.29.2: the melee setup's 8:00 woke every sleeping camp inside the call (none slept right after
 * RunInitializationTriggers) and the clock read 8 at once. They stay awake through the following ticks. */
TEST(wc3_creep_sleep_create, setting_day_wakes_sleeping_creeps_at_once) {
    csc_scene(0.0f);
    edict_t *creep = csc_make(PLAYER_NEUTRAL_AGGRESSIVE, 0);
    T_ASSERT(creep && G_UnitIsSleeping(creep));
    G_SetTimeOfDay(8.0f);
    T_FEQ(G_GetTimeOfDay(), 8.0f, 0.001f);
    T_ASSERT(creep && !G_UnitIsSleeping(creep));
    FOR_LOOP(i, 10) {
        level.time += FRAMETIME;
        G_UpdateTimeOfDay();
        G_RunEntities();
    }
    T_ASSERT(creep && !G_UnitIsSleeping(creep));
    T_ASSERT(G_GetTimeOfDay() >= 8.0f && G_GetTimeOfDay() < 8.1f);
    csc_restore();
}
#endif

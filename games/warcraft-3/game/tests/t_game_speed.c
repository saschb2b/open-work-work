#ifdef BZ_TESTS
/*
 * t_game_speed.c — Warcraft III game speed (Slow 0.6x, Normal 0.8x, Fast 1.0x) and CS_TICK_MSEC pacing (issue #308).
 *
 * Retail 1.29.2 (Warcraft III.exe 0x4a8790, 0x4c2450, 0x5ae760, table 0x10dc4fc / 5.0f) clamps speed to 0..2 with
 * multipliers 3/5 (0.6x Slow), 4/5 (0.8x Normal) and 5/5 (1.0x Fast), ignoring SetGameSpeed while MAP_LOCK_SPEED
 * is set. Each simulation tick stays FRAMETIME (100 ms) of game time while CS_TICK_MSEC paces real time per tick.
 */
#include "test.h"
#include "t_utils.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

static char gs_published_tick[32];
static uint32_t gs_published_calls;
static cstring_t gs_cvar_speed;
static uint32_t gs_game_time;

static uint32_t gs_get_time(void) { return gs_game_time; }

static void gs_capture_configstring(uint32_t index, cstring_t value) {
    if (index == CS_TICK_MSEC) {
        gs_published_calls++;
        snprintf(gs_published_tick, sizeof(gs_published_tick), "%s", value ? value : "");
    }
}

static cstring_t gs_fake_cvar(cstring_t name, cstring_t fallback) {
    if (name && !strcmp(name, "sv_game_speed") && gs_cvar_speed) return gs_cvar_speed;
    return fallback;
}

/* Advance the game by `real_ms` real-time milliseconds using the CS_TICK_MSEC cadence published by the game. */
static uint32_t gs_run_real_ms(uint32_t real_ms) {
    uint32_t ticks = 0, now = 0, next = Com_ParseTickMsec(gs_published_tick);
    while (now < real_ms) {
        now = MIN(real_ms, next);
        if (now >= next) {
            gs_game_time += FRAMETIME;
            globals.RunFrame();
            ticks++;
            next += Com_ParseTickMsec(gs_published_tick);
        }
    }
    return ticks;
}

TEST(wc3_game_speed, retail_clamping_lock_and_tick_publication) {
    void (*old_cs)(uint32_t, cstring_t) = gi.configstring;
    cstring_t (*old_cvar)(cstring_t, cstring_t) = gi.CvarString;

    gs_published_calls = 0;
    gs_published_tick[0] = '\0';
    gi.configstring = gs_capture_configstring;
    gi.CvarString = gs_fake_cvar;

    /* Startup reads sv_game_speed from the lobby/cvar (0=Slow 167ms, 1=Normal 125ms, 2=Fast 100ms). */
    gs_cvar_speed = "1";
    G_GameSpeedInitMap();
    T_EQ(level.setup.speed, 1u);
    T_STREQ(gs_published_tick, "125");
    T_EQ(G_GameSpeedTickMsec(0), 167u);
    T_EQ(G_GameSpeedTickMsec(1), 125u);
    T_EQ(G_GameSpeedTickMsec(2), 100u);

    /* JASS SetGameSpeed clamps >= 2 to 2 and respects MAP_LOCK_SPEED as retail 1.29.2 (0x4a8790 / 0x4c2450) does. */
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetGameSpeed(MAP_SPEED_SLOWEST)\n"
        "  call BJassAssert(GetGameSpeed() == MAP_SPEED_SLOWEST, \"slowest\")\n"
        "  call SetGameSpeed(MAP_SPEED_SLOW)\n"
        "  call BJassAssert(GetGameSpeed() == MAP_SPEED_SLOW, \"slow\")\n"
        "  call SetGameSpeed(MAP_SPEED_FAST)\n"
        "  call BJassAssert(GetGameSpeed() == MAP_SPEED_NORMAL, \"fast clamps to 2\")\n"
        "  call SetGameSpeed(MAP_SPEED_FASTEST)\n"
        "  call BJassAssert(GetGameSpeed() == MAP_SPEED_NORMAL, \"fastest clamps to 2\")\n"
        "  call SetMapFlag(MAP_LOCK_SPEED, true)\n"
        "  call SetGameSpeed(MAP_SPEED_SLOWEST)\n"
        "  call BJassAssert(GetGameSpeed() == MAP_SPEED_NORMAL, \"locked ignores SetGameSpeed\")\n"
        "  call SetMapFlag(MAP_LOCK_SPEED, false)\n"
        "  call SetGameSpeed(MAP_SPEED_SLOW)\n"
        "  call BJassAssert(GetGameSpeed() == MAP_SPEED_SLOW, \"unlocked accepts SetGameSpeed\")\n"
        "endfunction\n"));
    T_EQ(level.setup.speed, 1u);
    T_STREQ(gs_published_tick, "125");

    gs_cvar_speed = NULL;
    gi.configstring = old_cs;
    gi.CvarString = old_cvar;
}

/* Compare Normal (speed 1, 0.8x = 125 ms/tick) against Fast (speed 2, 1.0x = 100 ms/tick) over the same real-time
 * window for both a 1.0 s timer and a Footman's travel distance. */
TEST(wc3_game_speed, normal_vs_fast_timer_and_unit_travel_over_real_time) {
    void (*old_cs)(uint32_t, cstring_t) = gi.configstring;
    uint32_t (*old_time)(void) = gi.GetTime;
    uint8_t cells[64 * 64] = { 0 };
    float travel[3] = { 0.0f, 0.0f, 0.0f };
    uint64_t rem_at_1s[3] = { 0, 0, 0 };
    uint64_t rem_at_2s[3] = { 0, 0, 0 };
    vec2_t const goal = { 700.0f, 0.0f };

    gi.configstring = gs_capture_configstring;
    gi.GetTime = gs_get_time;
    FOR_LOOP(speed, 3) {
        reset_entities();
        setup_test_world();
        CM_SetupTestPathmap(64, 64, cells);
        CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { -1024.0f, -1024.0f }, .max = { 1024.0f, 1024.0f }));
        T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
        gs_game_time = 0;
        level.time = 0;
        level.started = true;
        G_SetGameSpeed(speed, false);
        gtimer_t *timer = G_AllocJassTimer();
        T_NOT_NULL(timer);
        if (!timer) continue;
        G_TimerStart(timer, 1000 * TIMER_TICKS_PER_MS, false, NULL);
        edict_t *unit = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 0.0f, 0.0f);
        T_NOT_NULL(unit);
        unit->svflags |= SVF_MONSTER;
        unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
        unit->movetype = MOVETYPE_STEP;
        unit->collision = 16.0f;
        unit->unitinfo.MoveSpeed = 270.0f;
        unit->s.angle = 0.0f;
        unit->s.player = 0;
        order_move(unit, Waypoint_add(&goal));

        /* 1002 real ms: Fast completes 10 ticks (1000 ms game), Normal 8 ticks (800 ms), Slow 6 ticks (600 ms). */
        gs_run_real_ms(1002);
        travel[speed] = unit->s.origin.x;
        rem_at_1s[speed] = G_TimerRemaining(timer);

        gs_run_real_ms(1000);
        rem_at_2s[speed] = G_TimerRemaining(timer);
    }

    T_EQ(rem_at_1s[2], 0u);
    T_EQ(rem_at_1s[1], 200u * TIMER_TICKS_PER_MS);
    T_EQ(rem_at_1s[0], 400u * TIMER_TICKS_PER_MS);
    T_EQ(rem_at_2s[2], 0u);
    T_EQ(rem_at_2s[1], 0u);
    T_EQ(rem_at_2s[0], 0u);

    /* Travel over 1002 real ms scales with speed: Slow (0.6x) < Normal (0.8x) < Fast (1.0x). */
    T_ASSERT(travel[2] > 100.0f);
    T_FEQ(travel[1] / travel[2], 0.8f, 0.05f);
    T_FEQ(travel[0] / travel[2], 0.6f, 0.05f);

    level.started = false;
    gi.GetTime = old_time;
    gi.configstring = old_cs;
}

/* Mid-game SetGameSpeed takes effect immediately without waiting for a map restart. */
TEST(wc3_game_speed, midgame_set_game_speed_takes_effect_immediately) {
    void (*old_cs)(uint32_t, cstring_t) = gi.configstring;
    uint32_t (*old_time)(void) = gi.GetTime;

    setup_test_world();
    gs_game_time = 0;
    level.time = 0;
    level.started = true;
    gi.configstring = gs_capture_configstring;
    gi.GetTime = gs_get_time;
    G_SetGameSpeed(2, false);
    T_STREQ(gs_published_tick, "100");
    T_ASSERT(run_test_jass(
        "function switch_slow takes nothing returns nothing\n"
        "  call SetGameSpeed(MAP_SPEED_SLOWEST)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local timer t = CreateTimer()\n"
        "  call TimerStart(t, 0.2, false, function switch_slow)\n"
        "endfunction\n"));
    gs_run_real_ms(300);
    T_EQ(level.setup.speed, 0u);
    T_STREQ(gs_published_tick, "167");

    level.started = false;
    gi.GetTime = old_time;
    gi.configstring = old_cs;
}

#endif /* BZ_TESTS */

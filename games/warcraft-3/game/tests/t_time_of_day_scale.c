#ifdef BZ_TESTS
#include "t_utils.h"

static void tcs_tick_second(void) {
    FOR_LOOP(i, 1000 / FRAMETIME) G_RunFrame();
}

static void tcs_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_time_scale, clock_uses_the_retail_script_rates) {
    setup_test_world();
    level.started = level.scriptsStarted = true;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(GetTimeOfDayScale() == 1.0, \"default clock scale\")\n"
        "  call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 10.0)\n"
        "endfunction\n"
        "function HalfRate takes nothing returns nothing\n"
        "  call SetTimeOfDayScale(0.5)\n"
        "  call BJassAssert(GetTimeOfDayScale() == 0.5, \"fractional scale reads back\")\n"
        "endfunction\n"
        "function DoubleAndZero takes nothing returns nothing\n"
        "  call SetTimeOfDayScale(2.0)\n"
        "  call SetTimeOfDayScale(0.0)\n"
        "  call BJassAssert(GetTimeOfDayScale() == 2.0, \"zero keeps the previous scale\")\n"
        "endfunction\n"
        "function Reverse takes nothing returns nothing\n"
        "  call SetTimeOfDayScale(-1.0)\n"
        "  call BJassAssert(GetTimeOfDayScale() == -1.0, \"negative scale reads back\")\n"
        "endfunction\n"
        "function SuspendClock takes nothing returns nothing\n"
        "  call SuspendTimeOfDay(true)\n"
        "  call SetTimeOfDayScale(2.0)\n"
        "  call BJassAssert(GetTimeOfDayScale() == 2.0, \"rate changes while the clock is suspended\")\n"
        "endfunction\n"
        "function ResumeClock takes nothing returns nothing\n"
        "  call SuspendTimeOfDay(false)\n"
        "endfunction\n"));
    G_UpdateTimeOfDay();
    tcs_tick_second();
    T_FEQ(G_GetTimeOfDay(), 10.05f, 0.0001f);
    tcs_call("HalfRate");
    tcs_tick_second();
    T_FEQ(G_GetTimeOfDay(), 10.075f, 0.0001f);
    tcs_call("DoubleAndZero");
    tcs_tick_second();
    T_FEQ(G_GetTimeOfDay(), 10.175f, 0.0001f);
    tcs_call("Reverse");
    tcs_tick_second();
    T_FEQ(G_GetTimeOfDay(), 10.125f, 0.0001f);
    G_SetTimeOfDay(0.025f);
    G_UpdateTimeOfDay();
    tcs_tick_second();
    T_FEQ(G_GetTimeOfDay(), 0.0f, 0.0001f);
    tcs_call("SuspendClock");
    tcs_tick_second();
    T_FEQ(G_GetTimeOfDay(), 0.0f, 0.0001f);
    tcs_call("ResumeClock");
    tcs_tick_second();
    T_FEQ(G_GetTimeOfDay(), 0.1f, 0.0001f);
    G_SetTimeOfDay(23.95f);
    G_UpdateTimeOfDay();
    tcs_tick_second();
    T_FEQ(G_GetTimeOfDay(), 0.05f, 0.0001f);
}

TEST(wc3_save, clock_scale_round_trips) {
    cstring_t save = Test_TempPath("clock-scale.bin");
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetTimeOfDayScale(-0.5)\n"
        "endfunction\n"
        "function ChangeScale takes nothing returns nothing\n"
        "  call SetTimeOfDayScale(2.0)\n"
        "endfunction\n"));
    G_SetTimeOfDay(12.0f);
    G_UpdateTimeOfDay();
    T_ASSERT(WriteGame(save));
    tcs_call("ChangeScale");
    G_UpdateTimeOfDay();
    float const step = FRAMETIME / 1000.0f * 24.0f / 480.0f;
    T_FEQ(G_GetTimeOfDay(), 12.0f + 2.0f * step, 0.0001f);
    T_ASSERT(ReadGame(save));
    G_UpdateTimeOfDay();
    T_FEQ(G_GetTimeOfDay(), 12.0f - 0.5f * step, 0.0001f);
    remove(save);
}
#endif

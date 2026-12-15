#ifdef BZ_TESTS
#include "t_utils.h"

/* #2347: hold the same hour on both sides of the phase change, including chained setters. */
static void crt_jump(float from, float to, bool night) {
    char script[512];
    snprintf(script, sizeof(script),
        "function main takes nothing returns nothing\n"
        "  call SuspendTimeOfDay(true)\n"
        "  call SetFloatGameState(GAME_STATE_TIME_OF_DAY, %.5f)\n"
        "  call SetFloatGameState(GAME_STATE_TIME_OF_DAY, %.5f)\n"
        "endfunction\n", from, to);
    T_ASSERT(run_test_jass(script));
    T_FEQ(G_GetTimeOfDay(), to, 0.000002f);
    T_EQ(G_IsNight(), night);
    G_UpdateTimeOfDay();
    T_EQ(G_IsNight(), night);
    G_SuspendTimeOfDay(false);
    G_UpdateTimeOfDay();
    T_EQ(G_IsNight(), night);
}

TEST(wc3_clock_retarget, forward_and_backward_dusk) {
    setup_test_world();
    crt_jump(17.95f, 18.00125f, false);
    crt_jump(18.05f, 18.00125f, true);
    crt_jump(12, 18.005f, true);
    crt_jump(21, 17.996f, true);
    crt_jump(21, 17.995f, false);
    crt_jump(0, 17.996f, false);
    crt_jump(0, 18, true);
}

TEST(wc3_clock_retarget, forward_and_backward_dawn) {
    setup_test_world();
    crt_jump(5.95f, 6, true);
    crt_jump(6.05f, 6, false);
    crt_jump(0, 6.00625f, false);
    crt_jump(12, 5.995f, false);
    crt_jump(12, 5.994f, true);
    crt_jump(21, 6, false);
}

TEST(wc3_clock_retarget, same_hour_retains_both_phases_across_a_save) {
    cstring_t save = Test_TempPath("clock-retarget.bin");
    setup_test_world();
    G_SuspendTimeOfDay(true);
    G_SetScriptTimeOfDay(12);
    G_SetScriptTimeOfDay(18);
    G_SetScriptTimeOfDay(18.00125f);
    G_UpdateTimeOfDay();
    T_ASSERT(!G_IsNight());
    T_ASSERT(WriteGame(save));
    G_SetScriptTimeOfDay(21);
    G_SetScriptTimeOfDay(18);
    G_SetScriptTimeOfDay(18.00125f);
    G_UpdateTimeOfDay();
    T_ASSERT(G_IsNight());
    T_ASSERT(ReadGame(save));
    T_ASSERT(!G_IsNight());
    G_SuspendTimeOfDay(false);
    G_UpdateTimeOfDay();
    T_ASSERT(!G_IsNight());
    G_UpdateTimeOfDay();
    T_ASSERT(G_IsNight());
    remove(save);
}
#endif

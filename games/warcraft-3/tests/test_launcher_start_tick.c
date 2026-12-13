/* The first frame after Play must agree on the start, even when SDL's tick is even. */
#include "test_launcher.h"
#include "client/cl_launcher_start.h"

TEST(launcher, start_guard_accepts_tick_zero_and_rollover) {
    launcherStart_t start = { 0 };
    T_ASSERT(!CL_StartRecent(start, 0, LN_START_HOLD));
    start.valid = true;
    T_ASSERT(CL_StartRecent(start, 0, LN_START_HOLD));
    T_ASSERT(!CL_StartRecent(start, LN_START_HOLD, LN_START_HOLD));
    start.tick = UINT32_MAX;
    T_ASSERT(CL_StartRecent(start, 0, LN_START_SHOW));
    T_ASSERT(!CL_StartRecent(start, LN_START_SHOW - 1, LN_START_SHOW));
}

static void LT_StartFrame(void) {
    if (!lt.starts) {
        LT_Click("Play");
        return;
    }
    T_ASSERT(LT_Find("Starting...") != NULL);
    T_ASSERT(LT_DrawnPart("Starting Warcraft III..."));
    SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT });
}

TEST(launcher, play_reports_start_on_the_same_tick) {
    PATHSTR dir;
    LT_Begin(LT_StartFrame);
    LT_Install("launcher-start-tick", true, dir);
    lt.close_on_start = false;
    Cvar_Set("data", dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.starts, 1u);
}

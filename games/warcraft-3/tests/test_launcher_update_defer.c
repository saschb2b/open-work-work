/*
 * test_launcher_update_defer.c — the launcher defers its automatic update check until after frame 1 and post-init
 * (client/cl_launcher.c, client/cl_update.c), so WinHTTP/TLS DLL loads never contend with startup on Windows.
 */
#include "test_launcher.h"

/* Frame 1 presents Play immediately; after post-init, CL_UpdateStartPending is safe to repeat and the check
 * settles cleanly without leaving looking stuck on exit. */
static void LUD_StepDefer(void) {
    updateStatus_t st;
    CL_UpdateStatus(&st);
    switch (lt.stage) {
    case 0:
        if (!LT_Find("Play")) return;
        T_EQ(lt.frames, 1u); /* frame 1 presented immediately without waiting on network or install probes */
        lt.stage++;
        break;
    case 1:
        if (lt.frames < 3u) return; /* past frame 1 post-init and frame 2 CL_UpdateStartPending */
        CL_UpdateStartPending();    /* idempotent once already started or cleared */
        if (st.looking) return;
        SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT });
        lt.stage++;
        break;
    }
}

TEST(launcher, deferred_update_check_does_not_block_frame_one) {
    PATHSTR dir;
    updateStatus_t st;
    launcherUpdateView_t view;

    /* Deferred check reports looking=true before the worker thread starts so frame 1 never flashes Offline. */
    CL_LauncherUpdateView(&(updateStatus_t){ .looking = true, .can_look = true, .current = "0.5.0" }, &view);
    T_STREQ(view.text, "v0.5.0 \xc2\xb7 Checking...");
    T_EQ(view.action, LU_NONE);
    T_ASSERT(!view.banner);

    LT_Begin(LUD_StepDefer);
    LT_Install("launcher-update-defer", true, dir);
    Cvar_Set("data", dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 2u);

    /* After launcher shutdown, pending/busy state is cleared cleanly. */
    CL_UpdateStatus(&st);
    T_ASSERT(!st.looking);
}

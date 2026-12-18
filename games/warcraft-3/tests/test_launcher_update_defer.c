/*
 * test_launcher_update_defer.c — the launcher defers its automatic update check and staggers post-init across
 * distinct frames (client/cl_launcher.c, client/cl_update.c, client/cl_statistics.c), so frame 1 stays responsive
 * and closing the launcher while network requests are in flight never hangs.
 */
#include "client/cl_statistics.h"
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
        if (lt.frames < 5u) return; /* past staggered post-init (controllers, audio, update check, stats) */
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

/* Closing on frame 1 must not synchronously open audio/controllers right after frame 1 presents. */
static void LUD_StepQuitFrameOne(void) {
    if (lt.stage == 0 && LT_Find("Play")) {
        T_EQ(lt.frames, 1u);
        T_EQ(lt.audio_init_frame, 0u);
        SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT });
        lt.stage++;
    }
}

static SDL_atomic_t lud_stats_frame;
static bool LUD_RecordStatsPost(cstring_t url, httpRequest_t *req, char err[256]) {
    (void)url, (void)req, (void)err;
    SDL_AtomicSet(&lud_stats_frame, (int)lt.frames);
    return true;
}

static bool LUD_WaitStatsPost(void) { return lt.stage == 1 && !SDL_AtomicGet(&lud_stats_frame); }

static void LUD_StepStagger(void) {
    switch (lt.stage) {
    case 0:
        if (!LT_Find("Play")) return;
        T_EQ(lt.frames, 1u);
        T_EQ(lt.audio_init_frame, 0u);
        lt.stage++;
        break;
    case 1:
        if (!SDL_AtomicGet(&lud_stats_frame)) return;
        SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT });
        lt.stage++;
        break;
    }
}

TEST(launcher, frame_one_skips_blocking_post_init_and_staggers_startup) {
    PATHSTR dir;

    /* Closing right after frame 1 skips audio/controller/network post-init completely. */
    LT_Begin(LUD_StepQuitFrameOne);
    LT_Install("launcher-quit-f1", true, dir);
    Cvar_Set("data", dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 1u);
    T_EQ(lt.audio_init_frame, 0u);

    /* Normal startup runs audio init after frame 1 and launches statistics on a later frame. */
    LT_Begin(LUD_StepStagger);
    T_ASSERT(CL_StatisticsSave(true));
    SDL_AtomicSet(&lud_stats_frame, 0);
    lt.http_post_hook = LUD_RecordStatsPost;
    lt.wait = LUD_WaitStatsPost;
    Cvar_Set("data", dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 2u);
    T_ASSERT(lt.audio_init_frame > 1u);
    T_ASSERT((uint32_t)SDL_AtomicGet(&lud_stats_frame) > lt.audio_init_frame);
}

/* Mock HTTP_PostJSON that waits either for req->cancel (cooperative) or an explicit latch (hung OS call,
 * capped at 2000 ms so a pre-fix unbounded SDL_WaitThread fails the timing assertion instead of deadlocking). */
static SDL_atomic_t lud_in_post, lud_saw_cancel, lud_ignore_cancel, lud_release, lud_post_exited;
static bool LUD_SlowPost(cstring_t url, httpRequest_t *req, char err[256]) {
    uint32_t const start = SDL_GetTicks();
    (void)url, (void)err;
    SDL_AtomicSet(&lud_in_post, 1);
    while (!SDL_AtomicGet(&lud_release) && SDL_GetTicks() - start < 2000u) {
        if (req->cancel && SDL_AtomicGet(req->cancel)) {
            SDL_AtomicSet(&lud_saw_cancel, 1);
            if (!SDL_AtomicGet(&lud_ignore_cancel)) break;
        }
        SDL_Delay(5);
    }
    SDL_AtomicSet(&lud_post_exited, 1);
    return false;
}

TEST(launcher, statistics_shutdown_cancels_promptly_and_bounds_stuck_network) {
    LT_Begin(NULL);
    T_ASSERT(CL_StatisticsSave(true));
    lt.http_post_hook = LUD_SlowPost;

    /* Cooperative cancel: CL_StatisticsShutdown signals req->cancel and returns promptly. */
    SDL_AtomicSet(&lud_in_post, 0);
    SDL_AtomicSet(&lud_saw_cancel, 0);
    SDL_AtomicSet(&lud_ignore_cancel, 0);
    SDL_AtomicSet(&lud_release, 0);
    SDL_AtomicSet(&lud_post_exited, 0);
    CL_StatisticsEvent(STATS_LAUNCHER);
    for (int i = 0; i < 500 && !SDL_AtomicGet(&lud_in_post); i++) SDL_Delay(2);
    T_EQ(SDL_AtomicGet(&lud_in_post), 1);
    uint32_t t0 = SDL_GetTicks();
    CL_StatisticsShutdown();
    uint32_t const cancel_ms = SDL_GetTicks() - t0;
    T_EQ(SDL_AtomicGet(&lud_saw_cancel), 1);
    T_ASSERT(cancel_ms < 250u);

    /* Hung OS call ignoring req->cancel: CL_StatisticsShutdown must still return within its bounded timeout. */
    SDL_AtomicSet(&lud_in_post, 0);
    SDL_AtomicSet(&lud_saw_cancel, 0);
    SDL_AtomicSet(&lud_ignore_cancel, 1);
    SDL_AtomicSet(&lud_release, 0);
    SDL_AtomicSet(&lud_post_exited, 0);
    CL_StatisticsEvent(STATS_LAUNCHER);
    for (int i = 0; i < 500 && !SDL_AtomicGet(&lud_in_post); i++) SDL_Delay(2);
    T_EQ(SDL_AtomicGet(&lud_in_post), 1);
    t0 = SDL_GetTicks();
    CL_StatisticsShutdown();
    uint32_t const hung_ms = SDL_GetTicks() - t0;
    T_EQ(SDL_AtomicGet(&lud_saw_cancel), 1);
    T_ASSERT(hung_ms < 1200u);
    /* Release the simulated hung thread cleanly so later tests and ASan see a clean shutdown. */
    SDL_AtomicSet(&lud_release, 1);
    for (int i = 0; i < 500 && !SDL_AtomicGet(&lud_post_exited); i++) SDL_Delay(2);
    T_EQ(SDL_AtomicGet(&lud_post_exited), 1);
    CL_StatisticsShutdown();
    lt.http_post_hook = NULL;
}

TEST(launcher, http_wait_budget_enforces_cancel_poll_and_deadlines) {
    bool timed_out = true;

    /* Normal wait caps at poll_ms so async cancellation checks stay responsive. */
    T_EQ(HTTP_WaitBudgetMs(100, 10000, 100, 5000, 25, &timed_out), 25u);
    T_ASSERT(!timed_out);

    /* Clamps to whichever remaining budget (total hop or per-operation) expires sooner. */
    T_EQ(HTTP_WaitBudgetMs(9990, 10000, 100, 5000, 25, &timed_out), 10u);
    T_ASSERT(!timed_out);
    T_EQ(HTTP_WaitBudgetMs(100, 10000, 4988, 5000, 25, &timed_out), 12u);
    T_ASSERT(!timed_out);

    /* Reports timeout at the exact boundary of either budget. */
    T_EQ(HTTP_WaitBudgetMs(10000, 10000, 100, 5000, 25, &timed_out), 0u);
    T_ASSERT(timed_out);
    T_EQ(HTTP_WaitBudgetMs(100, 10000, 5000, 5000, 25, &timed_out), 0u);
    T_ASSERT(timed_out);

    /* Unlimited total budget (rem_ms == 0, large downloads) still respects stall op_ms and poll_ms. */
    T_EQ(HTTP_WaitBudgetMs(60000, 0, 1000, 30000, 25, &timed_out), 25u);
    T_ASSERT(!timed_out);
    T_EQ(HTTP_WaitBudgetMs(60000, 0, 29992, 30000, 25, &timed_out), 8u);
    T_ASSERT(!timed_out);
    T_EQ(HTTP_WaitBudgetMs(60000, 0, 30000, 30000, 25, &timed_out), 0u);
    T_ASSERT(timed_out);

    /* Both budgets unlimited still wakes every poll_ms to check req->cancel. */
    T_EQ(HTTP_WaitBudgetMs(60000, 0, 60000, 0, 25, &timed_out), 25u);
    T_ASSERT(!timed_out);
}

/* F5 key-repeat events must be ignored while a real F5 press refreshes the feed without stalling the frame loop. */
static void LUD_StepManualF5(void) {
    updateStatus_t st;
    CL_UpdateStatus(&st);
    switch (lt.stage) {
    case 0:
        if (lt.frames < 5u || st.looking) return;
        LT_Feed("v1.9.0", "Manual F5 refresh");
        /* A key-repeat F5 must not start a check. */
        SDL_PushEvent(&(SDL_Event){ .key = { .type = SDL_KEYDOWN, .state = SDL_PRESSED, .repeat = 1,
                                             .keysym = { .sym = SDLK_F5 } } });
        lt.stage++;
        break;
    case 1:
        T_ASSERT(!LT_Find("Manual F5 refresh"));
        LT_Key(SDLK_F5);
        lt.stage++;
        break;
    case 2:
        if (!LT_Find("Manual F5 refresh")) return;
        T_ASSERT(!st.looking);
        CL_UpdateCancel();
        SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT });
        lt.stage++;
        break;
    }
}

TEST(launcher, manual_f5_ignores_key_repeat_and_refreshes_nonblocking) {
    PATHSTR dir;
    LT_Begin(LUD_StepManualF5);
    LT_Install("launcher-f5", true, dir);
    Cvar_Set("data", dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 3u);
    LT_Feed("v0.2.0", "One file to start");
}

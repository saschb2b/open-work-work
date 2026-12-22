/*
 * test_launcher_update_fast_fail.c - an update that fails at once still ends (#3284, client/cl_update.c). The install
 * thread can be through before the thread that started it goes on. "Downloading" was set only then, over the thread's
 * "failed", so the launcher showed a download that never ended and offered no Try Again. On CI that hung
 * launcher.chooser_offers_the_update_before_any_folder now and then.
 */
#include "test_launcher.h"

bool test_thread_first; /* tests/test_thread_first.h */

static int SDLCALL luf_nothing(void *data) { return (void)data, 0; }

SDL_Thread *Test_CreateThread(SDL_ThreadFunction fn, const char *name, void *data) {
    if (!test_thread_first) return SDL_CreateThread(fn, name, data);
    fn(data);
    return SDL_CreateThread(luf_nothing, name, NULL); /* a thread for the starter to detach */
}

/* Once the start's own look is over: an update into a root without .oww-update, whose download fails at once. */
static void LUF_Step(void) {
    updateStatus_t st;
    CL_UpdateStatus(&st);
    if (lt.stage || !LT_Chooser() || st.looking) return;
    CL_UpdateTestState(UPDATE_AVAILABLE, "0.3.0", Test_TempPath("launcher-fast-fail-root"));
    test_thread_first = true;
    Cmd_ExecuteString("update_install");
    test_thread_first = false;
    CL_UpdateStatus(&st);
    T_EQ(st.state, UPDATE_FAILED);
    T_ASSERT(st.error[0] && st.can_retry && !st.looking);
    SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT });
    lt.stage++;
}

TEST(launcher, an_update_that_fails_at_once_says_so) {
    LT_Begin(LUF_Step);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 1u);
    CL_UpdateTestState(UPDATE_NONE, "", "");
}

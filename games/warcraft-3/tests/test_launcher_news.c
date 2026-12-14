/*
 * test_launcher_news.c — the launcher's What's New (client/cl_launcher.c, client/cl_update.c): update.json from the
 * local feed (OWW_UPDATE_FEED, docs/updates.md), read again by Check. The update check is a real thread; LT_EndFrame
 * waits for it (issue #1271).
 */
#include "test_launcher.h"

/* What's New: update.json's title and entries; Release Notes opens the release's page by its tag; Check Now reads
 * update.json again. */
static void lnw_step(void) {
    switch (lt.stage) {
    case 0:
        if (!LT_Find("One file to start")) return;
        T_ASSERT(LT_Find("OPEN WORK WORK 0.2.0"));
        T_ASSERT(LT_Find("First entry") && LT_Find("Second entry"));
        T_ASSERT(LT_Click("Release Notes"));
        lt.stage++;
        break;
    case 1:
        if (!LT_Find("Check") || LT_Off("Check")) return; /* the start's look is over */
        T_STREQ(lt.url, "https://github.com/saschb2b/open-work-work/releases/tag/v0.2.0");
        LT_Feed("v0.3.0", "Second release");
        T_ASSERT(LT_Click("Check"));
        lt.stage++;
        break;
    case 2:
        if (!LT_Find("Second release")) return;
        T_ASSERT(LT_Find("OPEN WORK WORK 0.3.0"));
        Cmd_ExecuteString("launcher_quit");
        lt.stage++;
        break;
    }
}

TEST(launcher, whats_new_comes_from_update_json) {
    PATHSTR dir;
    LT_Begin(lnw_step);
    LT_Feed("v0.2.0", "One file to start");
    LT_Install("launcher-news", true, dir);
    Cvar_Set("data", dir);
    Cmd_ExecuteString("update_check"); /* this test's feed, whatever an earlier launcher read */
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 3u);
    LT_Feed("v0.2.0", "One file to start");
}

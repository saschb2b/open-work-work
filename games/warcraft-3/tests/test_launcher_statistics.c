/* Statistics are a local launcher choice. Exercise the real modal through SDL. */
#include "test_launcher.h"
#include "client/cl_statistics.h"

static SDL_atomic_t posts;
static char payload[512], destination[256];
static bool restricted;

/* The real worker calls this instead of reaching a server. Publish the result after copying the request. */
bool HTTP_PostJSON(cstring_t url, httpRequest_t *req, char err[256]) {
    if (lt.http_post_hook) return lt.http_post_hook(url, req, err);
    (void)err;
    snprintf(payload, sizeof(payload), "%s", req->json);
    snprintf(destination, sizeof(destination), "%s", url);
    restricted = req->allowed(url) && !req->allowed("https://other.invalid/api/send");
    SDL_AtomicIncRef(&posts);
    return true;
}

static void stats_decline(void) {
    if (!lt.stage) {
        T_ASSERT(LT_Find("Share usage statistics?"));
        T_ASSERT(LT_DrawnPart("umami.saschb2b.com"));
        T_ASSERT(LT_Find("No thanks") && LT_Find("Allow"));
        LT_Pad(SDL_CONTROLLER_BUTTON_START);
        LT_Key(SDLK_RETURN);
        lt.stage++;
    } else {
        T_ASSERT(!LT_Find("Share usage statistics?"));
        SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT });
    }
}

TEST(launcher, statistics_default_is_no_and_play_cannot_bypass_question) {
    PATHSTR dir, path;
    LT_Begin(stats_decline);
    SDL_AtomicSet(&posts, 0);
    FS_SetHomeDirectory(Test_TempPath("stats-home"));
    FS_ConfigPath("statistics", path, sizeof(path));
    remove(path);
    LT_Install("stats-install", true, dir);
    Cvar_Set("data", dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.starts, 0u);
    FILE *f = fopen(path, "rb");
    T_NOT_NULL(f);
    if (f) {
        T_EQ(fgetc(f), '0');
        T_EQ(fgetc(f), EOF);
        fclose(f);
    }
    T_EQ(CL_StatisticsChoice(), STATS_OFF);
    T_EQ(SDL_AtomicGet(&posts), 0);
}

/* Both runs' steps wait at stage 1 for the worker thread's post; the frames meanwhile take real time (lt.wait). */
static bool stats_unposted(void) { return lt.stage == 1 && !SDL_AtomicGet(&posts); }

static void stats_accept(void) {
    if (!lt.stage) {
        T_EQ(SDL_AtomicGet(&posts), 0);
        T_ASSERT(LT_Click("Allow"));
        lt.stage++;
    } else if (lt.stage == 1 && SDL_AtomicGet(&posts)) {
        T_ASSERT(!LT_Find("Share usage statistics?"));
        SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT });
        lt.stage++;
    }
}

static void stats_revoke(void) {
    switch (lt.stage) {
    case 0:
        T_ASSERT(!LT_Find("Share usage statistics?"));
        LT_Pad(SDL_CONTROLLER_BUTTON_Y);
        lt.stage++;
        break;
    case 1:
        if (!SDL_AtomicGet(&posts)) return;
        T_ASSERT(LT_Click("Usage statistics"));
        lt.stage++;
        break;
    case 2:
        T_ASSERT(LT_Find("Share usage statistics?"));
        LT_Key(SDLK_ESCAPE);
        lt.stage++;
        break;
    case 3:
        T_EQ(CL_StatisticsChoice(), STATS_ON);
        T_ASSERT(LT_Click("Usage statistics"));
        lt.stage++;
        break;
    case 4:
        LT_Pad(SDL_CONTROLLER_BUTTON_DPAD_LEFT);
        LT_Pad(SDL_CONTROLLER_BUTTON_A);
        lt.stage++;
        break;
    case 5:
        T_EQ(CL_StatisticsChoice(), STATS_OFF);
        LT_Key(SDLK_ESCAPE);
        LT_Pad(SDL_CONTROLLER_BUTTON_START);
        lt.stage++;
        break;
    }
}

TEST(launcher, statistics_accept_restart_and_revoke) {
    PATHSTR dir, path;
    LT_Begin(stats_accept);
    lt.wait = stats_unposted;
    SDL_AtomicSet(&posts, 0);
    FS_ConfigPath("statistics", path, sizeof(path));
    FILE *f = fopen(path, "wb");
    T_NOT_NULL(f);
    if (f) { fputs("1broken", f); fclose(f); }
    T_EQ(CL_StatisticsChoice(), STATS_UNASKED);
    LT_Install("stats-private-install", true, dir);
    Cvar_Set("data", dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(CL_StatisticsChoice(), STATS_ON);
    T_EQ(SDL_AtomicGet(&posts), 1);
    T_ASSERT(restricted);
    T_STREQ(destination, "https://umami.saschb2b.com/api/send");
    T_ASSERT(strstr(payload, "1d2ce6ba-b6ea-41ec-9252-61b364d9dc30"));
    T_ASSERT(strstr(payload, "\"name\":\"launcher-open\""));
    T_ASSERT(!strstr(payload, "stats-private-install") && !strstr(payload, "\"id\""));
    SDL_AtomicSet(&posts, 0);
    lt.step = stats_revoke;
    lt.stage = 0;
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 6u);
    T_EQ(lt.starts, 1u);
    T_EQ(SDL_AtomicGet(&posts), 1);
}

static void stats_unwritable(void) {
    if (!lt.stage) {
        T_ASSERT(LT_Click("Allow"));
        lt.stage++;
    } else if (lt.stage == 1) {
        T_ASSERT(LT_DrawnPart("Could not save. Sharing is off"));
        T_ASSERT(LT_Click("Continue"));
        lt.stage++;
    } else {
        T_ASSERT(!LT_Find("Share usage statistics?"));
        T_ASSERT(LT_Chooser());
        SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT });
    }
}

TEST(launcher, statistics_unwritable_answer_keeps_sharing_off_and_setup_accessible) {
    PATHSTR path;
    LT_Begin(stats_unwritable);
    SDL_AtomicSet(&posts, 0);
    FS_SetHomeDirectory(Test_TempPath("stats-blocked"));
    FS_ConfigPath("statistics", path, sizeof(path));
    T_ASSERT(FS_CreateDirectoryPath(path)); /* a directory cannot be replaced with a file */
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(CL_StatisticsChoice(), STATS_UNASKED);
    T_EQ(SDL_AtomicGet(&posts), 0);
}

TEST(launcher, statistics_game_observes_saved_permission) {
    LT_Begin(NULL);
    SDL_AtomicSet(&posts, 0);
    CL_StatisticsEvent(STATS_GAME);
    T_ASSERT(CL_StatisticsSave(true));
    CL_StatisticsEvent(STATS_LOCAL);
    for (int i = 0; i < 1000 && !SDL_AtomicGet(&posts); i++) SDL_Delay(1);
    T_ASSERT(CL_StatisticsSave(false));
    CL_StatisticsEvent(STATS_REMOTE);
    CL_StatisticsShutdown();
    T_EQ(SDL_AtomicGet(&posts), 1);
    T_ASSERT(strstr(payload, "\"url\":\"/game\",\"name\":\"local-session\""));
}

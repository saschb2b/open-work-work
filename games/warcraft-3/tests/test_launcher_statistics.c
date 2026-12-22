/* Statistics are a local launcher choice. Exercise the real modal through SDL. */
#include "test_launcher.h"
#include "client/cl_statistics.h"

#define STATS_SENT_MAX 4 // requests a test keeps; an open sends two

static SDL_atomic_t posts;
static struct { char payload[512], agent[128]; } sent[STATS_SENT_MAX]; /* in the order the worker sent them */
static char destination[256];
static bool restricted, withdraw; /* withdraw: the player turns sharing off while the first request is under way */

/* The real worker calls this instead of reaching a server. Publish the result after copying the request. */
bool HTTP_PostJSON(cstring_t url, httpRequest_t *req, char err[256]) {
    if (lt.http_post_hook) return lt.http_post_hook(url, req, err);
    (void)err;
    int const at = SDL_AtomicGet(&posts);
    if (at < STATS_SENT_MAX) {
        snprintf(sent[at].payload, sizeof(sent[at].payload), "%s", req->json);
        snprintf(sent[at].agent, sizeof(sent[at].agent), "%s", req->agent ? req->agent : "");
    }
    snprintf(destination, sizeof(destination), "%s", url);
    restricted = req->allowed(url) && !req->allowed("https://other.invalid/api/send");
    if (withdraw) CL_StatisticsSave(false);
    SDL_AtomicIncRef(&posts);
    return true;
}

/* Send one event with sharing on and wait until the worker sent want requests and had time for one too many. */
static void stats_share(statsEvent_t event, int want) {
    SDL_AtomicSet(&posts, 0);
    memset(sent, 0, sizeof(sent));
    T_ASSERT(CL_StatisticsSave(true));
    CL_StatisticsEvent(event);
    for (int i = 0; i < 1000 && SDL_AtomicGet(&posts) < want; i++) SDL_Delay(1);
    SDL_Delay(20);
    CL_StatisticsShutdown();
    T_EQ(SDL_AtomicGet(&posts), want);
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

/* Both runs' steps wait at stage 1 for the worker thread's two posts, the launcher's page and its event; the frames
 * meanwhile take real time (lt.wait). */
static bool stats_unposted(void) { return lt.stage == 1 && SDL_AtomicGet(&posts) < 2; }

static void stats_accept(void) {
    if (!lt.stage) {
        T_EQ(SDL_AtomicGet(&posts), 0);
        T_ASSERT(LT_Click("Allow"));
        lt.stage++;
    } else if (lt.stage == 1 && SDL_AtomicGet(&posts) == 2) {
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
        if (SDL_AtomicGet(&posts) < 2) return;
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
    T_EQ(SDL_AtomicGet(&posts), 2);
    T_ASSERT(restricted);
    T_STREQ(destination, "https://umami.saschb2b.com/api/send");
    FOR_LOOP(i, 2) {
        T_ASSERT(strstr(sent[i].payload, "1d2ce6ba-b6ea-41ec-9252-61b364d9dc30"));
        T_ASSERT(!strstr(sent[i].payload, "stats-private-install") && !strstr(sent[i].payload, "\"id\""));
    }
    T_ASSERT(strstr(sent[1].payload, "\"name\":\"launcher-open\""));
    SDL_AtomicSet(&posts, 0);
    lt.step = stats_revoke;
    lt.stage = 0;
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 6u);
    T_EQ(lt.starts, 1u);
    T_EQ(SDL_AtomicGet(&posts), 2);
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
    T_ASSERT(strstr(sent[0].payload, "\"url\":\"/game\",\"name\":\"local-session\""));
}

/* Umami's Overview leaves out a visit without a page view, so with named events alone it read 0 visitors while the
 * Events tab filled. The launcher and the game each post their page when they open; what happens in them does not. */
TEST(launcher, statistics_opening_posts_a_page_view_before_its_event) {
    static struct { statsEvent_t event; cstring_t page, name; } const opens[] = {
        { STATS_LAUNCHER, "\"url\":\"/launcher\"}}", "\"url\":\"/launcher\",\"name\":\"launcher-open\"" },
        { STATS_GAME, "\"url\":\"/game\"}}", "\"url\":\"/game\",\"name\":\"game-open\"" },
    };
    static statsEvent_t const inside[] = { STATS_PLAY, STATS_EDITOR, STATS_LOCAL, STATS_REMOTE, STATS_REPLAY };
    LT_Begin(NULL);
    FOR_LOOP(i, sizeof(opens) / sizeof(*opens)) {
        stats_share(opens[i].event, 2);
        T_ASSERT(strstr(sent[0].payload, "{\"type\":\"event\"") && strstr(sent[0].payload, opens[i].page));
        T_ASSERT(!strstr(sent[0].payload, "\"name\"") && !strstr(sent[0].payload, "\"data\""));
        T_ASSERT(strstr(sent[1].payload, opens[i].name) && strstr(sent[1].payload, "\"version\":\"" BZ_VERSION "\""));
    }
    FOR_LOOP(i, sizeof(inside) / sizeof(*inside)) {
        stats_share(inside[i], 1);
        T_ASSERT(strstr(sent[0].payload, "\"name\""));
    }
}

/* A page view has no data, so filtering Umami's Overview by the events' version finds nobody. By page title it works, so
 * every request has the version there. */
TEST(launcher, statistics_every_request_is_titled_with_the_version) {
    LT_Begin(NULL);
    for (int event = STATS_LAUNCHER; event <= STATS_REPLAY; event++) {
        int const want = event == STATS_LAUNCHER || event == STATS_GAME ? 2 : 1;
        stats_share((statsEvent_t)event, want);
        FOR_LOOP(i, want) T_ASSERT(strstr(sent[i].payload, "\"title\":\"Open Work Work " BZ_VERSION "\""));
    }
}

/* Umami takes address and User-Agent together for a visitor: with the version in it, each update counted the same
 * player again. It answers 200 and records nothing for a bot, which "Mozilla/5.0 OpenWorkWork" is to it. */
TEST(launcher, statistics_agent_names_the_system_and_never_the_version) {
    LT_Begin(NULL);
    stats_share(STATS_GAME, 2);
    T_ASSERT(!strncmp(sent[0].agent, "Mozilla/5.0 (", 13));
    cstring_t const tail = strchr(sent[0].agent, ')');
    T_STREQ(tail ? tail : "", ") OpenWorkWork");
    T_STREQ(sent[1].agent, sent[0].agent);
}

/* The page view and its event are two requests: a No between them holds the second back. */
TEST(launcher, statistics_opening_stops_when_sharing_ends_after_its_page_view) {
    LT_Begin(NULL);
    withdraw = true;
    stats_share(STATS_GAME, 1);
    withdraw = false;
    T_EQ(CL_StatisticsChoice(), STATS_OFF);
}

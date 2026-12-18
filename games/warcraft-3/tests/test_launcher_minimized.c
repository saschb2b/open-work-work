/*
 * test_launcher_minimized.c - "Start the game directly" (cl_launcher 0): a plain start runs the game at once and keeps
 * the launcher minimized beside it, so updates and settings stay in reach (client/cl_launcher.c,
 * client/cl_launcher_minimized.c). It went past the launcher before, and nothing ever said a release was out (#2893).
 */
#include <string.h>

#include "test_launcher.h"

static cstring_t const lm_set[] = { "openwarcraft3", "-tft", "+set", "r_vsync", "1" };

static void LM_Begin(ltStep_t step, string_t dir) {
    LT_Begin(step);
    LT_Install("launcher-minimized", true, dir);
    Cvar_Set("data", dir);
    Cvar_Set("cl_launcher", "0");
    lt.close_on_start = false, lt.running_game = 1;
}

/* The game runs: the launcher stays, minimized. It ends with nothing to say: the launcher goes with it. */
static void LM_StepCloses(void) {
    switch (lt.stage) {
    case 0:
        if (lt.frames < 20) return;
        T_EQ(lt.starts, 1u);
        T_EQ(lt.state, WINDOW_MINIMIZED);
        lt.running_game = 0;
        lt.stage++;
        break;
    }
}

TEST(launcher, direct_start_minimizes_the_launcher_and_closes_it_with_the_game) {
    PATHSTR dir;
    char want[MAX_PATHLEN + 64];
    LM_Begin(LM_StepCloses, dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 1u);
    T_EQ(lt.renderer_inits, 1u);
    T_EQ(lt.init_flags, (uint32_t)VID_HIDDEN); /* nothing flashes up before it is minimized */
    T_EQ(lt.state, WINDOW_MINIMIZED);
    snprintf(want, sizeof(want), "-play -data %s -tft", dir);
    T_STREQ(lt.args, want);

    /* The command line's other words reach the game, as they did when this process became it; the edition once. */
    LM_Begin(LM_StepCloses, dir);
    Cvar_Set("fs_expansion", "1");
    T_EQ(LT_Run(5, (cstring_t *)lm_set), LAUNCH_QUIT);
    snprintf(want, sizeof(want), "-play -data %s -tft +set r_vsync 1", dir);
    T_STREQ(lt.args, want);

    /* A platform that starts no second process plays in this one, as before. */
    LM_Begin(NULL, dir);
    lt.fail_start = true;
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_PLAY);
    T_EQ(lt.renderer_inits, 0u);
    T_STREQ(Cvar_String("fs_expansion", ""), "1");
}

/* The player opens it while the game runs: it is theirs, and stays after the game. */
static void LM_StepOpened(void) {
    switch (lt.stage) {
    case 0:
        if (lt.frames < 5) return;
        CL_LauncherEvent(&(SDL_Event){ .window = { .type = SDL_WINDOWEVENT, .event = SDL_WINDOWEVENT_RESTORED } });
        lt.state = WINDOW_NORMAL, lt.running_game = 0, lt.frames = 5;
        lt.stage++;
        break;
    case 1:
        if (lt.frames < 40) return;
        T_ASSERT(LT_Find("Reign of Chaos") != NULL);
        T_EQ(lt.starts, 1u);
        SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT });
        lt.stage++;
        break;
    }
}

/* The game fails: the launcher comes up and says so. */
static void LM_StepFailed(void) {
    switch (lt.stage) {
    case 0:
        if (lt.frames < 5) return;
        lt.running_game = 0, lt.fail_pending = true, lt.fail_code = 3;
        lt.stage++;
        break;
    case 1:
        if (!LT_DrawnPart("Warcraft III exited with an error (code 3)")) return;
        T_EQ(lt.state, WINDOW_NORMAL);
        SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT });
        lt.stage++;
        break;
    }
}

TEST(launcher, direct_start_keeps_a_launcher_the_player_opened_or_a_failed_game_needs) {
    PATHSTR dir;
    LM_Begin(LM_StepOpened, dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 2u);
    LM_Begin(LM_StepFailed, dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 2u);
}

/* What the minimized launcher does once its game ended, for each updater state: it waits for a look under way, comes
 * up for a release it has not come up for yet or a failed update, and else closes. */
TEST(launcher, minimized_launcher_comes_up_once_for_each_release) {
    updateStatus_t const look = { .looking = true, .can_look = true, .current = "0.5.0" };
    updateStatus_t const newest = { .answered = true, .can_look = true, .current = "0.5.0" };
    updateStatus_t const offline = { .can_look = true, .current = "0.5.0" };
    updateStatus_t const off = { .can_look = true, .current = "0.5.0", .skipped = "cl_update_check is 0" };
    updateStatus_t const found = { .state = UPDATE_AVAILABLE, .can_install = true, .version = "0.6.0",
                                   .current = "0.5.0" };
    updateStatus_t const loading = { .state = UPDATE_DOWNLOADING, .version = "0.6.0", .current = "0.5.0" };
    updateStatus_t const failed = { .state = UPDATE_FAILED, .current = "0.5.0", .error = "no space" };
    T_EQ(CL_LauncherAfterGame(&look, ""), LA_WAIT);
    T_EQ(CL_LauncherAfterGame(&newest, ""), LA_CLOSE);
    T_EQ(CL_LauncherAfterGame(&offline, ""), LA_CLOSE);
    T_EQ(CL_LauncherAfterGame(&off, ""), LA_CLOSE);
    T_EQ(CL_LauncherAfterGame(&found, ""), LA_OPEN);
    T_EQ(CL_LauncherAfterGame(&found, "0.5.1"), LA_OPEN);
    T_EQ(CL_LauncherAfterGame(&found, "0.6.0"), LA_CLOSE); /* closed before: declined */
    T_EQ(CL_LauncherAfterGame(&loading, "0.6.0"), LA_OPEN); /* closing would stop it */
    T_EQ(CL_LauncherAfterGame(&failed, "0.6.0"), LA_OPEN);
}

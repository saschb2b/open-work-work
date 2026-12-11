/*
 * test_launcher_steam_deck.c - Steam Deck Game Mode launcher optimizations (client/cl_launcher_pad.c):
 * pausing background 3D rendering while a launched child runs in Game Mode, and navigating dialogs with the left stick.
 */

#include "test_launcher.h"

static void SD_Axis(SDL_GameControllerAxis axis, int16_t value, uint32_t ts) {
    SDL_PushEvent(&(SDL_Event){ .caxis = { .type = SDL_CONTROLLERAXISMOTION, .timestamp = ts,
                                           .axis = (uint8_t)axis, .value = value } });
}

TEST(launcher, game_mode_skips_background_draw_while_child_runs) {
    /* Minimized skips everywhere. */
    T_ASSERT(CL_LauncherShouldSkipDraw(true, false, false, false));
    /* Steam Deck Game Mode pauses 3D drawing behind a running child when focus moves to the game. */
    T_ASSERT(CL_LauncherShouldSkipDraw(false, true, true, true));
    /* Focused Game Mode, desktop mode, or no running child keeps drawing. */
    T_ASSERT(!CL_LauncherShouldSkipDraw(false, false, true, true));
    T_ASSERT(!CL_LauncherShouldSkipDraw(false, true, false, true));
    T_ASSERT(!CL_LauncherShouldSkipDraw(false, true, true, false));
}

/* Open Settings with Y, ignore small stick drift, tilt left stick down to Music, toggle it with A, and close. */
static void SD_StepLeftStickSettings(void) {
    switch (lt.stage) {
    case 0:
        if (!LT_Find("Play")) return;
        LT_Pad(SDL_CONTROLLER_BUTTON_Y);
        lt.stage++;
        break;
    case 1:
        if (!LT_Find("Settings")) return;
        SD_Axis(SDL_CONTROLLER_AXIS_LEFTY, 4000, 1000);  /* below deadzone: stays on row 0 */
        SD_Axis(SDL_CONTROLLER_AXIS_LEFTY, 26000, 1050); /* tilts down onto Music (row 1) */
        SD_Axis(SDL_CONTROLLER_AXIS_LEFTY, 0, 1100);     /* back to neutral */
        LT_Pad(SDL_CONTROLLER_BUTTON_A);                 /* toggles cl_launcher_music 1 -> 0 */
        LT_Pad(SDL_CONTROLLER_BUTTON_B);                 /* closes Settings */
        lt.stage++;
        break;
    case 2:
        if (LT_Find("Settings")) return;
        T_STREQ(Cvar_String("cl_launcher", ""), "1");
        T_STREQ(Cvar_String("cl_launcher_music", ""), "0");
        SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT });
        lt.stage++;
        break;
    }
}

TEST(launcher, left_stick_navigates_settings_and_ignores_drift) {
    PATHSTR dir;
    LT_Begin(SD_StepLeftStickSettings);
    LT_Install("launcher-stick", true, dir);
    Cvar_Set("data", dir);
    Cvar_Set("cl_launcher", "1");
    Cvar_Set("cl_launcher_music", "1");
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 3u);
}

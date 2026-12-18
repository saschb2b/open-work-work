/*
 * test_launcher_audio.c - quiet launcher ambience, attenuated startup greeting and click sounds, smooth music
 * fade-in, mixer sync with saved Sound options, and the top-bar 1-click mute toggle button (client/cl_launcher.c,
 * client/cl_launcher_skin.c, games/warcraft-3/share/config.cfg).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_launcher.h"

extern PATHSTR test_sound_played;
extern float test_sound_volume;

/* Left click at window pixels x, y through SDL's event queue. */
static void LA_ClickAt(int x, int y) {
    SDL_PushEvent(&(SDL_Event){ .motion = { .type = SDL_MOUSEMOTION, .x = x, .y = y } });
    SDL_PushEvent(&(SDL_Event){ .button = { .type = SDL_MOUSEBUTTONDOWN, .button = SDL_BUTTON_LEFT,
                                            .state = SDL_PRESSED, .clicks = 1, .x = x, .y = y } });
}

/* Muted startup (cl_launcher_music 0): startup greeting, music and button clicks all stay silent. */
static void LA_StepMutedStartup(void) {
    switch (lt.stage) {
    case 0:
        if (lt.frames < 35u || !LT_Find("Play")) return; /* past SKIN_START_GAP (400 ms) */
        T_STREQ(test_sound_played, "");
        T_STREQ(lt.music_playlist, "");
        T_ASSERT(LT_Click("Reign of Chaos"));
        lt.stage++;
        break;
    case 1:
        T_EQ(lt.sound_plays, 0u);
        SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT });
        lt.stage++;
        break;
    }
}

TEST(launcher, muted_startup_silences_greeting_and_clicks) {
    PATHSTR dir;
    LT_Begin(LA_StepMutedStartup);
    LT_Install("launcher-muted-start", true, dir);
    Cvar_Set("cl_launcher_music", "0");
    Cvar_Set("cl_launcher_skin_music", "Fixture\\Tft.mp3");
    Cvar_Set("cl_launcher_skin_start_sound", "Fixture\\Work.wav");
    Cvar_Set("cl_launcher_skin_click", "GlueScreenClick");
    test_sound_played[0] = '\0';
    Cvar_Set("data", dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 2u);
    Cvar_Set("cl_launcher_skin_music", "");
    Cvar_Set("cl_launcher_skin_start_sound", "");
    Cvar_Set("cl_launcher_skin_click", "");
}

/* Unmuted startup: greeting plays at cl_launcher_skin_start_volume (0.2), music plays at quiet ambient gain (0.14 ->
 * 17/127) with >= 1000 ms fade-in, mixer mirrors player's saved Sound options, clicks play attenuated (0.35), and
 * regaining focus or switching editions fades music back in smoothly. */
static void LA_StepAttenuatedAndFade(void) {
    switch (lt.stage) {
    case 0:
        if (!LT_Find("Play") || !test_sound_played[0]) return;
        T_STREQ(test_sound_played, "Fixture\\Work.wav");
        T_FEQ(test_sound_volume, 0.2f, 0.001f);
        T_STREQ(lt.music_playlist, "Fixture\\Tft.mp3");
        T_EQ(lt.music_volume, 17); /* 0.14 of 127: quiet background ambience */
        T_ASSERT(lt.music_fade_ms >= 1000 && lt.music_fade_ms <= 1500);
        T_ASSERT(lt.mix_sets > 0u);
        T_FEQ(lt.mix.master, 0.6f, 0.001f);
        T_FEQ(lt.mix.bus[S_BUS_EFFECTS], 0.5f, 0.001f);
        T_FEQ(lt.mix.bus[S_BUS_INTERFACE], 0.4f, 0.001f); /* s_uivolume (0.8) * s_volume (0.5) */
        lt.music_fade_ms = -1;
        T_ASSERT(LT_Click("Reign of Chaos"));
        lt.stage++;
        break;
    case 1:
        if (strcmp(lt.music_playlist, "Fixture\\Roc.mp3")) return;
        T_EQ(lt.sound_plays, 1u);
        T_FEQ(lt.sound_click_volume, 0.35f, 0.001f);
        T_ASSERT(lt.music_fade_ms >= 1000 && lt.music_fade_ms <= 1500);
        CL_LauncherEvent(&(SDL_Event){ .window = { .type = SDL_WINDOWEVENT, .event = SDL_WINDOWEVENT_FOCUS_LOST } });
        lt.stage++;
        break;
    case 2:
        if (lt.music_playlist[0]) return; /* stopped while unfocused */
        lt.music_fade_ms = -1;
        CL_LauncherEvent(&(SDL_Event){ .window = { .type = SDL_WINDOWEVENT, .event = SDL_WINDOWEVENT_FOCUS_GAINED } });
        lt.stage++;
        break;
    case 3:
        if (strcmp(lt.music_playlist, "Fixture\\Roc.mp3")) return;
        T_ASSERT(lt.music_fade_ms >= 1000 && lt.music_fade_ms <= 1500);
        SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT });
        lt.stage++;
        break;
    }
}

TEST(launcher, greeting_clicks_and_music_respect_attenuation_mix_and_fade_in) {
    static cstring_t const vars[][2] = {
        { "cl_launcher_skin_music_v0", "Fixture\\Roc.mp3" },
        { "cl_launcher_skin_music_v1", "Fixture\\Tft.mp3" },
        { "cl_launcher_skin_music_volume", "0.14" },
        { "cl_launcher_skin_start_sound", "Fixture\\Work.wav" },
        { "cl_launcher_skin_start_volume", "0.2" },
        { "cl_launcher_skin_click", "GlueScreenClick" },
        { "cl_launcher_skin_click_volume", "0.35" },
        { "s_mastervolume", "0.6" },
        { "s_volume", "0.5" },
        { "s_uivolume", "0.8" },
    };
    PATHSTR dir;
    LT_Begin(LA_StepAttenuatedAndFade);
    LT_Install("launcher-audio-atten", true, dir);
    FOR_LOOP(i, sizeof(vars) / sizeof(*vars)) Cvar_Set(vars[i][0], vars[i][1]);
    test_sound_played[0] = '\0';
    Cvar_Set("data", dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 4u);
    FOR_LOOP(i, sizeof(vars) / sizeof(*vars)) Cvar_Set(vars[i][0], i >= 7 ? "1" : "");
}

/* Top-bar mute button beside Change Folder: mouse hover tooltip, 1-click toggle (silent on mute, subtle click on
 * unmute), Settings sync, keyboard focus + M shortcut, gamepad D-pad + A toggle, and config persistence. */
static void LA_StepMuteToggle(void) {
    ltText_t const *change = LT_Find("Change Folder");
    switch (lt.stage) {
    case 0:
        if (!change || !LT_Find("Play") || !lt.music_playlist[0]) return;
        {
            int const mx = (int)((change->rect.x + change->rect.w + SETUP_PX(16 + 10 + 18)) / look.px);
            int const my = (int)((change->rect.y + LT_LINE_H * 0.5f) / look.px);
            LT_Move(mx, my);
        }
        lt.stage++;
        break;
    case 1:
        if (!LT_Find("Mute launcher audio (M)")) return;
        {
            int const mx = (int)((change->rect.x + change->rect.w + SETUP_PX(16 + 10 + 18)) / look.px);
            int const my = (int)((change->rect.y + LT_LINE_H * 0.5f) / look.px);
            lt.sound_plays = 0;
            LA_ClickAt(mx, my);
        }
        lt.stage++;
        break;
    case 2:
        T_STREQ(Cvar_String("cl_launcher_music", ""), "0");
        T_EQ(lt.sound_plays, 0u); /* muting goes silent immediately without a click blast */
        T_STREQ(lt.music_playlist, "");
        T_ASSERT(LT_Find("Unmute launcher audio (M)") != NULL);
        LT_Pad(SDL_CONTROLLER_BUTTON_Y); /* open Settings to confirm sync */
        lt.stage++;
        break;
    case 3:
        if (!LT_Find("Settings")) return;
        LT_Pad(SDL_CONTROLLER_BUTTON_DPAD_DOWN); /* Music row */
        LT_Pad(SDL_CONTROLLER_BUTTON_A);         /* toggle back to 1 */
        LT_Pad(SDL_CONTROLLER_BUTTON_B);         /* close Settings */
        lt.stage++;
        break;
    case 4:
        if (LT_Find("Settings")) return;
        T_STREQ(Cvar_String("cl_launcher_music", ""), "1");
        T_ASSERT(lt.sound_plays >= 1u); /* unmuting gave subtle audio confirmation */
        T_STREQ(lt.music_playlist, "Fixture\\Tft.mp3");
        T_ASSERT(lt.music_fade_ms >= 1000 && lt.music_fade_ms <= 1500);
        LT_Key(SDLK_m); /* M shortcut mutes again */
        lt.stage++;
        break;
    case 5:
        T_STREQ(Cvar_String("cl_launcher_music", ""), "0");
        T_STREQ(lt.music_playlist, "");
        /* Keyboard navigation from Play -> RoC -> Change Folder -> Mute shows focus tooltip and toggles via Enter. */
        LT_Key(SDLK_UP), LT_Key(SDLK_UP), LT_Key(SDLK_RIGHT), LT_Key(SDLK_RIGHT);
        lt.stage++;
        break;
    case 6:
        if (!LT_Find("Unmute launcher audio (M)")) return; /* keyboard focus also names the icon button */
        LT_Key(SDLK_RETURN);
        lt.stage++;
        break;
    case 7:
        T_STREQ(Cvar_String("cl_launcher_music", ""), "1");
        LT_Pad(SDL_CONTROLLER_BUTTON_A); /* gamepad A toggles back to muted while focused */
        lt.stage++;
        break;
    case 8:
        T_STREQ(Cvar_String("cl_launcher_music", ""), "0");
        SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT });
        lt.stage++;
        break;
    }
}

TEST(launcher, top_bar_mute_button_toggles_and_syncs_with_settings) {
    PATHSTR dir;
    char config[MAX_PATHLEN], text[8192] = "";
    FILE *f;
    LT_Begin(LA_StepMuteToggle);
    LT_Install("launcher-mute-toggle", true, dir);
    snprintf(config, sizeof(config), "%s", Test_TempPath("launcher-mute-config.cfg"));
    remove(config);
    Cvar_Set("config", config);
    Cvar_Set("cl_launcher_skin_music_v1", "Fixture\\Tft.mp3");
    Cvar_Set("cl_launcher_skin_click", "GlueScreenClick");
    Cvar_Set("cl_launcher_skin_click_volume", "0.35");
    Cvar_Set("data", dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 9u);
    if ((f = fopen(config, "rb"))) text[fread(text, 1, sizeof(text) - 1, f)] = '\0', fclose(f);
    T_ASSERT(strstr(text, "seta cl_launcher_music \"0\"") != NULL);
    Cvar_Set("config", "");
    Cvar_Set("cl_launcher_skin_music_v1", "");
    Cvar_Set("cl_launcher_skin_click", "");
    Cvar_Set("cl_launcher_skin_click_volume", "");
}

/* Shipped Warcraft III launcher config defaults: keep PeonYes3.wav greeting, tune music, start and click levels down. */
TEST(launcher, wc3_config_defaults_keep_quiet_ambience_and_greeting) {
    FILE *f = fopen("games/warcraft-3/share/config.cfg", "rb");
    T_ASSERT(f != NULL);
    char buf[16384] = "";
    size_t const n = fread(buf, 1, sizeof(buf) - 1, f);
    buf[n] = '\0';
    fclose(f);
    T_ASSERT(strstr(buf, "set cl_launcher_skin_start_sound \"Units\\\\Orc\\\\Peon\\\\PeonYes3.wav\"") != NULL);
    T_ASSERT(strstr(buf, "set cl_launcher_skin_music_volume \"0.14\"") != NULL);
    T_ASSERT(strstr(buf, "set cl_launcher_skin_start_volume \"0.2\"") != NULL);
    T_ASSERT(strstr(buf, "set cl_launcher_skin_click_volume \"0.35\"") != NULL);
}

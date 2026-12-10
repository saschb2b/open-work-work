/*
 * test_launcher_behavior.c - runtime behavior and ergonomics of the desktop launcher (client/cl_launcher.c,
 * client/cl_setup.c, client/cl_launcher_skin.c): title-bar double-click maximize/restore, click-outside modal
 * dismissal, Shift+Tab navigation, live child-process status and early crash notices, silent disabled clicks,
 * Ctrl+Q quit, stale hover clearing on leave/focus loss, and mid-session install folder skin reload.
 */
#include <string.h>

#include "test_launcher.h"

/* A left mouse click (single or double) at window pixels x, y, through SDL's queue. */
static void LB_ClickAt(int x, int y, uint8_t clicks) {
    SDL_PushEvent(&(SDL_Event){ .motion = { .type = SDL_MOUSEMOTION, .x = x, .y = y } });
    SDL_PushEvent(&(SDL_Event){ .button = { .type = SDL_MOUSEBUTTONDOWN, .button = SDL_BUTTON_LEFT,
                                            .state = SDL_PRESSED, .clicks = clicks, .x = x, .y = y } });
}

static void LB_KeyMod(SDL_Keycode sym, uint16_t mod) {
    SDL_PushEvent(&(SDL_Event){ .key = { .type = SDL_KEYDOWN, .state = SDL_PRESSED,
                                         .keysym = { .sym = sym, .mod = mod } } });
}

/* Title-bar double-click toggles Maximize and Restore; double-clicking below the title bar does not. */
static void LB_StepTitleDoubleClick(void) {
    switch (lt.stage) {
    case 0:
        if (!LT_Find("Play")) return;
        T_EQ(lt.state, WINDOW_NORMAL);
        LB_ClickAt(200, 20, 2);
        lt.stage++;
        break;
    case 1:
        if (lt.state != WINDOW_MAXIMIZED) return;
        LB_ClickAt(200, 20, 2);
        lt.stage++;
        break;
    case 2:
        if (lt.state != WINDOW_NORMAL) return;
        LB_ClickAt(640, 240, 2); /* page body: must not toggle maximize */
        lt.stage++;
        break;
    case 3:
        T_EQ(lt.state, WINDOW_NORMAL);
        SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT });
        lt.stage++;
        break;
    }
}

TEST(launcher, title_bar_double_click_toggles_maximize) {
    PATHSTR dir;
    LT_Begin(LB_StepTitleDoubleClick);
    LT_Install("launcher-dblclick", true, dir);
    Cvar_Set("data", dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 4u);
}

/* Settings modal: Shift+Tab wraps backward from the first row onto Done, and clicking the dimmed backdrop closes it. */
static void LB_StepSettingsModal(void) {
    switch (lt.stage) {
    case 0:
        if (!LT_Find("Play")) return;
        LT_Pad(SDL_CONTROLLER_BUTTON_Y);
        lt.stage++;
        break;
    case 1:
        if (!LT_Find("Settings")) return;
        LB_KeyMod(SDLK_TAB, KMOD_LSHIFT); /* wraps from Start the game directly -> Done */
        LT_Key(SDLK_RETURN);
        lt.stage++;
        break;
    case 2:
        if (LT_Find("Settings")) return;
        T_STREQ(Cvar_String("cl_launcher", ""), "1");
        LT_Pad(SDL_CONTROLLER_BUTTON_Y);
        lt.stage++;
        break;
    case 3:
        if (!LT_Find("Settings")) return;
        LB_ClickAt(40, 120, 1); /* dimmed backdrop below the title bar, outside the modal */
        lt.stage++;
        break;
    case 4:
        if (LT_Find("Settings")) return;
        T_STREQ(Cvar_String("cl_launcher", ""), "1");
        T_STREQ(Cvar_String("cl_launcher_music", ""), "1");
        SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT });
        lt.stage++;
        break;
    }
}

TEST(launcher, settings_click_outside_and_shift_tab) {
    PATHSTR dir;
    LT_Begin(LB_StepSettingsModal);
    LT_Install("launcher-settings-ux", true, dir);
    Cvar_Set("data", dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 5u);
}

/* Install Chooser backdrop click: returns to the page when an install is chosen; never quits on first run. */
static void LB_StepChooserBack(void) {
    switch (lt.stage) {
    case 0:
        if (LT_Click("Change Folder")) lt.stage++;
        break;
    case 1:
        if (!LT_Chooser()) return;
        LB_ClickAt(40, 120, 1);
        lt.stage++;
        break;
    case 2:
        if (LT_Chooser() || !LT_Find("Play")) return;
        SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT });
        lt.stage++;
        break;
    }
}

static void LB_StepChooserFirstRun(void) {
    switch (lt.stage) {
    case 0:
        if (!LT_Chooser()) return;
        LB_ClickAt(40, 120, 1);
        lt.stage++;
        break;
    case 1:
        T_ASSERT(LT_Chooser()); /* backdrop click must not quit when there is no install to return to */
        LT_Pad(SDL_CONTROLLER_BUTTON_B);
        lt.stage++;
        break;
    }
}

TEST(launcher, chooser_click_outside_back_vs_first_run) {
    PATHSTR dir;
    LT_Begin(LB_StepChooserBack);
    LT_Install("launcher-chooser-back", true, dir);
    Cvar_Set("data", dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 3u);

    LT_Begin(LB_StepChooserFirstRun);
    Cvar_Set("data", "");
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 2u);
}

/* Running child-process status and early non-zero exit notice: crash clears "Starting...", running shows live state,
 * and switching editions clears the stale error notice. */
static void LB_StepProcessStatus(void) {
    switch (lt.stage) {
    case 0:
        if (LT_Click("Play")) lt.stage++;
        break;
    case 1:
        if (!LT_DrawnPart("Warcraft III is starting in its own window.")) return;
        T_ASSERT(LT_Find("Starting...") != NULL);
        lt.fail_pending = true;
        lt.fail_editor = false;
        lt.fail_code = 2;
        lt.stage++;
        break;
    case 2:
        if (!LT_DrawnPart("Warcraft III exited with an error (code 2). Check the log.")) return;
        T_ASSERT(LT_Find("Play") != NULL);
        lt.running_game = 1;
        lt.stage++;
        break;
    case 3:
        if (!LT_DrawnPart("Warcraft III is running.")) return;
        lt.running_editor = 1;
        lt.stage++;
        break;
    case 4:
        if (!LT_DrawnPart("Warcraft III and the editor are running.")) return;
        T_ASSERT(LT_Click("Reign of Chaos"));
        lt.stage++;
        break;
    case 5:
        if (LT_DrawnPart("exited with an error")) return;
        SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT });
        lt.stage++;
        break;
    }
}

TEST(launcher, running_process_status_and_early_crash_notice) {
    PATHSTR dir;
    LT_Begin(LB_StepProcessStatus);
    LT_Install("launcher-proc-status", true, dir);
    lt.close_on_start = false;
    lt.editor = true;
    Cvar_Set("data", dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 6u);
}

/* Clicking a disabled or already-selected edition stays silent; Ctrl+Q closes the launcher cleanly. */
static void LB_StepSilentDisabledAndQuit(void) {
    switch (lt.stage) {
    case 0:
        if (!LT_Find("Play")) return;
        T_ASSERT(LT_Off("The Frozen Throne"));
        T_ASSERT(LT_Click("The Frozen Throne")); /* disabled */
        T_ASSERT(LT_Click("Reign of Chaos"));    /* already active */
        lt.stage++;
        break;
    case 1:
        T_EQ(lt.sound_plays, 0u);
        LB_KeyMod(SDLK_q, KMOD_LCTRL);
        lt.stage++;
        break;
    }
}

TEST(launcher, disabled_click_is_silent_and_ctrl_q_quits) {
    PATHSTR dir;
    LT_Begin(LB_StepSilentDisabledAndQuit);
    LT_Install("launcher-silent-disabled", false, dir);
    Cvar_Set("cl_launcher_skin_click", "GlueScreenClick");
    Cvar_Set("data", dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 2u);
    Cvar_Set("cl_launcher_skin_click", "");
}

/* Leaving the window or losing focus clears stale hover tooltips immediately. */
static void LB_StepLeaveClearsHover(void) {
    switch (lt.stage) {
    case 0:
        if (!LT_Find("Play")) return;
        LT_Move(LT_WINDOW_W - 20, 20); /* over Close window button */
        lt.stage++;
        break;
    case 1:
        if (!LT_Find("Close")) return;
        CL_LauncherEvent(&(SDL_Event){ .window = { .type = SDL_WINDOWEVENT, .event = SDL_WINDOWEVENT_LEAVE } });
        lt.stage++;
        break;
    case 2:
        T_ASSERT(!LT_Find("Close"));
        LT_Move(LT_WINDOW_W - 20, 20);
        lt.stage++;
        break;
    case 3:
        if (!LT_Find("Close")) return;
        CL_LauncherEvent(&(SDL_Event){ .window = { .type = SDL_WINDOWEVENT, .event = SDL_WINDOWEVENT_FOCUS_LOST } });
        lt.stage++;
        break;
    case 4:
        T_ASSERT(!LT_Find("Close"));
        SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT });
        lt.stage++;
        break;
    }
}

TEST(launcher, leave_and_focus_loss_clear_stale_hover_tooltip) {
    PATHSTR dir;
    LT_Begin(LB_StepLeaveClearsHover);
    LT_Install("launcher-leave-hover", true, dir);
    Cvar_Set("data", dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 5u);
}

/* Switching from a RoC-only install to a RoC+TFT install reloads the skin and enables TFT accent/edition. */
TEST(launcher, folder_switch_reloads_skin_and_tft_archives) {
    PATHSTR dir_roc, dir_tft;
    wc3Data_t roc_data = { 0 }, tft_data = { 0 };
    LT_Begin(NULL);
    LT_Install("launcher-switch-roc", false, dir_roc);
    LT_Install("launcher-switch-tft", true, dir_tft);
    T_ASSERT(WC3Data_Probe(dir_roc, &roc_data) && !roc_data.tft);
    T_ASSERT(WC3Data_Probe(dir_tft, &tft_data) && tft_data.tft);
    Cvar_Set("cl_launcher_theme", "");
    Cvar_Set("cl_launcher_skin_accent_v0", "168 112 32");
    Cvar_Set("cl_launcher_skin_accent_v1", "36 110 176");

    CL_SkinLoad(&roc_data);
    color32_t const roc_acc = CL_SkinAccent();
    T_EQ(roc_acc.r, 168u);
    T_EQ(roc_acc.g, 112u);
    T_EQ(roc_acc.b, 32u);

    /* Switching to the TFT folder must reload skin.archives and activate TFT (not early-return on skin.wc3). */
    CL_SkinLoad(&tft_data);
    color32_t const tft_acc = CL_SkinAccent();
    T_EQ(tft_acc.r, 36u);
    T_EQ(tft_acc.g, 110u);
    T_EQ(tft_acc.b, 176u);

    CL_SkinUnload();
    Cvar_Set("cl_launcher_skin_accent_v0", "");
    Cvar_Set("cl_launcher_skin_accent_v1", "");
}

/* Loading a RoC+TFT install directly into RoC skips loading TFT first, and repeating the active edition is a no-op. */
TEST(launcher, skin_load_edition_avoids_redundant_switch) {
    PATHSTR dir;
    wc3Data_t data = { 0 };
    LT_Begin(NULL);
    LT_Install("launcher-direct-roc", true, dir);
    T_ASSERT(WC3Data_Probe(dir, &data) && data.tft);
    Cvar_Set("cl_launcher_theme", "");
    Cvar_Set("cl_launcher_skin_accent_v0", "168 112 32");
    Cvar_Set("cl_launcher_skin_accent_v1", "36 110 176");

    CL_SkinLoadEdition(&data, false);
    color32_t const roc_acc = CL_SkinAccent();
    T_EQ(roc_acc.r, 168u);
    T_EQ(roc_acc.g, 112u);
    T_EQ(roc_acc.b, 32u);
    T_FEQ(CL_SkinTransition(), 0.0f, 0.001f);

    /* Calling CL_SkinEdition with the already-shown edition must not restart the transition veil. */
    CL_SkinEdition(false);
    T_FEQ(CL_SkinTransition(), 0.0f, 0.001f);

    /* Switching to TFT triggers the transition and updates the accent. */
    CL_SkinEdition(true);
    T_ASSERT(CL_SkinTransition() > 0.0f);
    color32_t const tft_acc = CL_SkinAccent();
    T_EQ(tft_acc.r, 36u);
    T_EQ(tft_acc.g, 110u);
    T_EQ(tft_acc.b, 176u);

    CL_SkinUnload();
    Cvar_Set("cl_launcher_skin_accent_v0", "");
    Cvar_Set("cl_launcher_skin_accent_v1", "");
}

/* HiDPI desktop scaling (e.g. 2880x1920 at 200% / Xft.dpi 192): scales the 720p base height by the desktop UI scale
 * so fonts and controls match native desktop size instead of shrinking to half size, while clamping to 90% of area. */
TEST(launcher, hidpi_desktop_scale_sizes_window_for_readability) {
    static struct { size2_t area; float scale; bool fill; size2_t want; } const cases[] = {
        { { 2880, 1856 }, 2.0f, false, { 2560, 1440 } }, /* 2880x1920 laptop at 200%: 1280x720 logical */
        { { 3840, 2112 }, 2.0f, false, { 2560, 1440 } }, /* 4K at 200%: 1280x720 logical */
        { { 2560, 1400 }, 1.5f, false, { 1920, 1080 } }, /* 1440p at 150%: 1280x720 logical */
        { { 1920, 1040 }, 2.0f, false, { 1664, 936 } },  /* 1080p at 200%: clamped to 90% height */
        { { 2880, 1856 }, 0.5f, false, { 1649, 928 } },  /* below 1.0 clamps to 1.0 */
        { { 1280, 800 }, 2.0f, true, { 1280, 800 } },    /* Game Mode fills screen regardless */
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        size2_t const got = CL_LauncherWindowSizeScaled(cases[i].area, cases[i].scale, cases[i].fill);
        T_EQ(got.width, cases[i].want.width);
        T_EQ(got.height, cases[i].want.height);
    }
}

/*
 * test_launcher_cursor.c - launcher cursor smoothness and high-refresh-rate pacing (client/cl_launcher.c,
 * client/cl_launcher_skin.c, client/cl_launcher_pad.c): hardware OS cursor capture via re.CaptureCursor,
 * r_cursor 0 opt-out, unfocused fallback never dragging a 10 FPS software cursor, and display-refresh-rate pacing.
 */
#include <string.h>

#include "test_launcher.h"

static struct {
    uint32_t draw_calls;
    uint32_t capture_calls;
    uint32_t last_ref_h;
    bool provide_image;
} lc;

static bool LC_DrawCursor(drawCursor_t const *cursor) {
    (void)cursor;
    lc.draw_calls++;
    return true;
}

static bool LC_CaptureCursor(cursorImage_t *out) {
    lc.capture_calls++;
    lc.last_ref_h = out->ref_height;
    if (!lc.provide_image) return false;
    out->width = 4, out->height = 4, out->hot_x = 1, out->hot_y = 1;
    memset(out->pixels, 255, 4u * 4u * 4u);
    return true;
}

/* When r_cursor is 0 or the launcher is unfocused (idle at 10 FPS), the launcher must keep the OS cursor and must not
 * draw a software GL cursor over the window. When focused with r_cursor 1 and no hardware cursor, it tries
 * re.CaptureCursor once and falls back to re.DrawCursor while focused. */
static void LC_StepNativeAndUnfocused(void) {
    switch (lt.stage) {
    case 0:
        if (!LT_Find("Play")) return;
        LT_Move(400, 300);
        lt.stage++;
        break;
    case 1:
        /* r_cursor is 0: neither hardware capture nor software GL cursor runs. */
        T_EQ(lc.capture_calls, 0u);
        T_EQ(lc.draw_calls, 0u);
        Cvar_Set("r_cursor", "1");
        CL_LauncherEvent(&(SDL_Event){ .window = { .type = SDL_WINDOWEVENT, .event = SDL_WINDOWEVENT_FOCUS_LOST } });
        LT_Move(420, 310);
        lt.stage++;
        break;
    case 2:
        /* Capture attempted once for the scaled reference height; unfocused window must not draw a 10 FPS GL cursor. */
        T_EQ(lc.capture_calls, 1u);
        T_EQ(lc.last_ref_h, 1440u); /* 720 * 2.0 HiDPI display scale */
        T_EQ(lc.draw_calls, 0u);
        CL_LauncherEvent(&(SDL_Event){ .window = { .type = SDL_WINDOWEVENT, .event = SDL_WINDOWEVENT_FOCUS_GAINED } });
        LT_Move(440, 320);
        lt.stage++;
        break;
    case 3:
        /* Focused fallback draws via re.DrawCursor without retrying failed re.CaptureCursor every frame. */
        T_EQ(lc.capture_calls, 1u);
        T_ASSERT(lc.draw_calls >= 1u);
        SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT });
        lt.stage++;
        break;
    }
}

TEST(launcher_cursor, respects_native_cursor_and_skips_software_cursor_while_idle) {
    PATHSTR dir;
    char saved[32];
    snprintf(saved, sizeof(saved), "%s", Cvar_String("r_cursor", "0"));
    memset(&lc, 0, sizeof(lc));
    LT_Begin(LC_StepNativeAndUnfocused);
    lt.display_scale = 2.0f;
    re.DrawCursor = LC_DrawCursor;
    re.CaptureCursor = LC_CaptureCursor;
    LT_Install("launcher-cursor-idle", true, dir);
    Cvar_Set("r_cursor", "0");
    Cvar_Set("data", dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 4u);
    Cvar_Set("r_cursor", saved);
}

/* Display refresh rate clamping covers high-refresh laptop panels and defends against invalid 0/huge driver reports. */
TEST(launcher_pace, clamps_display_refresh_rates) {
    T_EQ(CL_LauncherClampHz(0), 60);
    T_EQ(CL_LauncherClampHz(-1), 60);
    T_EQ(CL_LauncherClampHz(15), 30);
    T_EQ(CL_LauncherClampHz(60), 60);
    T_EQ(CL_LauncherClampHz(120), 120);
    T_EQ(CL_LauncherClampHz(144), 144);
    T_EQ(CL_LauncherClampHz(165), 165);
    T_EQ(CL_LauncherClampHz(240), 240);
    T_EQ(CL_LauncherClampHz(360), 360);
    T_EQ(CL_LauncherClampHz(1000), 360);
}

/* Active-frame pacer matches 144 Hz and 240 Hz displays with zero drift, skips extra sleeping when VSync is active
 * (preventing 144->48 Hz halving), and re-anchors cleanly after a hitch without bursting catch-up frames. */
TEST(launcher_pace, high_refresh_rate_cadence_and_vsync_bypass) {
    uint64_t const freq = 1000000ULL; /* 1 MHz synthetic performance counter */
    static struct { int hz; uint64_t work_us; } const rates[] = {
        { 60, 1500 },
        { 120, 1200 },
        { 144, 1200 },
        { 240, 800 },
    };
    FOR_LOOP(r, sizeof(rates) / sizeof(*rates)) {
        clLauncherPace_t pace = { 0 };
        uint64_t clock = 0;
        for (int f = 0; f < rates[r].hz; f++) {
            uint64_t const start = clock;
            clock += rates[r].work_us;
            clLauncherPaceSample_t const s = { start, clock, freq, rates[r].hz, false };
            uint32_t const delay = CL_LauncherPaceDelayMs(&pace, &s);
            clock += (uint64_t)delay * 1000ULL;
        }
        /* One full second of frames at target Hz finishes within 2 ms of 1,000,000 us. */
        T_ASSERT(clock >= 998000ULL && clock <= 1002000ULL);
    }

    /* VSync active: returns 0 without sleeping and clears the deadline so SwapWindow paces natively. */
    clLauncherPace_t vp = { .next_tick = 12345 };
    T_EQ(CL_LauncherPaceDelayMs(&vp, &(clLauncherPaceSample_t){ 0, 6944, freq, 144, true }), 0u);
    T_EQ(vp.next_tick, 0ULL);

    /* Hitch recovery: a 50 ms frame returns 0 delay and the following normal frame resumes normal ~5-6 ms pacing. */
    clLauncherPace_t hp = { 0 };
    T_EQ(CL_LauncherPaceDelayMs(&hp, &(clLauncherPaceSample_t){ 0, 50000, freq, 144, false }), 0u);
    uint32_t const after = CL_LauncherPaceDelayMs(&hp, &(clLauncherPaceSample_t){ 50000, 51200, freq, 144, false });
    T_ASSERT(after >= 5u && after <= 6u);
}

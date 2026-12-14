/* The window the renderer sizes to fill the desktop (renderer/r_main.c, R_GetDesktopMode) is the display's bounds in
 * window coordinates, not the desktop mode's pixels: a DPI-aware Windows process at 200% scaling reports a 3840x2160
 * mode for a 1920x1080 screen of scaled points (docs/windows-build.md#display-scaling). */
#include "test.h"
#include "renderer/r_local.h"

static struct { SDL_DisplayMode mode; SDL_Rect bounds; } rw_desk;

static int rw_desktop_mode(int display, SDL_DisplayMode *mode) { (void)display; *mode = rw_desk.mode; return 0; }
static int rw_bounds(int display, SDL_Rect *rect) { (void)display; *rect = rw_desk.bounds; return 0; }

#define SDL_GetDesktopDisplayMode rw_desktop_mode
#define SDL_GetDisplayBounds rw_bounds
#include "renderer/r_main.c"
#undef SDL_GetDisplayBounds
#undef SDL_GetDesktopDisplayMode

static cstring_t rw_cvar(cstring_t name, cstring_t fallback) { (void)name; return fallback; }

TEST(renderer_window, native_window_takes_the_desktop_in_window_coordinates) {
    uint32_t w = 1280, h = 720;
    ri.CvarString = rw_cvar;
    rw_desk.mode = (SDL_DisplayMode){ .w = 3840, .h = 2160, .refresh_rate = 60 }; /* pixels at 200% */
    rw_desk.bounds = (SDL_Rect){ 0, 0, 1920, 1080 };                                /* scaled points */
    R_ResolveInitialWindowSize(&w, &h, VID_NATIVE);
    T_EQ(w, 1920u);
    T_EQ(h, 1080u);
}

/* Unscaled, the mode and the bounds agree, and a window that is not native keeps the size asked. */
TEST(renderer_window, unscaled_desktop_and_plain_windows_keep_their_sizes) {
    uint32_t w = 1280, h = 720;
    ri.CvarString = rw_cvar;
    rw_desk.mode = (SDL_DisplayMode){ .w = 2560, .h = 1440, .refresh_rate = 144 };
    rw_desk.bounds = (SDL_Rect){ 0, 0, 2560, 1440 };
    R_ResolveInitialWindowSize(&w, &h, VID_WINDOWED);
    T_EQ(w, 1280u);
    T_EQ(h, 720u);
    R_ResolveInitialWindowSize(&w, &h, VID_NATIVE);
    T_EQ(w, 2560u);
    T_EQ(h, 1440u);
}

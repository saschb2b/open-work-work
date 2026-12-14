/*
 * test_launcher_min_size.c - the launcher opens at least at its window's minimum (#1350). The window is centred at the
 * size CL_LauncherWindowSizeScaled picks; the renderer's minimum for a frameless window (R_SetWindowChrome) then grows
 * it from its top-left corner. On the AppImage catalog's 800x600 screen the 90% cap opened it at 720x405 at (40, 97),
 * and the 800x450 minimum pushed its close button 40 pixels off the screen's right edge.
 */

#include "test_launcher.h"

/* On every screen the window opens no smaller than the minimum the renderer will hold it to, and no larger than the
 * screen, so growing to the minimum never moves its right or bottom edge off the screen. */
TEST(launcher, window_opens_at_least_at_its_minimum) {
    static struct { size2_t area; float scale; } const cases[] = {
        { { 800, 600 }, 1.0f },   /* the AppImage catalog's Xvfb screen */
        { { 800, 480 }, 1.0f },   /* a 800x480 handheld: the minimum's height still fits */
        { { 1024, 600 }, 1.0f },  /* a netbook */
        { { 640, 480 }, 1.0f },   /* narrower than the minimum: the renderer clamps it to the screen too */
        { { 1366, 728 }, 1.0f },  /* a 1366x768 laptop under its panel */
        { { 1920, 1040 }, 2.0f }, /* 1080p at 200% */
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        size2_t const area = cases[i].area, got = CL_LauncherWindowSizeScaled(area, cases[i].scale, false);
        T_ASSERT(got.width >= MIN((uint32_t)WINDOW_CHROME_MIN_W, area.width));
        T_ASSERT(got.height >= MIN((uint32_t)WINDOW_CHROME_MIN_H, area.height));
        T_ASSERT(got.width <= area.width && got.height <= area.height);
    }
}

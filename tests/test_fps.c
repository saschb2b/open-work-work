/* Drive the screen with a known series of frame times and capture the bottom-left overlay. */
#include "test.h"
#include "../client/client.h"

void test_client_stubs_set_cvar(cstring_t name, cstring_t value);

static char lines[3][128];
static unsigned drawn;
static void fps_frame(void) {}
static frameStats_t fps_stats(void) {
    return (frameStats_t){ .draws = 37, .vertices = 900, .triangles = 300, .instances = 12 };
}

static void fps_text(int x, int y, cstring_t text) {
    T_ASSERT(x > 0 && y > 0 && y + 8 <= 768);
    if (drawn < 3) snprintf(lines[drawn], sizeof(lines[drawn]), "%s", text);
    drawn++;
}

static void fps_draw(cstring_t mode, uint32_t msec) {
    test_client_stubs_set_cvar("scr_showfps", mode);
    drawn = 0;
    SCR_UpdateScreen(msec);
}

TEST(screen, fps_overlay_levels_and_reset) {
    re.BeginFrame = re.EndFrame = fps_frame;
    re.DrawString = fps_text;
    re.GetFrameStats = fps_stats;
    cls.state = ca_active;
    cls.key_dest = key_game;
    scr_initialized = true;
    test_client_stubs_set_cvar("r_hud", "0");
    fps_draw("0", 400);
    T_EQ(drawn, 0);
    fps_draw("1", 20);
    T_EQ(drawn, 1);
    T_STREQ(lines[0], "FPS 50");
    fps_draw("2", 20);
    T_EQ(drawn, 1);
    T_STREQ(lines[0], "FPS 50  20.0 ms  Draw calls 37");
    FOR_LOOP(i, 20) fps_draw("3", 20);
    fps_draw("3", 60);
    T_EQ(drawn, 3);
    T_STREQ(lines[0], "FPS 46  21.7 ms  Draw calls 37");
    T_STREQ(lines[1], "Vertices 900  Triangles 300");
    T_STREQ(lines[2], "Instances 12  Slowest 60 ms");
    fps_draw("0", 10);
    T_EQ(drawn, 0);
    fps_draw("1", 0);
    T_STREQ(lines[0], "FPS --");
    fps_draw("1", 10);
    T_STREQ(lines[0], "FPS 100");
    /* Two frames can start in the same millisecond with the frame limit disabled. */
    fps_draw("1", 0);
    fps_draw("1", 490);
    T_STREQ(lines[0], "FPS 6");
    fps_draw("0", 10);
    scr_initialized = false;
}

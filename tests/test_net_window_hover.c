/* test_net_window_hover.c — a window's button under a resting cursor is lit as the window opens, and as the game
 * replaces its layout there. 1.29.2 lights Save Game when F10 opens the Game Menu over a mouse that lies on it; ours
 * waited for the mouse to move (#3042, tools/parity/probes/input-menu-keys.j). */
#include "test.h"
#include "../client/client.h"
#include "../client/ui_layout.h"

void test_client_stubs_init(void);

#define WHO_GLOW 5 // image index; the button's highlight texture

static bool who_lit;

static void who_draw_image(drawImage_t const *image) { who_lit |= image->texture == cl.pics[WHO_GLOW]; }

/* A modal window of one button at canvas (0.05..0.25, 0.05..0.09). */
static void who_open(uint32_t id) {
    static char const strings[] = "\0ok_command";
    uint8_t buf[1024];
    sizeBuf_t sb;
    uiFrame_t empty = { 0 };
    uiFrame_t frame = { .number = 2, .flags = { .type = FT_GLUETEXTBUTTON }, .size = { 0.2f, 0.04f },
                        .onclick = (cstring_t)(uintptr_t)1 };
    uiGlueTextButton_t const button = { .highlight = { .alphaFile = WHO_GLOW } };

    SZ_Init(&sb, buf, sizeof(buf));
    MSG_WriteByte(&sb, svc_window); MSG_WriteByte(&sb, UI_WINDOW_OPEN);
    MSG_WriteLong(&sb, id); MSG_WriteLong(&sb, id + 90); MSG_WriteLong(&sb, UI_WINDOW_MODAL | UI_WINDOW_NO_PAUSE);
    frame.points.x[FPP_MIN] = MAKE(uiFramePoint_t, .used = 1, .offset = 0.05f * UI_FRAMEPOINT_SCALE);
    frame.points.y[FPP_MIN] = MAKE(uiFramePoint_t, .used = 1, .offset = -0.05f * UI_FRAMEPOINT_SCALE);
    MSG_WriteDeltaUIWindowFrame(&sb, &empty, &frame, true);
    MSG_WriteByte(&sb, sizeof(button)); MSG_Write(&sb, &button, sizeof(button));
    MSG_WriteLong(&sb, 0); MSG_WriteShort(&sb, 0);
    MSG_WriteLong(&sb, sizeof(strings)); MSG_Write(&sb, strings, sizeof(strings));
    sb.readcount = 0;
    CL_ParseServerMessage(&sb);
}

static bool who_shows_light(void) {
    who_lit = false;
    CL_WindowDraw();
    return who_lit;
}

TEST(client_window, a_button_that_comes_under_a_resting_cursor_is_lit) {
    refExport_t const saved = re;
    texture_t const *const pic = cl.pics[WHO_GLOW];
    vec2_t const at = mouse.origin;

    test_client_stubs_init(), CL_WindowClear();
    re.DrawImageEx = who_draw_image;
    cl.pics[WHO_GLOW] = (texture_t const *)(uintptr_t)&who_lit;
    mouse.origin = (vec2_t){ 192.0f, 90.0f }; /* 1280 pixels to a canvas unit: 0.15, 0.07 */
    who_open(9);
    T_ASSERT(who_shows_light());
    who_open(9); /* a new layout for the same window */
    T_ASSERT(who_shows_light());
    CL_WindowMouseEvent(MENU_MOUSE_MOVE, 192, 400, 0);
    T_ASSERT(!who_shows_light());
    CL_WindowClear();
    mouse.origin.y = 400.0f; /* beside the button */
    who_open(10);
    T_ASSERT(!who_shows_light());
    CL_WindowClear();
    re = saved, cl.pics[WHO_GLOW] = pic, mouse.origin = at;
}

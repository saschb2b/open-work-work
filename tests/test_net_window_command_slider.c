/* test_net_window_command_slider.c — a server-authored slider whose pick is a server command
 * (`command_slider <command> <position>:<value>...`): it shows the value the server wrote, rests on the stop nearest
 * the pointer while dragged, sends "<command> <value>" when released and keeps that stop while the window stays open,
 * as the Esc menu's Game Speed slider runs `wc3_game_speed N` (docs/architecture/client-windows.md). */
#include "test.h"
#include "../client/client.h"
#include "../client/ui_layout.h"

void test_client_stubs_init(void);
void test_client_stubs_clear_cvars(void);
extern char test_forwarded_command[128];

/* One slider (frame 1) at canvas 0.05..0.25 x 0.1..0.3 holding `value`: pixel x 64 is its left end, 320 its right. */
static void wcs_send(uint32_t id, cstring_t action, float value) {
    uint8_t buf[1024], arena[256] = { 0 };
    sizeBuf_t sb;
    uiFrame_t empty = { 0 }, frame = { .number = 1, .flags = { .type = FT_SLIDER }, .value = value };
    uiScrollBar_t slider = { 0 };
    uint32_t const at = 1, size = at + (uint32_t)strlen(action) + 1;

    SZ_Init(&sb, buf, sizeof(buf));
    strlcpy((string_t)arena + at, action, sizeof(arena) - at);
    frame.onclick = (cstring_t)(uintptr_t)at;
    frame.size.width = 0.2f; frame.size.height = 0.2f;
    frame.points.x[FPP_MIN] = MAKE(uiFramePoint_t, .used = 1, .relativeTo = 0, .offset = 0.05f * UI_FRAMEPOINT_SCALE);
    frame.points.y[FPP_MIN] = MAKE(uiFramePoint_t, .used = 1, .relativeTo = 0, .offset = -0.1f * UI_FRAMEPOINT_SCALE);
    MSG_WriteByte(&sb, svc_window); MSG_WriteByte(&sb, UI_WINDOW_OPEN);
    MSG_WriteLong(&sb, id); MSG_WriteLong(&sb, id + 1000); MSG_WriteLong(&sb, UI_WINDOW_MODAL | UI_WINDOW_NO_PAUSE);
    MSG_WriteDeltaUIWindowFrame(&sb, &empty, &frame, true);
    MSG_WriteByte(&sb, sizeof(slider)); MSG_Write(&sb, &slider, sizeof(slider));
    MSG_WriteLong(&sb, 0); MSG_WriteShort(&sb, 0);
    MSG_WriteLong(&sb, size); MSG_Write(&sb, arena, size);
    sb.readcount = 0;
    CL_ParseServerMessage(&sb);
}

/* The server's Fast (2) shows at the right end; a drag rests on stops and sends nothing until released; the release
 * sends the stop's value, which the slider keeps while the window is open, and a window written anew shows the
 * server's value again. */
TEST(net, window_command_slider_sends_the_stop_it_rests_on) {
    cstring_t const action = UI_WINDOW_COMMAND_SLIDER_PREFIX "wc3_game_speed 0:0 0.5:1 1:2";
    test_client_stubs_init(); CL_WindowClear(); test_client_stubs_clear_cvars();
    test_forwarded_command[0] = '\0';
    wcs_send(71, action, 1.0f);
    CL_WindowMouseOver(128, 256);
    T_FEQ(SCR_Frame(1)->value, 1.0f, 0.0001f);

    T_ASSERT(CL_WindowMouseEvent(MENU_MOUSE_DOWN, 152, 256, 1)); /* 0.34 of the way: Normal's stop */
    T_FEQ(SCR_Frame(1)->value, 0.5f, 0.0001f);
    T_ASSERT(CL_WindowMouseEvent(MENU_MOUSE_MOVE, 70, 256, 0));
    CL_WindowMouseOver(128, 256);
    T_FEQ(SCR_Frame(1)->value, 0.0f, 0.0001f);
    T_STREQ(test_forwarded_command, "");
    T_ASSERT(CL_WindowMouseEvent(MENU_MOUSE_UP, 70, 256, 1));
    T_STREQ(test_forwarded_command, "wc3_game_speed 0");
    CL_WindowMouseOver(128, 256);
    T_FEQ(SCR_Frame(1)->value, 0.0f, 0.0001f);
    CL_WindowClear();

    wcs_send(71, action, 1.0f);
    CL_WindowMouseOver(128, 256);
    T_FEQ(SCR_Frame(1)->value, 1.0f, 0.0001f);
    CL_WindowClear();
}

/* Without stops it is no control: a click neither moves it nor sends anything. */
TEST(net, window_command_slider_without_stops_is_inert) {
    test_client_stubs_init(); CL_WindowClear(); test_client_stubs_clear_cvars();
    test_forwarded_command[0] = '\0';
    wcs_send(72, UI_WINDOW_COMMAND_SLIDER_PREFIX "wc3_game_speed", 1.0f);
    CL_WindowMouseEvent(MENU_MOUSE_DOWN, 70, 256, 1);
    CL_WindowMouseEvent(MENU_MOUSE_UP, 70, 256, 1);
    CL_WindowMouseOver(128, 256);
    T_FEQ(SCR_Frame(1)->value, 1.0f, 0.0001f);
    T_STREQ(test_forwarded_command, "");
    CL_WindowClear();
}

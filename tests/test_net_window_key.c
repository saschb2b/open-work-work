/* test_net_window_key.c — a window's own key (UI_SetWindowKey, #2957): a frame of no size that only its hotkey reaches.
 * 1.29.2 closes the Game Menu with F10 and Quests with F9, and the other window keys do nothing there. */
#include "test.h"
#include "../client/client.h"
#include "../client/ui_layout.h"
#include "keys.h"

void test_client_stubs_init(void);

/* A modal window with an OK button (2) at canvas (0.05..0.25, 0.05..0.09) and the key frame (3) in the corner. */
static void wk_open(void) {
    static char const strings[] = "\0ok_command\0" UI_WINDOW_CLOSE_NOTIFY_ACTION;
    uint8_t buf[1024];
    sizeBuf_t sb;
    uiFrame_t empty = { 0 };
    uiGlueTextButton_t button = { 0 };
    uiFrame_t frames[] = {
        { .number = 2, .flags = { .type = FT_GLUETEXTBUTTON }, .size = { 0.2f, 0.04f }, .onclick = (cstring_t)(uintptr_t)1 },
        { .number = 3, .flags = { .type = FT_FRAME }, .hotkey = K_F10, .onclick = (cstring_t)(uintptr_t)12 },
    };

    SZ_Init(&sb, buf, sizeof(buf));
    MSG_WriteByte(&sb, svc_window); MSG_WriteByte(&sb, UI_WINDOW_OPEN);
    MSG_WriteLong(&sb, 9); MSG_WriteLong(&sb, 99); MSG_WriteLong(&sb, UI_WINDOW_MODAL | UI_WINDOW_NO_PAUSE);
    FOR_LOOP(i, 2) {
        float const at = i ? 0.0f : 0.05f;
        frames[i].points.x[FPP_MIN] = MAKE(uiFramePoint_t, .used = 1, .offset = at * UI_FRAMEPOINT_SCALE);
        frames[i].points.y[FPP_MIN] = MAKE(uiFramePoint_t, .used = 1, .offset = -at * UI_FRAMEPOINT_SCALE);
        MSG_WriteDeltaUIWindowFrame(&sb, &empty, &frames[i], true);
        MSG_WriteByte(&sb, i ? 0 : sizeof(button));
        if (!i) MSG_Write(&sb, &button, sizeof(button));
    }
    MSG_WriteLong(&sb, 0); MSG_WriteShort(&sb, 0);
    MSG_WriteLong(&sb, sizeof(strings)); MSG_Write(&sb, strings, sizeof(strings));
    sb.readcount = 0;
    CL_ParseServerMessage(&sb);
}

TEST(client_window, its_own_key_closes_it_and_no_pointer_reaches_the_key) {
    vec2_t to = { 0 };
    test_client_stubs_init(), CL_WindowClear();
    wk_open();
    T_ASSERT(CL_WindowModalActive());
    T_ASSERT(CL_WindowKeyEvent(K_F9, 0)); /* taken by the window, which stays */
    T_ASSERT(CL_WindowModalActive());
    CL_WindowMouseEvent(MENU_MOUSE_DOWN, 0, 0, 1), CL_WindowMouseEvent(MENU_MOUSE_UP, 0, 0, 1);
    T_ASSERT(CL_WindowModalActive());
    /* From the button's middle the stick finds nothing up or left of it: the key's frame is no button to stop at. */
    FOR_LOOP(direction, 4) {
        to = (vec2_t){ 0.15f, 0.07f };
        if (CL_WindowGamepadNavigate((int)direction, to, &to)) T_ASSERT(to.x > 0.1f && to.y > 0.05f);
    }
    T_ASSERT(CL_WindowKeyEvent(K_F10, 0));
    T_ASSERT(!CL_WindowModalActive());
    CL_WindowClear();
}

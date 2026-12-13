/* test_net_window_checkbox.c — a server-authored checkbox may name the values its cvar takes unchecked and checked
 * (`local_cvar_checkbox <cvar> <unchecked> <checked>`), as the in-game Gameplay page's "Disable Mouse Scroll" box sets
 * cl_camera_edge_scroll to 0 when checked (docs/architecture/client-windows.md#server-authored-cvar-controls). */
#include "test.h"
#include "../client/client.h"
#include "../client/ui_layout.h"

void test_client_stubs_init(void);
void test_client_stubs_clear_cvars(void);
void test_client_stubs_set_cvar(cstring_t name, cstring_t value);
void test_client_stubs_set_cvar_flags(cstring_t name, uint32_t flags);

/* One modal window of a single checkbox-sized frame at the canvas' top left, its action `command`. */
static void wcb_send(uint32_t id, cstring_t command) {
    uint8_t buf[512], arena[128] = { 0 };
    sizeBuf_t sb;
    uiFrame_t empty = { 0 }, frame = { .number = 1, .flags = { .type = FT_TEXT } };
    uiLabel_t label = { 0 };
    uint32_t const at = 1, len = (uint32_t)strlen(command) + 1;

    SZ_Init(&sb, buf, sizeof(buf));
    memcpy(arena + at, command, len);
    frame.onclick = (cstring_t)(uintptr_t)at;
    frame.size.width = 0.2f, frame.size.height = 0.2f;
    frame.points.x[FPP_MIN] = MAKE(uiFramePoint_t, .used = 1, .offset = 0.05f * UI_FRAMEPOINT_SCALE);
    frame.points.y[FPP_MIN] = MAKE(uiFramePoint_t, .used = 1, .offset = -0.1f * UI_FRAMEPOINT_SCALE);
    MSG_WriteByte(&sb, svc_window); MSG_WriteByte(&sb, UI_WINDOW_OPEN);
    MSG_WriteLong(&sb, id); MSG_WriteLong(&sb, 100 + id); MSG_WriteLong(&sb, UI_WINDOW_MODAL | UI_WINDOW_NO_PAUSE);
    MSG_WriteDeltaUIWindowFrame(&sb, &empty, &frame, true);
    MSG_WriteByte(&sb, sizeof(label)); MSG_Write(&sb, &label, sizeof(label));
    MSG_WriteLong(&sb, 0); MSG_WriteShort(&sb, 0);
    MSG_WriteLong(&sb, at + len); MSG_Write(&sb, arena, at + len);
    sb.readcount = 0;
    CL_ParseServerMessage(&sb);
}

static void wcb_click(void) {
    T_ASSERT(CL_WindowMouseEvent(MENU_MOUSE_DOWN, 128, 256, 1));
    T_ASSERT(CL_WindowMouseEvent(MENU_MOUSE_UP, 128, 256, 1));
}

/* "Disable Mouse Scroll": the box shows checked while edge scrolling is off, and a click sets the other value. */
TEST(net, window_cvar_checkbox_with_values_inverts) {
    test_client_stubs_init(); CL_WindowClear(); test_client_stubs_clear_cvars();
    test_client_stubs_set_cvar("test_edge", "1");
    test_client_stubs_set_cvar_flags("test_edge", CVAR_UI);
    wcb_send(41, UI_WINDOW_CVAR_CHECKBOX_PREFIX "test_edge 1 0");
    CL_WindowMouseOver(128, 256); /* lays the window out and shows the cvar */
    T_FEQ(SCR_Frame(1)->value, 0.0f, 0.0001f);
    wcb_click();
    T_STREQ(Cvar_String("test_edge", ""), "0");
    CL_WindowMouseOver(128, 256);
    T_FEQ(SCR_Frame(1)->value, 1.0f, 0.0001f);
    wcb_click();
    T_STREQ(Cvar_String("test_edge", ""), "1");
    CL_WindowClear();

    /* Without values it stays 0 and 1. */
    test_client_stubs_set_cvar("test_plain", "0");
    test_client_stubs_set_cvar_flags("test_plain", CVAR_UI);
    wcb_send(42, UI_WINDOW_CVAR_CHECKBOX_PREFIX "test_plain");
    CL_WindowMouseOver(128, 256);
    T_FEQ(SCR_Frame(1)->value, 0.0f, 0.0001f);
    wcb_click();
    T_STREQ(Cvar_String("test_plain", ""), "1");
    CL_WindowClear();
}

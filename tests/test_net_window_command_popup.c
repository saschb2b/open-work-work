/* test_net_window_command_popup.c — a server-authored popup whose pick is a server command
 * (`command_popup <command>`): a click opens its rows, a row sends "<command> <row's hidden value>", and its title
 * keeps the text the server wrote, as the Messaging dialog's Send to Player popup runs `chatto player N`
 * (docs/architecture/client-windows.md#server-authored-cvar-controls). */
#include "test.h"
#include "../client/client.h"
#include "../client/ui_layout.h"

void test_client_stubs_init(void);
void test_client_stubs_clear_cvars(void);
extern char test_forwarded_command[128];

/* A popup (frame 1) with its title text (2) and its FT_MENU rows (3), laid out in canvas units: popup 0.05..0.25 x
 * 0.1..0.3, rows 0.33..0.48 (0.05 each) under it. Each row hides its player number after a tab. */
static void wcp_send(uint32_t id, cstring_t action) {
    uint8_t buf[2048], arena[256] = { 0 };
    sizeBuf_t sb;
    uiFrame_t empty = { 0 };
    uiGlueTextButton_t button = { 0 };
    uiLabel_t label = { 0 };
    uiListBox_t list = { .border = 0.01f, .itemHeight = 0.05f, .selectedIndex = -1 };
    cstring_t const rows = "Alice\t2\nBob\t5\nCarol\t7", title = "Bob";
    uint32_t const at = 1, rows_at = at + (uint32_t)strlen(action) + 1, title_at = rows_at + (uint32_t)strlen(rows) + 1;
    uint32_t const size = title_at + (uint32_t)strlen(title) + 1;
    struct { uiFrame_t frame; void const *payload; uint8_t size; float y, h; } frames[] = {
        { { .number = 1, .flags = { .type = FT_POPUPMENU }, .onclick = (cstring_t)(uintptr_t)at },
          &button, sizeof(button), 0.1f, 0.2f },
        { { .number = 2, .parent = 1, .flags = { .type = FT_TEXT }, .text = (cstring_t)(uintptr_t)title_at },
          &label, sizeof(label), 0.1f, 0.05f },
        { { .number = 3, .parent = 1, .flags = { .type = FT_MENU }, .text = (cstring_t)(uintptr_t)rows_at },
          &list, sizeof(list), 0.32f, 0.17f },
    };
    SZ_Init(&sb, buf, sizeof(buf));
    strlcpy((string_t)arena + at, action, sizeof(arena) - at);
    strlcpy((string_t)arena + rows_at, rows, sizeof(arena) - rows_at);
    strlcpy((string_t)arena + title_at, title, sizeof(arena) - title_at);
    MSG_WriteByte(&sb, svc_window); MSG_WriteByte(&sb, UI_WINDOW_OPEN);
    MSG_WriteLong(&sb, id); MSG_WriteLong(&sb, id + 1000); MSG_WriteLong(&sb, UI_WINDOW_MODAL | UI_WINDOW_NO_PAUSE);
    FOR_LOOP(i, sizeof(frames) / sizeof(*frames)) {
        uiFrame_t *frame = &frames[i].frame;
        frame->size.width = 0.2f; frame->size.height = frames[i].h;
        frame->points.x[FPP_MIN] = MAKE(uiFramePoint_t, .used = 1, .relativeTo = 0, .offset = 0.05f * UI_FRAMEPOINT_SCALE);
        frame->points.y[FPP_MIN] = MAKE(uiFramePoint_t, .used = 1, .relativeTo = 0, .offset = -frames[i].y * UI_FRAMEPOINT_SCALE);
        MSG_WriteDeltaUIWindowFrame(&sb, &empty, frame, true);
        MSG_WriteByte(&sb, frames[i].size); MSG_Write(&sb, frames[i].payload, frames[i].size);
    }
    MSG_WriteLong(&sb, 0); MSG_WriteShort(&sb, 0);
    MSG_WriteLong(&sb, size); MSG_Write(&sb, arena, size);
    sb.readcount = 0;
    CL_ParseServerMessage(&sb);
}

static void wcp_click(int x, int y) {
    T_ASSERT(CL_WindowMouseEvent(MENU_MOUSE_DOWN, x, y, 1));
    T_ASSERT(CL_WindowMouseEvent(MENU_MOUSE_UP, x, y, 1));
}

/* Closed, the rows take no click and the title is the server's; open, a row sends its hidden value and closes them;
 * a click elsewhere only closes them. */
TEST(net, window_command_popup_sends_the_picked_rows_value) {
    int const popup_x = 128, popup_y = 256, row3_y = 582; /* canvas 0.1,0.2 and 0.1,0.455 */
    test_client_stubs_init(); CL_WindowClear(); test_client_stubs_clear_cvars();
    test_forwarded_command[0] = '\0';
    wcp_send(70, UI_WINDOW_COMMAND_POPUP_PREFIX "chatto player");

    wcp_click(popup_x, row3_y); /* closed: the rows have no area */
    T_STREQ(test_forwarded_command, "");
    T_STREQ(SCR_Frame(2)->text, "Bob");
    T_FEQ(SCR_LayoutRect(SCR_Frame(3))->h, 0.0f, 0.0001f);

    wcp_click(popup_x, popup_y);
    CL_WindowMouseOver(popup_x, popup_y); /* lays the window out again, now open */
    T_FEQ(SCR_LayoutRect(SCR_Frame(3))->h, 0.17f, 0.0001f);
    T_STREQ(test_forwarded_command, "");
    wcp_click(popup_x, row3_y);
    T_STREQ(test_forwarded_command, "chatto player 7");
    T_STREQ(SCR_Frame(2)->text, "Bob"); /* the server answers with the dialog authored again */
    T_FEQ(SCR_LayoutRect(SCR_Frame(3))->h, 0.0f, 0.0001f);

    test_forwarded_command[0] = '\0';
    wcp_click(popup_x, popup_y);
    wcp_click(1000, 100); /* elsewhere: closes only */
    wcp_click(popup_x, row3_y - 64); /* would be row 2 if still open */
    T_STREQ(test_forwarded_command, "");
    CL_WindowClear();
}

/* Escape with the rows open closes them and nothing else, as measured in 1.29.2 (the Particles list on Options →
 * Video, 2026-12-22); it took the whole page back. The next Escape closes the window. */
TEST(net, window_command_popup_escape_closes_the_rows_first) {
    int const popup_x = 128, popup_y = 256;
    test_client_stubs_init(); CL_WindowClear(); test_client_stubs_clear_cvars();
    test_forwarded_command[0] = '\0';
    wcp_send(71, UI_WINDOW_COMMAND_POPUP_PREFIX "chatto player");

    wcp_click(popup_x, popup_y);
    CL_WindowMouseOver(popup_x, popup_y); /* lays the window out again, now open */
    T_FEQ(SCR_LayoutRect(SCR_Frame(3))->h, 0.17f, 0.0001f);
    T_ASSERT(CL_WindowKeyEvent(K_ESCAPE, 0));
    T_ASSERT(CL_WindowModalActive());
    CL_WindowMouseOver(popup_x, popup_y);
    T_FEQ(SCR_LayoutRect(SCR_Frame(3))->h, 0.0f, 0.0001f);
    T_STREQ(test_forwarded_command, "");

    T_ASSERT(CL_WindowKeyEvent(K_ESCAPE, 0));
    T_ASSERT(!CL_WindowModalActive());
    CL_WindowClear();
}

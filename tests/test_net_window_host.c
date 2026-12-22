/* test_net_window_host.c — windows no game of ours sends, but the host of a joined game can: a scrollbar that stands
 * alone and has no command, and a list whose command fills its field to the last byte. */
#include "test.h"
#include "../client/client.h"
#include "../client/ui_layout.h"

void test_client_stubs_init(void);
cstring_t Test_WindowChooserClick(float y);

/* Opens a window with the one frame, numbered 1, at canvas 0.05..0.25 x 0.1..0.3; `rows` is its text. */
static void wh_open(uiFrame_t frame, void const *payload, uint8_t size, cstring_t rows) {
    uint8_t buf[1024];
    sizeBuf_t sb = { .data = buf, .maxsize = sizeof(buf) };
    uiFrame_t const empty = { 0 };
    uint32_t const texts = (uint32_t)strlen(rows) + 2; /* the arena: the empty text at 0, then `rows` */

    frame.number = 1, frame.text = *rows ? (cstring_t)(uintptr_t)1 : NULL;
    frame.size.width = 0.2f, frame.size.height = 0.2f;
    frame.points.x[FPP_MIN] = (uiFramePoint_t){ .used = 1, .offset = 0.05f * UI_FRAMEPOINT_SCALE };
    frame.points.y[FPP_MIN] = (uiFramePoint_t){ .used = 1, .offset = -0.1f * UI_FRAMEPOINT_SCALE };
    MSG_WriteByte(&sb, svc_window), MSG_WriteByte(&sb, UI_WINDOW_OPEN);
    MSG_WriteLong(&sb, 91), MSG_WriteLong(&sb, 1091), MSG_WriteLong(&sb, UI_WINDOW_MODAL | UI_WINDOW_NO_PAUSE);
    MSG_WriteDeltaUIWindowFrame(&sb, &empty, &frame, true);
    MSG_WriteByte(&sb, size), MSG_Write(&sb, payload, size);
    MSG_WriteLong(&sb, 0), MSG_WriteShort(&sb, 0);
    MSG_WriteLong(&sb, texts), MSG_WriteByte(&sb, 0), MSG_Write(&sb, rows, texts - 1);
    test_client_stubs_init();
    CL_WindowClear();
    CL_ParseServerMessage(&sb);
}

/* A scrollbar that is no list's or text's sends its command with its new place. One without a command crashed the
 * client at the first click on it. */
TEST(net, window_scrollbar_without_a_command_only_moves) {
    uiScrollBar_t const art = { 0 };
    wh_open((uiFrame_t){ .flags.type = FT_SCROLLBAR }, &art, sizeof(art), "");
    T_STREQ(Test_WindowChooserClick(0.29f), "");
    T_FEQ(SCR_Frame(1)->value, 0.1f, 0.0001f);
    CL_WindowClear();
}

/* A list asks the game for a folder's rows with the command in its payload, which has 80 bytes for it. One that fills
 * them has no end of its own, and what stood behind it in the client's memory went to the host with it. */
TEST(net, window_list_command_ends_with_its_field) {
    uiListBox_t list = { .itemHeight = 0.05f, .selectedIndex = -1 };
    size_t const command = offsetof(uiListBox_t, fetchCommand);
    char expected[sizeof(list.fetchCommand) + 16];
    memset((uint8_t *)&list + command, 'a', sizeof(list) - command); /* and all that stands behind it */
    snprintf(expected, sizeof(expected), "%.*s \"Folder/\"", (int)sizeof(list.fetchCommand), list.fetchCommand);
    wh_open((uiFrame_t){ .flags.type = FT_LISTBOX }, &list, sizeof(list), "Folder/");
    T_STREQ(Test_WindowChooserClick(0.12f), "");
    T_STREQ(Test_WindowChooserClick(0.12f), expected);
    CL_WindowClear();
}

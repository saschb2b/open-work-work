/* test_net_window_gates.c — buttons a server-authored edit box or list gates, and the button Enter in the box clicks
 * (uiEditBox_t.enables and .enterTarget, uiListBox_t.enables in protocol 62), as 1.29.2's Save Replay panel greyed Save
 * until its name box held a name and Delete until a replay was picked, and saved on Enter (issue #843). */
#include "test.h"
#include "../client/client.h"
#include "../client/ui_layout.h"
#include "keys.h"
#include "common/replay_chooser.h"

void test_client_stubs_init(void);
void test_client_stubs_clear_cvars(void);
extern char test_forwarded_command[128];

/* The panel (frame 1, the window's area), Save (2) and Delete (3) buttons, the name box (4) with its text (5) and a
 * two-row list (6) filling the box, laid out in canvas units at x 0.05..0.25: Save y 0.05, Delete 0.10, the box 0.15,
 * the rows 0.22 and 0.27; Save's text (7) is white and greys to WG_GREY while Save is disabled. */
#define WG_GREY MAKE(color32_t, 128, 128, 128, 255) // the Save button's disabledText, its FDF FontDisabledColor

void Test_WindowChooser(uint32_t id, cstring_t rows, cstring_t fetch) {
    uint8_t buf[4096], arena[256] = { 0 };
    sizeBuf_t sb;
    uiFrame_t empty = { 0 };
    uiGlueTextButton_t button = { .disabledText = WG_GREY };
    uiLabel_t label = { 0 };
    uiEditBox_t edit = { .textColor = COLOR32_WHITE, .cursorColor = COLOR32_WHITE, .maxChars = 63, .enterTarget = 2,
                         .enables = 2 };
    uiListBox_t list = { .itemHeight = 0.05f, .selectedIndex = -1, .editTarget = 4, .enables = 3 };
    bool const local = !strncmp(fetch, UI_REPLAY_LOCAL, strlen(UI_REPLAY_LOCAL));
    bool const ask = !strcmp(fetch, UI_REPLAY_CONFIRM);
    cstring_t const strings[] = {
        ask ? UI_REPLAY_CONFIRM : local ? UI_REPLAY_SAVE : "save \"{GateEditBox}\"",
        local ? UI_REPLAY_DELETE : "delete \"{GateList}\"", ask ? UI_REPLAY_NAME : "", rows
    };
    strlcpy(list.fetchCommand, fetch, sizeof(list.fetchCommand));
    uint32_t at[4], used = 1;
    FOR_LOOP(i, 4) at[i] = used, used += (uint32_t)strlcpy((string_t)arena + used, strings[i], sizeof(arena) - used) + 1;
    strlcpy(edit.id, "GateEditBox", sizeof(edit.id)), strlcpy(list.id, "GateList", sizeof(list.id));
    struct { uiFrame_t frame; void const *payload; uint8_t size; float y, h; } frames[] = {
        { { .number = 1, .flags = { .type = FT_FRAME } }, &label, sizeof(label), 0.0f, 0.5f },
        { { .number = 2, .flags = { .type = FT_GLUETEXTBUTTON }, .onclick = (cstring_t)(uintptr_t)at[0] },
          &button, sizeof(button), 0.05f, 0.04f },
        { { .number = 3, .flags = { .type = FT_GLUETEXTBUTTON }, .onclick = (cstring_t)(uintptr_t)at[1] },
          &button, sizeof(button), 0.10f, 0.04f },
        { { .number = 4, .flags = { .type = FT_EDITBOX } }, &edit, sizeof(edit), 0.15f, 0.04f },
        { { .number = 5, .parent = 4, .flags = { .type = FT_TEXT }, .text = (cstring_t)(uintptr_t)at[2] },
          &label, sizeof(label), 0.15f, 0.04f },
        { { .number = 6, .flags = { .type = FT_LISTBOX }, .text = (cstring_t)(uintptr_t)at[3] },
          &list, sizeof(list), 0.22f, 0.10f },
        { { .number = 7, .parent = 2, .flags = { .type = FT_TEXT }, .color = COLOR32_WHITE },
          &label, sizeof(label), 0.05f, 0.04f },
    };
    SZ_Init(&sb, buf, sizeof(buf));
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
    MSG_WriteLong(&sb, used); MSG_Write(&sb, arena, used);
    sb.readcount = 0;
    CL_ParseServerMessage(&sb);
}

/* A click at canvas (0.15, y), 1280 pixels a canvas unit; the command it sent, "" for none. */
cstring_t Test_WindowChooserClick(float y) {
    test_forwarded_command[0] = '\0';
    CL_WindowMouseEvent(MENU_MOUSE_DOWN, 192, (int)(y * 1280.0f), 1);
    CL_WindowMouseEvent(MENU_MOUSE_UP, 192, (int)(y * 1280.0f), 1);
    return test_forwarded_command;
}

static void wg_send(uint32_t id) { Test_WindowChooser(id, "alpha\nbeta", ""); }
static cstring_t wg_click(float y) { return Test_WindowChooserClick(y); }

enum { SAVE = 2, DELETE = 3 }; /* the gated buttons' frame numbers */

static bool wg_enabled(uint32_t frame) { return SCR_LayoutFrameHasClickCommand(SCR_Frame(frame)); }

TEST(net, window_gates_grey_save_until_a_name_and_delete_until_a_row) {
    test_client_stubs_init(); CL_WindowClear(); test_client_stubs_clear_cvars();
    wg_send(71);
    T_ASSERT(!wg_enabled(SAVE)); /* the box is empty */
    T_EQ(SCR_Frame(7)->color.r, WG_GREY.r);
    T_ASSERT(!wg_enabled(DELETE)); /* no row is picked at first */
    T_STREQ(wg_click(0.07f), "");
    T_STREQ(wg_click(0.12f), "");
    wg_click(0.295f); /* the row "beta" fills the box: both enabled */
    T_ASSERT(wg_enabled(SAVE));
    T_ASSERT(wg_enabled(DELETE));
    T_STREQ(wg_click(0.12f), "delete \"beta\"");
    T_STREQ(wg_click(0.07f), "save \"beta\"");
    wg_send(71); /* the server writes the panel again: nothing typed or picked */
    T_ASSERT(!wg_enabled(SAVE));
    T_ASSERT(!wg_enabled(DELETE));
    CL_WindowClear();
}

TEST(net, window_gates_typing_enables_save_only_and_enter_saves) {
    test_client_stubs_init(); CL_WindowClear(); test_client_stubs_clear_cvars();
    wg_send(72);
    wg_click(0.17f); /* focus the box */
    test_forwarded_command[0] = '\0';
    T_ASSERT(CL_WindowKeyEvent(K_ENTER, 0));
    T_STREQ(test_forwarded_command, ""); /* Enter with an empty box: Save is greyed */
    wg_click(0.17f);
    T_ASSERT(CL_WindowTextInput("Mine"));
    wg_click(0.40f); /* elsewhere: lays the window out again */
    T_ASSERT(wg_enabled(SAVE));
    T_EQ(SCR_Frame(7)->color.r, 255); /* its own colour again */
    T_ASSERT(!wg_enabled(DELETE)); /* typing picks no replay */
    wg_click(0.17f);
    test_forwarded_command[0] = '\0';
    T_ASSERT(CL_WindowKeyEvent(K_ENTER, 0));
    T_STREQ(test_forwarded_command, "save \"Mine\"");
    CL_WindowClear();
}

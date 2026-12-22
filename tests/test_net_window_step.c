/* test_net_window_step.c — a page of settings opened from another one, as the in-game menu's HDR Calibration from Video:
 * OK, Cancel and Escape there end only what was changed on it, and the first page's Cancel takes back both
 * (UI_WINDOW_CVAR_TX_STEP_COMMAND_PREFIX, docs/architecture/client-windows.md#server-authored-cvar-controls). */
#include "test.h"
#include "../client/client.h"
#include "../client/ui_layout.h"
#include "keys.h"

void test_client_stubs_init(void);
void test_client_stubs_clear_cvars(void);
void test_client_stubs_set_cvar(cstring_t name, cstring_t value);
void test_client_stubs_set_cvar_flags(cstring_t name, uint32_t flags);
extern char test_forwarded_command[128];

#define WST_WINDOW 5 // the menu's window id; the game writes every page into this one window
#define WST_BEGIN UI_WINDOW_CVAR_TX_BEGIN_COMMAND_PREFIX
#define WST_OK UI_WINDOW_CVAR_TX_ACCEPT_COMMAND_PREFIX
#define WST_CANCEL UI_WINDOW_CVAR_TX_CANCEL_COMMAND_PREFIX
#define WST_STEP UI_WINDOW_CVAR_TX_STEP_COMMAND_PREFIX
#define WST_STEP_OK UI_WINDOW_CVAR_TX_STEP_ACCEPT_COMMAND_PREFIX
#define WST_STEP_CANCEL UI_WINDOW_CVAR_TX_STEP_CANCEL_COMMAND_PREFIX
#define WST_VIDEO UI_WINDOW_CVAR_CHECKBOX_PREFIX "test_video" // a box on the first page, unticked at the start
#define WST_INNER UI_WINDOW_CVAR_CHECKBOX_PREFIX "test_inner" // one on the page opened from it

/* The game writes a page: one frame at the canvas' top left whose click runs `action`. */
static void wst_page(cstring_t action) {
    uint8_t buf[512], arena[128] = { 0 };
    sizeBuf_t sb;
    uiFrame_t empty = { 0 }, frame = { .number = 1, .flags = { .type = FT_TEXT }, .size = { 0.2f, 0.2f } };
    uiLabel_t label = { 0 };
    uint32_t const at = 1, len = (uint32_t)strlen(action) + 1;

    SZ_Init(&sb, buf, sizeof(buf));
    memcpy(arena + at, action, len);
    frame.onclick = (cstring_t)(uintptr_t)at;
    frame.points.x[FPP_MIN] = MAKE(uiFramePoint_t, .used = 1, .offset = 0.05f * UI_FRAMEPOINT_SCALE);
    frame.points.y[FPP_MIN] = MAKE(uiFramePoint_t, .used = 1, .offset = -0.1f * UI_FRAMEPOINT_SCALE);
    MSG_WriteByte(&sb, svc_window); MSG_WriteByte(&sb, UI_WINDOW_OPEN);
    MSG_WriteLong(&sb, WST_WINDOW); MSG_WriteLong(&sb, WST_WINDOW);
    MSG_WriteLong(&sb, UI_WINDOW_MODAL | UI_WINDOW_UNIQUE | UI_WINDOW_NO_PAUSE | UI_WINDOW_ESCAPE_BACK);
    MSG_WriteDeltaUIWindowFrame(&sb, &empty, &frame, true);
    MSG_WriteByte(&sb, sizeof(label)); MSG_Write(&sb, &label, sizeof(label));
    MSG_WriteLong(&sb, 0); MSG_WriteShort(&sb, 0);
    MSG_WriteLong(&sb, at + len); MSG_Write(&sb, arena, at + len);
    sb.readcount = 0;
    CL_ParseServerMessage(&sb);
}

static void wst_press(void) {
    T_ASSERT(CL_WindowMouseEvent(MENU_MOUSE_DOWN, 128, 256, 1));
    T_ASSERT(CL_WindowMouseEvent(MENU_MOUSE_UP, 128, 256, 1));
}

static void wst_click(cstring_t action) { wst_page(action), wst_press(); }

static void wst_cvar(cstring_t name, cstring_t value) {
    test_client_stubs_set_cvar(name, value);
    test_client_stubs_set_cvar_flags(name, CVAR_UI);
}

static void wst_reset(void) {
    test_client_stubs_init(), CL_WindowClear(), test_client_stubs_clear_cvars();
    wst_cvar("test_video", "0"), wst_cvar("test_inner", "0");
}

static void wst_holds(int video, int inner) {
    T_EQ(Cvar_Integer("test_video", -1), video);
    T_EQ(Cvar_Integer("test_inner", -1), inner);
}

TEST(client_window, cancel_on_an_inner_page_takes_back_its_own_changes) {
    wst_reset();
    wst_click(WST_BEGIN "video"), wst_click(WST_VIDEO);
    wst_click(WST_STEP "inner");
    T_STREQ(test_forwarded_command, "inner");
    wst_click(WST_INNER), wst_click(WST_VIDEO); /* the first page's setting too, which the edit holds already */
    wst_holds(0, 1);
    wst_click(WST_STEP_CANCEL "video");
    T_STREQ(test_forwarded_command, "video");
    wst_holds(1, 0);
    wst_click(WST_CANCEL "list");
    T_STREQ(test_forwarded_command, "list");
    wst_holds(0, 0);
    CL_WindowClear();
}

/* OK on the inner page is no OK for the first one, whose Cancel still takes back both. */
TEST(client_window, ok_on_an_inner_page_leaves_the_first_pages_cancel) {
    wst_reset();
    wst_cvar("r_hdr_calibrate", "2"), wst_cvar("r_hdr_compare", "1");
    wst_click(WST_BEGIN "video"), wst_click(WST_STEP "inner"), wst_click(WST_INNER);
    wst_click(WST_STEP_OK "video");
    T_STREQ(test_forwarded_command, "video");
    wst_holds(0, 1);
    T_EQ(Cvar_Integer("r_hdr_calibrate", -1), 0); /* a preview ends with its page */
    T_EQ(Cvar_Integer("r_hdr_compare", -1), 0);
    wst_click(WST_VIDEO);
    wst_click(WST_CANCEL "list");
    wst_holds(0, 0);

    /* OK on both keeps both, and nothing is left to take back. */
    wst_click(WST_BEGIN "video"), wst_click(WST_STEP "inner"), wst_click(WST_INNER);
    wst_click(WST_STEP_OK "video"), wst_click(WST_OK "list");
    wst_click(WST_CANCEL "list");
    wst_holds(0, 1);
    CL_WindowClear();
}

/* The page stays until the server's next one is here, so a double click presses its button twice. */
TEST(client_window, a_double_click_on_an_inner_page_leaves_the_first_pages_edit) {
    static cstring_t const buttons[] = { WST_STEP_OK "video", WST_STEP_CANCEL "video" };
    FOR_LOOP(i, 2) {
        wst_reset();
        wst_click(WST_BEGIN "video"), wst_click(WST_VIDEO);
        wst_click(WST_STEP "inner"), wst_click(WST_INNER);
        wst_click(buttons[i]), wst_press();
        wst_holds(1, i ? 0 : 1);
        wst_click(WST_CANCEL "list");
        wst_holds(0, 0);
    }
    CL_WindowClear();
}

/* Escape is Cancel on each page, one page at a time. */
TEST(client_window, escape_on_an_inner_page_takes_back_its_own_changes) {
    char escape[32];
    wst_reset();
    snprintf(escape, sizeof(escape), "%s %u", UI_WINDOW_ESCAPE_COMMAND, (unsigned)WST_WINDOW);
    wst_click(WST_BEGIN "video"), wst_click(WST_VIDEO);
    wst_click(WST_STEP "inner"), wst_click(WST_INNER);
    T_ASSERT(CL_WindowKeyEvent(K_ESCAPE, 0));
    T_STREQ(test_forwarded_command, escape);
    wst_holds(1, 0);
    wst_page(WST_VIDEO); /* where the game leads from there */
    T_ASSERT(CL_WindowKeyEvent(K_ESCAPE, 0));
    wst_holds(0, 0);
    CL_WindowClear();
}

/* Another window may take the inner page's place. The next page the player opens from the list has no step in it. */
TEST(client_window, a_page_from_the_list_ends_a_step_left_open) {
    wst_reset();
    wst_click(WST_BEGIN "video"), wst_click(WST_VIDEO);
    wst_click(WST_STEP "inner"), wst_click(WST_INNER);
    wst_click("menu");
    wst_click(WST_BEGIN "sound"), wst_page(WST_VIDEO);
    T_ASSERT(CL_WindowKeyEvent(K_ESCAPE, 0));
    wst_holds(0, 0);

    /* An edit that a cleared client ends takes its step along. */
    wst_click(WST_BEGIN "video"), wst_click(WST_VIDEO), wst_click(WST_STEP "inner");
    CL_WindowClear();
    wst_click(WST_BEGIN "video"), wst_click(WST_INNER);
    wst_click(WST_CANCEL "list");
    wst_holds(1, 0);
    CL_WindowClear();
}

/* A step with no edit around it begins one, so the page it leads back to has something to cancel. */
TEST(client_window, a_step_without_an_edit_begins_one) {
    wst_reset();
    wst_click(WST_STEP "inner"), wst_click(WST_INNER);
    wst_click(WST_STEP_CANCEL "video");
    wst_holds(0, 0);
    wst_click(WST_VIDEO);
    wst_holds(1, 0);
    wst_click(WST_CANCEL "list");
    wst_holds(0, 0);
    CL_WindowClear();
}

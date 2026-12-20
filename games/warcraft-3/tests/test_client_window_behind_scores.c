/* test_client_window_behind_scores.c - a dialog the game opens while a presentation (the score screen) is up is not
 * drawn, and must not take the presentation's clicks either (#3240). A LAN game's map script runs on behind the score
 * screen, so a victory dialog a trigger opened there left every player with an OK that did nothing. */
#include "test.h"
#include "../../client/client.h"
#include "../../client/cl_window.h"

void test_client_stubs_init(void);
void crs_score_screen(void);
extern char test_forwarded_command[128];
extern unsigned int test_sdl_ticks;

#define CWB_DIALOG 77 // window id and class; any but the score screen's

static void cwb_draw_text(drawText_t const *text) { (void)text; }

/* A modal dialog without frames, opened or closed as the game does it. */
static void cwb_dialog(int op) {
    uint8_t buf[64];
    sizeBuf_t sb;
    SZ_Init(&sb, buf, sizeof(buf));
    MSG_WriteByte(&sb, svc_window); MSG_WriteByte(&sb, op); MSG_WriteLong(&sb, CWB_DIALOG);
    if (op == UI_WINDOW_OPEN) {
        MSG_WriteLong(&sb, CWB_DIALOG); MSG_WriteLong(&sb, UI_WINDOW_MODAL | UI_WINDOW_NO_PAUSE | UI_WINDOW_NO_ESCAPE);
        MSG_WriteLong(&sb, 0); MSG_WriteShort(&sb, 0); MSG_WriteLong(&sb, 1); MSG_WriteByte(&sb, 0);
    }
    sb.readcount = 0;
    CL_ParseServerMessage(&sb);
}

static void cwb_click(void) {
    CL_WindowMouseOver(128, 256); /* lays the window out */
    CL_WindowMouseEvent(MENU_MOUSE_DOWN, 128, 256, 1);
    CL_WindowMouseEvent(MENU_MOUSE_UP, 128, 256, 1);
    CL_WindowDraw();
    test_sdl_ticks += 400; /* the fade has reached black */
    CL_WindowDraw();
}

TEST(client_window_scores, a_dialog_behind_the_score_screen_leaves_its_ok_alive) {
    test_client_stubs_init(); CL_WindowClear();
    re.DrawText = cwb_draw_text;
    cls.state = ca_active;
    crs_score_screen();
    cwb_dialog(UI_WINDOW_OPEN);
    test_forwarded_command[0] = '\0';
    cwb_click();
    T_STREQ(test_forwarded_command, "scorescreen_continue");
    T_ASSERT(CL_WindowBlackoutSent());
    CL_WindowClear();
    cls.state = ca_disconnected;
}

/* Without a presentation the frontmost dialog still owns the input. */
TEST(client_window_scores, a_dialog_in_the_game_still_takes_the_input) {
    test_client_stubs_init(); CL_WindowClear();
    cls.state = ca_active;
    cwb_dialog(UI_WINDOW_OPEN);
    T_ASSERT(CL_WindowModalActive());
    T_ASSERT(CL_WindowMouseOver(900, 700)); /* modal: it takes the pointer everywhere */
    cwb_dialog(UI_WINDOW_CLOSE);
    T_ASSERT(!CL_WindowModalActive());
    cls.state = ca_disconnected;
}

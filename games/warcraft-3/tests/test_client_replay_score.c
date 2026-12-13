/* test_client_replay_score.c — a replay's end shows the score screen it recorded, and its OK leaves the replay for the
 * Single Player menu, as in 1.29.2 (issue #845). The replay's controls take every input, but a recorded presentation
 * (the score screen) gets the mouse as in the game; its OK fades to black and, with no server to take the next step,
 * disconnects, which returns a replay to Single Player (CL_DisconnectMenu). In a game the OK still goes to the server. */
#include <SDL2/SDL.h>

#include "test.h"
#include "../../client/client.h"
#include "../../client/cl_replay.h"

void test_client_stubs_init(void);
extern char test_forwarded_command[128];
extern char test_cbuf_last[256];
extern unsigned int test_sdl_ticks;

static void crs_draw_text(drawText_t const *text) { (void)text; }

/* The score screen as the game sends it: a modal presentation whose one button is OK at the canvas' top left; also
 * test_client_replay_exit.c's. */
void crs_score_screen(void) {
    uint8_t buf[512], arena[128] = { 0 };
    sizeBuf_t sb;
    uiFrame_t empty = { 0 }, frame = { .number = 1, .flags = { .type = FT_TEXT } };
    uiLabel_t label = { 0 };
    cstring_t const ok = UI_WINDOW_BLACKOUT_COMMAND_PREFIX "scorescreen_continue";
    uint32_t const at = 1, len = (uint32_t)strlen(ok) + 1;

    SZ_Init(&sb, buf, sizeof(buf));
    memcpy(arena + at, ok, len);
    frame.onclick = (cstring_t)(uintptr_t)at;
    frame.size.width = 0.2f, frame.size.height = 0.2f;
    frame.points.x[FPP_MIN] = MAKE(uiFramePoint_t, .used = 1, .offset = 0.05f * UI_FRAMEPOINT_SCALE);
    frame.points.y[FPP_MIN] = MAKE(uiFramePoint_t, .used = 1, .offset = -0.1f * UI_FRAMEPOINT_SCALE);
    MSG_WriteByte(&sb, svc_window); MSG_WriteByte(&sb, UI_WINDOW_OPEN);
    MSG_WriteLong(&sb, 9); MSG_WriteLong(&sb, 109); MSG_WriteLong(&sb, UI_WINDOW_MODAL | UI_WINDOW_PRESENTATION);
    MSG_WriteDeltaUIWindowFrame(&sb, &empty, &frame, true);
    MSG_WriteByte(&sb, sizeof(label)); MSG_Write(&sb, &label, sizeof(label));
    MSG_WriteLong(&sb, 0); MSG_WriteShort(&sb, 0);
    MSG_WriteLong(&sb, at + len); MSG_Write(&sb, arena, at + len);
    sb.readcount = 0;
    CL_ParseServerMessage(&sb);
}

/* A left click on OK the way the client gets it, through the replay's input first while one plays; then the fade. */
static void crs_click_ok_and_fade(void) {
    SDL_Event down = { .button = { .type = SDL_MOUSEBUTTONDOWN, .button = SDL_BUTTON_LEFT, .x = 128, .y = 256 } };
    SDL_Event up = { .button = { .type = SDL_MOUSEBUTTONUP, .button = SDL_BUTTON_LEFT, .x = 128, .y = 256 } };
    test_forwarded_command[0] = '\0'; /* opening it claimed the pause ("pause 1"), which a replay drops */
    CL_WindowMouseOver(128, 256); /* lays the window out */
    if (!CL_ReplayInputEvent(&down)) CL_WindowMouseEvent(MENU_MOUSE_DOWN, 128, 256, 1);
    if (!CL_ReplayInputEvent(&up)) CL_WindowMouseEvent(MENU_MOUSE_UP, 128, 256, 1);
    CL_WindowDraw();
    test_sdl_ticks = 400; /* the fade has reached black */
    CL_WindowDraw();
}

TEST(replay_playback, the_score_screen_at_a_replays_end_leaves_it_with_ok) {
    clReplay_t const old = cl_replay;
    test_client_stubs_init(); CL_WindowClear();
    re.DrawText = crs_draw_text, test_cbuf_last[0] = '\0';
    cls.state = ca_active, cl_replay.active = true;
    crs_score_screen();
    crs_click_ok_and_fade();
    T_STREQ(test_cbuf_last, "disconnect\n"); /* the replay ends: CL_DisconnectMenu shows Single Player */
    T_STREQ(test_forwarded_command, "");
    CL_WindowClear();
    cl_replay = old, cls.state = ca_disconnected;
}

TEST(replay_playback, the_score_screen_in_a_game_still_tells_the_server) {
    test_client_stubs_init(); CL_WindowClear();
    re.DrawText = crs_draw_text, test_cbuf_last[0] = '\0';
    cls.state = ca_active;
    crs_score_screen();
    crs_click_ok_and_fade();
    T_STREQ(test_forwarded_command, "scorescreen_continue");
    T_STREQ(test_cbuf_last, "");
    CL_WindowClear();
    cls.state = ca_disconnected;
}

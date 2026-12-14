/* test_replay_edge_scroll.c — while a replay plays the camera is the watched player's recorded camera (issue #1326):
 * the mouse at the window's edge neither scrolls it nor shows the scroll cursor, as the replay bar already keeps
 * every key and click from the world (docs/architecture/replays.md, Playback). In a game the same edge still
 * scrolls. Runs in the engine test binary, which links client/cl_input.c. */
#include <SDL2/SDL.h>
#include "test.h"
#include "../../../client/client.h"
#include "../../../client/cl_replay.h"

extern mouseEvent_t mouse;

static size2_t tres_window(void) { return (size2_t){ 1024, 768 }; }

TEST(client_input, replay_playback_mouse_edge_leaves_the_camera_alone) {
    struct client_state *saved = MemAlloc(sizeof(cl));
    struct client_static const old_cls = cls;
    refExport_t const old_re = re;
    mouseEvent_t const old_mouse = mouse;
    bool const old_active = cl_replay.active;
    float const old_edge = Cvar_Value("cl_camera_edge_scroll", 0), old_margin = Cvar_Value("cl_camera_edge_margin", 6);
    memcpy(saved, &cl, sizeof(cl));
    memset(&cl, 0, sizeof(cl));
    cls.state = ca_active; cls.key_dest = key_game;
    cl.playerstate.client_ui_state = CLIENT_UI_GAME;
    re.GetWindowSize = tres_window;
    Cvar_Set("cl_camera_edge_scroll", "1"); Cvar_Set("cl_camera_edge_margin", "0");
    FOR_LOOP(i, MAX_LAYOUT_LAYERS) SCR_ClearLayoutLayer(i);
    /* The pointer moves into the window's top-left corner: an origin no pointer event set does not scroll (#1776).
     * The motion arrives in the console so the hover pick stays out of it. */
    cls.key_dest = key_console;
    T_ASSERT(!SDL_InitSubSystem(SDL_INIT_EVENTS));
    T_EQ(SDL_PushEvent(&(SDL_Event){ .motion = { .type = SDL_MOUSEMOTION, .x = 0, .y = 0 } }), 1);
    CL_Input();
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
    cls.key_dest = key_game;
    cl_replay.active = false;
    vec2_t const game = CL_MouseScroll();
    T_FEQ(game.x, -1, 0.001f); /* in a game the edge scrolls */
    T_FEQ(game.y, 1, 0.001f);
    cl_replay.active = true;
    vec2_t const replay = CL_MouseScroll();
    T_FEQ(replay.x, 0, 0.001f);
    T_FEQ(replay.y, 0, 0.001f);
    cl_replay.active = old_active;
    cl = *saved; MemFree(saved); cls = old_cls; re = old_re; mouse = old_mouse;
    FOR_LOOP(i, MAX_LAYOUT_LAYERS) SCR_SetLayoutLayer(i, cl.layout[i]);
    Cvar_SetValue("cl_camera_edge_scroll", old_edge); Cvar_SetValue("cl_camera_edge_margin", old_margin);
}

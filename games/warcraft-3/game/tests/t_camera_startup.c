#ifdef BZ_TESTS
#include "t_utils.h"

/* Lost Temple, #2315. Save both reads in the quick position so the end-of-frame camera cannot mask a stale sample. */
static void cstart_sample(cstring_t move, vec2_t expected) {
    char script[1024];
    gameClient_t *client = game.clients;
    setup_test_world();
    client->ps.vieworigin = (vec3_t){ -6784, -2752, 0 };
    client->camera.state.position = (vec2_t){ -6784, -2752 };
    currentplayer = &client->ps;
    snprintf(script, sizeof(script),
        "globals\n"
        "  integer calls = 0\n"
        "  real initial = 0\n"
        "endglobals\n"
        "function Sample takes nothing returns nothing\n"
        "  if initial == -6784 then\n"
        "    call SetCameraQuickPosition(GetCameraTargetPositionX(), GetCameraTargetPositionY())\n"
        "  endif\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set calls = calls + 1\n"
        "  if calls == 2 then\n" /* run_test_jass calls main once before the real startup path. */
        "    call %s\n"
        "    set initial = GetCameraTargetPositionX()\n"
        "    call TimerStart(CreateTimer(), 0, false, function Sample)\n"
        "  endif\n"
        "endfunction\n", move);
    T_ASSERT(run_test_jass(script));
    level.started = true;
    level.scriptsStarted = false;
    globals.RunFrame();
    T_ASSERT(client->camera.quick_position_set);
    T_EQ(client->camera.quick_position.x, expected.x);
    T_EQ(client->camera.quick_position.y, expected.y);
    level.started = level.scriptsStarted = false;
    reset_entities();
}

TEST(wc3_camera_startup, main_keeps_the_start_and_its_zero_timer_sees_the_move) {
    cstart_sample("SetCameraPosition(512, -512)", (vec2_t){ 512, -512 });
}

TEST(wc3_camera_startup, a_timed_pan_does_not_jump_to_its_destination) {
    cstart_sample("PanCameraToTimed(512, -512, 5)", (vec2_t){ -6784, -2752 });
}
#endif

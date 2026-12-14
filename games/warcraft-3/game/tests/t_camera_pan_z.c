#ifdef BZ_TESTS
/*
 * t_camera_pan_z.c: retail 1.29.2 CGameCamera::Pan / PanTimed height contract.
 *
 * Retail skips the useZ height animation on its instant-snap paths (duration <
 * 0.001 or XY displacement < 0.001), leaving CAMERA_FIELD_ZOFFSET untouched.
 * Custom maps such as Green Circle TD call PanCameraToTimedWithZ(0, 0, 5000, 0)
 * at init; applying 5000 placed the camera past farz and rendered black.
 */

#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);

static void reset_pan_z_camera(gameClient_t *gc, vec2_t pos, float zoff) {
    gc->ps.number = 0;
    gc->camera.state.position = pos;
    gc->camera.state.z_offset = zoff;
    gc->camera.target_height = G_MakeServerOrigin(pos.x, pos.y, 0.0f).z;
    gc->camera.old_state = gc->camera.state;
    gc->camera.start_time = gc->camera.end_time = level.time;
    G_ClearCameraPan(gc);
}

TEST(wc3_camera_pan_z, timed_pan_zero_duration_keeps_z_offset) {
    gameClient_t *gc = &game.clients[0];
    level.time = 100;
    reset_pan_z_camera(gc, MAKE(vec2_t, 500.0f, -400.0f), 0.0f);
    currentplayer = &gc->ps;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call PanCameraToTimedWithZ(0.0, 0.0, 5000.0, 0.0)\n"
        "endfunction\n"));
    T_ASSERT(!gc->camera.pan.active);
    T_FEQ(gc->camera.state.position.x, 0.0f, 0.001f);
    T_FEQ(gc->camera.state.position.y, 0.0f, 0.001f);
    T_FEQ(gc->camera.state.z_offset, 0.0f, 0.001f);
    currentplayer = NULL;
}

TEST(wc3_camera_pan_z, timed_pan_zero_distance_keeps_z_offset) {
    gameClient_t *gc = &game.clients[0];
    level.time = 100;
    reset_pan_z_camera(gc, MAKE(vec2_t, 128.0f, 256.0f), 40.0f);
    currentplayer = &gc->ps;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call PanCameraToTimedWithZ(128.0, 256.0, 5000.0, 2.0)\n"
        "endfunction\n"));
    T_ASSERT(!gc->camera.pan.active);
    T_FEQ(gc->camera.state.z_offset, 40.0f, 0.001f);
    currentplayer = NULL;
}

TEST(wc3_camera_pan_z, timed_pan_with_displacement_and_duration_interpolates_z_offset) {
    gameClient_t *gc = &game.clients[0];
    level.time = 100;
    reset_pan_z_camera(gc, MAKE(vec2_t, 0.0f, 0.0f), 0.0f);
    currentplayer = &gc->ps;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call PanCameraToTimedWithZ(200.0, 300.0, 400.0, 2.0)\n"
        "endfunction\n"));
    T_ASSERT(gc->camera.pan.active);
    T_FEQ(gc->camera.state.z_offset, 400.0f, 0.001f);
    level.time = 1100;
    G_RunClients();
    T_FEQ(gc->ps.vieworigin.z, gc->camera.target_height + 200.0f, 0.001f);
    currentplayer = NULL;
}

TEST(wc3_camera_pan_z, default_pan_with_z_requires_displacement) {
    gameClient_t *gc = &game.clients[0];
    level.time = 100;
    reset_pan_z_camera(gc, MAKE(vec2_t, 64.0f, 64.0f), 25.0f);
    currentplayer = &gc->ps;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call PanCameraToWithZ(64.0, 64.0, 5000.0)\n"
        "endfunction\n"));
    T_FEQ(gc->camera.state.z_offset, 25.0f, 0.001f);

    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call PanCameraToWithZ(320.0, 64.0, 180.0)\n"
        "endfunction\n"));
    T_FEQ(gc->camera.state.z_offset, 180.0f, 0.001f);
    currentplayer = NULL;
}

#endif

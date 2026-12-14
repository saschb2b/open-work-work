#ifdef BZ_TESTS
/*
 * SetCameraRotateMode(x, y, radiansToSweep, duration) turns the camera round a point (Blizzard.j's
 * RotateCameraAroundLocBJ passes degrees * bj_DEGTORAD). It was not registered, so a call unwound the calling
 * thread: Angel Arena Allstars 1.61's duel trigger stopped at it and never announced the duel or started its timer.
 * A full turn, 2π, must turn the view once round, which a field transition's shortest arc cannot express.
 */

#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);

#define CRM_YAW0 270.0f // degrees; view yaw of authored rotation 90 at a positive pitch (G_CameraAuthoredToYaw)

/* The signed difference a - b folded into (-180, 180], so a full turn compares equal to none. */
static float crm_angle_diff(float a, float b) {
    float d = fmodf(a - b, 360.0f);
    return d > 180.0f ? d - 360.0f : d <= -180.0f ? d + 360.0f : d;
}

TEST(wc3_camera_rotate_mode, full_sweep_turns_round_the_point_and_the_thread_goes_on) {
    gameClient_t *gc = &game.clients[0];
    level.time = 100;
    gc->ps.number = 0;
    gc->camera.state.position = MAKE(vec2_t, 0.0f, 0.0f);
    gc->camera.state.viewangles = MAKE(vec3_t, 56.0f, 0.0f, CRM_YAW0);
    gc->camera.old_state = gc->camera.state;
    gc->camera.start_time = gc->camera.end_time = level.time;
    G_ClearCameraPan(gc);
    currentplayer = &gc->ps;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetCameraRotateMode(256.0, 512.0, 6.2831853, 10.0)\n"
        "  call SetCameraField(CAMERA_FIELD_ZOFFSET, 64.0, 0.0)\n"
        "endfunction\n"));
    T_FEQ(gc->camera.state.z_offset, 64.0f, 0.001f);
    level.time = 100 + 2500;
    G_RunClients();
    T_FEQ(crm_angle_diff(gc->ps.viewangles.z, CRM_YAW0), -90.0f, 0.01f);
    level.time = 100 + 5000;
    G_RunClients();
    T_FEQ(fabsf(crm_angle_diff(gc->ps.viewangles.z, CRM_YAW0)), 180.0f, 0.01f);
    /* The target orbits the point from where it was (1.29.2, #414): half way it is opposite, then back home. */
    T_FEQ(gc->ps.vieworigin.x, 512.0f, 0.01f);
    T_FEQ(gc->ps.vieworigin.y, 1024.0f, 0.01f);
    level.time = 100 + 10000;
    G_RunClients();
    T_FEQ(crm_angle_diff(gc->ps.viewangles.z, CRM_YAW0), 0.0f, 0.01f);
    T_FEQ(gc->ps.vieworigin.x, 0.0f, 0.01f);
    T_FEQ(gc->ps.vieworigin.y, 0.0f, 0.01f);
    level.time = 100 + 12000;
    G_RunClients();
    T_FEQ(crm_angle_diff(gc->ps.viewangles.z, CRM_YAW0), 0.0f, 0.01f);
    currentplayer = NULL;
}

/* StopCamera freezes a sweep where it is, as it freezes any in-flight camera transition. */
TEST(wc3_camera_rotate_mode, stop_camera_freezes_the_sweep) {
    gameClient_t *gc = &game.clients[0];
    level.time = 100;
    gc->ps.number = 0;
    gc->camera.state.position = MAKE(vec2_t, 0.0f, 0.0f);
    gc->camera.state.viewangles = MAKE(vec3_t, 56.0f, 0.0f, CRM_YAW0);
    gc->camera.old_state = gc->camera.state;
    gc->camera.start_time = gc->camera.end_time = level.time;
    G_ClearCameraPan(gc);
    currentplayer = &gc->ps;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetCameraRotateMode(0.0, 0.0, 6.2831853, 4.0)\n"
        "endfunction\n"));
    level.time = 100 + 1000;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call StopCamera()\n"
        "endfunction\n"));
    level.time = 100 + 3000;
    G_RunClients();
    T_FEQ(crm_angle_diff(gc->ps.viewangles.z, CRM_YAW0), -90.0f, 0.01f);
    currentplayer = NULL;
}

#endif

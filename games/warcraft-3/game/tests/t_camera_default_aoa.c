#ifdef BZ_TESTS
/*
 * A camera field set on the game's default camera keeps the view facing north. The default pitch is stored as 326,
 * the same orientation as AoA 304's -394 modulo 360; reading the rotation back by the pitch's sign took 326 for a low
 * AoA above the target and turned the view 180 degrees whenever a map set the AoA alone. Battle Tanks sets AoA 305 at
 * its start, which turned every player's view to the south while the minimap's camera box stayed where it was.
 */

#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);

/* The spawn's camera (g_spawn.c): the default Euler angles, distance and field of view. */
static gameClient_t *cda_default_camera(void) {
    gameClient_t *gc = &game.clients[0];
    gameCamera_t cam;
    T_ASSERT(CL_GameDefaultCamera(&cam));
    level.time = 100;
    gc->ps.number = 0;
    gc->camera.state.viewangles = MAKE(vec3_t, cam.pitch, 0.0f, cam.yaw);
    gc->camera.state.target_distance = cam.distance;
    gc->camera.state.fov = cam.fov;
    gc->camera.old_state = gc->camera.state;
    gc->camera.start_time = gc->camera.end_time = level.time;
    gc->camera.rotate.active = false;
    G_ClearCameraPan(gc);
    currentplayer = &gc->ps;
    G_RunClients();
    return gc;
}

TEST(wc3_camera_default_aoa, the_default_camera_reads_aoa_304_and_rotation_90) {
    cda_default_camera();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(RAbsBJ(GetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK) * 57.2957795 - 304.0) < 0.1, \"aoa\")\n"
        "  call BJassAssert(RAbsBJ(GetCameraField(CAMERA_FIELD_ROTATION) * 57.2957795 - 90.0) < 0.1, \"rotation\")\n"
        "endfunction\n"));
    currentplayer = NULL;
}

TEST(wc3_camera_default_aoa, setting_the_aoa_alone_keeps_the_view_facing_north) {
    gameClient_t *gc = cda_default_camera();
    float yaw = gc->ps.viewangles.z;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 305.0, 0.0)\n"
        "endfunction\n"));
    G_RunClients();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(RAbsBJ(GetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK) * 57.2957795 - 305.0) < 0.1, \"aoa\")\n"
        "  call BJassAssert(RAbsBJ(GetCameraField(CAMERA_FIELD_ROTATION) * 57.2957795 - 90.0) < 0.1, \"rotation\")\n"
        "endfunction\n"));
    /* The same heading as the default's, modulo a full turn. */
    T_FEQ(fmodf(gc->ps.viewangles.z - yaw + 720.0f, 360.0f), 0.0f, 0.01f);
    currentplayer = NULL;
}
#endif

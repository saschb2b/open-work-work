#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);

/* 1.29.2 on flat ground: the linear fog ramp gives the focal length in pixels at 800x600 (#1058).
 * Check the actual lens sent to the client after both reset and a script changing the field. */
TEST(wc3_camera_projection, flat_ground_matches_retail_fog_rows) {
    gameClient_t *gc = &game.clients[0];
    player_t *saved = currentplayer;
    gc->ps.number = 0;
    currentplayer = &gc->ps;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call ResetToGameCamera(0.0)\n"
        "endfunction\n"));
    G_RunClients();
    T_FEQ(gc->ps.vieworigin.z, CM_GetHeightAtPoint(gc->ps.vieworigin.x, gc->ps.vieworigin.y), 0.01f);
    T_FEQ(225.0f / tanf(DEG2RAD(gc->ps.fov * 0.5f)), 729.0f, 1.0f);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(RAbsBJ(GetCameraField(CAMERA_FIELD_FIELD_OF_VIEW)*57.29578-70.0)<0.01, \"FOV\")\n"
        "  call SetCameraField(CAMERA_FIELD_FIELD_OF_VIEW, 100.0, 0.0)\n"
        "endfunction\n"));
    G_RunClients();
    T_FEQ(225.0f / tanf(DEG2RAD(gc->ps.fov * 0.5f)), 494.0f, 1.0f);
    currentplayer = saved;
}
#endif

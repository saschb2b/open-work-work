#ifdef BZ_TESTS
/*
 * t_camera_height.c: the ground 1.29.2's camera target stands on (#1233).
 *
 * GetCameraTargetPositionZ with a zero Z offset reads a smoothed copy of the ground, not GetLocationZ. The expected
 * values are retail's own, from tools/parity/probes/camera-height-bump.py: a flat map with single vertices raised by
 * 512, read at block centres, between them and on the bump.
 */

#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);

#define CAMH_SIZE 64 // vertices per side of the test map: room for two bumps 34 vertices apart
#define CAMH_BUMP (0x2000 + 4 * 512) // W3E accurate height of a vertex 512 above the flat 0x2000

static war3mapVertex_t camh_vertices[CAMH_SIZE * CAMH_SIZE];
static war3map_t camh_map;

/* A flat map at the origin with a 512 bump at vertex (12, 12), on a block's corner, and at (46, 46), a block's centre. */
static void camh_world(void) {
    FOR_LOOP(i, CAMH_SIZE * CAMH_SIZE) camh_vertices[i] = (war3mapVertex_t){ .accurate_height = 0x2000, .level = 2 };
    camh_vertices[12 * CAMH_SIZE + 12].accurate_height = camh_vertices[46 * CAMH_SIZE + 46].accurate_height = CAMH_BUMP;
    camh_map = (war3map_t){ .width = CAMH_SIZE, .height = CAMH_SIZE, .vertices = camh_vertices };
    world.map = &camh_map;
}

/* The camera's target Z after SetCameraPosition to vertex (x, y) and a client frame, as GetCameraTargetPositionZ
 * reads it. */
static float camh_target_z(float x, float y) {
    gameClient_t *gc = &game.clients[0];
    char script[256];
    gc->ps.number = 0, gc->camera.state.z_offset = 0, gc->camera.old_state = gc->camera.state;
    currentplayer = &gc->ps;
    snprintf(script, sizeof(script), "function main takes nothing returns nothing\n"
             "  call SetCameraPosition(%g, %g)\nendfunction\n", x * TILE_SIZE, y * TILE_SIZE);
    T_ASSERT(run_test_jass(script));
    G_RunClients();
    currentplayer = NULL;
    return gc->ps.vieworigin.z;
}

TEST(wc3_camera_height, a_bump_on_a_block_corner_reads_as_1_29_2_reads_it) {
    camh_world();
    T_FEQ(CM_GetHeightAtPoint(12 * TILE_SIZE, 12 * TILE_SIZE), 512.0f, 0.001f); /* GetLocationZ stays the ground */
    T_FEQ(camh_target_z(2, 14), 0.0f, 0.002f);
    T_FEQ(camh_target_z(6, 14), 1.792f, 0.002f);
    T_FEQ(camh_target_z(9, 14), 3.218f, 0.002f);
    T_FEQ(camh_target_z(10, 14), 3.722f, 0.002f);
    T_FEQ(camh_target_z(12, 14), 3.765f, 0.002f);
    T_FEQ(camh_target_z(12, 12), 3.808f, 0.002f);
    T_FEQ(camh_target_z(12, 13), 3.808f, 0.002f);
}

TEST(wc3_camera_height, a_bump_on_a_block_centre_reads_as_1_29_2_reads_it) {
    camh_world();
    T_FEQ(camh_target_z(46, 46), 3.325f, 0.002f);
    T_FEQ(camh_target_z(50, 46), 4.395f, 0.002f);
    T_FEQ(camh_target_z(50, 50), 2.774f, 0.002f);
    T_FEQ(camh_target_z(54, 46), 0.0f, 0.002f); /* two blocks off: outside the reach */
}

#endif

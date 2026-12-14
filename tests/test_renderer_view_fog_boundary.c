/* The boundary tint's per-view state (R_SetSceneLight, renderer/r_view.c; issue #1676): a world view hands the ground's
 * program the playable edge in fog coordinates and the fog grid's size, the ramp's unit. A view the game turned the
 * tint off in (EnableWorldFogBoundary(false): RDF_NOFOGBOUNDARY), a view without the world (portraits, UI models) and
 * one without fog data get zero bounds, which tint nothing. Runs in test-renderer-view, whose stubs stand in for GL. */
#include "test.h"
#include "renderer/r_local.h"
#include "renderer/r_game.h"

static vec4_t const fbv_edge = { 0.125f, 0.25f, 0.75f, 0.875f };

/* The game renderer's edge (r_war3map_bounds.c), which this program does not link. */
vec4_t R_FogBoundary(void) { return fbv_edge; }

static void fbv_render(uint32_t rdflags, uint32_t fow_width) {
    viewDef_t view = { .time = 1, .rdflags = rdflags, .fow_width = fow_width, .fow_height = 64 };
    Matrix4_identity(&view.viewProjectionMatrix);
    R_RenderFrame(&view);
}

TEST(renderer_view_fog_boundary, world_view_carries_the_edge_to_the_ground_program) {
    fbv_render(0, 128);
    T_FEQ(tr.scene.fogBounds.x, fbv_edge.x, 0.0f);
    T_FEQ(tr.scene.fogBounds.w, fbv_edge.w, 0.0f);
    T_FEQ(tr.scene.fogTexels.x, 128.0f, 0.0f);
    T_FEQ(tr.scene.fogTexels.y, 64.0f, 0.0f);
    T_FEQ(tr.shader_default.state.scene.fogBounds.z, fbv_edge.z, 0.0f);
}

TEST(renderer_view_fog_boundary, no_edge_where_the_tint_is_off) {
    uint32_t const cases[][2] = { { RDF_NOFOGBOUNDARY, 128 }, { RDF_NOWORLDMODEL, 128 }, { 0, 0 } };
    FOR_LOOP(i, 3) {
        fbv_render(0, 128);
        fbv_render(cases[i][0], cases[i][1]);
        T_FEQ(tr.scene.fogBounds.x, 0.0f, 0.0f);
        T_FEQ(tr.scene.fogBounds.z, 0.0f, 0.0f);
    }
}

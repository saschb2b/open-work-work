/* The scene fog's equation and density reach the fog shaders (#991): u_fogParams is (start, end, density, equation)
 * for terrain, models and shadow splats alike. The renderer uploaded the start and end only. */
#include "test.h"
#include "renderer/r_local.h"

/* The shadow splats take the view's whole fog, and the next view's replaces it. */
TEST(renderer_view, shadow_fog_takes_the_equation_and_density) {
    renderEntity_t ent = {0};
    viewDef_t view = { .time = 1, .fogEnable = true, .fogEquation = FOG_EXP2, .fogStart = 0, .fogEnd = 6000,
        .fogDensity = 0.0002f, .fogColor = {1, 0, 0}, .entities = &ent, .num_entities = 1 };
    spriteState_t const *fog = &tr.shader_shadowSplat.state;
    R_RenderFrame(&view);
    T_ASSERT(fog->fogEnable);
    T_FEQ(fog->fogParams.z, 0.0002f, 1e-9f);
    T_FEQ(fog->fogParams.w, (float)FOG_EXP2, 0.0001f);
    view.fogEquation = FOG_LINEAR;
    R_RenderFrame(&view);
    T_FEQ(fog->fogParams.w, (float)FOG_LINEAR, 0.0001f);
    T_FEQ(fog->fogParams.y, 6000.0f, 0.0001f);
}

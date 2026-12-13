/* The scene fog's equation reaches the view (#991). CS_SCENE_FOG carries "style start end density r g b"; 1.29.2
 * draws style 2 (SetTerrainFogEx 1) as exp(-density depth) and style 3 (SetTerrainFogEx 2) as exp(-(density depth)^2)
 * whatever the start and end (fog-exp.j). The client dropped the density and handed every style the linear range. */
#include "test.h"
#include "../client/client.h"

static void scene_fog(cstring_t value, viewDef_t *view) {
    snprintf(cl.configstrings[CS_SCENE_FOG], sizeof(cl.configstrings[CS_SCENE_FOG]), "%s", value);
    *view = (viewDef_t){0};
    V_UpdateSceneFog(view, true);
}

/* Each positive style picks its equation and keeps its density, range and colour. */
TEST(client_view, scene_fog_carries_its_equation_and_density) {
    viewDef_t view;
    scene_fog("1 800 3500 0.5 0.2 0.3 0.4", &view);
    T_ASSERT(view.fogEnable);
    T_EQ(view.fogEquation, FOG_LINEAR);
    T_FEQ(view.fogStart, 800.0f, 0.0001f);
    T_FEQ(view.fogEnd, 3500.0f, 0.0001f);
    scene_fog("2 0 6000 0.0002 1 0 0", &view);
    T_ASSERT(view.fogEnable);
    T_EQ(view.fogEquation, FOG_EXP);
    T_FEQ(view.fogDensity, 0.0002f, 1e-9f);
    T_FEQ(view.fogColor.x, 1.0f, 0.0001f);
    scene_fog("3 1000 6000 0.001 0 0 1", &view);
    T_ASSERT(view.fogEnable);
    T_EQ(view.fogEquation, FOG_EXP2);
    T_FEQ(view.fogDensity, 0.001f, 1e-9f);
    cl.configstrings[CS_SCENE_FOG][0] = '\0';
}

/* Style 0 disables the fog; a style past the last equation is refused rather than drawn as another one. */
TEST(client_view, scene_fog_off_and_unknown_styles_draw_none) {
    viewDef_t view;
    scene_fog("0 0 6000 0.5 1 0 0", &view);
    T_ASSERT(!view.fogEnable);
    scene_fog("4 0 6000 0.5 1 0 0", &view);
    T_ASSERT(!view.fogEnable);
    scene_fog("2 0 6000 0.5 1 0 0", &view);
    view.fogEnable = true;
    V_UpdateSceneFog(&view, false);
    T_ASSERT(!view.fogEnable);
    cl.configstrings[CS_SCENE_FOG][0] = '\0';
}

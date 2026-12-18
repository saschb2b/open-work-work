/* 1.29.2 draws a model outside a map's playable area black where it would draw visible (UI\MiscData.txt [FogOfWar]
 * BoundaryObject=255,0,0,0) and fogged as inside (FoggedBoundaryObject = FoggedObject), issue #1766. The rule is the
 * model's position as a whole, not each pixel: tools/parity/probes/boundary-models.j drew a tree 60 units outside the
 * west edge lit and one 64 outside black, at scales 0.5, 1 and 2 alike.
 * docs/games/warcraft-3/fog-and-cinematics.md#the-boundary-tint. */
#include "test.h"
#include "renderer/r_local.h"
#include "renderer/r_game.h"
#include "renderer/r_shader.h"
#include "games/warcraft-3/renderer/w3m/r_war3map.h"
#include "test_renderer_boundary_tiles.h"

/* A war3map.w3i (format 25) whose only content the test needs is its four margins. */
static size_t rbm_w3i(uint8_t *out, int32_t const margins[4]) {
    uint32_t const format = 25;
    size_t at = 12;
    memset(out, 0, 160);
    memcpy(out, &format, 4);
    memcpy(out + at, "Probe", 6), at += 6 + 3 + 8 * 4;
    memcpy(out + at, margins, 16), at += 16 + 8;
    return at + 4;
}

#include "test_renderer_boundary_model_edges.inc"
#include "test_renderer_boundary_effect.inc"
#include "test_renderer_boundary_footprint.inc"
#include "test_renderer_boundary_terrain.inc"

/* The probe's map: 64x64 tiles from (-4096, -4096), margins 6, 6, 4 and 8 tiles: the west edge at x = -3328. */
TEST(renderer_boundary_models, a_model_64_outside_the_playable_edge_draws_black) {
    struct render_globals saved = tr;
    int32_t const margins[4] = { 6, 6, 4, 8 };
    war3map_t map = { .width = 65, .height = 65, .center = { -4096, -4096 } };
    uint8_t w3i[160];
    renderEntity_t ent = { 0 };
    tr.world = &map;
    rbt_tiles(&map, margins);
    T_ASSERT(R_W3LoadMapInfo(w3i, rbm_w3i(w3i, margins)));
    tr.scene.fogBounds = R_FogBoundary();
    ent.origin = (vec3_t){ -3328 + 128, 0, 0 };
    T_FEQ(R_W3BoundaryObject(&ent), 0.0f, 0.0f);
    ent.origin.x = -3328 - 60; /* lit in 1.29.2, its trunk over the dark ground */
    T_FEQ(R_W3BoundaryObject(&ent), 0.0f, 0.0f);
    ent.origin.x = -3328 - 64;
    T_FEQ(R_W3BoundaryObject(&ent), 1.0f, 0.0f);
    ent.origin = (vec3_t){ 0, 4096 - 8 * 128 + 64, 0 }; /* well past the north edge */
    T_FEQ(R_W3BoundaryObject(&ent), 1.0f, 0.0f);
    ent.flags = RF_NO_FOGOFWAR; /* drawn without the fog: no tint either */
    T_FEQ(R_W3BoundaryObject(&ent), 0.0f, 0.0f);
    ent.flags = 0;
    tr.scene.fogBounds = (vec4_t){ 0 }; /* EnableWorldFogBoundary(false), a view without the world */
    T_FEQ(R_W3BoundaryObject(&ent), 0.0f, 0.0f);
    R_W3LoadMapInfo(NULL, 0);
    tr = saved;
}

TEST(renderer_boundary_models, model_program_takes_the_weight_in_its_object_fog) {
    /* Visible: black at weight 1; fogged and masked keep the fog's colours, as inside. */
    T_NOT_NULL(strstr(BZ_FOW_OBJECT_GLSL, "vec3 apply_fow_object(vec3 rgb, float fog, float edge)"));
    T_NOT_NULL(strstr(BZ_FOW_OBJECT_GLSL, "vec3 lit = rgb * (1.0 - edge);"));
    T_NOT_NULL(strstr(BZ_FOW_OBJECT_GLSL, ": mix(explored, lit, f * 2.0 - 1.0);"));
    T_NOT_NULL(strstr(sd_model.FragmentBody, "apply_fow_object(col.rgb, fog, v_texcoord2.z)"));
    /* The model program has no varying to spare (gl_shader's 8): the weight rides with the fog coordinate. */
    T_NOT_NULL(strstr(sd_model.VertexBody, "v_texcoord2 = vec3((u_textureMatrix * worldPos4).xy, where.z);"));
    T_NOT_NULL(strstr(sd_model.VertexBody, "v_texcoord2 = vec3((u_textureMatrix * worldPos4).xy, u_boundary);"));
}

/* 1.29.2's boundary tint (issue #1676): ground outside a map's playable area draws at 25/255 where it would draw
 * visible (UI\MiscData.txt [FogOfWar] BoundaryTerrain=230,0,0,0); fogged or never explored it keeps the fog's colours
 * (FoggedBoundaryTerrain = FoggedTerrain). The edge comes from W3E tiles, handed to the ground's program in the fog
 * texture's coordinates; it ramps over one fog cell, as 1.29.2's does. Models take one weight each instead (#1766,
 * test_renderer_boundary_models.c).
 * docs/games/warcraft-3/fog-and-cinematics.md#the-boundary-tint. */
#include "test.h"
#include "renderer/r_local.h"
#include "renderer/r_game.h"
#include "renderer/r_shader.h"
#include "games/warcraft-3/renderer/w3m/r_war3map.h"
#include "test_renderer_boundary_tiles.h"

#define FBT_DECL_SIZE 16384 // bytes; room for a program's generated uniform and varying declarations

/* A war3map.w3i (format 25) whose only content the test needs is its four margins. */
static size_t fbt_w3i(uint8_t *out, int32_t const margins[4]) {
    uint32_t const format = 25;
    size_t at = 12;
    memset(out, 0, 160);
    memcpy(out, &format, 4);
    memcpy(out + at, "Probe", 6), at += 6 + 3 + 8 * 4;
    memcpy(out + at, margins, 16), at += 16 + 8;
    return at + 4;
}

/* (2)BootyBay's terrain, 192x96 tiles from (-12544, -6400), with margins 18, 14, 8 and 16 tiles. */
TEST(renderer_fog_boundary, playable_edge_in_fog_coordinates) {
    struct render_globals saved = tr;
    int32_t const margins[4] = { 18, 14, 8, 16 };
    war3map_t map = { .width = 193, .height = 97, .center = { -12544, -6400 } };
    uint8_t w3i[160];
    tr.world = &map;
    rbt_tiles(&map, margins);
    T_ASSERT(R_W3LoadMapInfo(w3i, fbt_w3i(w3i, margins)));
    vec4_t edge = R_FogBoundary();
    T_FEQ(edge.x, 18.0f / 192.0f, 1e-6f);
    T_FEQ(edge.y, 8.0f / 96.0f, 1e-6f);
    T_FEQ(edge.z, 178.0f / 192.0f, 1e-6f);
    T_FEQ(edge.w, 80.0f / 96.0f, 1e-6f);
    /* SetCameraBounds moves the minimap's area (CS_MINIMAP_WORLD), not the map's playable edge. */
    tr.viewDef.minimapWorld = (rect_t){ -4096, -2048, 8192, 4096 };
    edge = R_FogBoundary();
    T_FEQ(edge.x, 18.0f / 192.0f, 1e-6f);
    T_FEQ(edge.w, 80.0f / 96.0f, 1e-6f);
    tr.world = NULL;
    edge = R_FogBoundary();
    T_FEQ(edge.z, 0.0f, 0.0f);
    tr = saved;
}

TEST(renderer_fog_boundary, ground_program_tints_outside_the_edge) {
    static char decl[FBT_DECL_SIZE];
    /* Visible ground keeps 25 of 255 outside; fogged and masked take the fog's colours as inside. */
    T_NOT_NULL(strstr(BZ_FOW_TERRAIN_GLSL, "vec3 lit = rgb * (1.0 - edge * 230.0 / 255.0);"));
    T_NOT_NULL(strstr(BZ_FOW_TERRAIN_GLSL, ": mix(explored, lit, f * 2.0 - 1.0);"));
    T_NOT_NULL(strstr(sd_default.FragmentBody, "apply_fow_terrain(col.rgb, get_fogofwar(), fow_boundary())"));
    /* One fog cell of ramp, centred on the edge; no edge (zero bounds) tints nothing. */
    T_NOT_NULL(strstr(sd_default.FragmentBody, "max(u_fogBounds.xy - v_texcoord2, v_texcoord2 - u_fogBounds.zw) * u_fogTexels"));
    T_NOT_NULL(strstr(sd_default.FragmentBody, "u_fogBounds.z > u_fogBounds.x ? clamp(max(d.x, d.y) + 0.5, 0.0, 1.0) : 0.0"));
    T_ASSERT(gs_declarations(decl, sizeof(decl), &sd_default, false, GLSL_DIALECT_ES3) > 0);
    T_NOT_NULL(strstr(decl, "vec4 u_fogBounds;"));
    T_NOT_NULL(strstr(decl, "vec2 u_fogTexels;"));
    T_NULL(strstr(sd_model.FragmentBody, "fow_boundary")); /* models: one weight per model, not per pixel (#1766) */
}

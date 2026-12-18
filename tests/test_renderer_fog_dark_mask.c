/* How the fog shades never-explored ground, from the levels a 1.29.2 probe measured on (2)BootyBay with war3map.w3i
 * flag 0x0010 set and cleared (issue #513, docs/games/warcraft-3/minimap-playable-area.md): over a magenta minimap
 * picture visible ground stays 255, fogged 192, never-explored 96 under the dark mask and 0 under the black one;
 * FogMaskEnable(false) shows never-explored ground as fogged. In the 3D view the dark mask keeps 25/255 of the ground. */
#include "test.h"
#include "renderer/r_local.h"
#include "renderer/r_shader.h"

TEST(renderer_fog_dark_mask, view_flags_choose_the_mask) {
    T_EQ(R_FogMaskMode(0), R_FOG_MASK_BLACK);
    T_EQ(R_FogMaskMode(RDF_DARKMASK), R_FOG_MASK_DARK);
    T_EQ(R_FogMaskMode(RDF_NOFOGMASK), R_FOG_MASK_FOGGED);
    /* FogMaskEnable(false) on a 0x10 map: the probe's never-explored ground matched fogged ground there too. */
    T_EQ(R_FogMaskMode(RDF_NOFOGMASK | RDF_DARKMASK), R_FOG_MASK_FOGGED);
    /* FogEnable(false) with mask still on keeps black/dark mask on unexplored ground while lighting explored (#2794). */
    T_EQ(R_FogMaskMode(RDF_NOFOG), R_FOG_MASK_BLACK_NOFOG);
    T_EQ(R_FogMaskMode(RDF_NOFOG | RDF_DARKMASK), R_FOG_MASK_DARK_NOFOG);
    T_EQ(R_FogMaskMode(RDF_NOFOG | RDF_NOFOGMASK), R_FOG_MASK_FOGGED);
}

TEST(renderer_fog_dark_mask, minimap_levels_are_the_probes) {
    cstring_t const body = sd_minimap_fog.FragmentBody;
    T_NOT_NULL(strstr(body, "63.0 / 255.0"));  /* fogged: 192 of 255 left */
    T_NOT_NULL(strstr(body, "159.0 / 255.0")); /* dark mask: 96 of 255 left */
    T_NULL(strstr(body, "230.0 / 255.0"));
}

TEST(renderer_fog_dark_mask, world_shades_by_mask_mode) {
    /* Only the black mask hides models; the dark mask dims them and the fogged mode shades them as fogged. */
    T_NOT_NULL(strstr(sd_model.FragmentBody, "if (fog <= 0.0 && (u_fogMask == 1 || u_fogMask == 3)) discard;"));
    T_NOT_NULL(strstr(BZ_FOW_TERRAIN_GLSL, "(u_fogMask == 2 || u_fogMask == 4) ? rgb * (25.0 / 255.0) : explored"));
    T_NOT_NULL(strstr(BZ_FOW_OBJECT_GLSL, "(u_fogMask == 2 || u_fogMask == 4) ? rgb * (vec3(32.0, 32.0, 48.0) / 255.0) : explored"));
}

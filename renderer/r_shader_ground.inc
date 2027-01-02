/* r_shader_ground.inc - the program of the ground and what lies on it; part of r_shader.c. Included twice: with
 * GROUND_MAPS 1 for ground, cliffs and water that have maps of their own (SURFACE_MAPPED and SURFACE_WAVES), with 0 for
 * all others, whose every pixel would pay for the maps otherwise. The one with maps always lights by the pixel. */
/* --- default: ground/world sprite with per-vertex lighting --------------- */
#define SHADER_TYPE defaultState_t
#if GROUND_MAPS
const shader_desc_t sd_default_maps = {
    .Name = "ground with maps",
#else
const shader_desc_t sd_default = {
    .Name = "default",
#endif
    .Uniforms = {
        UNIFORM(viewProjection, UT_FLOAT_MAT4, PRECISION_HIGH),
        UNIFORM(textureMatrix,  UT_FLOAT_MAT4, PRECISION_HIGH),
        UNIFORM(model,          UT_FLOAT_MAT4, PRECISION_HIGH),
        UNIFORM(lightMatrix,    UT_FLOAT_MAT4, PRECISION_HIGH),
        UNIFORM(normalMatrix,   UT_FLOAT_MAT3_TRANSPOSE, PRECISION_HIGH),
        UNIFORM(lightCount,     UT_INT,        PRECISION_LOW),
        UNIFORM(lights,         UT_FLOAT_MAT4, PRECISION_HIGH, BZ_TERRAIN_LIGHT_MAX),
        UNIFORM(texture,        UT_SAMPLER_2D, PRECISION_LOW),
        UNIFORM(shadowmap,      UT_SAMPLER_2D, PRECISION_LOW),
        UNIFORM(fogOfWar,       UT_SAMPLER_2D, PRECISION_LOW),
        UNIFORM(localShadows,   UT_SAMPLER_2D, PRECISION_HIGH),
        UNIFORM(fogEnable,      UT_BOOL,       PRECISION_LOW),
        UNIFORM(fogColor,       UT_FLOAT_VEC3, PRECISION_LOW),
        UNIFORM(fogParams,      UT_FLOAT_VEC4, PRECISION_HIGH),
        UNIFORM(baseColor,      UT_FLOAT_VEC4, PRECISION_LOW),
        UNIFORM(shadowMode,     UT_INT,        PRECISION_LOW),
        UNIFORM(shadeColor,     UT_FLOAT_VEC4, PRECISION_LOW),
        UNIFORM(shadeGrid,      UT_FLOAT_VEC3, PRECISION_HIGH),
#if GROUND_MAPS
        UNIFORM(orm,            UT_SAMPLER_2D, PRECISION_LOW),
        UNIFORM(normals,        UT_SAMPLER_2D, PRECISION_LOW),
        UNIFORM(waveTime,       UT_FLOAT,      PRECISION_HIGH),
        UNIFORM(occlusion,      UT_FLOAT,      PRECISION_LOW),
#else
        UNIFORM(surface,        UT_INT,        PRECISION_LOW),
        UNIFORM_AT(scene.water, waterMode, UT_INT, PRECISION_LOW),
#endif
        UNIFORM_AT(scene.fogBounds, fogBounds, UT_FLOAT_VEC4, PRECISION_HIGH),
        UNIFORM_AT(scene.fogTexels, fogTexels, UT_FLOAT_VEC2, PRECISION_HIGH),
        BZ_SCENE_UNIFORMS,
    },
    .Attributes = {
        ATTRIB(position, attrib_position, UT_FLOAT_VEC3),
        ATTRIB(texcoord, attrib_texcoord, UT_FLOAT_VEC2),
        ATTRIB(normal,   attrib_normal,   UT_FLOAT_VEC3),
        ATTRIB(color,    attrib_color,    UT_COLOR),
    },
    .Shared = {
        SHARED(texcoord,    UT_FLOAT_VEC2),
        SHARED(texcoord2,   UT_FLOAT_VEC2),
        SHARED(normal,      UT_FLOAT_VEC3),
        SHARED(worldPos,    UT_FLOAT_VEC3),
#if !GROUND_MAPS
        SHARED(lighting,    UT_FLOAT_VEC3),
        SHARED(shadowlight, UT_FLOAT_VEC3),
#endif
        SHARED(color,       UT_COLOR),
        SHARED(shadow,      UT_FLOAT_VEC4),
    },
    .VertexBody =
#if !GROUND_MAPS
        "const int MODEL_LIGHT_OMNI = 0;\n"
        "const int MODEL_LIGHT_DIRECT = 1;\n"
        "const int MODEL_LIGHT_AMBIENT = 2;\n"
        "vec3 apply_environment_light(mat4 light, vec3 n, vec3 worldPos) {\n"
        "  int type = int(light[0].w + 0.5);\n"
        "  vec3 color = light[2].rgb * light[2].a;\n"
        "  vec3 ambient = light[3].rgb * light[3].a;\n"
        "  if (type == MODEL_LIGHT_AMBIENT) return color + ambient;\n"
        "  if (type == MODEL_LIGHT_DIRECT) {\n"
        "    vec3 l = normalize(-light[1].xyz);\n"
        "    return clamp(color * max(dot(n, l), 0.0), vec3(0.0), vec3(1.0)) + ambient;\n"
        "  }\n"
        "  vec3 delta = light[0].xyz - worldPos;\n"
        "  vec3 l = normalize(delta);\n"
        "  float atten = " BZ_OMNI_ATTEN_GLSL("dot(delta, delta)") ";\n"
        "  return clamp(light[2].rgb * atten * max(dot(n, l), 0.0), vec3(0.0), vec3(1.0)) + ambient * atten;\n"
        "}\n"
        "vec3 environment_lighting(vec3 normal, vec3 worldPos) {\n"
        "  vec3 n = normalize(normal);\n"
        "  vec3 result = vec3(0.0);\n"
        "#ifndef BZ_CLASSIC_ONLY\n"
        "  v_shadowlight = vec3(0.0);\n"
        "#endif\n"
        "  for (int i = 0; i < " R_GLSL_INT(BZ_TERRAIN_LIGHT_MAX) "; ++i) {\n"
        "    if (i >= u_lightCount) break;\n"
        "    vec3 contribution = apply_environment_light(u_lights[i], n, worldPos);\n"
        "    result += contribution;\n"
        "#ifndef BZ_CLASSIC_ONLY\n"
        "    if (i == 0 && int(u_lights[i][0].w + 0.5) == MODEL_LIGHT_DIRECT)\n"
        "      v_shadowlight = contribution - u_lights[i][3].rgb * u_lights[i][3].a;\n"
        "#endif\n"
        "  }\n"
        "  return result;\n"
        "}\n"
#endif
        BZ_LIGHTING_MODES_GLSL
        "vec4 vert() {\n"
        "  vec4 pos = u_model * vec4(a_position, 1.0);\n"
        "  v_texcoord = a_texcoord;\n"
        "  v_texcoord2 = (u_textureMatrix * pos).xy;\n"
#if GROUND_MAPS
        "  v_normal = normalize(u_normalMatrix * a_normal);\n"
        "  v_worldPos = pos.xyz;\n"
        "  v_shadow = u_lightMatrix * pos;\n"
#else
        "#ifdef BZ_CLASSIC_ONLY\n"
        "  vec3 norm = normalize(u_normalMatrix * a_normal);\n"
        "  v_lighting = environment_lighting(norm, pos.xyz);\n"
        "#else\n"
        "  v_normal = normalize(u_normalMatrix * a_normal);\n"
        "  v_worldPos = pos.xyz;\n"
        "  v_shadowlight = vec3(0.0);\n"
        /* Enhanced lights each pixel (enh_lighting); the per-vertex sum is Classic's. */
        "  v_lighting = u_lightCount > 0 && u_lightMode != LIGHTING_ENHANCED ?\n"
        "    environment_lighting(v_normal, pos.xyz) : vec3(0.0);\n"
        "  v_shadow = u_lightMatrix * pos;\n"
        "#endif\n"
#endif
        "  v_color = a_color;\n"
        "  return u_viewProjection * pos;\n"
        "}\n",
    .FragmentBody =
        BZ_ENHANCED_FOG_GLSL
        "#ifndef BZ_CLASSIC_ONLY\n"
        BZ_ENHANCED_LIGHT_GLSL_MAX(BZ_TERRAIN_LIGHT_MAX)
#if GROUND_MAPS
        "#ifdef BZ_WAVES\n"
        BZ_ENHANCED_WATER_GLSL
        BZ_ENHANCED_WAVES_GLSL
        "#else\n"
        BZ_MAP_OCCLUSION_GLSL
        BZ_ENHANCED_SURFACE_GLSL(BZ_TERRAIN_LIGHT_MAX)
        "#endif\n"
        "#endif\n"
#else
        BZ_ENHANCED_WATER_GLSL
        BZ_SURFACES_GLSL
        /* The fixed light without an environment light: toward the shadow map's light, which the varying v_lightDir
         * once carried from the vertex stage; it depends on uniforms only, and Enhanced needed the varying slot. */
        "float get_light() {\n"
        "  vec3 toLight = -normalize(vec3(u_lightMatrix[0][2], u_lightMatrix[1][2], u_lightMatrix[2][2]));\n"
        "  return dot(v_normal, toLight * 1.2);\n"
        "}\n"
        "#endif\n"
#endif
        BZ_SHADOW_GLSL
        "#ifndef BZ_CLASSIC_ONLY\n"
        "float get_shadow() {\n"
        "  return u_shadowMode == SHADOW_RECEIVE ? shadow_visibility(u_shadowmap, v_shadow) : 1.0;\n"
        "}\n"
#if !GROUND_MAPS
        "vec3 get_lighting() {\n"
        "  if (u_lightCount > 0) return clamp(v_lighting - v_shadowlight * (1.0 - get_shadow()), vec3(0.0), vec3(1.0));\n"
        "  return vec3(min(1.0, mix(0.35, 1.0, get_shadow() * get_light()) * 1.1));\n"
        "}\n"
#endif
        "#endif\n"
        "#ifdef USE_FOGOFWAR\n"
        "float get_fogofwar() {\n"
        "  return texture(u_fogOfWar, v_texcoord2).r;\n"
        "}\n"
        "#endif\n"
        BZ_FOW_BOUNDARY_GLSL
        BZ_FOW_TERRAIN_GLSL
        "float ground_shade() {\n"
        "  vec2 cell = clamp(v_texcoord2, 0.0, 1.0) * u_shadeGrid.xy;\n"
        "  vec2 piece = min(floor(cell / u_shadeGrid.z) * u_shadeGrid.z, u_shadeGrid.xy - 1.0);\n"
        "  vec2 at = piece + 0.5 + (cell - piece) * (u_shadeGrid.z - 1.0) / u_shadeGrid.z;\n"
        "  return texture(u_shadowmap, at / u_shadeGrid.xy).a;\n"
        "}\n"
        "vec4 frag() {\n"
        "  vec4 texel = texture(u_texture, v_texcoord);\n"
        "  vec4 col = texel * v_color * u_baseColor;\n"
        "  vec3 light;\n"
#if GROUND_MAPS
        "  vec3 n = normalize(v_normal), view = normalize(v_worldPos - u_eye);\n"
        "  float shadow = get_shadow();\n"
        "#ifdef BZ_WAVES\n"
        "  vec3 toSun, sunColor, wave = enh_waves(v_worldPos.xy);\n"
        "  enh_key(toSun, sunColor);\n"
        "  light = enh_lighting(wave, v_worldPos, shadow);\n"
        "  vec4 sea = enh_water(col, vec4(enh_wave_crest(wave, view, toSun)), 1.0, v_color.a, n, wave, view, toSun,\n"
        "                       sunColor, light, shadow);\n"
        "  col = vec4(mix(enh_tone(col.rgb * col.rgb * light * ENH_EXPOSURE), sea.rgb, ENH_WAVE_MIRROR), sea.a);\n"
        "#else\n"
        "  col.rgb = enh_mapped_color(col.rgb * map_occlusion(v_texcoord), n, v_worldPos, view, v_texcoord, shadow, light);\n"
        "#endif\n"
#else
        "#ifdef BZ_CLASSIC_ONLY\n"
        "  light = clamp(v_lighting, vec3(0.0), vec3(1.0));\n"
        "  col.rgb *= light;\n"
        "#else\n"
        /* r_water is its own setting: Enhanced water also runs under Classic lighting, and Classic water under
         * Enhanced lighting is the plain surface lit like the rest. */
        "  bool water = u_surface == SURFACE_WATER && u_waterMode == WATER_ENHANCED;\n"
        "  if ((u_lightMode == LIGHTING_ENHANCED || water) && u_lightCount > 0) {\n"
        "    vec3 n = normalize(v_normal), view = normalize(v_worldPos - u_eye), toSun, sunColor;\n"
        "    float shadow = get_shadow();\n"
        "    enh_key(toSun, sunColor);\n"
        "    vec3 bump = n;\n"
        /* Atlas tiles cannot take a wider mip tap. Differentiate the paint already sampled, keeping the
         * blend mask out of the height and fading the slope where a neighbour is transparent. */
        "    if (u_surface == SURFACE_ATLAS) {\n"
        "      float opaque = clamp(texel.a - fwidth(texel.a), 0.0, 1.0);\n"
        "      bump = enh_relief(n, v_worldPos, dot(texel.rgb, ENH_LUMA), opaque * ENH_ATLAS_RELIEF);\n"
        "    } else if (water || u_surface == SURFACE_RELIEF) {\n"
        "      float height = enh_height(texture(u_texture, v_texcoord, ENH_RELIEF_BIAS));\n"
        "      bump = enh_relief(n, v_worldPos, height, water ? ENH_WATER_RELIEF : 1.0);\n"
        "    }\n"
        "    light = enh_lighting(bump, v_worldPos, shadow);\n"
        "    if (water) {\n"
        /* v_color.a is the Water.slk depth tint's alpha: 0 at the dry rim, rising with depth. */
        "      float mean = enh_height(texture(u_texture, v_texcoord, ENH_WATER_MEAN_BIAS));\n"
        "      col = enh_water(col, texel, mean, v_color.a, n, bump, view, toSun, sunColor, light, shadow);\n"
        "    } else {\n"
        "      col.rgb = enh_material(col.rgb, n, view, toSun, sunColor, light, shadow);\n"
        "    }\n"
        "  } else {\n"
        "    light = get_lighting();\n"
        "    col.rgb *= light;\n"
        "  }\n"
        "#endif\n"
#endif
        /* Baked map texels cover the whole map like the fog-of-war texture; apply before fog shading. */
        "  if (u_shadowMode == SHADOW_BAKED) col.rgb = mix(col.rgb, u_shadeColor.rgb * light, u_shadeColor.a * ground_shade());\n"
        "#ifdef USE_FOGOFWAR\n"
        "  col.rgb = apply_fow_terrain(col.rgb, get_fogofwar(), fow_boundary());\n"
        "#endif\n"
        BZ_SCENE_FOG_GLSL
        "  return col;\n"
        "}\n",
};
#undef SHADER_TYPE

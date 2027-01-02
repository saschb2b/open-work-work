/* r_shader_model.inc - the program of skinned models; part of r_shader.c, which had outgrown one file. Included twice:
 * with MODEL_MAPS 1 for the layers that have maps of their own (modelState_t.materialMaps), with 0 for all others,
 * whose every pixel would pay for the maps otherwise. */
/* --- model: shared skinned shader for MDX, compiled twice -----------------
 * (normal + BZ_USE_INSTANCING).  USE_FOGOFWAR/BZ_USE_MSAA are
 * injected as GLSL defines from the matching C preprocessor macros. The
 * instanced variant reads each instance's matrix and bone palette from a float
 * texture (u_instances): GL 3.1 and GLES 3.0 have no texture buffers on both,
 * and a 16 KB uniform block holds one footman's palette, not a crowd's. That
 * is why bones have two representations; see docs/architecture/model-shader.md. */
#define SHADER_TYPE modelState_t
#if MODEL_MAPS
const shader_desc_t sd_model_maps = {
    .Name = "model with maps",
#else
const shader_desc_t sd_model = {
    .Name = "model",
#endif
    .Uniforms = {
        UNIFORM(bones, UT_FLOAT_MAT4, PRECISION_HIGH, BZ_BONE_PALETTE_MAX, boneCount),
        UNIFORM(viewProjection,            UT_FLOAT_MAT4, PRECISION_HIGH),
        UNIFORM(lightMatrix,               UT_FLOAT_MAT4, PRECISION_HIGH),
        UNIFORM(textureMatrix,             UT_FLOAT_MAT4, PRECISION_HIGH),
        UNIFORM(lightCount,                UT_INT,        PRECISION_LOW),
        UNIFORM(firstBoneLookupIndex,      UT_FLOAT,      PRECISION_LOW),
        UNIFORM(manyGroups,                UT_BOOL,       PRECISION_LOW),
        UNIFORM(lights,                    UT_FLOAT_MAT4, PRECISION_HIGH, BZ_MODEL_LIGHT_MAX),
        UNIFORM(model,                     UT_FLOAT_MAT4, PRECISION_HIGH),
        UNIFORM(normalMatrix,       UT_FLOAT_MAT3_TRANSPOSE, PRECISION_HIGH),
        UNIFORM(texture,                   UT_SAMPLER_2D, PRECISION_LOW),
        UNIFORM(shadowmap,                 UT_SAMPLER_2D, PRECISION_LOW),
        UNIFORM(fogOfWar,                  UT_SAMPLER_2D, PRECISION_LOW),
        UNIFORM(geosetColor,               UT_FLOAT_VEC4, PRECISION_LOW),
        UNIFORM(boundary,                  UT_FLOAT,      PRECISION_LOW),
        UNIFORM(uvMatrix,                  UT_FLOAT_MAT3, PRECISION_HIGH),
        UNIFORM(alphaKey,                  UT_BOOL,       PRECISION_LOW),
        UNIFORM(alphaCutoff,               UT_FLOAT,      PRECISION_LOW),
        UNIFORM(unshaded,                  UT_BOOL,       PRECISION_LOW),
        UNIFORM(fogEnable,                 UT_BOOL,       PRECISION_LOW),
        UNIFORM(fogColor,                  UT_FLOAT_VEC3, PRECISION_LOW),
        UNIFORM(fogParams,                 UT_FLOAT_VEC4, PRECISION_HIGH),
        UNIFORM(shadowMode,                UT_INT,        PRECISION_LOW),
        /* Instanced variant only: float32 matrices need a highp sampler on GLES (the prologue's default is lowp). */
        UNIFORM(instances,                 UT_SAMPLER_2D, PRECISION_HIGH),
        UNIFORM(localShadows,              UT_SAMPLER_2D, PRECISION_HIGH),
#if MODEL_MAPS
        UNIFORM(orm,                       UT_SAMPLER_2D, PRECISION_LOW),
        UNIFORM(normals,                   UT_SAMPLER_2D, PRECISION_LOW),
        UNIFORM(emissiveMap,               UT_SAMPLER_2D, PRECISION_LOW),
        UNIFORM(team,                      UT_SAMPLER_2D, PRECISION_LOW),
        UNIFORM(emissive,                  UT_FLOAT,      PRECISION_LOW),
        UNIFORM(occlusion,                 UT_FLOAT,      PRECISION_LOW),
#endif
        UNIFORM(instanceBase,              UT_INT,        PRECISION_HIGH),
        BZ_SCENE_UNIFORMS,
    },
    .Attributes = {
        ATTRIB(position,     attrib_position,     UT_FLOAT_VEC3),
        ATTRIB(color,        attrib_color,        UT_COLOR),
        ATTRIB(texcoord,     attrib_texcoord,     UT_FLOAT_VEC2),
        ATTRIB(normal,       attrib_normal,       UT_FLOAT_VEC3),
        ATTRIB(skin1,        attrib_skin1,        UT_FLOAT_VEC4),
        ATTRIB(boneWeight1,  attrib_boneWeight1,  UT_FLOAT_VEC4),
    },
    .Shared = {
        SHARED(color,       UT_COLOR),
        SHARED(shadow,      UT_FLOAT_VEC4),
        SHARED(shadowlight, UT_FLOAT_VEC3),
        SHARED(texcoord,    UT_FLOAT_VEC2),
        SHARED(texcoord2,   UT_FLOAT_VEC3), /* the fog texture's coordinate; z the boundary weight (u_boundary) */
        SHARED(lighting,    UT_FLOAT_VEC3),
        SHARED(normal,      UT_FLOAT_VEC3),
        SHARED(worldPos,    UT_FLOAT_VEC3),
    },
    .VertexBody =
        BZ_LIGHTING_MODES_GLSL
        "const int MODEL_LIGHT_OMNI = 0;\n"
        "const int MODEL_LIGHT_DIRECT = 1;\n"
        "const int MODEL_LIGHT_AMBIENT = 2;\n"
        "vec3 apply_light(mat4 light, vec3 n, vec3 worldPos) {\n"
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
        /* A vertex's normal after its bones (the weighted average of their matrices), not normalised: 1.29.2 lights with
         * its length (#3105, docs/games/warcraft-3/mdx-materials.md). A mesh of several matrix groups takes the matrix
         * itself, so a bone at half its size halves the light of the sun and a bent joint is darker. A mesh of one group
         * takes the inverse transpose, so that bone doubles it. */
        "vec3 bone_normal(mat3 bone, vec3 n) {\n"
        "  if (u_manyGroups) return bone * n;\n"
        "  mat3 cofactor = mat3(cross(bone[1], bone[2]), cross(bone[2], bone[0]), cross(bone[0], bone[1]));\n"
        "  float det = dot(bone[0], cofactor[0]);\n"
        "  return cofactor * n / (abs(det) > 1.0e-9 ? det : 1.0e-9);\n"
        "}\n"
        /* Into the world: the entity's own turn and scale give the direction alone. */
        "vec3 world_normal(mat3 entity, vec3 n) {\n"
        "  float size = length(n);\n"
        "  return size > 0.0 ? normalize(entity * n) * size : vec3(0.0);\n"
        "}\n"
        /* Classic lights each vertex; Enhanced passes the normal and position on and lights each pixel. */
        "vec3 vertex_lighting(vec3 n, vec3 worldPos) {\n"
        "  vec3 lighting = vec3(0.0);\n"
        "#ifndef BZ_CLASSIC_ONLY\n"
        "  v_shadowlight = vec3(0.0);\n"
        "  v_normal = n == vec3(0.0) ? n : normalize(n);\n"
        "  v_worldPos = worldPos;\n"
        "  if (u_lightMode == LIGHTING_ENHANCED) return lighting;\n"
        "#endif\n"
        "  for (int i = 0; i < " R_GLSL_INT(BZ_MODEL_LIGHT_MAX) "; ++i) {\n"
        "    if (i >= u_lightCount) break;\n"
        "    vec3 contribution = apply_light(u_lights[i], n, worldPos);\n"
        "    lighting += contribution;\n"
        "#ifndef BZ_CLASSIC_ONLY\n"
        "    if (i == 0 && int(u_lights[i][0].w + 0.5) == MODEL_LIGHT_DIRECT)\n"
        "      v_shadowlight = contribution - u_lights[i][3].rgb * u_lights[i][3].a;\n"
        "#endif\n"
        "  }\n"
        "  return lighting;\n"
        "}\n"
        /* One RGBA32F texel per row of an affine 3x4 matrix, BZ_INSTANCE_ROW_TEXELS texels per texture row. */
        "#ifdef BZ_USE_INSTANCING\n"
        "vec4 instance_texel(int index) {\n"
        "  return texelFetch(u_instances, ivec2(index & " R_GLSL_INT(BZ_INSTANCE_ROW_MASK) ", index >> "
        R_GLSL_INT(BZ_INSTANCE_ROW_SHIFT) "), 0);\n"
        "}\n"
        "mat4 instance_matrix(int index) {\n"
        "  vec4 r0 = instance_texel(index), r1 = instance_texel(index + 1), r2 = instance_texel(index + 2);\n"
        "  return mat4(r0.x, r1.x, r2.x, 0.0, r0.y, r1.y, r2.y, 0.0, r0.z, r1.z, r2.z, 0.0, r0.w, r1.w, r2.w, 1.0);\n"
        "}\n"
        "#endif\n"
        "vec4 vert() {\n"
        "  vec4 pos4 = vec4(a_position, 1.0);\n"
        "  mat4 bone = mat4(0.0);\n"
        /* A draw record is two texels: colour multiplier, then the texel indices of the instance's model matrix
         * and of its bone palette (shared by instances of one pose) and its boundary weight (u_boundary's value);
         * u_firstBoneLookupIndex is the geoset's first palette entry. */
        "#ifdef BZ_USE_INSTANCING\n"
        "  int record = u_instanceBase + gl_InstanceID * 2;\n"
        "  vec4 tint = instance_texel(record);\n"
        "  vec3 where = instance_texel(record + 1).xyz;\n"
        "  int base = int(where.x);\n"
        "  int palette = int(where.y) + int(u_firstBoneLookupIndex) * 3;\n"
        "  if (a_boneWeight1.x >= 0.999) {\n"
        "    bone = instance_matrix(palette + int(a_skin1.x) * 3);\n"
        "  } else {\n"
        "    for (int i = 0; i < 4; ++i) {\n"
        "      if (a_boneWeight1[i] <= 0.0) continue;\n"
        "      bone += instance_matrix(palette + int(a_skin1[i]) * 3) * a_boneWeight1[i];\n"
        "    }\n"
        "  }\n"
        "  vec4 position = vec4((bone * pos4).xyz, 1.0);\n"
        "  mat4 model = instance_matrix(base);\n"
        /* The cofactor matrix is det(M) * inverse(M)^T: after normalize, the same normal as u_normalMatrix. */
        "  mat3 basis = mat3(model);\n"
        "  mat3 normalMatrix = mat3(cross(basis[1], basis[2]), cross(basis[2], basis[0]), cross(basis[0], basis[1]));\n"
        "  vec4 worldPos4 = model * position;\n"
        "  v_color = a_color * tint;\n"
        "  v_texcoord = a_texcoord;\n"
        "  v_texcoord2 = vec3((u_textureMatrix * worldPos4).xy, where.z);\n"
        "  v_lighting = vertex_lighting(world_normal(normalMatrix, bone_normal(mat3(bone), a_normal)), worldPos4.xyz);\n"
        "#ifndef BZ_CLASSIC_ONLY\n"
        "  v_shadow = u_lightMatrix * worldPos4;\n"
        "#endif\n"
        "  return u_viewProjection * worldPos4;\n"
        "#else\n"
        "  if (a_boneWeight1.x >= 0.999) {\n"
        "    bone = u_bones[int(a_skin1.x) + int(u_firstBoneLookupIndex)];\n"
        "  } else {\n"
        "    for (int i = 0; i < 4; ++i) {\n"
        "      if (a_boneWeight1[i] <= 0.0) continue;\n"
        "      bone += u_bones[int(a_skin1[i]) + int(u_firstBoneLookupIndex)] * a_boneWeight1[i];\n"
        "    }\n"
        "  }\n"
        "  vec4 position = vec4((bone * pos4).xyz, 1.0);\n"
        "  vec4 worldPos4 = u_model * position;\n"
        "  v_color = a_color;\n"
        "  v_texcoord = a_texcoord;\n"
        "  v_texcoord2 = vec3((u_textureMatrix * worldPos4).xy, u_boundary);\n"
        "  v_lighting = vertex_lighting(world_normal(u_normalMatrix, bone_normal(mat3(bone), a_normal)), worldPos4.xyz);\n"
        "#ifndef BZ_CLASSIC_ONLY\n"
        "  v_shadow = u_lightMatrix * worldPos4;\n"
        "#endif\n"
        "  return u_viewProjection * worldPos4;\n"
        "#endif\n"
        "}\n",
    .FragmentBody =
        "#ifdef USE_FOGOFWAR\n"
        "float get_fogofwar() {\n"
        "  return texture(u_fogOfWar, v_texcoord2.xy).r;\n"
        "}\n"
        "#endif\n"
        BZ_FOW_OBJECT_GLSL
        BZ_FOW_TERRAIN_GLSL
        BZ_ENHANCED_FOG_GLSL
        BZ_SHADOW_GLSL
#if MODEL_MAPS
        BZ_MAP_OCCLUSION_GLSL
        BZ_MATERIAL_MAPS_GLSL
#endif
        "#ifndef BZ_CLASSIC_ONLY\n"
        BZ_ENHANCED_LIGHT_GLSL
#if MODEL_MAPS
        BZ_ENHANCED_SURFACE_GLSL(BZ_MODEL_LIGHT_MAX)
#endif
        "#endif\n"
        "vec4 frag() {\n"
        "  vec2 uv = (u_uvMatrix * vec3(v_texcoord, 1.0)).xy;\n"
        "  vec4 col = texture(u_texture, uv);\n"
        "  col *= u_geosetColor;\n"
        "  col *= v_color;\n"
#if MODEL_MAPS
        "  col.rgb *= map_tint(uv);\n"
#endif
        "#ifdef BZ_CLASSIC_ONLY\n"
        "  if (!u_unshaded) col.rgb *= min(v_lighting, vec3(1.0));\n"
        "#else\n"
        /* The depth pass needs the cutout only: MSAA's alpha-to-coverage has no samples in a depth map. */
        "  if (u_shadowMode == SHADOW_CAST) {\n"
        "    if (col.a < u_alphaCutoff) discard;\n"
        "    return col;\n"
        "  }\n"
        "  if (!u_unshaded) {\n"
        "    float visible = u_shadowMode == SHADOW_RECEIVE ? shadow_visibility(u_shadowmap, v_shadow) : 1.0;\n"
        "    if (u_lightMode == LIGHTING_ENHANCED) {\n"
        "      vec3 n = normalize(v_normal), view = normalize(v_worldPos - u_eye), toSun, sunColor;\n"
#if MODEL_MAPS
        "      vec3 light;\n"
        "      col.rgb = enh_mapped_color(col.rgb, n, v_worldPos, view, uv, visible, light);\n"
#else
        "      vec3 bump = enh_relief(n, v_worldPos, enh_height(texture(u_texture, uv, ENH_RELIEF_BIAS)), 1.0);\n"
        "      enh_key(toSun, sunColor);\n"
        "      vec3 light = enh_lighting(bump, v_worldPos, visible);\n"
        "      col.rgb = enh_material(col.rgb, n, view, toSun, sunColor, light, visible);\n"
#endif
        "    } else {\n"
        "      col.rgb *= min(v_lighting - v_shadowlight * (1.0 - visible), vec3(1.0));\n"
        "    }\n"
        "  }\n"
        "#endif\n"
#if MODEL_MAPS
        "  col.rgb += map_glow(uv);\n"
#endif
        "#ifdef USE_FOGOFWAR\n"
        "  float fog = get_fogofwar();\n"
        "  if (fog <= 0.0 && (u_fogMask == 1 || u_fogMask == 3)) discard;\n"
        "  if (v_texcoord2.z < 0.0) col.rgb = apply_fow_terrain(col.rgb, fog, -1.0 - v_texcoord2.z);\n"
        "  else col.rgb = apply_fow_object(col.rgb, fog, v_texcoord2.z);\n"
        "#endif\n"
        BZ_SCENE_FOG_GLSL
        "#ifdef BZ_USE_MSAA\n"
        "  if (u_alphaKey) {\n"
        "    float edge = max(fwidth(col.a), 1.0 / 255.0);\n"
        "    col.a = smoothstep(u_alphaCutoff - edge, u_alphaCutoff + edge, col.a);\n"
        "  } else\n"
        "#endif\n"
        "  if (col.a < u_alphaCutoff) discard;\n"
        "  return col;\n"
        "}\n",
};
#undef SHADER_TYPE

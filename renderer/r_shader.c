#include "r_local.h"
#include "r_shader.h"

_Static_assert(LIGHTING_ENHANCED == 1, "BZ_LIGHTING_MODES_GLSL writes lightingMode_t's values into GLSL");
_Static_assert(SURFACE_PLAIN == 0 && SURFACE_RELIEF == 1 && SURFACE_WATER == 2 &&
               SURFACE_ATLAS == 3 && WATER_ENHANCED == 1,
               "BZ_SURFACES_GLSL writes surfaceKind_t's and waterMode_t's values into GLSL");

/* -----------------------------------------------------------------------
 * Built-in renderer programs, described entirely as shader_desc_t.  Bodies
 * define vec4 vert()/frag(); the version prologue, declarations, and main()
 * are generated from the descriptor tables at load time.
 *
 * Each program owns GL handles plus a separate typed value state. Descriptor
 * offsets address values; R_ApplyShader submits them at the draw boundary.
 * ----------------------------------------------------------------------- */

/* --- unlit / ui: texture * vertex-color, no lighting ------------------- */
#define SHADER_TYPE spriteState_t
const shader_desc_t sd_unlit = {
    .Name = "unlit",
    .Uniforms = {
        UNIFORM(viewProjection, UT_FLOAT_MAT4, PRECISION_HIGH),
        UNIFORM(model,          UT_FLOAT_MAT4, PRECISION_HIGH),
        UNIFORM(texture,        UT_SAMPLER_2D, PRECISION_LOW),
    },
    .Attributes = {
        ATTRIB(position, attrib_position, UT_FLOAT_VEC3),
        ATTRIB(texcoord, attrib_texcoord, UT_FLOAT_VEC2),
        ATTRIB(color,    attrib_color,    UT_COLOR),
    },
    .Shared = {
        SHARED(texcoord, UT_FLOAT_VEC2),
        SHARED(color,    UT_COLOR),
    },
    .VertexBody =
        "vec4 vert() {\n"
        "  v_texcoord = a_texcoord;\n"
        "  v_color = a_color;\n"
        "  return u_viewProjection * u_model * vec4(a_position, 1.0);\n"
        "}\n",
    .FragmentBody =
        "vec4 frag() {\n"
        "  return texture(u_texture, v_texcoord) * v_color;\n"
        "}\n",
};
#undef SHADER_TYPE

/* --- minimap: circular mask applied to alpha ---------------------------- */
#define SHADER_TYPE spriteState_t
const shader_desc_t sd_minimap = {
    .Name = "minimap",
    .Uniforms = {
        UNIFORM(viewProjection, UT_FLOAT_MAT4, PRECISION_HIGH),
        UNIFORM(model,          UT_FLOAT_MAT4, PRECISION_HIGH),
        UNIFORM(texture,        UT_SAMPLER_2D, PRECISION_LOW),
    },
    .Attributes = {
        ATTRIB(position, attrib_position, UT_FLOAT_VEC3),
        ATTRIB(texcoord, attrib_texcoord, UT_FLOAT_VEC2),
        ATTRIB(color,    attrib_color,    UT_COLOR),
    },
    .Shared = {
        SHARED(texcoord, UT_FLOAT_VEC2),
        SHARED(color,    UT_COLOR),
    },
    .VertexBody =
        "vec4 vert() {\n"
        "  v_texcoord = a_texcoord;\n"
        "  v_color = a_color;\n"
        "  return u_viewProjection * u_model * vec4(a_position, 1.0);\n"
        "}\n",
    .FragmentBody =
        "vec4 frag() {\n"
        "  float mask = 1.0 - smoothstep(0.49, 0.5, length(v_color.rg - vec2(0.5)));\n"
        "  vec4 tex = texture(u_texture, v_texcoord);\n"
        "  return vec4(tex.rgb, tex.a * mask);\n"
        "}\n",
};
#undef SHADER_TYPE

/* --- splat: crop edges to [0,1] bounds ---------------------------------- */
#define SHADER_TYPE spriteState_t
const shader_desc_t sd_splat = {
    .Name = "splat",
    .Uniforms = {
        UNIFORM(viewProjection, UT_FLOAT_MAT4, PRECISION_HIGH),
        UNIFORM(model,          UT_FLOAT_MAT4, PRECISION_HIGH),
        UNIFORM(texture,        UT_SAMPLER_2D, PRECISION_LOW),
        UNIFORM(fogEnable,      UT_BOOL,       PRECISION_LOW),
        UNIFORM(fogColor,       UT_FLOAT_VEC3, PRECISION_LOW),
        UNIFORM(fogParams,      UT_FLOAT_VEC4, PRECISION_HIGH),
        BZ_SCENE_UNIFORMS,
    },
    .Attributes = {
        ATTRIB(position, attrib_position, UT_FLOAT_VEC3),
        ATTRIB(texcoord, attrib_texcoord, UT_FLOAT_VEC2),
        ATTRIB(color,    attrib_color,    UT_COLOR),
    },
    .Shared = {
        SHARED(texcoord, UT_FLOAT_VEC2),
        SHARED(color,    UT_COLOR),
        SHARED(worldPos, UT_FLOAT_VEC3),
    },
    .VertexBody =
        "vec4 vert() {\n"
        "  vec4 pos = u_model * vec4(a_position, 1.0);\n"
        "  v_texcoord = a_texcoord;\n"
        "  v_color = a_color;\n"
        "  v_worldPos = pos.xyz;\n"
        "  return u_viewProjection * pos;\n"
        "}\n",
    .FragmentBody =
        BZ_ENHANCED_FOG_GLSL
        "float crop_edges(vec2 tc) {\n"
        "  return step(abs(tc.x - 0.5), 0.5) * step(abs(tc.y - 0.5), 0.5);\n"
        "}\n"
        "vec4 frag() {\n"
        "  vec4 col = texture(u_texture, v_texcoord) * v_color;\n"
        "  col.a *= crop_edges(v_texcoord);\n"
        /* Fix (#3131): a selection ring stayed green in fog that had swallowed its unit; 1.29.2 fades both. */
        BZ_SCENE_FOG_GLSL
        "  return col;\n"
        "}\n",
};
#undef SHADER_TYPE

/* --- shadow splat: black silhouette with texture alpha ------------------ */
#define SHADER_TYPE spriteState_t
const shader_desc_t sd_shadow_splat = {
    .Name = "shadow_splat",
    .Uniforms = {
        UNIFORM(viewProjection, UT_FLOAT_MAT4, PRECISION_HIGH),
        UNIFORM(model,          UT_FLOAT_MAT4, PRECISION_HIGH),
        UNIFORM(texture,        UT_SAMPLER_2D, PRECISION_LOW),
        UNIFORM(fogEnable,      UT_BOOL,       PRECISION_LOW),
        UNIFORM(fogColor,       UT_FLOAT_VEC3, PRECISION_LOW),
        UNIFORM(fogParams,      UT_FLOAT_VEC4, PRECISION_HIGH),
        BZ_SCENE_UNIFORMS,
    },
    .Attributes = {
        ATTRIB(position, attrib_position, UT_FLOAT_VEC3),
        ATTRIB(texcoord, attrib_texcoord, UT_FLOAT_VEC2),
        ATTRIB(color,    attrib_color,    UT_COLOR),
    },
    .Shared = {
        SHARED(texcoord, UT_FLOAT_VEC2),
        SHARED(color,    UT_COLOR),
        SHARED(worldPos, UT_FLOAT_VEC3),
    },
    .VertexBody =
        "vec4 vert() {\n"
        "  vec4 pos = u_model * vec4(a_position, 1.0);\n"
        "  v_texcoord = a_texcoord;\n"
        "  v_color = a_color;\n"
        "#ifndef BZ_CLASSIC_ONLY\n"
        "  v_worldPos = pos.xyz;\n"
        "#endif\n"
        "  return u_viewProjection * pos;\n"
        "}\n",
    .FragmentBody =
        BZ_ENHANCED_FOG_GLSL
        "float crop_edges(vec2 tc) {\n"
        "  return step(abs(tc.x - 0.5), 0.5) * step(abs(tc.y - 0.5), 0.5);\n"
        "}\n"
        "vec4 frag() {\n"
        "  vec4 tex = texture(u_texture, v_texcoord);\n"
        "  vec4 col = vec4(0.0, 0.0, 0.0, tex.a * v_color.a * crop_edges(v_texcoord));\n"
        /* Fog the shadow colour before blending, so it no longer darkens already-fogged terrain. */
        BZ_SCENE_FOG_GLSL
        "  return col;\n"
        "}\n",
};
#undef SHADER_TYPE

/* --- commandbutton: clockwise cooldown shade by u_radialShade ----------- */
#define SHADER_TYPE spriteState_t
const shader_desc_t sd_commandbutton = {
    .Name = "commandbutton",
    .Uniforms = {
        UNIFORM(viewProjection, UT_FLOAT_MAT4, PRECISION_HIGH),
        UNIFORM(model,          UT_FLOAT_MAT4, PRECISION_HIGH),
        UNIFORM(texture,        UT_SAMPLER_2D, PRECISION_LOW),
        UNIFORM(radialShade,    UT_FLOAT,      PRECISION_LOW),
    },
    .Attributes = {
        ATTRIB(position, attrib_position, UT_FLOAT_VEC3),
        ATTRIB(texcoord, attrib_texcoord, UT_FLOAT_VEC2),
        ATTRIB(color,    attrib_color,    UT_COLOR),
    },
    .Shared = {
        SHARED(texcoord, UT_FLOAT_VEC2),
        SHARED(color,    UT_COLOR),
    },
    .VertexBody =
        "vec4 vert() {\n"
        "  v_texcoord = a_texcoord;\n"
        "  v_color = a_color;\n"
        "  return u_viewProjection * u_model * vec4(a_position, 1.0);\n"
        "}\n",
    .FragmentBody =
        "vec4 frag() {\n"
        "  vec4 col = texture(u_texture, v_texcoord) * v_color;\n"
        "  vec2 radial = v_texcoord - vec2(0.5);\n"
        "  float angle = atan(radial.x, -radial.y) / 6.28318530718;\n"
        "  angle = angle < 0.0 ? angle + 1.0 : angle;\n"
        "  float elapsed = 1.0 - clamp(u_radialShade, 0.0, 1.0);\n"
        "  float shade = step(elapsed, angle) * step(0.000001, u_radialShade);\n"
        /* 1.29.2 leaves 0.38 to 0.41 of eight sold-out wares' enabled icons (#2941); this was 0.35. */
        "  col.rgb *= mix(1.0, 0.4, shade);\n"
        "  float crop = step(abs(v_texcoord.x - 0.5), 0.5) * step(abs(v_texcoord.y - 0.5), 0.5);\n"
        "  col.a *= crop;\n"
        "  return col;\n"
        "}\n",
};
#undef SHADER_TYPE

/* --- minimap fog: fog-of-war overlay with y-flip ------------------------ */
#define SHADER_TYPE spriteState_t
const shader_desc_t sd_minimap_fog = {
    .Name = "minimap_fog",
    .Uniforms = {
        UNIFORM(viewProjection, UT_FLOAT_MAT4, PRECISION_HIGH),
        UNIFORM(model,          UT_FLOAT_MAT4, PRECISION_HIGH),
        UNIFORM(texture,        UT_SAMPLER_2D, PRECISION_LOW),
        UNIFORM_AT(scene.fogMask, fogMask, UT_INT, PRECISION_LOW),
    },
    .Attributes = {
        ATTRIB(position, attrib_position, UT_FLOAT_VEC3),
        ATTRIB(texcoord, attrib_texcoord, UT_FLOAT_VEC2),
        ATTRIB(color,    attrib_color,    UT_COLOR),
    },
    .Shared = {
        SHARED(texcoord, UT_FLOAT_VEC2),
        SHARED(color,    UT_COLOR),
    },
    .VertexBody =
        "vec4 vert() {\n"
        "  v_texcoord = a_texcoord;\n"
        "  v_color = a_color;\n"
        "  return u_viewProjection * u_model * vec4(a_position, 1.0);\n"
        "}\n",
    .FragmentBody =
        "vec4 frag() {\n"
        /* The mask holds 0 unexplored, 0.5 explored and 1 visible (CL_UpdateFogTextureRows); the alpha is the
         * cover. A 1.29.2 probe over a magenta picture (issue #513) left 192 of 255 on fogged ground, 96 on
         * never-explored ground under the dark mask (u_fogMask 2), 0 under the black mask (1), and drew it as fogged
         * under FogMaskEnable(false) (0). The fogged cover was 163 before: it was calibrated on dark-masked ground. */
        "  float visibility = clamp(texture(u_texture, vec2(v_texcoord.x, 1.0 - v_texcoord.y)).r, 0.0, 1.0);\n"
        "  float fogged = u_fogMask >= 3 ? 0.0 : 63.0 / 255.0;\n"
        "  float unexp = (u_fogMask == 1 || u_fogMask == 3) ? 1.0 : (u_fogMask == 2 || u_fogMask == 4) ? 159.0 / 255.0 : fogged;\n"
        "  float alpha = visibility < 0.5 ? mix(unexp, fogged, visibility * 2.0)\n"
        "                                 : mix(fogged, 0.0, visibility * 2.0 - 1.0);\n"
        "  return vec4(v_color.rgb, alpha);\n"
        "}\n",
};
#undef SHADER_TYPE

#define GROUND_MAPS 0
#include "renderer/r_shader_ground.inc"
#undef GROUND_MAPS
#define GROUND_MAPS 1
#include "renderer/r_shader_ground.inc"
#undef GROUND_MAPS


#define MODEL_MAPS 0
#include "renderer/r_shader_model.inc"
#undef MODEL_MAPS
#define MODEL_MAPS 1
#include "renderer/r_shader_model.inc"
#undef MODEL_MAPS

/* Compile-time GLSL defines derived from C build macros; prepended to every
   built-in program.  Extra per-variant defines (e.g. BZ_USE_INSTANCING) are
   added by the callers. */
static char shader_defines_buf[256];
static cstring_t R_ShaderDefinesVariant(bool instancing, bool classic) {
    int n = 0;
    /* Each variant owns its defines; the old retained instancing after the grass program compiled first. */
    shader_defines_buf[0] = '\0';
    if (instancing)
        n += snprintf(shader_defines_buf + n, sizeof(shader_defines_buf) - n, "#define BZ_USE_INSTANCING 1\n");
    if (classic)
        n += snprintf(shader_defines_buf + n, sizeof(shader_defines_buf) - n, "#define BZ_CLASSIC_ONLY 1\n");
#ifdef USE_FOGOFWAR
    n += snprintf(shader_defines_buf + n, sizeof(shader_defines_buf) - n, "#define USE_FOGOFWAR 1\n");
#endif
#ifdef BZ_USE_MSAA
    n += snprintf(shader_defines_buf + n, sizeof(shader_defines_buf) - n, "#define BZ_USE_MSAA 1\n");
#endif
    (void)n;
    return shader_defines_buf;
}

cstring_t R_ShaderDefines(bool instancing) {
    return R_ShaderDefinesVariant(instancing, false);
}

static GLuint r_bound_program;
static bool r_program_known;
static bool r_program_cache = true;
static shaderBindStats_t r_program_stats;

/* A new frame/context must not inherit the binding last observed in another GL owner. */
void R_ResetShaderBinding(bool cache) {
    r_program_known = false;
    r_program_cache = cache;
    r_program_stats = (shaderBindStats_t){0};
}

/* Another GL owner, the editor's UI (games/warcraft-3/editor/ed_gl.c), binds its own program and textures between two
 * views of one frame; R_BeginFrame's reset alone let the second view draw with that program. */
void R_ForgetGLBindings(void) { r_program_known = false; R_InvalidateTextureBindingCache(); }

shaderBindStats_t R_GetShaderBindStats(void) { return r_program_stats; }

/* Uniform validation stays in gs_apply; only an unchanged context binding is elided. */
static void R_BindShaderProgram(GLuint program) {
    r_program_stats.requests++;
    if (r_program_cache && r_program_known && r_bound_program == program) return;
    glUseProgram(program);
    r_bound_program = program; r_program_known = true; r_program_stats.binds++;
}

/* GL names may be reused immediately after deletion; a recycled name must bind again. */
static void R_DeleteShaderProgram(GLuint program) {
    if (r_program_known && r_bound_program == program) r_program_known = false;
    glDeleteProgram(program);
}

/* Keep the shared module byte-identical; only this renderer context owns a binding cache.
 * Restore loader/test GL macros after its implementation has compiled. */
#pragma push_macro("glUseProgram")
#pragma push_macro("glDeleteProgram")
#undef glUseProgram
#undef glDeleteProgram
#define glUseProgram R_BindShaderProgram
#define glDeleteProgram R_DeleteShaderProgram
#include "vendor/gl_shader/gl_shader.c"
#pragma pop_macro("glDeleteProgram")
#pragma pop_macro("glUseProgram")

static gs_options_t R_ShaderOptions(char const *defines) {
    return (gs_options_t){ .dialect =
#ifdef BZ_GL_ES3
        GLSL_DIALECT_ES3,
#elif defined(BZ_GLSL_120)
        GLSL_DIALECT_120,
#elif defined(BZ_GLSL_150)
        GLSL_DIALECT_150,
#else
        GLSL_DIALECT_140,
#endif
        .defines = defines,
    };
}

/* Public source inspection uses the same generator as compilation. */
int R_BuildShaderDeclarations(char *buf, int size, shader_desc_t const *desc, bool vertex, glsl_dialect_t dialect) {
    return gs_declarations(buf, size > 0 ? (size_t)size : 0, desc, vertex, dialect);
}
int R_BuildShaderMain(char *buf, int size, bool vertex, glsl_dialect_t dialect) {
    return gs_main(buf, size > 0 ? (size_t)size : 0, vertex, dialect);
}

/* The reusable module returns failure; the engine retains its fatal built-in shader policy. */
bool R_TryLoadShaderState(shaderLoad_t const *load) {
    gs_options_t options = R_ShaderOptions(load->defines);
    return gs_load(load->prog, load->desc, load->state, load->state_size, &options);
}
void R_LoadShaderState(shaderLoad_t const *load) { if (!R_TryLoadShaderState(load)) Sys_Exit(EXIT_FAILURE); }
void R_DeleteShader(shaderProg_t *prog) { gs_delete(prog); }
static void R_EnsureBuiltinShader(shaderProg_t *prog);

static modelProg_t model_shader;
static modelProg_t instanced_shader;
static bool model_shader_loaded;
static bool instanced_shader_loaded;

/* Classic-only compiled programs: strip Enhanced PBR, relief derivatives, Enhanced water, and PCF
 * shadows so default Classic draws keep low VGPR pressure and skip unused uniforms in gs_apply. */
static shaderProg_t default_shader_classic;
static shaderProg_t shadow_splat_classic;
static shaderProg_t model_shader_classic;
static shaderProg_t instanced_shader_classic;

#include "renderer/r_shader_fires.inc"
#include "renderer/r_shader_maps.inc"

static shaderProg_t *R_SelectClassicShader(shaderProg_t *prog, void const *state) {
    if (prog == &tr.shader_default.prog) {
        defaultState_t const *s = state;
        if (s->lightCount > 0 && s->scene.mode != LIGHTING_ENHANCED && s->scene.water != WATER_ENHANCED &&
            s->shadowMode != BZ_SHADOW_RECEIVE) {
            if (!default_shader_classic.progid) {
                R_LoadShaderState(&(shaderLoad_t){ .desc = &sd_default,
                    .defines = R_ShaderDefinesVariant(false, true), .prog = &default_shader_classic,
                    .state = &tr.shader_default.state, .state_size = sizeof(tr.shader_default.state) });
            }
            return &default_shader_classic;
        }
    } else if (prog == &tr.shader_shadowSplat.prog) {
        spriteState_t const *s = state;
        if (s->scene.mode != LIGHTING_ENHANCED) {
            if (!shadow_splat_classic.progid) {
                R_LoadShaderState(&(shaderLoad_t){ .desc = &sd_shadow_splat,
                    .defines = R_ShaderDefinesVariant(false, true), .prog = &shadow_splat_classic,
                    .state = &tr.shader_shadowSplat.state, .state_size = sizeof(tr.shader_shadowSplat.state) });
            }
            return &shadow_splat_classic;
        }
    } else if (prog == &model_shader.prog || prog == &instanced_shader.prog) {
        modelState_t const *s = state;
        if (s->scene.mode != LIGHTING_ENHANCED && s->shadowMode == BZ_SHADOW_NONE) {
            bool const instancing = prog == &instanced_shader.prog;
            shaderProg_t *classic = instancing ? &instanced_shader_classic : &model_shader_classic;
            if (!classic->progid) {
                modelState_t dummy;
                R_LoadShaderState(&(shaderLoad_t){ .desc = &sd_model,
                    .defines = R_ShaderDefinesVariant(instancing, true), .prog = classic,
                    .state = &dummy, .state_size = sizeof(dummy) });
            }
            return classic;
        }
    }
    return NULL;
}

void R_UploadShader(shaderProg_t *prog, void const *state) {
    shaderProg_t *maps = R_SelectMapsShader(prog, state);
    if (maps) {
        if (!gs_apply(maps, state)) Sys_Exit(EXIT_FAILURE);
        return;
    }
    shaderProg_t *classic = R_SelectClassicShader(prog, state);
    if (classic) {
        if (!gs_apply(classic, state)) Sys_Exit(EXIT_FAILURE);
        return;
    }
    R_EnsureBuiltinShader(prog);
    if (!gs_apply(R_SelectFireShader(prog, state), state)) Sys_Exit(EXIT_FAILURE);
}

static void R_LoadModelShader(modelProg_t *out, bool instancing) {
    memset(out, 0, sizeof(*out));
    R_LoadShader(&sd_model, R_ShaderDefines(instancing), out);

    out->state.alphaCutoff = ALPHA_CUT_KEY;
    out->state.localShadows = BZ_LOCAL_SHADOW_UNIT;
    out->state.orm = BZ_ORM_UNIT;
    out->state.normals = BZ_NORMAL_UNIT;
    out->state.emissiveMap = BZ_EMISSIVE_UNIT;
    out->state.team = BZ_TEAM_UNIT;
}

/* Returns the shared model shader, compiling it on first call. All three model
   formats (MDX/M2/M3) use this single shader; per-format data is normalised at
   load time so the GPU path is identical. */
modelProg_t *R_ModelShader(void) {
    if (!model_shader_loaded) {
        R_LoadModelShader(&model_shader, false);
        model_shader_loaded = true;
    }
    return &model_shader;
}

/* Instanced skinned models: the variant compiled with BZ_USE_INSTANCING reads each
   instance's model matrix and bone palette from the u_instances texture, so the
   uniform palette goes unused. One identity entry keeps the counted upload valid. */
modelProg_t *R_ModelShaderInstanced(void) {
    if (!instanced_shader_loaded) {
        R_LoadModelShader(&instanced_shader, true);
        Matrix4_identity(&instanced_shader.state.bones[0]);
        instanced_shader.state.boneCount = 1;
        instanced_shader_loaded = true;
    }
    return &instanced_shader;
}

/* Ground/world callers use the same semantic light schema as models. A zero
 * count explicitly selects the legacy fixed terrain light so games without an
 * environment-light model retain their existing appearance. */
void R_SetDefaultLighting(defaultProg_t *shader, modelLighting_t const *lighting) {
    if (!shader) return;
    if (!lighting || lighting->count == 0) {
        shader->state.lightCount = 0;
        return;
    }
    if (lighting->count > BZ_MODEL_LIGHT_MAX) {
        ri.error("R_SetDefaultLighting: light count must be 0..%u, got %u", BZ_MODEL_LIGHT_MAX,
                 lighting->count);
        return;
    }
    R_PackModelLighting(shader->state.lights, lighting);
    shader->state.lightCount = lighting->count;
}

void R_SetTerrainLighting(defaultProg_t *shader, terrainLighting_t const *lighting) {
    if (!shader) return;
    if (!lighting || lighting->count == 0) {
        shader->state.lightCount = 0;
        return;
    }
    if (lighting->count > BZ_TERRAIN_LIGHT_MAX) {
        ri.error("R_SetTerrainLighting: light count must be 0..%u, got %u", BZ_TERRAIN_LIGHT_MAX,
                 lighting->count);
        return;
    }
    R_PackLights(shader->state.lights, lighting->lights, lighting->ambient, lighting->count);
    shader->state.lightCount = lighting->count;
}

/* Model callers submit one semantic lighting state; only this proxy knows the uniform packing contract. */
void R_SetModelLighting(modelProg_t *shader, modelLighting_t const *lighting) {
    if (!lighting || lighting->count < 1 || lighting->count > BZ_MODEL_LIGHT_MAX) {
        ri.error("R_SetModelLighting: light count must be 1..%u, got %u", BZ_MODEL_LIGHT_MAX,
                 lighting ? lighting->count : 0);
        return;
    }
    R_PackModelLighting(shader->state.lights, lighting);
    shader->state.lightCount = lighting->count;
}

void R_ShutdownModelShader(void) {
    R_DeleteShader(&model_shader.prog);
    R_DeleteShader(&instanced_shader.prog);
    R_DeleteShader(&model_shader_classic);
    R_DeleteShader(&instanced_shader_classic);
    R_DeleteShader(&model_shader_fires);
    R_DeleteShader(&instanced_shader_fires);
    FOR_LOOP(i, 2) FOR_LOOP(kind, MAPS_KINDS) R_DeleteShader(&maps_shaders[i][kind]);
    model_shader_loaded = instanced_shader_loaded = false;
}

/* Builtin lifetime is renderer-owned; this table is shared by load, lazy ensure and shutdown. */
static struct { shader_desc_t const *desc; spriteProg_t *shader; } builtin_shaders[] = {
    { &sd_unlit, &tr.shader_ui }, { &sd_splat, &tr.shader_splat },
    { &sd_shadow_splat, &tr.shader_shadowSplat }, { &sd_commandbutton, &tr.shader_commandButton },
    { &sd_minimap, &tr.shader_minimap }, { &sd_minimap_fog, &tr.shader_minimapFog },
    { &sd_unlit, &tr.shader_unlit },
};

/* Compile a builtin program on first use so UI-only starts (the launcher) skip terrain, water, splat and minimap
 * shader compilation altogether. gs_load populates only sampler units, leaving caller-filled state intact. */
static void R_EnsureBuiltinShader(shaderProg_t *prog) {
    if (!prog || prog->progid) return;
    if (prog == &tr.shader_default.prog) {
        R_LoadShader(&sd_default, R_ShaderDefines(false), &tr.shader_default);
        tr.shader_default.state.localShadows = BZ_LOCAL_SHADOW_UNIT;
        tr.shader_default.state.orm = BZ_ORM_UNIT;
        tr.shader_default.state.normals = BZ_NORMAL_UNIT;
        return;
    }
    FOR_LOOP(i, sizeof(builtin_shaders) / sizeof(*builtin_shaders)) {
        if (prog == &builtin_shaders[i].shader->prog) {
            R_LoadShader(builtin_shaders[i].desc, R_ShaderDefines(false), builtin_shaders[i].shader);
            return;
        }
    }
}

/* Map the public SHADERTYPE selector to the matching sprite program, compiling it on first use. */
spriteProg_t *R_SpriteShader(SHADERTYPE type) {
    spriteProg_t *shader;
    switch (type) {
        case SHADER_SPLAT:         shader = &tr.shader_splat; break;
        case SHADER_SHADOWSPLAT:   shader = &tr.shader_shadowSplat; break;
        case SHADER_COMMANDBUTTON: shader = &tr.shader_commandButton; break;
        case SHADER_MINIMAP:       shader = &tr.shader_minimap; break;
        case SHADER_MINIMAP_FOG:   shader = &tr.shader_minimapFog; break;
        case SHADER_UNLIT:         shader = &tr.shader_unlit; break;
        default:                   shader = &tr.shader_ui; break;
    }
    R_EnsureBuiltinShader(&shader->prog);
    return shader;
}

void R_LoadBuiltinShaders(void) {
    FOR_LOOP(i, sizeof(builtin_shaders) / sizeof(*builtin_shaders))
        memset(builtin_shaders[i].shader, 0, sizeof(*builtin_shaders[i].shader));
    memset(&tr.shader_default, 0, sizeof(tr.shader_default));
    memset(&default_shader_classic, 0, sizeof(default_shader_classic));
    memset(&default_shader_fires, 0, sizeof(default_shader_fires));
    memset(ground_maps_shaders, 0, sizeof(ground_maps_shaders));
    memset(&shadow_splat_classic, 0, sizeof(shadow_splat_classic));
    /* Only the UI shader is compiled eagerly; every other builtin compiles lazily on first draw. */
    R_LoadShader(&sd_unlit, R_ShaderDefines(false), &tr.shader_ui);
}

void R_ShutdownBuiltinShaders(void) {
    FOR_LOOP(i, sizeof(builtin_shaders) / sizeof(*builtin_shaders))
        R_DeleteShader(&builtin_shaders[i].shader->prog);
    R_DeleteShader(&tr.shader_default.prog);
    R_DeleteShader(&default_shader_classic);
    R_DeleteShader(&default_shader_fires);
    FOR_LOOP(i, 2) FOR_LOOP(fires, 2) R_DeleteShader(&ground_maps_shaders[i][fires]);
    R_DeleteShader(&shadow_splat_classic);
}

/* Programs for model layers with maps of their own (modelState_t.materialMaps). Asking in the shared programs whether a
 * layer has them made every classic model 1 to 3 % slower to draw. The same three kinds as without maps, each compiled
 * when a layer first needs it. */
enum { MAPS_FULL, MAPS_CLASSIC, MAPS_FIRES, MAPS_KINDS };
static shaderProg_t maps_shaders[2][MAPS_KINDS]; /* by instancing */

static shaderProg_t ground_maps_shaders[2][2]; /* by waves, by fires that cast shadows */

/* The ground's, for a surface whose maps show: waves in every lighting, the others with r_lighting 1 only. */
static shaderProg_t *R_SelectGroundMapsShader(shaderProg_t *prog, defaultState_t const *s) {
    bool const waves = s->surface == SURFACE_WAVES;
    if (s->lightCount <= 0 || !(waves || (s->surface == SURFACE_MAPPED && s->scene.mode == LIGHTING_ENHANCED))) return NULL;
    bool const fires = R_LightsCastShadows(s->lights, s->lightCount);
    shaderProg_t *maps = &ground_maps_shaders[waves][fires];
    R_EnsureBuiltinShader(prog); /* fills in the state's texture units */
    if (!maps->progid) {
        static defaultState_t units;
        if (fires) R_FireShaderDefines(false);
        else R_ShaderDefines(false);
        if (waves) strlcat(shader_defines_buf, "#define BZ_WAVES 1\n", sizeof(shader_defines_buf));
        R_LoadShaderState(&(shaderLoad_t){ .desc = &sd_default_maps, .defines = shader_defines_buf, .prog = maps,
            .state = &units, .state_size = sizeof(units) });
    }
    return maps;
}

static shaderProg_t *R_SelectMapsShader(shaderProg_t *prog, void const *state) {
    if (prog == &tr.shader_default.prog) return R_SelectGroundMapsShader(prog, state);
    if (prog != &model_shader.prog && prog != &instanced_shader.prog) return NULL;
    modelState_t const *s = state;
    if (!s->materialMaps) return NULL;
    bool const instancing = prog == &instanced_shader.prog;
    int const kind = s->scene.mode != LIGHTING_ENHANCED && s->shadowMode == BZ_SHADOW_NONE ? MAPS_CLASSIC :
        R_LightsCastShadows(s->lights, s->lightCount) ? MAPS_FIRES : MAPS_FULL;
    shaderProg_t *maps = &maps_shaders[instancing][kind];
    if (!maps->progid) {
        static modelState_t units;
        R_LoadShaderState(&(shaderLoad_t){ .desc = &sd_model_maps, .prog = maps, .state = &units,
            .defines = kind == MAPS_FIRES ? R_FireShaderDefines(instancing) :
                R_ShaderDefinesVariant(instancing, kind == MAPS_CLASSIC), .state_size = sizeof(units) });
    }
    return maps;
}

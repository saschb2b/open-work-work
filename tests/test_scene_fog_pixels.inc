/* The scene fog's three equations in BZ_SCENE_FOG_GLSL (#991). A white surface at eye depth 0.5 under black fog
 * reads its visibility: (end - d) / (end - start) linear, exp(-density d) and exp(-(density d)^2), the curves 1.29.2
 * draws for SetTerrainFogEx styles 0, 1 and 2 (fog-exp.j). Ours drew every style linear. */
typedef struct {
    bool fogEnable;
    vec3_t fogColor;
    vec4_t fogParams;
} fogPixelState_t;

#define SHADER_TYPE fogPixelState_t
static shader_desc_t const sd_fog_pixel = {
    .Name = "scene_fog_pixel",
    .Uniforms = {
        UNIFORM(fogEnable, UT_BOOL, PRECISION_LOW),
        UNIFORM(fogColor, UT_FLOAT_VEC3, PRECISION_LOW),
        UNIFORM(fogParams, UT_FLOAT_VEC4, PRECISION_HIGH),
    },
    .Attributes = { ATTRIB(position, attrib_position, UT_FLOAT_VEC3) },
    /* Hold eye depth at 0.5 with window depth 0.75. Including window depth would fog at 0.375 (#1058). */
    .VertexBody = "vec4 vert() { return vec4(a_position.xy * 0.5, 0.25, 0.5); }\n",
    .FragmentBody =
        "vec4 frag() {\n"
        "  vec4 col = vec4(1.0);\n"
        BZ_SCENE_FOG_GLSL
        "  return col;\n"
        "}\n",
};
#undef SHADER_TYPE

TEST(renderer_shadow_pixels, scene_fog_draws_linear_and_both_exponential_curves) {
    SDL_Window *window = pixels_window();
    if (!window) return;
    struct { shaderProg_t prog; fogPixelState_t state; } fog = {0};
    static struct { vec4_t params; uint8_t expect; } const cases[] = {
        { { 0.0f, 1.0f, 0.0f, FOG_LINEAR }, 128 },  /* (1 - 0.5) / 1 */
        { { 0.0f, 1.0f, 1.2f, FOG_EXP }, 140 },     /* exp(-0.6) */
        { { 0.0f, 1.0f, 1.2f, FOG_EXP2 }, 178 },    /* exp(-0.36) */
        { { 0.9f, 2.0f, 1.2f, FOG_EXP }, 140 },     /* start and end do not move the exponential curves */
    };
    color32_t pixel;
    buffer_t *buf = pixels_quad();
    glViewport(0, 0, 4, 4); glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND);
    R_LoadShader(&sd_fog_pixel, "#define BZ_CLASSIC_ONLY 1\n", &fog);
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        fog.state = (fogPixelState_t){ .fogEnable = true, .fogParams = cases[i].params };
        R_ApplyShader(&fog);
        R_DrawBuffer(buf, 6);
        glReadPixels(1, 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, &pixel);
        T_EQ(glGetError(), GL_NO_ERROR);
        T_ASSERT(abs(pixel.r - cases[i].expect) <= 1);
    }
    R_DeleteShader(&fog.prog);
    R_ReleaseVertexArrayObject(buf);
    pixels_close(window);
}

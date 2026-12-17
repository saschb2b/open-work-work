/* Render a straight blocker edge at eight pixels per shadow texel. The first row sees a contact,
 * the second a high caster. Green and blue isolate the indirect and fully lit ground responses. */
typedef struct {
    int lightMode, depth;
} edgeState_t;

#define SHADER_TYPE edgeState_t
static shader_desc_t const sd_edge = {
    .Name = "shadow_edge",
    .Uniforms = {
        UNIFORM(lightMode, UT_INT, PRECISION_LOW),
        UNIFORM(depth, UT_SAMPLER_2D, PRECISION_HIGH),
    },
    .Attributes = { ATTRIB(position, attrib_position, UT_FLOAT_VEC3) },
    .VertexBody = "vec4 vert() { return vec4(a_position, 1.0); }\n",
    .FragmentBody =
        BZ_ENHANCED_FOG_GLSL
        BZ_SHADOW_GLSL
        "mat4 u_lights[8];\n"
        "const int u_lightCount = 1;\n"
        "const int u_hdrScene = 0;\n"
        BZ_ENHANCED_LIGHT_GLSL
        "vec4 frag() {\n"
        "  float x = (gl_FragCoord.x - 32.0) / (4.0 * " R_GLSL_INT(SHADOW_TEXSIZE) ".0);\n"
        "  float z = gl_FragCoord.y < 1.0 ? 0.008 : 0.2;\n"
        "  float v = shadow_visibility(u_depth, vec4(x, 0.0, z, 1.0));\n"
        "  vec3 up = vec3(0.0, 0.0, 1.0);\n"
        "  u_lights[0] = mat4(vec4(1.0), vec4(-up, 0.0), vec4(1.0, 1.0, 1.0, 0.75), vec4(0.25));\n"
        "  u_lights[0][3].a = 1.0;\n"
        "  return vec4(v, sqrt(enh_lighting(up, vec3(0.0), 0.0).g), sqrt(enh_lighting(up, vec3(0.0), 1.0).g), 1.0);\n"
        "}\n",
};
#undef SHADER_TYPE

TEST(renderer_shadow_pixels, enhanced_softens_distant_shadows_and_fills_shade) {
    SDL_Window *window = pixels_window();
    if (!window) return;
    struct { shaderProg_t prog; edgeState_t state; } edge = {0};
    uint8_t depths[SHADOW_TEXSIZE];
    color32_t rows[2][64];
    GLuint tex = pixels_texture();
    buffer_t *buf = pixels_quad();
    FOR_LOOP(i, SHADOW_TEXSIZE) depths[i] = i < SHADOW_TEXSIZE / 2 ? 128 : 255;
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, SHADOW_TEXSIZE, 1, 0, GL_RED, GL_UNSIGNED_BYTE, depths);
    glViewport(0, 0, 64, 2);
    R_LoadShader(&sd_edge, NULL, &edge);
    FOR_LOOP(mode, LIGHTING_COUNT) {
        edge.state.lightMode = mode;
        R_ApplyShader(&edge);
        R_DrawBuffer(buf, 6);
        glReadPixels(0, 0, 64, 2, GL_RGBA, GL_UNSIGNED_BYTE, rows);
        T_EQ(glGetError(), GL_NO_ERROR);
        FOR_LOOP(y, 2) {
            T_EQ(rows[y][0].r, 0);
            T_EQ(rows[y][63].r, 255);
            FOR_LOOP(x, 63) T_ASSERT(rows[y][x].r <= rows[y][x+1].r + 1);
        }
        if (mode == LIGHTING_CLASSIC) {
            T_EQ(rows[0][31].r, 85);
            T_EQ(rows[1][32].r, 170);
        } else {
            T_ASSERT(rows[1][31].r > 110 && rows[1][32].r < 145);
            T_ASSERT(rows[1][22].r > rows[0][22].r + 5);
            T_ASSERT(rows[0][0].g > 75 && rows[0][0].g < 130);
            T_ASSERT(rows[0][0].b > 235 && rows[0][0].b < 250);
        }
    }
    R_DeleteShader(&edge.prog);
    R_ReleaseVertexArrayObject(buf);
    glDeleteTextures(1, &tex);
    pixels_close(window);
}

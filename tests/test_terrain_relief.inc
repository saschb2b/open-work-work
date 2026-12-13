/* The middle two pixels have identical paint but opposite slopes. Lighting should distinguish them
 * only on Enhanced terrain. A pure alpha transition must never emboss a ridge in the ground. */
TEST(renderer_shadow_pixels, ground_relief_uses_paint_and_ignores_blend_masks) {
    SDL_Window *window = pixels_window();
    if (!window) return;
    defaultProg_t shader = {0};
    defaultState_t *s = &shader.state;
    GLuint tex = pixels_texture();
    buffer_t *buf = pixels_quad();
    color32_t pixels[4], paint[] = {
        {50,50,50,255}, {150,150,150,255}, {150,150,150,255}, {50,50,50,255},
    };
    glViewport(0, 0, 4, 2);
    R_LoadShader(&sd_default, NULL, &shader);
    Matrix4_identity(&s->viewProjection);
    Matrix4_identity(&s->model);
    Matrix3_normal(&s->normalMatrix, &s->model);
    s->scene.eye.z = 50;
    s->baseColor = (vec4_t){1,1,1,1};
    modelLighting_t sun = { .count = 1, .lights = {{
        .type = R_MODEL_LIGHT_DIRECT, .dir = {0.8f,0,0.6f}, .color = {1,1,1}, .intensity = 1,
    }} };
    R_SetDefaultLighting(&shader, &sun);
    FOR_LOOP(mask, 2) {
        if (mask) paint[0] = paint[3] = (color32_t){150,150,150,0};
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 4, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, paint);
        FOR_LOOP(mode, LIGHTING_COUNT) FOR_LOOP(atlas, 2) {
            s->scene.mode = mode;
            s->surface = atlas ? SURFACE_ATLAS : SURFACE_PLAIN;
            R_ApplyShader(&shader);
            R_DrawBuffer(buf, 6);
            glReadPixels(0, 0, 4, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
            T_EQ(glGetError(), GL_NO_ERROR);
            if (atlas && mode == LIGHTING_ENHANCED && !mask)
                T_ASSERT(pixels[2].g > pixels[1].g + 5);
            else
                T_ASSERT(abs(pixels[2].g - pixels[1].g) <= 1);
        }
    }
    R_DeleteShader(&shader.prog);
    R_ReleaseVertexArrayObject(buf);
    glDeleteTextures(1, &tex);
    pixels_close(window);
}

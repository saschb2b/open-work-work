#include "renderer/r_post.h"

/* Exercise the real framebuffer, scene copy and output shader with an RGB10_A2 stand-in for a Wayland drawable.
 * The display peak is injected at the platform boundary. The test owns no colour-managed surface. */
static cstring_t hdr_pixels_cvar(cstring_t name, cstring_t fallback) {
    if (!strcmp(name, "r_hdr_white")) return "100";
    return fallback;
}

static void hdr_pixel(int x, float r, float g, float b) {
    glScissor(x, 0, 1, 1);
    glClearBufferfv(GL_COLOR, 0, (float[]){ r, g, b, 1 });
}

/* Resize the running pipeline. The metering patch must bypass the creative shoulder and compare to known
 * absolute PQ codes, even when an SDR screenshot was requested on the same frame. */
static void hdr_check_patches(GLuint drawable, GLuint target) {
    static float const black[] = { 0, 0.015076f, 0.030170f, 0.046111f, 0.062337f };
    float row[128][4];
    tr.drawableSize = (size2_t){128, 64};
    R_BindGLTexture(GL_TEXTURE_2D, target);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB10_A2, 128, 64, 0, GL_RGBA, GL_UNSIGNED_INT_2_10_10_10_REV, NULL);
    for (hdrPage_t page = HDR_WHITE; page <= HDR_SHADOWS; page++) {
        GLuint frame = R_HDRBegin(drawable, 1400);
        T_ASSERT(frame != drawable);
        glBindFramebuffer(GL_FRAMEBUFFER, frame);
        glClearBufferfv(GL_COLOR, 0, (float[]){ 0, 0, 0, 1 });
        R_CalibrateHDR(&(hdrCalibration_t){ page, 160, 1000 });
        R_HDRScreenshot();
        T_EQ(R_HDREnd(), drawable);
        glReadPixels(0, 28, 128, 1, GL_RGBA, GL_FLOAT, row);
        T_EQ(glGetError(), GL_NO_ERROR);
        T_EQ(row[64][0], 0);
        if (page == HDR_WHITE) T_ASSERT(fabsf(row[7][0] - 0.555955f) < 0.001f);
        if (page == HDR_HIGHLIGHTS) {
            T_ASSERT(fabsf(row[7][0] - 0.746237f) < 0.001f);
            T_ASSERT(fabsf(row[13][0] - 0.751827f) < 0.001f);
        }
        if (page == HDR_SHADOWS) FOR_LOOP(i, 5) T_ASSERT(fabsf(row[7 + 7 * i][0] - black[i]) < 0.001f);
    }
}

TEST(renderer_shadow_pixels, hdr_encodes_scene_but_caps_ui_at_paper_white) {
    SDL_Window *window = pixels_window();
    if (!window) return;
    GLuint drawable, target = pixels_texture();
    float samples[9][4];
    ri.CvarString = hdr_pixels_cvar;
    tr.drawableSize = (size2_t){9, 1};
    tr.buffer[RBUF_TEMP1] = R_MakeVertexArrayObject(NULL, 0);
    R_InvalidateTextureBindingCache();
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB10_A2, 9, 1, 0, GL_RGBA, GL_UNSIGNED_INT_2_10_10_10_REV, NULL);
    glGenFramebuffers(1, &drawable);
    glBindFramebuffer(GL_FRAMEBUFFER, drawable);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target, 0);
    T_EQ(glCheckFramebufferStatus(GL_FRAMEBUFFER), GL_FRAMEBUFFER_COMPLETE);
    T_EQ(R_HDRBegin(drawable, 0), drawable);
    T_EQ(R_HDRBegin(drawable, 90), drawable);
    GLuint frame = R_HDRBegin(drawable, 400);
    T_ASSERT(frame != drawable);
    glBindFramebuffer(GL_FRAMEBUFFER, frame);
    glEnable(GL_SCISSOR_TEST);
    hdr_pixel(0, 0, 0, 0);
    hdr_pixel(1, 0.5f, 0.5f, 0.5f);
    hdr_pixel(2, 1, 1, 1);
    hdr_pixel(3, 1.5f, 1.5f, 1.5f);
    hdr_pixel(4, 3, 3, 3);
    hdr_pixel(5, 16, 16, 16);
    hdr_pixel(6, 1, 0, 0);
    hdr_pixel(7, 0, 0, 0);
    hdr_pixel(8, 3, 3, 3);
    R_HDRCaptureScene();
    hdr_pixel(7, 4, 4, 4); /* additive UI over black */
    hdr_pixel(8, 1, 1, 1); /* opaque UI over a highlight */
    T_EQ(R_HDREnd(), drawable);
    glReadPixels(0, 0, 9, 1, GL_RGBA, GL_FLOAT, samples);
    T_EQ(glGetError(), GL_NO_ERROR);
    /* ST 2084 code values for black, sRGB 0.5 (21.404 nits), 100 and 400 nits. Allow one 10-bit code step. */
    FOR_LOOP(i, 3) {
        T_EQ(samples[0][i], 0);
        T_ASSERT(fabsf(samples[1][i] - 0.363f) < 0.001f);
        T_ASSERT(fabsf(samples[2][i] - 0.508078f) < 0.001f);
        T_ASSERT(samples[3][i] > samples[2][i] && samples[4][i] > samples[3][i]);
        T_ASSERT(samples[5][i] > samples[4][i] && samples[5][i] <= 0.6531f);
        T_ASSERT(fabsf(samples[5][i] - 0.652579f) < 0.001f);
        T_EQ(samples[7][i], samples[2][i]);
        T_EQ(samples[8][i], samples[2][i]);
    }
    /* Red maps to three positive Rec.2020 components, preserving the original chromaticity. */
    T_ASSERT(fabsf(samples[6][0] - 0.462073f) < 0.001f);
    T_ASSERT(fabsf(samples[6][1] - 0.271342f) < 0.001f);
    T_ASSERT(fabsf(samples[6][2] - 0.176620f) < 0.001f);
    T_EQ(R_HDRBegin(drawable, 400), frame);
    glBindFramebuffer(GL_FRAMEBUFFER, frame);
    glClearBufferfv(GL_COLOR, 0, (float[]){ 3, 3, 3, 1 });
    T_EQ(R_HDREnd(), drawable);
    glReadPixels(0, 0, 9, 1, GL_RGBA, GL_FLOAT, samples);
    T_ASSERT(fabsf(samples[5][0] - 0.508078f) < 0.001f); /* menu must forget the previous world */
    /* A higher display peak leaves the same white and lets highlights clear the original 600 nit ceiling. */
    T_EQ(R_HDRBegin(drawable, 1400), frame);
    glBindFramebuffer(GL_FRAMEBUFFER, frame);
    glEnable(GL_SCISSOR_TEST);
    hdr_pixel(0, 1, 1, 1);
    hdr_pixel(1, 16, 16, 16);
    R_HDRCaptureScene();
    T_EQ(R_HDREnd(), drawable);
    glReadPixels(0, 0, 9, 1, GL_RGBA, GL_FLOAT, samples);
    T_ASSERT(fabsf(samples[0][0] - 0.508078f) < 0.001f);
    T_ASSERT(samples[1][0] > 0.780f && samples[1][0] <= 0.790f);
    hdr_check_patches(drawable, target);
    T_EQ(R_HDRBegin(drawable, 0), drawable);
    R_ShutdownPost();
    R_ReleaseVertexArrayObject(tr.buffer[RBUF_TEMP1]);
    tr.buffer[RBUF_TEMP1] = NULL;
    glDeleteFramebuffers(1, &drawable);
    glDeleteTextures(1, &target);
    pixels_close(window);
}

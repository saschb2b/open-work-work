/*
 * test_renderer_cursor_capture.c - black/white difference matting, GL-to-SDL vertical flip, auto-cropping and hotspot
 * clamping for R_CursorMatteCrop (renderer/r_cursor.c).
 */
#include <stdlib.h>
#include <string.h>

#include "test.h"
#include "renderer/r_local.h"

/* Blend straight-alpha pixel (r,g,b,a) onto opaque black (0) and white (255) in GL bottom-to-top row order, matching
 * GL_SRC_ALPHA / GL_ONE_MINUS_SRC_ALPHA compositing into an FBO. */
static void rc_plot(uint8_t *black, uint8_t *white, uint32_t dim, uint32_t top_x, uint32_t top_y, color32_t c) {
    uint32_t const gl_y = dim - 1u - top_y;
    uint32_t const idx = (gl_y * dim + top_x) * 4u;
    uint8_t const ch[3] = { c.r, c.g, c.b };
    for (int i = 0; i < 3; i++) {
        uint32_t const premul = ((uint32_t)ch[i] * c.a + 127u) / 255u;
        uint32_t const inv = 255u - c.a;
        black[idx + i] = (uint8_t)premul;
        white[idx + i] = (uint8_t)(premul + inv);
    }
    /* Deliberately write a*a to alpha, as glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA) does. */
    uint8_t const sq_a = (uint8_t)(((uint32_t)c.a * c.a + 127u) / 255u);
    black[idx + 3] = sq_a;
    white[idx + 3] = 255u;
}

TEST(renderer_cursor_capture, difference_matte_recovers_straight_alpha_and_crops) {
    uint32_t const dim = 32;
    size_t const bytes = (size_t)dim * dim * 4u;
    uint8_t *const black = calloc(1, bytes);
    uint8_t *const white = malloc(bytes);
    uint8_t *const out_px = calloc(1, bytes);
    memset(white, 255, bytes);

    /* Plot opaque and semi-transparent pixels in top-down [10..13] x [6..8] with hotspot at (10, 6). */
    rc_plot(black, white, dim, 10, 6, (color32_t){ 220, 160, 40, 255 });
    rc_plot(black, white, dim, 13, 8, (color32_t){ 200, 100, 50, 128 });

    cursorImage_t img = { .ref_height = 720, .max_size = dim, .pixels = out_px };
    T_ASSERT(R_CursorMatteCrop(&(cursorMatte_t){ black, white, dim, 10, 6 }, &img));
    T_EQ(img.width, 4u);
    T_EQ(img.height, 3u);
    T_EQ(img.hot_x, 0);
    T_EQ(img.hot_y, 0);

    /* Top-left cropped pixel (0,0) -> opaque gold. */
    T_EQ(out_px[0], 220u);
    T_EQ(out_px[1], 160u);
    T_EQ(out_px[2], 40u);
    T_EQ(out_px[3], 255u);

    /* Bottom-right cropped pixel (3,2) -> recovered straight alpha ~128 and un-premultiplied RGB. */
    uint8_t const *const p = out_px + (2u * img.width + 3u) * 4u;
    T_ASSERT(abs((int)p[0] - 200) <= 2);
    T_ASSERT(abs((int)p[1] - 100) <= 2);
    T_ASSERT(abs((int)p[2] - 50) <= 2);
    T_ASSERT(abs((int)p[3] - 128) <= 1);

    /* Unplotted interior pixel (1,0) -> fully transparent. */
    T_EQ(out_px[4 + 3], 0u);

    free(black), free(white), free(out_px);
}

TEST(renderer_cursor_capture, clamps_hotspot_into_bounds_and_rejects_empty_canvas) {
    uint32_t const dim = 32;
    size_t const bytes = (size_t)dim * dim * 4u;
    uint8_t *const black = calloc(1, bytes);
    uint8_t *const white = malloc(bytes);
    uint8_t *const out_px = calloc(1, bytes);
    memset(white, 255, bytes);

    cursorImage_t img = { .ref_height = 720, .max_size = dim, .pixels = out_px };
    T_ASSERT(!R_CursorMatteCrop(&(cursorMatte_t){ black, white, dim, 8, 8 }, &img));

    /* Single pixel at (12, 14) while hotspot sits at (8, 8): crop expands to include hotspot cleanly. */
    rc_plot(black, white, dim, 12, 14, (color32_t){ 255, 255, 255, 255 });
    T_ASSERT(R_CursorMatteCrop(&(cursorMatte_t){ black, white, dim, 8, 8 }, &img));
    T_EQ(img.width, 5u);
    T_EQ(img.height, 7u);
    T_EQ(img.hot_x, 0);
    T_EQ(img.hot_y, 0);

    free(black), free(white), free(out_px);
}

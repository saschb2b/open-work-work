/* The loading spinner (renderer/r_spinner.c) is rasterized texel for pixel at the size it is drawn on the screen and
 * drawn unrotated on whole pixels, so neither shrinking nor turning resamples it (docs/renderer-backend.md). */
#include "test.h"
#include "renderer/r_local.h"

#include "renderer/r_spinner.c"

enum { RSPIN_MAX = 64 }; // pixels; the largest baked side the captures keep

static struct {
    uint32_t uploads, width, height;
    uint8_t alpha[RSPIN_MAX * RSPIN_MAX];
    drawImage_t drawn;
} rspin;

void R_LoadTextureMipLevel(texture_t *texture, texMip_t const *mip) {
    color32_t const *pixels = mip->pixels;
    (void)texture;
    rspin.uploads++, rspin.width = mip->width, rspin.height = mip->height;
    if (mip->width <= RSPIN_MAX && mip->height <= RSPIN_MAX)
        FOR_LOOP(i, mip->width * mip->height) rspin.alpha[i] = pixels[i].a;
}
void R_DrawImageEx(drawImage_t const *image) { rspin.drawn = *image; }
rect_t R_UISceneRect(void) { return tr.uiScene; }
static handle_t rspin_alloc(long size) { return malloc((size_t)size); }

/* A window of w x h drawable pixels showing the 0.6-high UI scene at the window's aspect, as the client resolves it. */
static texture_t *rspin_window(uint32_t w, uint32_t h, texture_t *texture) {
    memset(&rspin, 0, sizeof(rspin));
    *texture = (texture_t){ 0 };
    tr.texture[TEX_LOADING_INDICATOR] = texture;
    tr.drawableSize = (size2_t){ w, h };
    tr.uiScene = (rect_t){ 0, 0, 0.6f * w / h, 0.6f };
    ri.MemAlloc = rspin_alloc, ri.MemFree = free;
    return texture;
}

/* What rspin_window set, cleared at each test's end so no other test draws into a texture on this test's stack. */
static void rspin_done(void) {
    tr.texture[TEX_LOADING_INDICATOR] = NULL, tr.drawableSize = (size2_t){ 0 }, tr.uiScene = (rect_t){ 0 };
    ri.MemAlloc = NULL, ri.MemFree = NULL;
}

/* The launcher's 20-pixel rect at 720p draws a 7-pixel spinner: it is baked at 7 x 7, not shrunk from a larger
 * texture, and lands on whole pixels unrotated. */
static void rspin_check_size(uint32_t w, uint32_t h, uint32_t want) {
    texture_t texture;
    rspin_window(w, h, &texture);
    rect_t const scene = tr.uiScene;
    float const px = w / scene.w, unit = 0.6f / 720.0f;
    R_DrawLoadingIndicator(&(rect_t){ 0.3123f, 0.2071f, 20 * unit, 20 * unit }, 100, (color32_t){ 0 });
    T_EQ(rspin.uploads, 1u);
    T_EQ(rspin.width, want);
    T_EQ(rspin.height, want);
    T_EQ(texture.width, want);
    T_FEQ(rspin.drawn.angle, 0.0f, 0.0f);
    T_FEQ(rspin.drawn.screen.w * px, (float)want, 0.001f);
    T_FEQ(rspin.drawn.screen.h * h / scene.h, (float)want, 0.001f);
    T_FEQ(rspin.drawn.screen.x * px, roundf(rspin.drawn.screen.x * px), 0.001f);
    T_FEQ(rspin.drawn.screen.y * h / scene.h, roundf(rspin.drawn.screen.y * h / scene.h), 0.001f);
    rspin_done();
}

TEST(renderer_spinner, baked_at_its_drawn_pixel_size_on_whole_pixels) {
    rspin_check_size(1280, 720, 7);
    rspin_check_size(2560, 1440, 14);
    rspin_check_size(3840, 2160, 22);
}

/* The turn is in the pixels: a quarter of the 900 ms turn later the image is the first one turned a quarter
 * counterclockwise on the y-down screen, as the rotated quad turned; a second draw at the same time bakes nothing. */
TEST(renderer_spinner, turns_in_its_pixels_and_bakes_once_per_time) {
    texture_t texture;
    uint8_t first[RSPIN_MAX * RSPIN_MAX];
    rect_t const rect = { 0.1f, 0.1f, 0.3f, 0.3f };
    uint32_t n, partial = 0;
    rspin_window(1280, 720, &texture);
    R_DrawLoadingIndicator(&rect, 0, (color32_t){ 0 });
    n = rspin.width;
    T_EQ(n, 40u);
    memcpy(first, rspin.alpha, sizeof(first));
    R_DrawLoadingIndicator(&rect, 0, (color32_t){ 0 });
    T_EQ(rspin.uploads, 1u);
    R_DrawLoadingIndicator(&rect, 225, (color32_t){ 0 });
    T_EQ(rspin.uploads, 2u);
    T_FEQ(rspin.drawn.angle, 0.0f, 0.0f);
    FOR_LOOP(y, n) FOR_LOOP(x, n) {
        int const was = first[y * n + x], now = rspin.alpha[(n - 1 - x) * n + y];
        T_ASSERT(abs(was - now) <= 1);
        partial += was > 0 && was < 255;
    }
    /* Anti-aliased: the ring's edges carry partial coverage. */
    T_ASSERT(partial > n);
    rspin_done();
}

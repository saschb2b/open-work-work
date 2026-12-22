/* test_mark_pixels.inc — another player's broken ring (renderer/r_marks.c) as a real driver builds and draws it.
 * test_renderer_marks.inc measures its shape in C; what only a driver can show is how the program takes a pixel's share
 * of it. Included from test_renderer_shadow_pixels.c. */

#define MARK_VIEW 144.0f // world units across the picture; a ring around an entity of radius 60, with room to spare
#define MARK_DASHES 17 // dashes; what fits round that ring, 63 units from its middle, at 14 units and a gap of 9
#define MARK_STEPS 1440 // places on the walk round the ring, some eighty to a dash and its gap

/* What a picture of one white ring on black shows: how far the line lies from the middle, in world units; the strongest
 * pixel beside it; the dashes met on a walk round it; and the area that the faintest and the strongest of them cover,
 * in square units. */
typedef struct { float radius, beside, least, most; uint32_t dashes; } markPicture_t;
typedef struct { float dist, turn, strength; } markPixel_t; /* turn: the angle, times the number of dashes */

/* Strength 0..1 on the walk, read between the pixels. */
static float mark_strength(uint8_t const *image, uint32_t side, float radius, float angle) {
    float const x = (cosf(angle) * radius / MARK_VIEW + 0.5f) * side - 0.5f;
    float const y = (sinf(angle) * radius / MARK_VIEW + 0.5f) * side - 0.5f;
    float const fx = x - floorf(x), fy = y - floorf(y);
    uint8_t const *low = image + ((uint32_t)y * side + (uint32_t)x) * 4, *high = low + side * 4;
    return ((low[0] * (1 - fx) + low[4] * fx) * (1 - fy) + (high[0] * (1 - fx) + high[4] * fx) * fy) / 255;
}

static markPicture_t mark_measure(uint8_t const *image, uint32_t side) {
    static markPixel_t pixels[192 * 192];
    float const unit = MARK_VIEW / side; /* of a pixel, in world units */
    float area[MARK_DASHES] = { 0 }, sum = 0, peak = 0;
    markPicture_t shown = { 0 };
    vec2_t wave = { 0 };
    bool drawn = false;
    FOR_LOOP(i, side * side) {
        float const x = (i % side + 0.5f) * unit - MARK_VIEW / 2, y = (i / side + 0.5f) * unit - MARK_VIEW / 2;
        pixels[i] = (markPixel_t){ hypotf(x, y), atan2f(y, x) * MARK_DASHES, image[i * 4] / 255.0f };
        sum += pixels[i].strength, shown.radius += pixels[i].strength * pixels[i].dist;
        wave.x += pixels[i].strength * cosf(pixels[i].turn), wave.y += pixels[i].strength * sinf(pixels[i].turn);
    }
    shown.radius /= MAX(sum, 1);
    float const middle = atan2f(wave.y, wave.x); /* of a dash: where their common wave is highest */
    FOR_LOOP(i, side * side) {
        float const dash = (pixels[i].turn - middle) / (2 * (float)M_PI) + 0.5f + MARK_DASHES;
        area[(uint32_t)dash % MARK_DASHES] += pixels[i].strength * unit * unit;
        if (fabsf(pixels[i].dist - shown.radius) > 2.5f + unit) shown.beside = MAX(shown.beside, pixels[i].strength);
    }
    shown.least = shown.most = area[0];
    FOR_LOOP(i, MARK_DASHES) shown.least = MIN(shown.least, area[i]), shown.most = MAX(shown.most, area[i]);
    FOR_LOOP(pass, 2) FOR_LOOP(i, MARK_STEPS) {
        float const strength = mark_strength(image, side, shown.radius, 2 * (float)M_PI * i / MARK_STEPS);
        if (!pass) peak = MAX(peak, strength);
        else if (!drawn && strength > peak * 0.6f) drawn = true, shown.dashes++;
        else if (drawn && strength < peak * 0.4f) drawn = false;
    }
    return shown;
}

/* One ring with nothing beside it and every dash to be told from the next, each as strong as its area (a line of 4
 * units, 14 of every 23 drawn): from a near camera, from the game's own on 1080 lines, and from its farthest on 1080
 * and on 720 lines, where a pixel is as wide as the line. The limits catch a program that forgets how large a pixel is,
 * whose dashes differ by a quarter in the third view, and one that takes a pixel's size from the angle, which jumps at
 * half a turn, so that the dash there loses a twelfth in the second. */
TEST(renderer_shadow_pixels, a_mark_is_the_same_broken_ring_near_and_far) {
    static struct { uint32_t side; float apart; } const views[] = { { 192, 0.03f }, { 102, 0.03f }, { 56, 0.03f }, { 38, 0.12f } };
    static uint8_t image[192 * 192 * 4];
    viewDef_t const saved = tr.viewDef;
    texture_t *old_white = (texture_t *)tr.texture[TEX_WHITE];
    model_t model = { 0 };
    renderEntity_t entity = { .model = &model, .radius = 60, .flags = RF_SELECTION_CIRCLE_ON_WATER };
    renderMark_t const mark = { .color = COLOR32_WHITE };
    SDL_Window *window = pixels_window();
    if (!window) return;
    R_InitTextureFormats();
    tr.buffer[RBUF_TEMP1] = R_MakeVertexArrayObject(NULL, 0);
    texture_t *texture = R_AllocateTexture(1, 1);
    R_LoadTextureMipLevel(texture, &(texMip_t){ &(color32_t){ 255, 255, 255, 255 }, 1, 1, 0, PIXEL_RGBA });
    tr.texture[TEX_WHITE] = texture;
    tr.viewDef = (viewDef_t){ .entities = &entity, .num_entities = 1, .marks = &mark, .num_marks = 1, .rdflags = RDF_NOFRUSTUMCULL };
    Matrix4_ortho(&tr.viewDef.viewProjectionMatrix, -MARK_VIEW / 2, MARK_VIEW / 2, -MARK_VIEW / 2, MARK_VIEW / 2, -1000, 1000);
    glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    FOR_LOOP(i, sizeof(views) / sizeof(*views)) {
        uint32_t const side = views[i].side;
        glViewport(0, 0, side, side);
        glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
        R_DrawMarks();
        glReadPixels(0, 0, side, side, GL_RGBA, GL_UNSIGNED_BYTE, image);
        T_EQ(glGetError(), GL_NO_ERROR);
        markPicture_t const shown = mark_measure(image, side);
        float const want = 2 * (float)M_PI * shown.radius / MARK_DASHES * 4 * 14 / 23;
        T_ASSERT(shown.radius > 61 && shown.radius < 65);
        T_FEQ(shown.beside, 0, 0);
        T_EQ(shown.dashes, MARK_DASHES);
        T_ASSERT(shown.least > want * (1 - views[i].apart)); T_ASSERT(shown.most < want * (1 + views[i].apart));
    }
    R_ShutdownMarks();
    R_ReleaseTexture(texture);
    tr.texture[TEX_WHITE] = old_white;
    R_ReleaseVertexArrayObject(tr.buffer[RBUF_TEMP1]); tr.buffer[RBUF_TEMP1] = NULL;
    tr.viewDef = saved;
    pixels_close(window);
}

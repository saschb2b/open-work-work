/* Which corners SetBlight and SetBlightPoint blight, and what IsPointBlighted reads round them, as 1.29.2 does
 * (issue #932). The rays are the first unblighted distance from the call's point in 8-unit steps along +x, -x, +y and
 * -y (tools/parity/probes/blight-raster.j); the circles are the corner sets tools/parity/probes/blight-grid.j read,
 * one row of corners at a time. Sites keep the measured point's offset from its corner and the signs of its
 * coordinates, which the corner rounding depends on. */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"

void setup_test_world(void);

typedef struct {
    float x, y, radius; /* the call's point; a negative radius is SetBlightPoint */
    int32_t ray[4]; /* 1.29.2: +x, -x, +y, -y */
} brRay_t;

/* Half-widths of each row of corners, from the centre row out (blight-grid.j); -2 marks n = 2's row 0, -2..1. */
typedef struct {
    float radius;
    int32_t rows[8];
} brCircle_t;

static brRay_t const br_rays[] = {
    { 256.0f, 128.0f, 0.0f, { 128, 136, 128, 136 } }, /* radius 0 to 128: the corner alone, four tiles round it */
    { 256.0f, 128.0f, 64.0f, { 128, 136, 128, 136 } },
    { 256.0f, 128.0f, 128.0f, { 128, 136, 128, 136 } },
    { 288.0f, 160.0f, 0.0f, { 96, 168, 96, 168 } },
    { 288.0f, 160.0f, 128.0f, { 96, 168, 96, 168 } },
    { 256.0f, 128.0f, 192.0f, { 256, 392, 384, 392 } }, /* n = 2: one corner short on +x */
    { 256.0f, 128.0f, 256.0f, { 256, 392, 384, 392 } },
    { 288.0f, -352.0f, 192.0f, { 224, 424, 352, 424 } }, /* 32 past: the nearest corner */
    { -352.0f, 32.0f, 256.0f, { 224, 424, 352, 424 } },
    { 192.0f, -320.0f, 192.0f, { 320, 328, 320, 456 } }, /* a tile's centre: halves round away from zero */
    { -448.0f, 64.0f, 256.0f, { 192, 456, 448, 328 } },
    { 512.0f, 0.0f, -1.0f, { 128, 136, 128, 136 } }, /* SetBlightPoint */
    { 576.0f, 64.0f, -1.0f, { 192, 72, 192, 72 } },
};

static brCircle_t const br_circles[] = {
    { 191.0f, { 0, -1 } },
    { 193.0f, { -2, 1, 0, -1 } },
    { 319.0f, { -2, 1, 0, -1 } },
    { 321.0f, { 3, 3, 2, 1, -1 } },
    { 512.0f, { 4, 4, 3, 3, 1, -1 } },
    { 576.0f, { 5, 5, 5, 4, 3, 2, -1 } },
    { 704.0f, { 6, 6, 6, 5, 4, 3, 2, -1 } },
};

static void br_clear(void) { memset(level.blight.cells, 0, level.blight.width * level.blight.height); }

static bool br_blighted(float x, float y) { return G_IsPointBlighted(&MAKE(vec2_t, x, y)); }

static int32_t br_edge(float x, float y, float dx, float dy) {
    if (!br_blighted(x, y)) return -1;
    for (int32_t d = 8; d <= 640; d += 8)
        if (!br_blighted(x + dx * d, y + dy * d)) return d;
    return 9999;
}

/* Whether corner i, j (in corners from the circle's centre) is in the measured circle. */
static bool br_in_circle(brCircle_t const *c, int32_t i, int32_t j) {
    int32_t n = 0;
    while (c->rows[n + 1] >= 0) n++;
    if (abs(j) > n) return false;
    return c->rows[abs(j)] == -2 ? i >= -2 && i <= 1 : abs(i) <= c->rows[abs(j)];
}

TEST(wc3_blight_raster, set_blight_and_set_blight_point_read_the_retail_rays) {
    static float const dir[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
    setup_test_world();
    FOR_LOOP(k, sizeof(br_rays) / sizeof(*br_rays)) {
        brRay_t const *r = &br_rays[k];
        br_clear();
        if (r->radius < 0.0f) G_SetBlightPoint(&MAKE(vec2_t, r->x, r->y), true);
        else G_SetBlightRadius(&MAKE(vec2_t, r->x, r->y), r->radius, true);
        FOR_LOOP(d, 4) {
            int32_t const got = br_edge(r->x, r->y, dir[d][0], dir[d][1]);
            if (got != r->ray[d])
                printf("  ray %u (%.0f, %.0f) r=%.0f dir %u: %d, 1.29.2 %d\n", (unsigned)k, r->x, r->y, r->radius,
                       (unsigned)d, got, r->ray[d]);
            T_EQ(got, r->ray[d]);
        }
    }
}

TEST(wc3_blight_raster, set_blight_fills_the_retail_circle_of_corners) {
    setup_test_world();
    FOR_LOOP(k, sizeof(br_circles) / sizeof(*br_circles)) {
        brCircle_t const *c = &br_circles[k];
        uint32_t wrong = 0;
        br_clear();
        G_SetBlightRadius(&MAKE(vec2_t, 0.0f, 0.0f), c->radius, true);
        /* Tile a, b reads blighted when any of its corners a..a+1, b..b+1 is in the circle. */
        for (int32_t b = -8; b < 8; b++)
            for (int32_t a = -8; a < 8; a++) {
                bool const want = br_in_circle(c, a, b) || br_in_circle(c, a + 1, b) ||
                                  br_in_circle(c, a, b + 1) || br_in_circle(c, a + 1, b + 1);
                wrong += br_blighted((a + 0.5f) * 128.0f, (b + 0.5f) * 128.0f) != want;
            }
        if (wrong) printf("  radius %.0f: %u tiles differ from 1.29.2\n", c->radius, (unsigned)wrong);
        T_EQ(wrong, 0u);
    }
}

TEST(wc3_blight_raster, set_blight_point_takes_the_corner_a_c_cast_rounds_to) {
    setup_test_world();
    /* (int)(-4 + 0.5) is -3: a point on a corner west and south of world 0 blights the corner one up from it. */
    G_SetBlightPoint(&MAKE(vec2_t, -512.0f, -512.0f), true);
    T_ASSERT(br_blighted(-500.0f, -500.0f));
    T_ASSERT(br_blighted(-260.0f, -260.0f));
    T_ASSERT(!br_blighted(-520.0f, -500.0f));
    T_ASSERT(!br_blighted(-250.0f, -300.0f));
}

/* Unblighting a corner clears the four tiles round it, the ones its blighted neighbour shares too, as 1.29.2 does
 * (tools/parity/probes/create-dispel-grid.j's point, #1029); the neighbour keeps its other two. */
TEST(wc3_blight_raster, unblighting_a_corner_clears_the_tiles_it_shares_with_its_neighbour) {
    setup_test_world();
    G_SetBlightPoint(&MAKE(vec2_t, 0.0f, 0.0f), true);
    G_SetBlightPoint(&MAKE(vec2_t, 128.0f, 0.0f), true);
    T_ASSERT(br_blighted(200.0f, 64.0f));
    T_ASSERT(br_blighted(64.0f, 64.0f));
    G_SetBlightPoint(&MAKE(vec2_t, 128.0f, 0.0f), false);
    T_ASSERT(br_blighted(-64.0f, 64.0f));
    T_ASSERT(br_blighted(-64.0f, -64.0f));
    T_ASSERT(!br_blighted(64.0f, 64.0f)); /* the tile both corners covered */
    T_ASSERT(!br_blighted(64.0f, -64.0f));
    T_ASSERT(!br_blighted(200.0f, 64.0f));
    T_ASSERT(!br_blighted(200.0f, -64.0f));
}
#endif

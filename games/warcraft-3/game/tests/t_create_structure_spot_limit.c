#ifdef BZ_TESTS
/* #1077. The structure fixture in t_create_structure_snap.c supplies the stock footprint and placement flags.
 * A single blighted corner fits the Ziggurat at four centres. From the north-east, even the nearest one
 * falls outside the measured search when the request is (2080, 2080). */
#include "test.h"
#include "t_utils.h"
#include "t_create_structure_snap.h"
#include "../g_local.h"

TEST(wc3_create_structure_limit, blight_sixteen_steps_southwest_is_out_of_reach) {
    cssFix_t f = css_install();
    G_SetBlightPoint(&MAKE(vec2_t, 1024, 1024), true);
    CSS_AT(CSS_ZIG, 2080, 2080, 2080, 2080);
    CSS_AT(CSS_ZIG, 2016, 2016, 1056, 1056);
    css_restore(f);
}

/* Restrict buildability to one footprint, as in the flat-map probe. */
static void csl_only_site(int start, int size) {
    memset(css_pathmap, WC3_PATH_UNBUILDABLE, sizeof(css_pathmap));
    FOR_LOOP(y, size)
        memset(css_pathmap + (start + y) * CSS_CELLS + start, 0, size);
    css_publish();
}

TEST(wc3_create_structure_limit, half_grid_centre_reaches_sixteen_steps_east_and_north) {
    cssFix_t f = css_install();
    csl_only_site(CSS_CELLS / 2 + 30, 6);
    G_SetBlightPoint(&MAKE(vec2_t, 1024, 1024), true);
    CSS_AT(CSS_ZIG, 32, 32, 1056, 1056);
    CSS_AT(CSS_ZIG, -32, -32, -32, -32);
    CSS_AT(CSS_ZIG, 2080, 1056, 2080, 1056);
    CSS_AT(CSS_ZIG, 1056, 2080, 1056, 2080);
    css_restore(f);
}

/* On the negative half, a request 16 steps east reaches the centre and one 16 west does not. */
TEST(wc3_create_structure_limit, a_negative_half_grid_centre_reverses_the_last_ring) {
    cssFix_t f = css_install();
    csl_only_site(CSS_CELLS / 2 - 34, 6);
    G_SetBlightPoint(&MAKE(vec2_t, -1152, -1152), true);
    CSS_AT(CSS_ZIG, 32, 32, -992, -992);
    CSS_AT(CSS_ZIG, -2016, -2016, -2016, -2016);
    CSS_AT(CSS_ZIG, -1952, -1952, -992, -992);
    css_restore(f);
}

TEST(wc3_create_structure_limit, full_grid_centre_reaches_sixteen_steps_on_both_sides) {
    cssFix_t f = css_install();
    csl_only_site(CSS_CELLS / 2 - 2, 4);
    CSS_AT(CSS_FARM, 1024, 1024, 0, 0);
    CSS_AT(CSS_FARM, -1024, -1024, 0, 0);
    CSS_AT(CSS_FARM, 1088, 0, 1088, 0);
    CSS_AT(CSS_FARM, 0, -1088, 0, -1088);
    css_restore(f);
}
#endif

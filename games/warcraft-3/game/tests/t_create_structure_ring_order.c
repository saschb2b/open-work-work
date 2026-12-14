#ifdef BZ_TESTS
/* #2125. CreateUnit's site search for a structure walks the unit free-spot rings in 32-unit cells and snaps each spot
 * toward zero to the build grid, so which fitting spot comes first depends on the quadrant. 1.29.2 on (4)LostTemple
 * (probes struct-reach.j and struct-sides.j): a Farm asked for in the middle of an unbuildable square round
 * (2496, -1920) went to S + (128, 192), and to S + (256, 320) for a square twice the size; one beside a patch on its
 * east side at (2560, 2560) went west, to S + (-64, 0); one beside a patch on its north side at (-3584, -3584) went
 * south, to S + (0, -64). Walking rings of 64-unit grid steps gave S - (128, 192), S - (256, 320), S + (-64, 64) and
 * S + (-64, -64). */
#include "test.h"
#include "t_utils.h"
#include "t_create_structure_snap.h"
#include "../g_local.h"
#include "games/warcraft-3/common/terrain.h"

/* Makes the square of half-size HALF round (sx, sy) unbuildable, every other cell buildable. */
static void cso_square(float sx, float sy, float half) {
    int const x0 = (int)((sx - half + CSS_HALF) / 32.0f), y0 = (int)((sy - half + CSS_HALF) / 32.0f);
    int const n = (int)(half * 2.0f / 32.0f);
    memset(css_pathmap, 0, sizeof(css_pathmap));
    FOR_LOOP(y, n) memset(css_pathmap + (y0 + y) * CSS_CELLS + x0, WC3_PATH_UNBUILDABLE, (size_t)n);
    css_publish();
}

TEST(wc3_create_structure_ring_order, an_enclosed_farm_south_east_of_zero_goes_north_east) {
    cssFix_t f = css_install();
    cso_square(2496.0f, -1920.0f, 128.0f);
    CSS_AT(CSS_FARM, 2496.0f, -1920.0f, 2624.0f, -1728.0f);
    cso_square(2496.0f, -1920.0f, 256.0f);
    CSS_AT(CSS_FARM, 2496.0f, -1920.0f, 2752.0f, -1600.0f);
    css_restore(f);
}

TEST(wc3_create_structure_ring_order, a_patch_beside_it_sends_it_by_the_quadrant_order) {
    cssFix_t f = css_install();
    css_patch(2560.0f + 32.0f, 2560.0f - 64.0f, WC3_PATH_UNBUILDABLE);
    CSS_AT(CSS_FARM, 2560.0f, 2560.0f, 2496.0f, 2560.0f);
    css_patch(2560.0f + 32.0f, 2560.0f - 64.0f, 0);
    css_patch(-3584.0f - 64.0f, -3584.0f + 32.0f, WC3_PATH_UNBUILDABLE);
    CSS_AT(CSS_FARM, -3584.0f, -3584.0f, -3584.0f, -3648.0f);
    css_restore(f);
}

/* Makes the Farm footprint centred on (x, y) buildable again. */
static void cso_site(float x, float y) {
    int const x0 = (int)((x - 64.0f + CSS_HALF) / 32.0f), y0 = (int)((y - 64.0f + CSS_HALF) / 32.0f);
    FOR_LOOP(j, 4) memset(css_pathmap + (y0 + j) * CSS_CELLS + x0, 0, 4);
}

/* The walk skips spots on another cliff level than the request's, as the unit walk does (#968). On (4)LostTemple
 * 1.29.2 kept every structure larger than a Farm where it was asked on the unbuildable high ground round
 * (1472, -1664), even a second Barracks on a first: the buildable sites in reach lie below the cliff (site-zone.j,
 * 255 of 255 requests). Here a Farm on level 2 has one site 192 east on level 1 and one 448 north on its own level. */
TEST(wc3_create_structure_ring_order, a_site_on_another_cliff_level_does_not_fit) {
    cssFix_t f = css_install();
    war3mapVertex_t *vertices = (war3mapVertex_t *)world.map->vertices;
    FOR_LOOP(i, world.map->width * world.map->height)
        vertices[i].level = i % world.map->width >= 9 ? 1 : 2;
    memset(css_pathmap, WC3_PATH_UNBUILDABLE, sizeof(css_pathmap));
    cso_site(1216.0f, 1024.0f);
    cso_site(1024.0f, 1472.0f);
    css_publish();
    CSS_AT(CSS_FARM, 1024.0f, 1024.0f, 1024.0f, 1472.0f);
    css_restore(f);
}
#endif

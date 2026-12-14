#ifdef BZ_TESTS
/*
 * Where a build order puts a structure, measured in 1.29.2 (IssueBuildOrderById at off-grid points on walkback.w3m,
 * the construction's start position read back; docs/games/warcraft-3/create-structure-snap.md). It snaps as
 * CreateUnit does: truncated toward zero to the 64 grid, then 32 further from zero on an axis whose footprint is an
 * odd number of 64-unit steps wide. Open Work Work floored instead, so every order at a negative coordinate stood one
 * step lower (#1645).
 */
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);
void setup_test_pathmap(uint32_t width, uint32_t height, uint8_t const *cells);
void CM_SetupTestWorldBounds(box2_t const *bounds);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);

#include "t_create_structure_snap.h"

#define BOS_AT(type, ax, ay, ex, ey) do { \
    vec2_t at_ = { ax, ay }; \
    G_SnapBuildingPoint(type, &at_); \
    T_FEQ(at_.x, ex, CSS_EPS); T_FEQ(at_.y, ey, CSS_EPS); \
} while (0)

/* The measured pairs of the snap probe: a Farm (4x4 texels, even) and an Altar of Kings (odd, as the 10x10 Lumber
 * Mill is) on both sides of the origin. */
TEST(wc3_build_order_snap, order_snaps_toward_zero_as_1_29_2_does) {
    cssFix_t f = css_install();
    BOS_AT(CSS_FARM, -2696.0f, -5672.0f, -2688.0f, -5632.0f);
    BOS_AT(CSS_FARM, -2808.0f, -5560.0f, -2752.0f, -5504.0f);
    BOS_AT(CSS_FARM, 3816.0f, 5736.0f, 3776.0f, 5696.0f);
    BOS_AT(CSS_FARM, 3736.0f, 5656.0f, 3712.0f, 5632.0f);
    BOS_AT(CSS_MILL, -2752.0f, -5632.0f, -2784.0f, -5664.0f);
    BOS_AT(CSS_MILL, -2776.0f, -5656.0f, -2784.0f, -5664.0f);
    BOS_AT(CSS_MILL, 3776.0f, 5696.0f, 3808.0f, 5728.0f);
    css_restore(f);
}

#endif

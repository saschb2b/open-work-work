#ifdef BZ_TESTS
#include "t_utils.h"

/* #1513. The centre lies between two rows. A preplaced Farm forces the search onto the right or left
 * column, where both sites nearest the centre line have room. Retail picked y = 0 for both mine signs. */
TEST(wc3_bot_site_ties, the_nearest_pair_in_a_column_breaks_toward_zero) {
    for (int y = -64; y <= 64; y += 128) {
        test_first_farm(MAKE(vec2_t, 1408, y), MAKE(vec2_t, 576, 0), MAKE(vec2_t, 832, 0));
        test_first_farm(MAKE(vec2_t, -1408, y), MAKE(vec2_t, -576, 0), MAKE(vec2_t, -896, 0));
    }
}

/* The hall and the blocker share y. Translating both puts world zero on the far side of the mine. */
TEST(wc3_bot_site_ties, the_column_does_not_follow_the_hall) {
    test_first_farm(MAKE(vec2_t, 1408, -960), MAKE(vec2_t, 576, -1024), MAKE(vec2_t, 832, -960));
    test_first_farm(MAKE(vec2_t, 1408, 960), MAKE(vec2_t, 576, 1024), MAKE(vec2_t, 832, 960));
    test_first_farm(MAKE(vec2_t, 1408, -960), MAKE(vec2_t, 0, -1024), MAKE(vec2_t, 704, -960));
    test_first_farm(MAKE(vec2_t, 1472, -960), MAKE(vec2_t, 0, -1024), MAKE(vec2_t, 704, -960));
}

/* Without the blocker the first two sites are on opposite sides of the smallest ring. */
TEST(wc3_bot_site_ties, a_free_centre_between_two_sites_starts_toward_zero) {
    vec2_t const none = {0, 0};
    for (int sign = -1; sign <= 1; sign += 2) {
        test_first_farm(MAKE(vec2_t, 1408, sign * 64), none, MAKE(vec2_t, 704, 0));
        test_first_farm(MAKE(vec2_t, sign * 64, 1408), none, MAKE(vec2_t, 0, 704));
        test_first_farm(MAKE(vec2_t, 1408, sign * 192), none, MAKE(vec2_t, 704, sign * 64));
        test_first_farm(MAKE(vec2_t, sign * 192, 1408), none, MAKE(vec2_t, sign * 64, 704));
    }
}
#endif

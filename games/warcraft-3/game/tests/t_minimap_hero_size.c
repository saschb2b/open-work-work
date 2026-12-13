#ifdef BZ_TESTS
/* The Hero's minimap marker shrinks as the map grows (#825). Measured 2026-12-13 in 1.29.2 (probe mm3: one Paladin on
 * copies of one map resized to 32, 64 and 128 tiles a side, PNG shots at 800x600): the lit diamond was 24, 12 and 6 px
 * across, so its size times the map's width in tiles is constant; it blinks between white and the player's colour
 * at that size. Our marker texture lights about 0.68 of its quad (10 of 14 px), hence a quad of 1.13 UI units over the
 * map's tiles. We drew 0.014 UI units on every map: half retail's on Pudge Wars, twice it on a big melee map. */
#include "test.h"
#include "../g_local.h"
#include "games/warcraft-3/common/minimap_render.h"

#define MHS_LIT 0.68f // fraction of the Hero marker's quad its texture lights, read from our 800x600 shots

TEST(wc3_minimap_hero_size, the_marker_is_retails_size_on_every_map_size) {
    static struct { float tiles, lit_px; } const retail[] = { { 32.0f, 24.0f }, { 64.0f, 12.0f }, { 128.0f, 6.0f } };
    FOR_LOOP(i, sizeof(retail) / sizeof(retail[0])) {
        float const lit = wc3_minimap_hero_size(retail[i].tiles) * MHS_LIT * 1000.0f; /* 1000 px a UI unit at 800x600 */
        T_FEQ(lit, retail[i].lit_px, 0.5f);
    }
    T_FEQ(wc3_minimap_hero_size(0.0f), 0.0f, 0.000001f); /* no world: no marker */
}

#endif

#ifdef BZ_TESTS
/* Large custom maps (such as Direct Strike 6.5.13f) allocate hundreds of
 * per-player vision fog modifiers at map startup; 256 filled the pool and
 * returned NULL for later CreateFogModifierRect/Radius calls. */
#include "test.h"
#include "../g_local.h"

void reset_entities(void);
void setup_test_world(void);

TEST(wc3_fog_modifier_pool, supports_more_than_256_concurrent_fog_modifiers) {
    enum { COUNT = 512 };
    fogModifier_t *mods[COUNT] = { 0 };
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, COUNT) {
        mods[i] = G_FogModifierCreate(i % 6, 4, true);
        T_NOT_NULL(mods[i]);
        if (mods[i]) G_FogModifierStart(mods[i]);
    }
    FOR_LOOP(i, COUNT) {
        G_FogModifierDestroy(mods[i]);
    }
}
#endif

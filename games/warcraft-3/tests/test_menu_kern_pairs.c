/* The menu hands the renderer 1.29.2's character pairs, by code point (#1016): "11" a pixel past its truncated kern
 * in every font, measured in the title of kern-pairs.j (docs/text-glyph-spacing.md). */
#include "test.h"
#include "../menu/menu_local.h"

static kernPair_t mkp_got[4];
static int mkp_count;

static void mkp_set(kernPair_t const *pairs, uint32_t count) {
    mkp_count = (int)count;
    FOR_LOOP(i, MIN(count, 4)) mkp_got[i] = pairs[i];
}
static refExport_t *mkp_renderer(void) {
    static refExport_t renderer = { .SetKernPairs = mkp_set };
    return &renderer;
}

TEST(menu_kern_pairs, eleven_is_set_a_pixel_wider) {
    menuImport_t const saved = mi;
    mi.GetRenderer = mkp_renderer, mkp_count = -1;
    UI_SetKernPairs();
    mi = saved;
    T_EQ(mkp_count, 1);
    T_EQ(mkp_got[0].first, '1');
    T_EQ(mkp_got[0].second, '1');
    T_EQ(mkp_got[0].pixels, 1);
}

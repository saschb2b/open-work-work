/* The menu hands the renderer 1.29.2's character pairs, by code point (#1016): "11" a pixel past its truncated kern
 * in every font, measured in the title of kern-pairs.j (docs/text-glyph-spacing.md). */
#include "test.h"
#include "../menu/menu_local.h"

static kernPair_t mkp_got[4];
static int mkp_count;
static uint32_t mkp_reference;

static void mkp_set(kernPair_t const *pairs, uint32_t count) {
    mkp_count = (int)count;
    FOR_LOOP(i, MIN(count, 4)) mkp_got[i] = pairs[i];
}
static void mkp_set_reference(uint32_t size) { mkp_reference = size; }
static refExport_t *mkp_renderer(void) {
    static refExport_t renderer = { .SetKernPairs = mkp_set, .SetTextStepReference = mkp_set_reference };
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

/* Text tags scale their whole-pixel steps from the 0.05 tag, 36 px high at 720 lines (#1403): the font size the game
 * registers for a tag of that height, 0.05 * UI_BASE_HEIGHT * UI_FONT_COORD_SCALE. */
TEST(menu_kern_pairs, text_tags_step_from_the_005_tag) {
    menuImport_t const saved = mi;
    mi.GetRenderer = mkp_renderer, mkp_reference = 0;
    UI_SetKernPairs();
    mi = saved;
    T_EQ(mkp_reference, 30u);
}

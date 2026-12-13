#ifdef BZ_TESTS
/*
 * t_texttag_layout.c - a JASS text tag's height is a share of the viewport's height, and 1.29.2 drew its font that
 * tall: TextTagSize2Height(15) = 0.0345 gave lines 25-26 px apart and capitals 18 px tall at 720 lines (issue #781,
 * probe texttag-layout.j, docs/games/warcraft-3/multiboard-and-texttag.md#text-tag-layout). The game registered the
 * font at the height times 500 font coordinates, five sixths of the 600 the canvas is tall, so its letters came out
 * about 0.85 times retail's.
 */
#include "test.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

/* The size of the last font the game registered for a text tag. */
static uint32_t ttl_size;

static void ttl_write(pfWriteType_t type, void const *value) { (void)type; (void)value; }
static void ttl_multicast(vec3_t const *origin, multicast_t to) { (void)origin; (void)to; }
static int ttl_font(cstring_t name, uint32_t size) { (void)name; ttl_size = size; return 1; }

TEST(wc3_texttag_layout, the_font_is_as_tall_as_the_tags_share_of_the_viewport) {
    void (*saved_write)(pfWriteType_t, void const *) = gi.Write;
    void (*saved_multicast)(vec3_t const *, multicast_t) = gi.multicast;
    int (*saved_font)(cstring_t, uint32_t) = game_test_media.FontIndex;
    setup_test_world();
    gi.Write = ttl_write, gi.multicast = ttl_multicast, game_test_media.FontIndex = ttl_font;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local texttag t = CreateTextTag()\n"
        "  call SetTextTagPos(t, 0.0, 0.0, 16.0)\n"
        "  call SetTextTagText(t, \"Pick The Hero Of Your Choice!\", 0.0345)\n" /* TextTagSize2Height(15) */
        "endfunction\n"));
    T_EQ(ttl_size, 21u); /* 0.0345 of a 600-coordinate canvas */
    gi.Write = saved_write, gi.multicast = saved_multicast, game_test_media.FontIndex = saved_font;
}
#endif

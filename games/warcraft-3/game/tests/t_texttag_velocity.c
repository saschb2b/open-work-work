#ifdef BZ_TESTS
/*
 * t_texttag_velocity.c - a JASS text tag rises at its velocity times the viewport's height a second (issue #739).
 * 1.29.2's SetTextTagVelocity(t, 0, 0.04) rose 35 pixels a second in a 900-line window, as a critical strike text with
 * CriticalStrikeTextVelocity=0,0.04,100 did (docs/games/warcraft-3/attack-damage.md#combat-text-velocity). The client
 * draws TE_TEXT_TAG velocities in canvas units a second (UI_BASE_HEIGHT tall), and the game sent the velocity as it
 * stood: 0.04 / 0.6 of the height, 60 pixels a second.
 */
#include "test.h"
#include "../g_local.h"
#include "common/ui_constants.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

#define TTV_FLOATS 8 // writes; more PF_FLOAT values than one TE_TEXT_TAG message carries (4)

/* The floats of the last TE_TEXT_TAG the game wrote: height offset, em, x velocity, y velocity. */
static struct {
    uint32_t count;
    float real[TTV_FLOATS];
} ttv;

static void ttv_write(pfWriteType_t type, void const *value) {
    if (type == PF_FLOAT && ttv.count < TTV_FLOATS) ttv.real[ttv.count++] = *(float const *)value;
}
static void ttv_multicast(vec3_t const *origin, multicast_t to) { (void)origin; (void)to; }
static int ttv_font(cstring_t name, uint32_t size) { (void)name; (void)size; return 1; }

TEST(wc3_texttag_velocity, a_velocity_is_a_share_of_the_viewport_height_a_second) {
    void (*saved_write)(pfWriteType_t, void const *) = gi.Write;
    void (*saved_multicast)(vec3_t const *, multicast_t) = gi.multicast;
    int (*saved_font)(cstring_t, uint32_t) = game_test_media.FontIndex;
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n  texttag t = null\nendglobals\n"
        "function stock takes nothing returns nothing\n  call SetTextTagVelocity(t, 0.0, 0.04)\nendfunction\n"
        "function own takes nothing returns nothing\n  call SetTextTagVelocity(t, 0.01, 0.07)\nendfunction\n"
        "function main takes nothing returns nothing\n"
        "  set t = CreateTextTag()\n"
        "  call SetTextTagText(t, \"150!\", 0.024)\n"
        "  call SetTextTagPos(t, 0.0, 0.0, 16.0)\n"
        "endfunction\n"));
    gi.Write = ttv_write, gi.multicast = ttv_multicast, game_test_media.FontIndex = ttv_font;

    ttv.count = 0;
    jass_callbyname(level.vm, "stock", false);
    T_EQ(ttv.count, 4u);
    T_FEQ(ttv.real[2], 0.0f, 0.00001f);
    T_FEQ(ttv.real[3], 0.04f * UI_BASE_HEIGHT, 0.00001f); /* 0.024 canvas units: 36 px a second at 900 lines */

    ttv.count = 0;
    jass_callbyname(level.vm, "own", false);
    T_EQ(ttv.count, 4u);
    T_FEQ(ttv.real[2], 0.01f * UI_BASE_HEIGHT, 0.00001f); /* horizontal in the same unit */
    T_FEQ(ttv.real[3], 0.07f * UI_BASE_HEIGHT, 0.00001f);

    gi.Write = saved_write, gi.multicast = saved_multicast, game_test_media.FontIndex = saved_font;
}
#endif

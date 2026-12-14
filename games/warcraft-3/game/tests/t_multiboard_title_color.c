#ifdef BZ_TESTS
/* MultiboardSetTitleTextColor (issue #1408). In tools/parity/probes/kern-pairs.j, MultiboardSetTitleTextColor(b, 255,
 * 255, 255, 255) gave 1.29.2's board a white title; MultiBoard.fdf's MultiboardTitle is gold. The native was a stub,
 * so ours stayed gold. A board whose title colour was never set keeps the FDF's. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

static color32_t mbtc_color;
static bool mbtc_seen;

static void mbtc_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type != PF_UIFRAME || !frame || (frame->flags.type != FT_STRING && frame->flags.type != FT_TEXT) ||
        !frame->text || strcmp(frame->text, "Kern")) return;
    mbtc_color = frame->color;
    mbtc_seen = true;
}

static void mbtc_unicast(edict_t *ent) { (void)ent; }

/* The title's colour as player 0's HUD writes the board the script made. */
static color32_t mbtc_title(cstring_t script) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;

    setup_test_world();
    G_ClearMultiboardRegistry();
    G_SetClientConnected(&g_edicts[0], true);
    UI_ResetHud();
    UI_LoadHudCorner();
    UI_LoadHudMultiboard();
    T_ASSERT(run_test_jass(script));
    G_LayOutDisplayedBoards(); /* G_RunFrame's layout pass (#485) */
    mbtc_seen = false;
    gi.Write = mbtc_write, gi.unicast = mbtc_unicast;
    UI_WriteMultiboard(&g_edicts[0]);
    gi.Write = old_write, gi.unicast = old_unicast;
    G_ClearMultiboardRegistry();
    T_ASSERT(mbtc_seen);
    return mbtc_color;
}

#define MBTC_SCRIPT(colour) \
    "function main takes nothing returns nothing\n" \
    "  local multiboard b = CreateMultiboard()\n" \
    "  call MultiboardSetRowCount(b, 1)\n" \
    "  call MultiboardSetColumnCount(b, 1)\n" \
    "  call MultiboardSetTitleText(b, \"Kern\")\n" colour \
    "  call MultiboardDisplay(b, true)\n" \
    "endfunction\n"

TEST(wc3_multiboard_title_color, the_title_takes_the_scripts_colour) {
    color32_t const fdf = mbtc_title(MBTC_SCRIPT(""));
    color32_t const white = mbtc_title(MBTC_SCRIPT("  call MultiboardSetTitleTextColor(b, 255, 255, 255, 255)\n"));
    color32_t const teal = mbtc_title(MBTC_SCRIPT("  call MultiboardSetTitleTextColor(b, 20, 180, 160, 255)\n"));
    T_ASSERT(fdf.r > 200 && fdf.g > 150 && fdf.b < 100); /* EscMenuLabelTextTemplate's gold */
    T_EQ(white.r, 255);
    T_EQ(white.g, 255);
    T_EQ(white.b, 255);
    T_EQ(teal.r, 20);
    T_EQ(teal.g, 180);
    T_EQ(teal.b, 160);
    color32_t const again = mbtc_title(MBTC_SCRIPT(""));
    T_ASSERT(!memcmp(&again, &fdf, sizeof(fdf))); /* the FDF frame was put back */
}

#endif

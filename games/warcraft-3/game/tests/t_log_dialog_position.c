#ifdef BZ_TESTS
/*
 * t_log_dialog_position.c — the single-player Message Log (F12) sits where 1.29.2 puts it (#815): its centre
 * 0.0485 above the screen's. Measured 2026-12-13 at 800x600 (probe ml3, the frame's edges against a shot without
 * it): 1.29.2's box spans y 38 to 464, ours centred spanned 88 to 511 (docs/games/warcraft-3/chat.md).
 */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);

TEST(wc3_log_dialog_position, centre_sits_above_the_screen_centre) {
    frameDef_t ref = { 0 };
    setup_test_world();
    UI_LoadHudLog();
    T_ASSERT(hud.log.LogDialog != NULL);
    if (!hud.log.LogDialog) return;
    UI_SetPoint(&ref, FRAMEPOINT_CENTER, NULL, FRAMEPOINT_CENTER, 0.0f, 0.0485f);
    T_ASSERT(hud.log.LogDialog->Points.x[FPP_MID].used && hud.log.LogDialog->Points.y[FPP_MID].used);
    T_EQ(hud.log.LogDialog->Points.x[FPP_MID].offset, 0);
    T_EQ(hud.log.LogDialog->Points.y[FPP_MID].offset, ref.Points.y[FPP_MID].offset);
    T_EQ(hud.log.LogDialog->Points.y[FPP_MID].relativeTo, ref.Points.y[FPP_MID].relativeTo);
    T_ASSERT(!hud.log.LogDialog->Points.y[FPP_MIN].used && !hud.log.LogDialog->Points.y[FPP_MAX].used);
}

#endif

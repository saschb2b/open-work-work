#ifdef BZ_TESTS
/*
 * t_info_panel_frame.c — the selected-unit info panel's own frame, which no FDF defines.
 *
 * SimpleInfoPanel.fdf anchors the unit, building, cargo and item names `Anchor TOP,0,0` to that frame, so its top
 * is where 1.29.2 draws a name. Measured in a 1.29.2 frame (Element TD, 1280x720), the name's cap top sits at 0.4875
 * and the first status icon at 0.5183: a 0.112-high frame on the console's bottom edge (top 0.488, the icons
 * 0.030125 below it, as Warsmash places them). A 0.120-high frame put every name 0.008 too high.
 */

#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
#include <string.h>

TEST(wc3_info_panel_frame, names_start_where_retail_draws_them) {
    UI_ClearTemplates(); memset(&hud, 0, sizeof(hud));
    UI_LoadHudInfoPanel();
    T_FEQ(hud.bottom.Width, 0.180f, 0.0001f);
    T_FEQ(hud.bottom.Height, 0.112f, 0.0001f);
    T_EQ(hud.bottom.SetPoint.type, FRAMEPOINT_TOPLEFT);
    T_FEQ(hud.bottom.SetPoint.x, 0.310f, 0.0001f);
    T_FEQ(-hud.bottom.SetPoint.y, 0.488f, 0.0001f);
    T_FEQ(-hud.bottom.SetPoint.y + hud.bottom.Height, UI_BASE_HEIGHT, 0.0001f); /* still on the console's bottom edge */
    UI_ClearTemplates(); memset(&hud, 0, sizeof(hud));
}

#endif

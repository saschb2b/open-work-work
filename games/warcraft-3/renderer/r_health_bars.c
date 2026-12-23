/*
 * r_health_bars.c -- the colour of the bar over a unit by whose it is (r_health_bar_colors; Options, Interface, Health
 * Bar Colors; #2967). Read at every bar, so the choice and a change of alliances show on the next frame. Each LAN
 * player's own, never sent to the server.
 */
#include "renderer/r_local.h"
#include "renderer/r_game.h"
#include "games/warcraft-3/common/health_bar_colors.h"

/* False where the bar shows the life's own colours: by default, as in 1.29.2, and at an unknown value. */
bool R_HealthBarColor(entityState_t const *unit, uint32_t viewer, color32_t *color) {
    uint32_t const colors = (uint32_t)atoi(ri.CvarString("r_health_bar_colors", "0"));
    if (colors == WC3_HEALTH_BARS_LIFE || colors >= WC3_HEALTH_BARS_COUNT) return false;
    *color = WC3_HealthBarColor(colors, WC3_HealthBarSide(unit->flags, unit->player, viewer));
    return true;
}

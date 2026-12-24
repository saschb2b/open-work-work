/* cl_health_bar.h - what a health bar is drawn in: the colour of the life, or over a unit the colour of its side when
 * the player picked one (re.HealthBarColor). Used by cl_scrn.c. */
#ifndef CL_HEALTH_BAR_H
#define CL_HEALTH_BAR_H

#include "client.h"

#define HEALTH_BAR_TRACK 4 // divisor of the side's colour for the life that is lost: dark enough that the rest stands out at 4:1, and a nearly dead unit's bar still says whose it is

typedef struct {
    color32_t fill, track; // the life that is left and, behind it, the whole bar; a track without alpha is not drawn
} healthBar_t;

/* Common health tint used by Warcraft III's percentage-driven life displays.
 * 0% red, 50% yellow, 100% green; interpolate in both halves. */
static inline color32_t SCR_HealthFractionColor(float fraction) {
    float const ratio = MAX(0.0f, MIN(1.0f, fraction));
    float const red = MIN(1.0f, (1.0f - ratio) * 2.0f);
    float const green = MIN(1.0f, ratio * 2.0f);
    return MAKE(color32_t, (uint8_t)(red * 255.0f + 0.5f), (uint8_t)(green * 255.0f + 0.5f), 0, 255);
}

/* The bar over `unit`; NULL for one of the HUD, where all units are the player's own or an ally's and the life matters. */
static inline healthBar_t SCR_HealthBar(entityState_t const *unit, float fraction) {
    color32_t side;
    if (!unit || !re.HealthBarColor(unit, cl.playerstate.number, &side)) return MAKE(healthBar_t, .fill = SCR_HealthFractionColor(fraction));
    return MAKE(healthBar_t, .fill = side, .track = { side.r / HEALTH_BAR_TRACK, side.g / HEALTH_BAR_TRACK, side.b / HEALTH_BAR_TRACK, side.a });
}

#endif

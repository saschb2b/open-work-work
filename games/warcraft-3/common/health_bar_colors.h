#pragma once

#include "common/mapinfo.h"

/* What the bars over units are coloured by (r_health_bar_colors; Options, Interface, Health Bars; #2967,
 * docs/games/warcraft-3/health-bar-colors.md). Read by the game's renderer (R_HealthBarColor), which the client asks
 * through re.HealthBarColor. The bars of the HUD, under the player's own portraits, always show the life. */
typedef enum {
    WC3_HEALTH_BARS_LIFE, /* 1.29.2's green, yellow and red */
    WC3_HEALTH_BARS_SIDE, /* whose unit it is */
    WC3_HEALTH_BARS_SAFE, /* the same, in colours that every kind of colour blindness keeps apart */
    WC3_HEALTH_BARS_COUNT,
} wc3HealthBars_t;

typedef enum {
    WC3_BAR_OWN,
    WC3_BAR_ALLY,
    WC3_BAR_NEUTRAL, /* a neutral player's, creeps too, and players at peace */
    WC3_BAR_ENEMY,
    WC3_BAR_SIDES,
} wc3BarSide_t;

/* The colours, as docs/design/foundations/color.md names them (bars.* and bars-safe.*). An ally's teal and an enemy's
 * red are Ally Color Mode's (Alt+A), so the two never disagree. */
#define BARS_OWN 32, 224, 32 // RGB: green
#define BARS_ALLY 28, 230, 185 // RGB: teal, MiscData ColorIndexAlly
#define BARS_NEUTRAL 255, 230, 0 // RGB: yellow
#define BARS_ENEMY 255, 3, 3 // RGB: red, MiscData ColorIndexEnemy
#define BARS_SAFE_OWN 61, 155, 255 // RGB: blue
#define BARS_SAFE_ALLY 255, 255, 255 // RGB: white
#define BARS_SAFE_NEUTRAL 144, 144, 144 // RGB: gray
#define BARS_SAFE_ENEMY 255, 128, 0 // RGB: orange

/* The side of `owner`'s unit for `viewer`, from the flags the game gives each player's copy of it. Creeps are the
 * neutrals', as in Ally Color Mode: their ring is an enemy's red, but the bar tells them from the army beside them.
 * A tree or a gate has no owner (its number says player 1) and is neutral without being an ally's. */
static inline wc3BarSide_t WC3_HealthBarSide(uint32_t flags, uint32_t owner, uint32_t viewer) {
    if (owner >= PLAYER_NEUTRAL_AGGRESSIVE || (flags & (EF_NEUTRAL | EF_ALLIED)) == EF_NEUTRAL) return WC3_BAR_NEUTRAL;
    if (owner == viewer) return WC3_BAR_OWN;
    return flags & EF_HOSTILE ? WC3_BAR_ENEMY : flags & EF_ALLIED ? WC3_BAR_ALLY : WC3_BAR_NEUTRAL;
}

/* A side's colour by side or, with WC3_HEALTH_BARS_SAFE, in the second set. */
static inline color32_t WC3_HealthBarColor(wc3HealthBars_t colors, wc3BarSide_t side) {
    static color32_t const sides[WC3_BAR_SIDES][2] = {
        [WC3_BAR_OWN] = { { BARS_OWN, 255 }, { BARS_SAFE_OWN, 255 } },
        [WC3_BAR_ALLY] = { { BARS_ALLY, 255 }, { BARS_SAFE_ALLY, 255 } },
        [WC3_BAR_NEUTRAL] = { { BARS_NEUTRAL, 255 }, { BARS_SAFE_NEUTRAL, 255 } },
        [WC3_BAR_ENEMY] = { { BARS_ENEMY, 255 }, { BARS_SAFE_ENEMY, 255 } },
    };
    return sides[side][colors == WC3_HEALTH_BARS_SAFE];
}

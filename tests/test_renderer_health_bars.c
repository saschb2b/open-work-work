/* The Health Bars setting (r_health_bar_colors; Options, Interface; #2967): the game's renderer names the colour of the
 * bar over a unit by whose it is, or leaves the bar to the life, which is 1.29.2's and the default. Runs in
 * test-renderer-model with r_health_bars.c. */
#include "test.h"
#include "renderer/r_local.h"
#include "renderer/r_game.h"
#include "games/warcraft-3/common/health_bar_colors.h"
#include <math.h>

#define RHB_VIEWER 3 // the player who looks
#define RHB_OTHER 5 // another player's slot, foe or friend by the flags alone
#define RHB_TRACK 4 // cl_health_bar.h HEALTH_BAR_TRACK: the lost life shows the colour divided by this
#define RHB_CONTRAST 4.0f // WCAG contrast of the life left against the life lost; it asks 3 of a graphic that carries meaning
#define RHB_APART 35.0f // CIE76 distance between two sides; 2.3 is just noticeable side by side, bars are met one by one

static char rhb_cvar[8];
static cstring_t rhb_cvar_string(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "r_health_bar_colors") && rhb_cvar[0] ? rhb_cvar : fallback;
}

/* 0xRRGGBB of the bar over a unit, 0 where it keeps the life's colours. */
static uint32_t rhb_bar(uint32_t flags, uint32_t owner) {
    entityState_t const unit = { .flags = EF_HOVER_HEALTH | flags, .player = owner };
    color32_t color = { 0 };
    if (!R_HealthBarColor(&unit, RHB_VIEWER, &color)) return 0;
    T_EQ(color.a, 255);
    return color.r << 16 | color.g << 8 | color.b;
}

TEST(renderer_health_bars, the_cvar_picks_life_side_or_the_safe_colours) {
    cstring_t (*saved)(cstring_t, cstring_t) = ri.CvarString;
    ri.CvarString = rhb_cvar_string;
    /* Unset, 0 and what a later build may know: the life's own colours. */
    static cstring_t const life[] = { "", "0", "7", "-1" };
    FOR_LOOP(i, sizeof(life) / sizeof(*life)) {
        snprintf(rhb_cvar, sizeof(rhb_cvar), "%s", life[i]);
        T_EQ(rhb_bar(0, RHB_VIEWER), 0);
        T_EQ(rhb_bar(EF_HOSTILE, RHB_OTHER), 0);
    }
    static struct { cstring_t cvar; uint32_t rgb[WC3_BAR_SIDES]; } const sets[] = {
        { "1", { 0x20E020, 0x1CE6B9, 0xFFE600, 0xFF0303 } },
        { "2", { 0x3D9BFF, 0xFFFFFF, 0x909090, 0xFF8000 } },
    };
    FOR_LOOP(i, sizeof(sets) / sizeof(*sets)) {
        snprintf(rhb_cvar, sizeof(rhb_cvar), "%s", sets[i].cvar);
        T_EQ(rhb_bar(EF_ALLIED, RHB_VIEWER), sets[i].rgb[WC3_BAR_OWN]);
        T_EQ(rhb_bar(EF_ALLIED, RHB_OTHER), sets[i].rgb[WC3_BAR_ALLY]); /* an ally with shared units */
        T_EQ(rhb_bar(EF_ALLIED | EF_NEUTRAL, RHB_OTHER), sets[i].rgb[WC3_BAR_ALLY]); /* and one without */
        T_EQ(rhb_bar(EF_HOSTILE, RHB_OTHER), sets[i].rgb[WC3_BAR_ENEMY]);
        T_EQ(rhb_bar(EF_HOSTILE, PLAYER_NEUTRAL_AGGRESSIVE), sets[i].rgb[WC3_BAR_NEUTRAL]);
        T_EQ(rhb_bar(EF_ALLIED | EF_NEUTRAL, PLAYER_NEUTRAL_PASSIVE), sets[i].rgb[WC3_BAR_NEUTRAL]);
        T_EQ(rhb_bar(EF_NEUTRAL, RHB_VIEWER), sets[i].rgb[WC3_BAR_NEUTRAL]); /* a tree wears a player's number */
    }
    ri.CvarString = saved;
}

/* Sight as three linear channels: as it is, and without the red, the green or the blue cones (Machado, Oliveira and
 * Fernandes 2009, severity 1). */
static float const rhb_sight[][3][3] = {
    { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } },
    { { 0.152286f, 1.052583f, -0.204868f }, { 0.114503f, 0.786281f, 0.099216f }, { -0.003882f, -0.048116f, 1.051998f } },
    { { 0.367322f, 0.860646f, -0.227968f }, { 0.280085f, 0.672501f, 0.047413f }, { -0.011820f, 0.042940f, 0.968881f } },
    { { 1.255528f, -0.076749f, -0.178779f }, { -0.078411f, 0.930809f, 0.147602f }, { 0.004733f, 0.691367f, 0.303900f } },
};

static float rhb_linear(uint32_t byte) {
    float const c = byte / 255.0f;
    return c <= 0.04045f ? c / 12.92f : powf((c + 0.055f) / 1.055f, 2.4f);
}

static float rhb_luminance(color32_t c, uint32_t divisor) {
    return 0.2126f * rhb_linear(c.r / divisor) + 0.7152f * rhb_linear(c.g / divisor) + 0.0722f * rhb_linear(c.b / divisor);
}

static float rhb_lab_curve(float t) { return t > 0.008856f ? cbrtf(t) : 7.787f * t + 16.0f / 116; }

/* The CIE L*a*b* of a colour as the given sight sees it. */
static vec3_t rhb_lab(color32_t color, float const sight[3][3]) {
    float const lin[3] = { rhb_linear(color.r), rhb_linear(color.g), rhb_linear(color.b) };
    float c[3];
    FOR_LOOP(i, 3) c[i] = MAX(0, MIN(1, sight[i][0] * lin[0] + sight[i][1] * lin[1] + sight[i][2] * lin[2]));
    float const x = rhb_lab_curve((0.4124f * c[0] + 0.3576f * c[1] + 0.1805f * c[2]) / 0.95047f);
    float const y = rhb_lab_curve(0.2126f * c[0] + 0.7152f * c[1] + 0.0722f * c[2]);
    float const z = rhb_lab_curve((0.0193f * c[0] + 0.1192f * c[1] + 0.9505f * c[2]) / 1.08883f);
    return MAKE(vec3_t, 116 * y - 16, 500 * (x - y), 200 * (y - z));
}

/* How far the two sides that look most alike are from each other. */
static float rhb_nearest(wc3HealthBars_t colors, float const sight[3][3]) {
    float nearest = 1000;
    FOR_LOOP(a, WC3_BAR_SIDES) FOR_LOOP(b, a) {
        vec3_t const one = rhb_lab(WC3_HealthBarColor(colors, a), sight);
        vec3_t const other = rhb_lab(WC3_HealthBarColor(colors, b), sight);
        nearest = MIN(nearest, Vector3_distance(&one, &other));
    }
    return nearest;
}

/* A bar by side says the life by its length alone, so the part that is left must stand out from the part that is lost. */
TEST(renderer_health_bars, the_life_left_stands_out_from_the_life_lost) {
    FOR_LOOP(i, WC3_BAR_SIDES * 2) {
        color32_t const color = WC3_HealthBarColor(WC3_HEALTH_BARS_SIDE + i % 2, i / 2);
        T_ASSERT((rhb_luminance(color, 1) + 0.05f) / (rhb_luminance(color, RHB_TRACK) + 0.05f) >= RHB_CONTRAST);
    }
}

TEST(renderer_health_bars, the_safe_colours_stay_apart_for_every_sight) {
    FOR_LOOP(i, sizeof(rhb_sight) / sizeof(*rhb_sight)) T_ASSERT(rhb_nearest(WC3_HEALTH_BARS_SAFE, rhb_sight[i]) >= RHB_APART);
    T_ASSERT(rhb_nearest(WC3_HEALTH_BARS_SIDE, rhb_sight[0]) >= RHB_APART);
    /* Why there is a second set: green and red meet for a player without the green cones. */
    T_ASSERT(rhb_nearest(WC3_HEALTH_BARS_SIDE, rhb_sight[2]) < RHB_APART);
}

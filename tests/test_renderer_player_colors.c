/* The Reforged Player Colors setting (r_player_colors, Options, Interface; #490): the game's renderer gives a team colour
 * index the RGB of the palette the player picked, read at every call so a change applies on the next frame. Classic is
 * 1.29.2's (its TeamColor00-27.blp) and the default. Runs in test-renderer-model, which compiles r_game.c
 * (test_renderer_game.c). */
#include "test.h"
#include "renderer/r_local.h"
#include "renderer/r_game.h"

static char player_colors_cvar[8];
static cstring_t player_colors_cvar_string(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "r_player_colors") && player_colors_cvar[0] ? player_colors_cvar : fallback;
}

static bool player_colors_is(uint32_t team, uint8_t r, uint8_t g, uint8_t b) {
    color32_t const c = R_TeamColor(team);
    return c.r == r && c.g == g && c.b == b && c.a == 255;
}

TEST(renderer_player_colors, the_cvar_switches_the_palette_at_once) {
    cstring_t (*saved)(cstring_t, cstring_t) = ri.CvarString;
    ri.CvarString = player_colors_cvar_string;

    snprintf(player_colors_cvar, sizeof(player_colors_cvar), "0");
    T_ASSERT(player_colors_is(0, 255, 3, 3));     /* red, as retail drew a leaderboard row of Player 1 */
    T_ASSERT(player_colors_is(1, 0, 66, 255));
    T_ASSERT(player_colors_is(4, 255, 252, 0));   /* yellow: the old classic table had FFFC01 */
    T_ASSERT(player_colors_is(5, 254, 138, 14));  /* orange: the old classic table had FEBA0E */
    T_ASSERT(player_colors_is(12, 155, 0, 0));    /* maroon: the old classic table wrapped 12 to red */
    T_ASSERT(player_colors_is(23, 164, 111, 51)); /* peanut */
    T_ASSERT(player_colors_is(24, 0, 0, 0));      /* the neutral players' black */
    T_ASSERT(player_colors_is(40, 255, 3, 3));    /* past the table, the first, as TEAM_INDEX */

    snprintf(player_colors_cvar, sizeof(player_colors_cvar), "1");
    T_ASSERT(player_colors_is(0, 248, 4, 2));
    T_ASSERT(player_colors_is(4, 248, 249, 0));
    T_ASSERT(player_colors_is(12, 152, 0, 0));

    /* Unset or unknown: Classic, the default, so the first start draws 1.29.2's colours. */
    player_colors_cvar[0] = '\0';
    T_ASSERT(player_colors_is(0, 255, 3, 3));
    snprintf(player_colors_cvar, sizeof(player_colors_cvar), "7");
    T_ASSERT(player_colors_is(1, 0, 66, 255));
    ri.CvarString = saved;
}

#ifdef BZ_TESTS
/* The minimap's colours for the neutral players and the ally filter a game starts in (#824). Measured 2026-12-13 in
 * 1.29.2 (probes mm4 to mm6: Farms and Footmen of Players 2, 13, 14, 21, 9, Neutral Hostile and Neutral Passive,
 * paused, fog off; the filter set by SetAllyColorFilterState, read from PNG shots at 800x600):
 * - a game starts with GetAllyColorFilterState() 1, ally colours on the minimap; its button is the Inactive art;
 * - in states 1 and 2 enemies are (255,0,0) and both neutral players (0,0,50), units and buildings alike;
 * - in state 0 every player is its colour, Neutral Passive black (GetPlayerColor is 27) and Neutral Hostile (0,0,50).
 * We started in state 0, drew Neutral Passive light grey (colour 8) there and the neutrals black in states 1 and 2.
 * See docs/games/warcraft-3/minimap-markers.md#ordinary-contact-colours. */
#include "test.h"
#include "../g_local.h"
#include "games/warcraft-3/common/minimap_render.h"

static wc3MinimapColorKind_t mnc_kind(uint32_t owner, uint32_t filter, bool hostile) {
    return wc3_minimap_ordinary_color_kind(&(wc3MinimapColorParams_t){ .owner = owner, .viewer = 0,
        .filter = filter, .hostile = hostile });
}

TEST(wc3_minimap_neutral_color, a_map_starts_with_ally_colors_and_neutral_passive_in_its_colour) {
    static mapInfo_t info;
    memset(&info, 0, sizeof(info));
    FOR_LOOP(i, MAX_PLAYERS) info.players[i].color = i; /* SV_ApplyLobbySettings' colours */
    G_InitMapPlayer(g_edicts + 0, &info, 0);
    G_InitMapPlayer(g_edicts + PLAYER_NEUTRAL_PASSIVE, &info, PLAYER_NEUTRAL_PASSIVE);
    T_EQ(game.clients[0].ps.stats[WC3_PLAYERSTAT_MINIMAP_ALLY_COLOR], WC3_MINIMAP_ALLY_COLOR_MINIMAP);
    T_EQ(game.clients[PLAYER_NEUTRAL_PASSIVE].ps.color, (uint32_t)PLAYER_NEUTRAL_PASSIVE);
}

TEST(wc3_minimap_neutral_color, neutral_players_are_dark_blue_except_passive_in_player_colors) {
    T_EQ(mnc_kind(PLAYER_NEUTRAL_AGGRESSIVE, WC3_MINIMAP_ALLY_COLOR_PLAYERS, true), WC3_MINIMAP_COLOR_NEUTRAL);
    T_EQ(mnc_kind(PLAYER_NEUTRAL_PASSIVE, WC3_MINIMAP_ALLY_COLOR_PLAYERS, false), WC3_MINIMAP_COLOR_TEAM);
    T_EQ(mnc_kind(3, WC3_MINIMAP_ALLY_COLOR_PLAYERS, true), WC3_MINIMAP_COLOR_TEAM);
    FOR_LOOP(i, 2) {
        uint32_t const filter = i ? WC3_MINIMAP_ALLY_COLOR_WORLD : WC3_MINIMAP_ALLY_COLOR_MINIMAP;
        T_EQ(mnc_kind(PLAYER_NEUTRAL_AGGRESSIVE, filter, true), WC3_MINIMAP_COLOR_NEUTRAL);
        T_EQ(mnc_kind(PLAYER_NEUTRAL_PASSIVE, filter, false), WC3_MINIMAP_COLOR_NEUTRAL);
        T_EQ(mnc_kind(3, filter, true), WC3_MINIMAP_COLOR_ENEMY_RED);
    }
    /* The dark blue is MiscData's FogColorCreepNormal: renderer_game.minimap_colours_come_from_fog_of_war_data. */
}

#endif

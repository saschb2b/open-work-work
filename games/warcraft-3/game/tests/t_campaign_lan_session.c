#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

void setup_test_world(void);
void G_TestResetScoreTransition(void);

static cstring_t clan_cvar(cstring_t name, cstring_t fallback) {
    if (!strcmp(name, WC3_CAMPAIGN_LAUNCH_CVAR)) return "0"; /* a lobby's map command, not the campaign screen's */
    if (!strcmp(name, WC3_CAMPAIGN_DIFFICULTY_CVAR)) return "2";
    return fallback;
}

/* The map a LAN lobby loads, with the lobby's options, as SV_ApplyLobbySettings hands it to SpawnEntities. */
static void clan_spawn(mapInfo_t *map, cstring_t path, uint32_t options) {
    map->lobbyOptions = options;
    level.mapinfo = map;
    strlcpy(level.map_path, path, sizeof(level.map_path));
    level.setup.campaign_session = false;
    G_InitMapDifficulty(path);
    G_GameOptionsInitMap(map);
}

/* A campaign mission hosted from the campaign screen on LAN (#1320) plays as the campaign: the lobby's
 * WC3_MAP_CAMPAIGN_SESSION makes it a campaign session (the Difficulty row, progress on a win, the next mission),
 * at the host's campaign difficulty. The same map from LAN Create is a plain multiplayer game, and the bit makes
 * nothing of a map that is not a campaign mission. */
TEST(wc3_campaign_lan_session, lobby_bit_makes_a_campaign_session) {
    __typeof__(gi) imports = gi;
    __typeof__(level.setup) setup = level.setup;
    mapInfo_t const *old_info = level.mapinfo;
    mapInfo_t map = { 0 };
    PATHSTR old_map;

    setup_test_world();
    G_TestResetScoreTransition();
    gi.CvarString = clan_cvar;
    strlcpy(old_map, level.map_path, sizeof(old_map));
    clan_spawn(&map, "Maps\\Campaign\\Human02.w3m", WC3_MAP_CAMPAIGN_SESSION | WC3_MAP_FOG_DEFAULT);
    T_ASSERT(level.setup.campaign_session);
    T_EQ(level.setup.difficulty, WC3_CAMPAIGN_DIFFICULTY_HARD);
    T_ASSERT(!level.setup.direct_random);
    clan_spawn(&map, "Maps\\Campaign\\Human02.w3m", WC3_MAP_FOG_DEFAULT);
    T_ASSERT(!level.setup.campaign_session);
    clan_spawn(&map, "Maps\\(4)LostTemple.w3m", WC3_MAP_CAMPAIGN_SESSION | WC3_MAP_FOG_DEFAULT);
    T_ASSERT(!level.setup.campaign_session);
    level.mapinfo = old_info;
    strlcpy(level.map_path, old_map, sizeof(level.map_path));
    gi = imports;
    level.setup = setup;
}
#endif

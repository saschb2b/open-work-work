/* Included by common/online_eos.c in EOS builds (BZ_EOS), next to online_acceptance.h.
 *
 * online_fixture: the Internet game list filled with canned rooms, without signing in to an Epic deployment, so
 * the browser (games/warcraft-3/menu/screens/online_browser.c) can be looked at, driven and pictured. Registered
 * only with OWW_UI_TEST=1, like the click and type commands (docs/architecture/epic-online-services.md):
 *
 *   OWW_UI_TEST=1 openwarcraft3 -data <wc3> +menu_online +online_fixture +screenshot 360
 *
 * Each room's map state comes from Online_MapState, the search's own path: a room on a retail map in the player's
 * install is "same" when its CRC is the file's, "different" when the fixture flips it, and missing elsewhere. The
 * list has no lobby handles, so Join does not work from it. */

/* A canned room: the game's name (its map's title), map path, host, players of slots, speed, minutes since it was
 * created and whether its CRC is the player's file's (else another version). */
typedef struct {
    cstring_t name, map, host;
    uint32_t players, slots, speed, minutes;
    bool same;
} onlineFixtureRoom_t;

static onlineFixtureRoom_t const online_fixture_rooms[] = {
    { "Twisted Meadows", "Maps\\FrozenThrone\\(4)TwistedMeadows.w3x", "Grubby", 3, 4, 2, 2, true },
    { "Echo Isles", "Maps\\FrozenThrone\\(2)EchoIsles.w3x", "Moon", 1, 2, 2, 0, true },
    { "DotA Allstars 6.83d", "Maps\\Download\\DotA v6.83d.w3x", "IceFrog", 7, 10, 2, 12, true },
    { "Turtle Rock", "Maps\\FrozenThrone\\(4)TurtleRock.w3x", "Sky", 4, 4, 2, 5, true },
    { "Footmen Frenzy 5.4", "Maps\\Download\\FootmenFrenzy5.4.w3x", "Ashley", 2, 8, 2, 64, true },
    { "Gnoll Wood", "Maps\\FrozenThrone\\(6)GnollWood.w3x", "Lucifer", 2, 6, 1, 25, false },
    { "Sanctuary", "Maps\\FrozenThrone\\(8)Sanctuary.w3x", "ToD", 5, 8, 2, 180, true },
    { "Lost Temple", "Maps\\FrozenThrone\\(4)LostTemple.w3x", "Remo", 1, 4, 2, 1, true },
};

void Online_Fixture_f(void) {
    uint32_t const now = (uint32_t)time(NULL);
    Online_ClearGames();
    online.enabled = online.ready = true;
    FOR_LOOP(i, sizeof(online_fixture_rooms) / sizeof(online_fixture_rooms[0])) {
        onlineFixtureRoom_t const *room = &online_fixture_rooms[i];
        onlineGame_t *game = &online.games[online.num_games++].game;
        uint32_t crc = 0;
        *game = (onlineGame_t){ .players = room->players, .slots = room->slots, .maxPlayers = room->slots,
            .speed = room->speed, .created = now - room->minutes * 60 - 20 };
        snprintf(game->address, sizeof(game->address), "eos:fixture%u", i);
        snprintf(game->hostname, sizeof(game->hostname), "%s", room->name);
        snprintf(game->mapname, sizeof(game->mapname), "%s", room->map);
        snprintf(game->host, sizeof(game->host), "%s", room->host);
        Online_MapCrc(room->map, &crc); /* a room whose map is not installed keeps 0: it lists as missing */
        game->crc = room->same ? crc : crc ^ 1;
        game->map = Online_MapState(game->mapname, game->crc);
    }
    online.searched = true;
    snprintf(online.status, sizeof(online.status), "%u Internet games found.", online.num_games);
}

#ifdef BZ_TESTS
/* The map-state cache: a second search of the same map does not read the file again (the remembered CRC is used,
 * even when it is stale), and a rescan (Refresh) reads it again. */
TEST(online_service, listed_maps_are_read_once_until_a_rescan) {
    void *saved = malloc(sizeof(online));
    cstring_t const path = "Maps\\online_fixture_missing.w3x";
    T_NOT_NULL(saved); if (!saved) return;
    memcpy(saved, &online, sizeof(online)); memset(&online, 0, sizeof(online));
    online.enabled = true;
    T_EQ(Online_MapState(path, 7), ONLINE_MAP_MISSING); /* miss: no such file */
    T_EQ(online.num_crcs, 1u);
    online.crcs[0].present = true, online.crcs[0].crc = 7; /* what a read would have found */
    T_EQ(Online_MapState(path, 7), ONLINE_MAP_SAME); /* hit: the file is not read again */
    T_EQ(Online_MapState(path, 8), ONLINE_MAP_DIFFERENT);
    T_EQ(online.num_crcs, 1u);
    Online_Refresh(false, false);
    T_EQ(Online_MapState(path, 7), ONLINE_MAP_SAME); /* the timer's search keeps what was read */
    Online_Refresh(true, true);
    T_ASSERT(online.search_full && online.search_pending);
    T_EQ(Online_MapState(path, 7), ONLINE_MAP_MISSING); /* a rescan reads the disk again */
    FOR_LOOP(i, ONLINE_MAX_GAMES + 1) { /* a full cache starts over instead of growing */
        char other[64];
        snprintf(other, sizeof(other), "Maps\\online_fixture_%u.w3x", i);
        Online_MapState(other, 0);
    }
    T_ASSERT(online.num_crcs <= ONLINE_MAX_GAMES);
    memcpy(&online, saved, sizeof(online)); free(saved);
}
#endif

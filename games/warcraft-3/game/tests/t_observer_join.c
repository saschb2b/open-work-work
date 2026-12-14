#ifdef BZ_TESTS
/*
 * t_observer_join.c — joining a running game as an observer (issue #557, beyond 1.29.2, where observers sit down
 * only in the lobby). The host's Join In Progress (WC3_MAP_OBSERVERS_JOIN, Full Observers only) lets the game seat a
 * late observer on a map player that plays nothing: no lobby or map slot, no client, no unit. It then watches as a
 * lobby observer does (t_lobby_observers.c): every player's sight over an explored map, nothing to order. The server's
 * side is test_server_observer_join.c; the whole path is `tools/lan_pair.py --guest native --observe-late`.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../g_minimap_markers.h"
#include "common/game_options.h"

void reset_entities(void);
void setup_test_world(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);

#define OJ_LATE 2 // player number; the first map player that plays nothing, beside players 0 and 1
#define OJ_SIGHT 128.0f // world units; each unit's sight, so the units' cells (448 apart) see only themselves

/* Players 0 and 1 play (humans the lobby seated, connected); 2 and 3 are empty map players with no client. */
static void oj_game(uint32_t flags) {
    mapInfo_t *info;
    reset_entities();
    setup_test_world();
    info = (mapInfo_t *)level.mapinfo;
    FOR_LOOP(i, OJ_LATE + 2) {
        gameClient_t *client = &game.clients[i];
        client->ps.number = i, client->connected = i < OJ_LATE, client->ps.stats[PLAYERSTATE_OBSERVER] = 0;
        info->players[i] = (mapPlayer_t){ .used = i < OJ_LATE, .lobbyResolved = true,
                                          .playerType = i < OJ_LATE ? kPlayerTypeHuman : kPlayerTypeNone };
        client->mapplayer = &info->players[i];
    }
    level.setup.map_flags = flags;
    G_FowInit();
    FOR_LOOP(i, OJ_LATE + 1) G_FowConnectPlayer(i);
}

static void oj_end(void) {
    mapInfo_t *info = (mapInfo_t *)level.mapinfo;
    G_FowShutdown();
    FOR_LOOP(i, OJ_LATE + 2) {
        game.clients[i].mapplayer = NULL, game.clients[i].ps.stats[PLAYERSTATE_OBSERVER] = 0;
        info->players[i] = (mapPlayer_t){ 0 };
    }
    level.setup.map_flags = 0;
}

static edict_t *oj_unit(uint32_t player, float x, float y) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, y);
    T_NOT_NULL(ent);
    if (!ent) return NULL;
    ent->s.player = player;
    ent->runtime.sight_radius.day = ent->runtime.sight_radius.night = OJ_SIGHT;
    ent->health.value = ent->health.max_value = 100.0f;
    return ent;
}

static uint8_t oj_cell(uint8_t const *plane, float x, float y) {
    return plane[G_FowWorldToCellY(y) * level.fow.width + G_FowWorldToCellX(x)];
}

/* With Join In Progress a late observer sits on the first empty map player, named as it asked: it sees both players'
 * units over an explored map, as a lobby observer does, and can order neither. */
TEST(wc3_observer_join, a_late_observer_sees_the_game_and_orders_nothing) {
    edict_t *red, *blue;

    oj_game(WC3_GAME_OPTIONS_DEFAULT | WC3_MAP_OBSERVERS | WC3_MAP_OBSERVERS_ON_DEATH | WC3_MAP_OBSERVERS_JOIN);
    red = oj_unit(0, 96.0f, 96.0f), blue = oj_unit(1, 544.0f, 96.0f);
    T_ASSERT(!globals.ObserverSeat(0, NULL, NULL)); /* a player's own number */
    T_ASSERT(globals.ObserverSeat(OJ_LATE, NULL, NULL));
    T_EQ(game.clients[OJ_LATE].ps.stats[PLAYERSTATE_OBSERVER], 0); /* only asked: nobody seated yet */
    T_ASSERT(globals.ObserverSeat(OJ_LATE, "Caster", NULL));
    T_EQ(game.clients[OJ_LATE].ps.stats[PLAYERSTATE_OBSERVER], 1);
    T_ASSERT(G_PlayerIsObserver(OJ_LATE));
    T_STREQ(game.clients[OJ_LATE].ps.name, "Caster");
    T_ASSERT(oj_cell(level.fow.players[OJ_LATE].explored, 544.0f, 544.0f)); /* explored, no black mask */
    G_FowUpdate();
    T_ASSERT(oj_cell(level.fow.players[OJ_LATE].visible, 96.0f, 96.0f));
    T_ASSERT(oj_cell(level.fow.players[OJ_LATE].visible, 544.0f, 96.0f));
    T_ASSERT(G_SnapshotCanSeeEntity(OJ_LATE, red) && G_SnapshotCanSeeEntity(OJ_LATE, blue));
    T_ASSERT(!G_UnitCanControl(&game.clients[OJ_LATE], red) && !G_UnitCanControl(&game.clients[OJ_LATE], blue));
    oj_end();
}

/* Without Join In Progress no number takes a late observer, and asking changes nothing. */
TEST(wc3_observer_join, without_join_in_progress_no_one_is_seated) {
    oj_game(WC3_GAME_OPTIONS_DEFAULT | WC3_MAP_OBSERVERS | WC3_MAP_OBSERVERS_ON_DEATH);
    T_ASSERT(!globals.ObserverSeat(OJ_LATE, NULL, NULL));
    T_ASSERT(!globals.ObserverSeat(OJ_LATE, "Caster", NULL));
    T_EQ(game.clients[OJ_LATE].ps.stats[PLAYERSTATE_OBSERVER], 0);
    oj_end();
}

/* An empty map player whose units the map's script made (a custom map's helper player), a connected one and a
 * neutral never take a late observer, who would otherwise order those units or play on someone's slot. */
TEST(wc3_observer_join, a_number_with_units_a_client_or_a_neutral_is_refused) {
    oj_game(WC3_GAME_OPTIONS_DEFAULT | WC3_MAP_OBSERVERS | WC3_MAP_OBSERVERS_ON_DEATH | WC3_MAP_OBSERVERS_JOIN);
    oj_unit(OJ_LATE + 1, 96.0f, 544.0f);
    T_ASSERT(!globals.ObserverSeat(OJ_LATE + 1, NULL, NULL));
    game.clients[OJ_LATE].connected = true;
    T_ASSERT(!globals.ObserverSeat(OJ_LATE, NULL, NULL));
    game.clients[OJ_LATE].connected = false;
    T_ASSERT(!globals.ObserverSeat(PLAYER_NEUTRAL_AGGRESSIVE, NULL, NULL));
    T_ASSERT(!globals.ObserverSeat(MAX_PLAYERS, NULL, NULL));
    oj_end();
}
#endif

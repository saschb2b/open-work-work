#ifdef BZ_TESTS
/*
 * t_observer_delay.c — the host's Observer Delay (issue #1261, beyond 1.29.2): the game hands the server how far
 * behind the game a late observer watches when it seats one (ge->ObserverSeat's delay), read from the lobby's options
 * word (WC3_MAP_OBSERVERS_DELAY). The server's side, the delayed snapshots, is test_server_observer_delay.c.
 */
#include "test.h"
#include "../g_local.h"
#include "common/game_options.h"

void reset_entities(void);
void setup_test_world(void);

#define OD_LATE 2 // player number; an empty map player beside the two who play

static void od_game(uint32_t flags) {
    mapInfo_t *info;
    reset_entities();
    setup_test_world();
    info = (mapInfo_t *)level.mapinfo;
    FOR_LOOP(i, OD_LATE + 1) {
        game.clients[i].ps.number = i, game.clients[i].connected = i < OD_LATE;
        game.clients[i].ps.stats[PLAYERSTATE_OBSERVER] = 0;
        info->players[i] = (mapPlayer_t){ .used = i < OD_LATE, .lobbyResolved = true,
                                          .playerType = i < OD_LATE ? kPlayerTypeHuman : kPlayerTypeNone };
        game.clients[i].mapplayer = &info->players[i];
    }
    level.setup.map_flags = flags;
    G_FowInit();
}

static void od_end(void) {
    mapInfo_t *info = (mapInfo_t *)level.mapinfo;
    G_FowShutdown();
    FOR_LOOP(i, OD_LATE + 1) {
        game.clients[i].mapplayer = NULL, game.clients[i].ps.stats[PLAYERSTATE_OBSERVER] = 0;
        info->players[i] = (mapPlayer_t){ 0 };
    }
    level.setup.map_flags = 0;
}

/* Each Observer Delay row gives its seconds, asked for the list or seated; None is a live view. */
TEST(wc3_observer_delay, the_seat_carries_the_hosts_delay) {
    uint32_t const join = WC3_GAME_OPTIONS_DEFAULT | WC3_MAP_OBSERVERS | WC3_MAP_OBSERVERS_ON_DEATH |
                          WC3_MAP_OBSERVERS_JOIN;
    uint32_t const expect[] = { 0, 60, 120, 300 };
    uint32_t delay;
    FOR_LOOP(row, 4) {
        od_game(join | row << WC3_MAP_OBSERVERS_DELAY_SHIFT);
        delay = 7;
        T_ASSERT(globals.ObserverSeat(OD_LATE, NULL, &delay));
        T_EQ(delay, expect[row]);
        delay = 7;
        T_ASSERT(globals.ObserverSeat(OD_LATE, "Caster", &delay));
        T_EQ(delay, expect[row]);
        od_end();
    }
    od_game(WC3_GAME_OPTIONS_DEFAULT | WC3_MAP_OBSERVERS | WC3_MAP_OBSERVERS_ON_DEATH | 1u << WC3_MAP_OBSERVERS_DELAY_SHIFT);
    delay = 7;
    T_ASSERT(!globals.ObserverSeat(OD_LATE, NULL, &delay)); /* no Join In Progress: nobody to delay */
    T_EQ(delay, 7u);
    od_end();
}
#endif

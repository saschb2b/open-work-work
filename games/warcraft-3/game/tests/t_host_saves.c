#ifdef BZ_TESTS
/*
 * t_host_saves.c — Host Keeps Saves, the host's opt-in LAN option (#2209, beyond 1.29.2). 1.29.2 writes the host's
 * multiplayer save on every machine and a guest's on the guest's, and a save is the whole world, fog or not. With the
 * option the host alone may save and the save stays on the host's machine; without it everything stays as 1.29.2's
 * (t_mp_save.c). docs/architecture/fog-leaks.md has the leak, multiplayer-save-load.md the option.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "common/game_options.h"

#define HSV_PLAYERS 3 // players; host 0 and guest 1 play, player 2 watches as a referee

static mapInfo_t hsv_info;
static mapInfo_t const *hsv_old_info;
static uint32_t hsv_sent, hsv_sends;

static uint32_t hsv_send(gameStorageKind_t kind, cstring_t name, uint32_t clients) {
    (void)kind, (void)name;
    hsv_sends++, hsv_sent = clients;
    return clients & ~1u ? 1 : 0; /* client 0 is the host's own: the engine skips it */
}
static bool hsv_edit(gameStorageKind_t kind, gameStorageEdit_t edit, cstring_t name, cstring_t destination) {
    (void)kind, (void)edit, (void)name, (void)destination;
    return true;
}
static bool hsv_local(edict_t *ent) { return ent && ent->client == game.clients; }

/* Two humans and a referee in a LAN game whose lobby set `map_flags`. */
static void hsv_seat(uint32_t map_flags) {
    setup_test_world();
    hsv_old_info = level.mapinfo;
    memset(&hsv_info, 0, sizeof(hsv_info));
    memset(&level.mp_save, 0, sizeof(level.mp_save));
    FOR_LOOP(i, HSV_PLAYERS) {
        gameClient_t *client = game.clients + i;
        hsv_info.players[i].used = i != 2;
        hsv_info.players[i].playerType = i == 2 ? kPlayerTypeNone : kPlayerTypeHuman;
        hsv_info.players[i].lobbyObserver = i == 2;
        client->mapplayer = hsv_info.players + i;
        client->ps.number = i, client->connected = true, client->ps.stats[PLAYERSTATE_OBSERVER] = i == 2;
    }
    level.mapinfo = &hsv_info;
    level.setup.map_flags = map_flags | WC3_MAP_REFEREES;
    hsv_sent = hsv_sends = 0;
}

static void hsv_end(void) {
    level.mapinfo = hsv_old_info;
    level.setup.map_flags = 0;
    memset(&level.mp_save, 0, sizeof(level.mp_save));
}

/* The host's save, as the engine reports it written. */
static void hsv_written(uint32_t player, cstring_t name) {
    __typeof__(gi.SendStorage) send = gi.SendStorage;
    __typeof__(gi.EditStorage) edit = gi.EditStorage;
    __typeof__(gi.ClientIsLocal) local = gi.ClientIsLocal;
    gi.SendStorage = hsv_send, gi.EditStorage = hsv_edit, gi.ClientIsLocal = hsv_local;
    snprintf(level.mp_save.asked[player], sizeof(level.mp_save.asked[0]), "%s", name);
    T_ASSERT(G_Checkpoint(GAME_CHECKPOINT_SAVE_COMMITTED, name));
    gi.SendStorage = send, gi.EditStorage = edit, gi.ClientIsLocal = local;
}

/* With the option the host may save; a guest and a referee may not, so the Save Game button is disabled for them. */
TEST(wc3_host_saves, only_the_host_may_save) {
    __typeof__(gi.ClientIsLocal) local = gi.ClientIsLocal;
    hsv_seat(WC3_MAP_HOST_SAVES);
    gi.ClientIsLocal = hsv_local;
    T_ASSERT(G_MultiplayerSaveAllowed(game.clients + 0));
    T_ASSERT(!G_MultiplayerSaveAllowed(game.clients + 1));
    T_ASSERT(!G_MultiplayerSaveAllowed(game.clients + 2));
    gi.ClientIsLocal = local;
    hsv_end();
}

/* Without it every player and the referee may save, as in 1.29.2. */
TEST(wc3_host_saves, without_the_option_everyone_saves_as_retail) {
    __typeof__(gi.ClientIsLocal) local = gi.ClientIsLocal;
    hsv_seat(0);
    gi.ClientIsLocal = hsv_local;
    FOR_LOOP(i, HSV_PLAYERS) T_ASSERT(G_MultiplayerSaveAllowed(game.clients + i));
    gi.ClientIsLocal = local;
    hsv_end();
}

/* With the option the host's written save goes to no other machine; without it, to every one (1.29.2's copies). */
TEST(wc3_host_saves, the_hosts_save_stays_on_the_host) {
    hsv_seat(WC3_MAP_HOST_SAVES);
    hsv_written(0, "hsv-host");
    T_EQ(hsv_sent & ~1u, 0u);
    hsv_end();
    hsv_seat(0);
    hsv_written(0, "hsv-retail");
    T_EQ(hsv_sent, 0x7u);
    hsv_end();
}
#endif

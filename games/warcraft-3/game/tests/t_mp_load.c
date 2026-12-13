#ifdef BZ_TESTS
/*
 * t_mp_load.c — what a multiplayer save keeps for the lobby that loads it (issue #554 part 3,
 * docs/games/warcraft-3/multiplayer-save-load.md): 1.29.2's load lobby showed the saved players' rows as they were,
 * every popup locked. The save's header holds each player as a fixed lobby row and the lobby's options, read
 * without loading the game (GetSaveLobby).
 */
#include "test.h"
#include "../g_local.h"
#include "common/game_options.h"

void setup_test_world(void);

#define ML_PLAYERS 4 // players; host 0 and guest 1 play, computer 2, player 3 watches

static mapInfo_t ml_info;
static char const *const ml_names[ML_PLAYERS] = { "Host", "Guest", "Computer", "Watcher" };

TEST(wc3_mp_load, a_save_keeps_its_players_as_fixed_lobby_rows) {
    cstring_t const filename = Test_TempPath("mp-load-rows.sav");
    mapInfo_t const *old_info = level.mapinfo;
    saveLobby_t lobby;
    setup_test_world();
    memset(&ml_info, 0, sizeof(ml_info));
    FOR_LOOP(i, ML_PLAYERS) {
        gameClient_t *client = game.clients + i;
        mapPlayer_t *slot = ml_info.players + i;
        slot->used = i != 3;
        slot->playerType = i == 3 ? kPlayerTypeNone : i == 2 ? kPlayerTypeComputer : kPlayerTypeHuman;
        slot->lobbyObserver = i == 3;
        client->mapplayer = slot;
        slot->playerRace = i == 1 ? kPlayerRaceNone : (playerRace_t)(kPlayerRaceHuman + i % 4); /* the guest's Random */
        client->ps.number = i, client->ps.race = kPlayerRaceOrc, client->ps.team = i % 2; /* what was drawn */
        client->ps.color = 6 + i, client->jass.handicap = i == 1 ? 0.7f : 1.0f;
        client->jass.ai_difficulty = i == 2 ? WC3_AI_DIFFICULTY_INSANE : WC3_AI_DIFFICULTY_NORMAL;
        strlcpy(client->jass.name, ml_names[i], sizeof(client->jass.name));
    }
    ml_info.lobbyOptions = WC3_MAP_REFEREES | WC3_MAP_RANDOM_RACES;
    level.mapinfo = &ml_info;
    T_ASSERT(WriteGame(filename));
    T_ASSERT(G_GetSaveLobby(filename, &lobby));
    T_STREQ(lobby.map, level.map_path);
    T_EQ(lobby.options, (uint32_t)(WC3_MAP_REFEREES | WC3_MAP_RANDOM_RACES));
    T_EQ(lobby.count, (uint32_t)ML_PLAYERS);
    FOR_LOOP(i, MIN(lobby.count, (uint32_t)ML_PLAYERS)) {
        lobbySlot_t const *row = lobby.slots + i;
        T_ASSERT(row->visible && !row->occupied && !row->picks);
        T_EQ(row->client, (uint32_t)MAX_CLIENTS);
        T_EQ(row->map_player, i);
        T_EQ(row->type, i == 2 ? LOBBY_SLOT_COMPUTER : LOBBY_SLOT_HUMAN);
        T_EQ(row->race, i == 1 ? kPlayerRaceNone : (playerRace_t)(kPlayerRaceHuman + i % 4));
        T_EQ(row->team, i == 3 ? (uint32_t)LOBBY_TEAM_OBSERVER : i % 2);
        T_EQ(row->color, 6 + i);
        T_EQ(row->handicap, i == 1 ? 70u : 100u);
        T_EQ(row->difficulty, (uint32_t)(i == 2 ? WC3_AI_DIFFICULTY_INSANE : WC3_AI_DIFFICULTY_NORMAL));
        T_STREQ(row->name, ml_names[i]);
    }
    /* a player the map does not use and nobody watches with is no row */
    ml_info.players[1].used = false;
    T_ASSERT(WriteGame(filename));
    T_ASSERT(G_GetSaveLobby(filename, &lobby));
    T_EQ(lobby.count, (uint32_t)ML_PLAYERS - 1);
    T_EQ(lobby.slots[1].map_player, 2u);
    remove(filename);
    level.mapinfo = old_info;
    FOR_LOOP(i, ML_PLAYERS) game.clients[i].mapplayer = NULL, game.clients[i].jass.name[0] = '\0';
}

/* A saved player whose row nobody took in the load lobby leaves at the first frame (server/sv_lobby_load.c): the
 * save restored it connected, and it is not any more, so nothing waits on it (a dialog it held, quest pause). */
TEST(wc3_mp_load, a_saved_player_nobody_took_leaves_disconnected) {
    gameClient_t *client;
    setup_test_world();
    client = G_GetPlayerClientByNumber(1);
    T_NOT_NULL(client);
    if (!client) return;
    client->connected = true, client->jass.left = false, client->quest_dialog_open = true;
    globals.PlayerConnection(1, PLAYER_CONNECTION_GONE, 0);
    T_ASSERT(client->jass.left);
    T_ASSERT(!client->connected && !client->quest_dialog_open);
    client->jass.left = false;
}
#endif

#ifdef BZ_TESTS
/*
 * t_message_log_chat.c — the single-player Message Log (F12) lists the game's text, never a chat line (#786).
 * Measured 2026-12-13 in 1.29.2 in a -loadfile probe game and in Single Player, Custom Game, (2)BootyBay.w3m: after
 * chat lines and one DisplayTextToPlayer line the Log showed the DisplayTextToPlayer text only
 * (docs/games/warcraft-3/chat.md#ally-color-mode-and-the-names-colour). A multiplayer game's Messaging dialog keeps
 * its Chat History of chat lines (#571).
 */
#include "test.h"
#include "../g_local.h"
#include "../hud/chat_lines.h"

void setup_test_world(void);
cstring_t UI_MessageLogText(gameClient_t const *client);

static mapInfo_t const *mlc_saved_mapinfo;
static mapInfo_t mlc_info;
static char mlc_names[2][16] = { "Host", "Guest" };

/* `humans` players seated: one is a single-player game (no map info), two a LAN game. */
static void MLC_Seat(uint32_t humans) {
    setup_test_world();
    mlc_saved_mapinfo = level.mapinfo;
    memset(&mlc_info, 0, sizeof(mlc_info));
    FOR_LOOP(i, 2) {
        gameClient_t *client = game.clients + i;
        mlc_info.players[i].used = i < humans, mlc_info.players[i].playerType = kPlayerTypeHuman;
        memset(&client->message, 0, sizeof(client->message));
        memset(&client->message_log, 0, sizeof(client->message_log));
        client->mapplayer = i < humans ? mlc_info.players + i : NULL;
        client->ps.number = i, client->ps.name = mlc_names[i], client->connected = i < humans;
        client->chat.to = CHAT_TO_UNSET;
    }
    level.mapinfo = humans > 1 ? &mlc_info : NULL;
}

static void MLC_End(void) {
    level.mapinfo = mlc_saved_mapinfo;
    FOR_LOOP(i, 2) game.clients[i].mapplayer = NULL, game.clients[i].connected = false;
}

static void MLC_SayAll(cstring_t text) {
    G_ClientCommand(G_GetPlayerEntityByNumber(0), 2, (cstring_t[]){ "say_all", text });
}

TEST(wc3_message_log_chat, single_player_log_keeps_game_text_not_chat) {
    MLC_Seat(1);
    T_ASSERT(G_IsSinglePlayer());
    MLC_SayAll("gg");
    T_ASSERT(strstr(UI_TestChatLine(&game.clients[0], 0), "gg") != NULL);
    UI_ShowText(G_GetPlayerEntityByNumber(0), &MAKE(vec2_t, 0, 0), "Quest updated", 5.0f);
    MLC_SayAll("wp");
    T_STREQ(UI_MessageLogText(&game.clients[0]), "Quest updated");
    MLC_End();
}

TEST(wc3_message_log_chat, multiplayer_chat_history_keeps_chat_lines) {
    MLC_Seat(2);
    T_ASSERT(!G_IsSinglePlayer());
    MLC_SayAll("gg");
    T_ASSERT(strstr(UI_MessageLogText(&game.clients[1]), "gg") != NULL);
    T_ASSERT(strstr(UI_MessageLogText(&game.clients[0]), "gg") != NULL);
    T_EQ(game.clients[0].message_log.count, 1);
    T_EQ(game.clients[1].message_log.count, 1);
    MLC_End();
}

#endif

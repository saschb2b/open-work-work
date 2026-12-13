#ifdef BZ_TESTS
/*
 * t_chat_cheats_game_end.c — allyourbasearebelongtous, somebodysetupusthebomb, itvexesme and strengthandhonor (issue
 * #623), as 1.29.2 measured them (docs/games/warcraft-3/chat-cheats.md): the first two fire EVENT_PLAYER_VICTORY and
 * EVENT_PLAYER_DEFEAT for the player and remove no one; the other two are toggles the natives IsNoVictoryCheat and
 * IsNoDefeatCheat report, which Blizzard.j's AllowVictoryDefeat reads before a victory or a defeat.
 */
#include "test.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

static mapInfo_t const *cge_saved;
static mapInfo_t cge_info;

/* Player 0 the one human of a single-player game, no codes on, and a script whose triggers write into its gold. */
static void cge_seat(cstring_t script) {
    gameClient_t *client = game.clients;
    setup_test_world();
    cge_saved = level.mapinfo;
    memset(&cge_info, 0, sizeof(cge_info));
    cge_info.players[0].used = true;
    cge_info.players[0].playerType = kPlayerTypeHuman;
    client->mapplayer = cge_info.players;
    client->ps.number = 0;
    client->connected = true;
    client->chat.to = CHAT_TO_UNSET;
    client->chat_cheats = 0;
    client->jass.removed = false;
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    level.mapinfo = &cge_info;
    T_ASSERT(G_IsSinglePlayer());
    T_ASSERT(run_test_jass(script));
}

static void cge_end(void) {
    game.clients[0].chat_cheats = 0;
    game.clients[0].mapplayer = NULL;
    level.mapinfo = cge_saved;
}

static void cge_say(cstring_t text) {
    G_ClientCommand(G_GetPlayerEntityByNumber(0), 2, (cstring_t[]){ "say", text });
    G_RunEvents();
    jass_runevents(level.vm);
}

static uint32_t cge_gold(void) { return game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD]; }

/* A victory trigger adds 1 to the gold, a defeat trigger 10; neither code removes the player. */
TEST(wc3_chat_cheats_game_end, the_codes_fire_the_players_victory_and_defeat) {
    cge_seat("function won takes nothing returns nothing\n"
             "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD) + 1)\n"
             "endfunction\n"
             "function lost takes nothing returns nothing\n"
             "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD) + 10)\n"
             "endfunction\n"
             "function main takes nothing returns nothing\n"
             "  local trigger v = CreateTrigger()\n"
             "  local trigger d = CreateTrigger()\n"
             "  call TriggerRegisterPlayerEvent(v, Player(0), EVENT_PLAYER_VICTORY)\n"
             "  call TriggerAddAction(v, function won)\n"
             "  call TriggerRegisterPlayerEvent(d, Player(0), EVENT_PLAYER_DEFEAT)\n"
             "  call TriggerAddAction(d, function lost)\n"
             "endfunction\n");
    cge_say("allyourbasearebelongtous");
    T_EQ(cge_gold(), 1);
    cge_say("SomebodySetUpUsTheBomb");
    T_EQ(cge_gold(), 11);
    cge_say("allyourbasearebelongtous");
    T_EQ(cge_gold(), 12);
    T_ASSERT(!game.clients[0].jass.removed);
    cge_end();
}

/* A chat line "c" writes IsNoVictoryCheat as 1 and IsNoDefeatCheat as 2 into the gold; each code typed again is off. */
TEST(wc3_chat_cheats_game_end, itvexesme_and_strengthandhonor_turn_the_natives_on_and_off) {
    cge_seat("function check takes nothing returns nothing\n"
             "  local integer n = 0\n"
             "  if IsNoVictoryCheat() then\n"
             "    set n = n + 1\n"
             "  endif\n"
             "  if IsNoDefeatCheat() then\n"
             "    set n = n + 2\n"
             "  endif\n"
             "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, n)\n"
             "endfunction\n"
             "function main takes nothing returns nothing\n"
             "  local trigger t = CreateTrigger()\n"
             "  call TriggerRegisterPlayerChatEvent(t, Player(0), \"c\", true)\n"
             "  call TriggerAddAction(t, function check)\n"
             "endfunction\n");
    cge_say("c");
    T_EQ(cge_gold(), 0);
    cge_say("itvexesme");
    cge_say("c");
    T_EQ(cge_gold(), 1);
    cge_say("strengthandhonor");
    cge_say("c");
    T_EQ(cge_gold(), 3);
    cge_say("itvexesme");
    cge_say("c");
    T_EQ(cge_gold(), 2);
    cge_say("strengthandhonor");
    cge_say("c");
    T_EQ(cge_gold(), 0);
    cge_end();
}

#endif

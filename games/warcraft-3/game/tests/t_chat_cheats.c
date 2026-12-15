#ifdef BZ_TESTS
/*
 * t_chat_cheats.c — cheat codes typed into a single-player game's chat (issue #623), as 1.29.2 measured them
 * (docs/games/warcraft-3/chat-cheats.md): a code adds resources or sets the clock, its line reaches no one and the
 * player reads "name: Cheat enabled!" or, when a toggle goes off, "Cheat disabled!". A multiplayer game's line is
 * ordinary chat. Each test chats through the say command, as Enter does.
 */
#include "test.h"
#include "../g_local.h"
#include "../hud/chat_lines.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

#define CC_START 1000 // gold and lumber; each test's start, so an addition shows
#define CC_HOST "|cffff0303Host|r" // player 0's name in its colour, the default palette's red

static mapInfo_t const *cc_saved_mapinfo;
static mapInfo_t cc_info;
static char cc_names[2][8] = { "Host", "Guest" };

/* Player 0 a human with 1000 gold and lumber; player 1 a human too when `humans` is 2: a LAN game. */
static void cc_seat(uint32_t humans) {
    setup_test_world();
    cc_saved_mapinfo = level.mapinfo;
    memset(&cc_info, 0, sizeof(cc_info));
    FOR_LOOP(i, 2) {
        gameClient_t *client = game.clients + i;
        cc_info.players[i].used = i < humans;
        cc_info.players[i].playerType = i < humans ? kPlayerTypeHuman : kPlayerTypeNone;
        memset(&client->message, 0, sizeof(client->message));
        client->mapplayer = cc_info.players + i;
        client->ps.number = i, client->ps.color = i, client->ps.name = cc_names[i];
        client->connected = i < humans;
        client->chat.to = CHAT_TO_UNSET;
        client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = CC_START;
    }
    level.mapinfo = &cc_info;
    level.timeofday.pending_valid = level.timeofday.suspended = false;
}

static void cc_end(void) {
    level.mapinfo = cc_saved_mapinfo;
    level.timeofday.pending_valid = level.timeofday.suspended = false;
    FOR_LOOP(i, 2) game.clients[i].mapplayer = NULL;
}

static void cc_say(cstring_t text) { G_ClientCommand(G_GetPlayerEntityByNumber(0), 2, (cstring_t[]){ "say", text }); }
static uint32_t cc_gold(void) { return game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD]; }
static uint32_t cc_lumber(void) { return game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_LUMBER]; }

/* The newest message player 0 was given, "" when none. */
static cstring_t cc_last(void) {
    messageLine_t const *line = &game.clients[0].message.lines[0];
    return line->inuse ? line->text : "";
}

/* The hour a cheat set the clock to, or -1 when it set none. */
static float cc_hour(void) { return level.timeofday.pending_valid ? level.timeofday.pending : -1.0f; }

/* greedisgood gives gold and lumber, keysersoze gold, leafittome lumber; 500 without a number. The code is not shown:
 * the player reads only the message. */
TEST(wc3_chat_cheats, resource_codes_give_gold_and_lumber) {
    cc_seat(1);
    cc_say("greedisgood 250");
    T_EQ(cc_gold(), CC_START + 250);
    T_EQ(cc_lumber(), CC_START + 250);
    T_STREQ(cc_last(), CC_HOST ": Fixture Cheat enabled!");
    cc_say("keysersoze");
    T_EQ(cc_gold(), CC_START + 750);
    T_EQ(cc_lumber(), CC_START + 250);
    cc_say("leafittome 7");
    T_EQ(cc_gold(), CC_START + 750);
    T_EQ(cc_lumber(), CC_START + 257);
    cc_end();
}

/* The number is the next word's digits: a minus sign and letters are dropped, case and spaces do not matter, and a
 * third word leaves nothing to give, though the message still shows. */
TEST(wc3_chat_cheats, the_number_is_read_as_retail_reads_it) {
    cc_seat(1);
    cc_say("GreedIsGood -100");
    T_EQ(cc_gold(), CC_START + 100);
    cc_say("  greedisgood  12abc");
    T_EQ(cc_gold(), CC_START + 112);
    game.clients[0].message.lines[0].inuse = false;
    cc_say("greedisgood 1 2");
    T_EQ(cc_gold(), CC_START + 112);
    T_STREQ(cc_last(), CC_HOST ": Fixture Cheat enabled!");
    cc_end();
}

/* riseandshine sets dawn, lightsout dusk, daylightsavings N the hour N (0 past the day's last hour or unreadable). */
TEST(wc3_chat_cheats, clock_codes_set_the_hour) {
    cc_seat(1);
    cc_say("riseandshine");
    T_FEQ(cc_hour(), 6.0f, 0.001f);
    cc_say("lightsout");
    T_FEQ(cc_hour(), 18.0f, 0.001f);
    cc_say("daylightsavings 3");
    T_FEQ(cc_hour(), 3.0f, 0.001f);
    cc_say("daylightsavings 25");
    T_FEQ(cc_hour(), 0.0f, 0.001f);
    cc_say("daylightsavings 12.5");
    T_FEQ(cc_hour(), 0.0f, 0.001f);
    cc_end();
}

/* daylightsavings alone stops the clock, Cheat enabled, and starts it again, Cheat disabled. */
TEST(wc3_chat_cheats, daylightsavings_alone_stops_and_starts_the_clock) {
    cc_seat(1);
    cc_say("daylightsavings");
    T_ASSERT(level.timeofday.suspended);
    T_ASSERT(!level.timeofday.pending_valid);
    T_STREQ(cc_last(), CC_HOST ": Fixture Cheat enabled!");
    cc_say("daylightsavings");
    T_ASSERT(!level.timeofday.suspended);
    T_STREQ(cc_last(), CC_HOST ": Fixture Cheat disabled!");
    cc_end();
}

/* A code fires no chat trigger, though one registered on every line: 1.29.2's probe trigger saw only the others. */
TEST(wc3_chat_cheats, a_code_fires_no_chat_trigger) {
    cc_seat(1);
    T_ASSERT(run_test_jass(
        "function on_chat takes nothing returns nothing\n"
        "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 7)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterPlayerChatEvent(t, Player(0), \"\", false)\n"
        "  call TriggerAddAction(t, function on_chat)\n"
        "endfunction\n"));
    cc_say("greedisgood 5");
    jass_runevents(level.vm);
    T_EQ(cc_gold(), CC_START + 5);
    cc_say("hello");
    jass_runevents(level.vm);
    T_EQ(cc_gold(), 7);
    cc_end();
}

/* In a multiplayer game a code is a chat line like any other and gives nothing. */
TEST(wc3_chat_cheats, a_multiplayer_game_takes_no_code) {
    cc_seat(2);
    cc_say("greedisgood 500");
    T_EQ(cc_gold(), CC_START);
    T_STREQ(UI_TestChatLine(game.clients, 0), "[Fixture All] " CC_HOST ": greedisgood 500");
    cc_end();
}

/* Other lines stay chat, tagged "[All]" as a single-player game's chat lines were in 1.29.2 (only the cheat's own
 * confirmation had no tag; docs/games/warcraft-3/chat.md). */
TEST(wc3_chat_cheats, other_lines_stay_chat) {
    cc_seat(1);
    cc_say("greedisgoodness");
    T_EQ(cc_gold(), CC_START);
    T_STREQ(UI_TestChatLine(game.clients, 0), "[Fixture All] " CC_HOST ": greedisgoodness");
    cc_end();
}

#endif

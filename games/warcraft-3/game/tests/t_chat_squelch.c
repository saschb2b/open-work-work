#ifdef BZ_TESTS
/*
 * t_chat_squelch.c — "/squelch NAME" and its kin (#2969), as a LAN game of two 1.29.2 machines and the program's own
 * table of chat commands showed them (docs/games/warcraft-3/chat.md#squelch). Each went out as an ordinary line.
 */
#include "t_utils.h"
#include "../hud/chat_lines.h"

cstring_t UI_MessageLogText(gameClient_t const *client);

#define CSQ_PLAYERS 4 // players; Anna and her ally Ben Two against Foe and the computer Annabel
#define CSQ_IGNORES "Fixture Ignoring " // the fixture's SQUELCH_PLAYER_NOTIFY before the name

static mapInfo_t csq_info;
static mapInfo_t const *csq_saved;
static char csq_names[CSQ_PLAYERS][16] = { "Anna", "Ben Two", "Foe", "Annabel" };
static uint32_t csq_pings[CSQ_PLAYERS];
static __typeof__(gi.MinimapPing) csq_old_ping;

static void csq_ping(edict_t *ent, vec2_t const *position, float duration, color32_t color, uint32_t flags) {
    (void)position; (void)duration; (void)color; (void)flags;
    csq_pings[ent->client->ps.number]++;
}

static void csq_seat(uint32_t i) {
    gameClient_t *client = game.clients + i;
    client->mapplayer = csq_info.players + i, client->ps.name = csq_names[i];
    client->ps.number = i, client->ps.color = i, client->connected = i != 3;
}

static void csq_begin(void) {
    UI_ResetChatLines();
    reset_entities(); setup_test_world();
    csq_saved = level.mapinfo, level.mapinfo = &csq_info;
    memset(&csq_info, 0, sizeof(csq_info));
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, CSQ_PLAYERS) {
        csq_info.players[i].used = true;
        csq_info.players[i].playerType = i == 3 ? kPlayerTypeComputer : kPlayerTypeHuman;
        csq_seat(i);
        memset(&game.clients[i].message_log, 0, sizeof(game.clients[i].message_log));
        memset(&game.clients[i].chat, 0, sizeof(game.clients[i].chat));
    }
    FOR_LOOP(a, CSQ_PLAYERS) FOR_LOOP(b, CSQ_PLAYERS)
        if (a != b && (a < 2) == (b < 2)) level.alliances[a][b] |= 1u << ALLIANCE_PASSIVE;
    memset(csq_pings, 0, sizeof(csq_pings));
    csq_old_ping = gi.MinimapPing, gi.MinimapPing = csq_ping;
}

static void csq_end(void) {
    gi.MinimapPing = csq_old_ping;
    level.mapinfo = csq_saved;
    FOR_LOOP(i, CSQ_PLAYERS) {
        gameClient_t *client = game.clients + i;
        client->mapplayer = NULL, client->connected = false, client->cursor_signal = false;
        memset(&client->chat, 0, sizeof(client->chat));
    }
    memset(level.alliances, 0, sizeof(level.alliances));
    UI_ResetChatLines();
}

static void csq_say(uint32_t player, cstring_t text) {
    G_ClientCommand(G_GetPlayerEntityByNumber(player), 2, (cstring_t[]){ "say_all", text });
}

/* The newest line on the player's screen, "" with none. */
static cstring_t csq_last(uint32_t player) { return UI_TestChatLine(game.clients + player, 0); }
static bool csq_reads(uint32_t player, cstring_t text) { return strstr(csq_last(player), text) != NULL; }
static bool csq_logged(uint32_t player, cstring_t text) {
    return strstr(UI_MessageLogText(game.clients + player), text) != NULL;
}

/* An Alt-click on the ground. */
static void csq_signal(uint32_t player) {
    G_SignalCommand(G_GetPlayerEntityByNumber(player), 1, (cstring_t[]){ "signal" });
    G_SignalCommand(G_GetPlayerEntityByNumber(player), 3, (cstring_t[]){ "point", "64", "64" });
}

/* The one who squelches alone reads a notice, for the time of a chat line and not in the history. The other's lines of
 * every kind stay off that screen but stand in the Messaging dialog, and everyone else goes on reading them. */
TEST(wc3_chat_squelch, a_squelched_player_s_lines_stay_off_one_screen) {
    csq_begin();
    csq_say(0, "/squelch foe");
    T_STREQ(csq_last(0), CSQ_IGNORES "Foe.");
    T_ASSERT(!csq_logged(0, "Ignoring"));
    T_STREQ(csq_last(1), "");
    T_STREQ(csq_last(2), "");
    csq_say(2, "an insult");
    T_STREQ(csq_last(0), CSQ_IGNORES "Foe.");
    T_ASSERT(csq_logged(0, "an insult"));
    T_ASSERT(csq_reads(1, "an insult") && csq_reads(2, "an insult"));
    G_ClientCommand(G_GetPlayerEntityByNumber(2), 3, (cstring_t[]){ "chatto", "player", "0" });
    G_ClientCommand(G_GetPlayerEntityByNumber(2), 2, (cstring_t[]){ "say", "in private" });
    T_STREQ(csq_last(0), CSQ_IGNORES "Foe.");
    T_ASSERT(csq_logged(0, "in private"));
    csq_say(1, "from an ally");
    T_ASSERT(csq_reads(0, "from an ally"));
    csq_say(0, "/unsquelch Foe");
    T_STREQ(csq_last(0), "Fixture Resuming Foe.");
    csq_say(2, "good game");
    T_ASSERT(csq_reads(0, "good game"));
    csq_end();
}

/* The command is one whole word in small letters. The name is the first word after it, compared whole and without case.
 * What names no one, or one already squelched, is swallowed in silence. */
TEST(wc3_chat_squelch, the_line_is_read_as_1_29_2_reads_it) {
    csq_begin();
    csq_say(0, "/squelch ann");
    csq_say(0, "/squelch");
    csq_say(0, "/unsquelch foe");
    csq_say(0, "/squelch anna"); /* her own name */
    FOR_LOOP(i, CSQ_PLAYERS) T_STREQ(csq_last(i), "");
    csq_say(0, "/SQUELCH foe");
    T_ASSERT(csq_reads(2, "/SQUELCH foe"));
    csq_say(0, "/squelchfoe");
    T_ASSERT(csq_reads(2, "/squelchfoe"));
    csq_say(0, "/ignore\tFOE and more");
    T_STREQ(csq_last(0), CSQ_IGNORES "Foe.");
    csq_say(0, "/squelch annabel");
    T_STREQ(csq_last(0), CSQ_IGNORES "Annabel.");
    csq_say(0, "/squelch foe");
    T_STREQ(csq_last(0), CSQ_IGNORES "Annabel.");
    csq_say(0, "/unignore foe");
    T_STREQ(csq_last(0), "Fixture Resuming Foe.");
    csq_end();
}

/* A name with a blank could not be squelched in 1.29.2, whose name is one word: here the whole rest counts too. */
TEST(wc3_chat_squelch, a_name_with_a_blank_can_be_squelched) {
    csq_begin();
    csq_say(2, "/squelch ben two");
    T_STREQ(csq_last(2), CSQ_IGNORES "Ben Two.");
    csq_say(1, "hello");
    T_STREQ(csq_last(2), CSQ_IGNORES "Ben Two.");
    csq_end();
}

/* A map's commands ("-ar") come as chat too: they run for a squelched player as for any other, or the game would part
 * from the others'. The command itself is no chat and no trigger hears it. */
TEST(wc3_chat_squelch, a_map_still_hears_a_squelched_player) {
    csq_begin();
    T_ASSERT(run_test_jass(
        "globals\n  integer csq_heard = 0\nendglobals\n"
        "function csq_hear takes nothing returns nothing\n  set csq_heard = csq_heard + 1\nendfunction\n"
        "function csq_check takes integer want returns nothing\n"
        "  call BJassAssert(csq_heard == want, \"heard \" + I2S(csq_heard))\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterPlayerChatEvent(t, Player(0), \"\", false)\n"
        "  call TriggerRegisterPlayerChatEvent(t, Player(2), \"\", false)\n"
        "  call TriggerAddAction(t, function csq_hear)\n"
        "endfunction\n"));
    csq_say(0, "/squelch foe");
    csq_say(2, "-ar");
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "csq_check"));
    jass_pushinteger(level.vm, 1);
    jass_call(level.vm, 1);
    T_ASSERT(!jass_rterror_pending(level.vm));
    csq_end();
}

/* The minimap signals of a squelched ally are hidden too, and /hideminimapsignals hides everybody's but one's own. */
TEST(wc3_chat_squelch, a_squelched_ally_s_minimap_signals_are_hidden) {
    csq_begin();
    csq_signal(1);
    T_EQ(csq_pings[0], 1);
    T_EQ(csq_pings[1], 1);
    csq_say(0, "/squelch ben two");
    csq_signal(1);
    T_EQ(csq_pings[0], 1);
    T_EQ(csq_pings[1], 2);
    csq_say(0, "/unsquelch ben two");
    csq_say(0, "/hideminimapsignals");
    csq_signal(1), csq_signal(0);
    T_EQ(csq_pings[0], 2); /* her own */
    T_EQ(csq_pings[1], 4);
    csq_say(0, "/showminimapsignals");
    csq_signal(1);
    T_EQ(csq_pings[0], 3);
    T_ASSERT(!csq_reads(1, "minimapsignals"));
    csq_end();
}

TEST(wc3_save, a_squelch_round_trips) {
    PATHSTR filename;
    strlcpy(filename, Test_TempPath("wc3-chat-squelch-save.bin"), sizeof(filename));
    csq_begin();
    csq_say(0, "/squelch foe");
    T_ASSERT(WriteGame(filename));
    csq_say(0, "/unsquelch foe");
    T_ASSERT(ReadGame(filename));
    level.mapinfo = &csq_info;
    FOR_LOOP(i, CSQ_PLAYERS) csq_seat(i); /* what the world gives each player again after a load */
    UI_ResetChatLines();
    csq_say(2, "after the load");
    T_STREQ(csq_last(0), "");
    T_ASSERT(csq_reads(1, "after the load"));
    csq_end();
}
#endif

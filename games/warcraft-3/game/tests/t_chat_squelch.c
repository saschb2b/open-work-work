#ifdef BZ_TESTS
/*
 * t_chat_squelch.c — "/squelch NAME" and its kin (#2969), as a LAN game of two 1.29.2 machines and the program's own
 * table of chat commands showed them (docs/games/warcraft-3/chat.md#squelch). Each went out as an ordinary line. Then
 * what we add (#2970): the mute that outlasts a game and the choice of whose chat is shown at all.
 */
#include "t_utils.h"
#include "../hud/chat_lines.h"

cstring_t UI_MessageLogText(gameClient_t const *client);

#define CSQ_PLAYERS 4 // players; Anna and her ally Ben Two against Foe and the computer Annabel
#define CSQ_HUMANS 3 // players; those with a screen, the computer being the last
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

/* "userinfo cl_chat_from <chatFrom_t>", as the player's client tells the Options row. */
static void csq_show(uint32_t player, cstring_t from) {
    G_ClientCommand(G_GetPlayerEntityByNumber(player), 3, (cstring_t[]){ "userinfo", "cl_chat_from", from });
}

static void csq_end(void) {
    gi.MinimapPing = csq_old_ping;
    level.mapinfo = csq_saved;
    FOR_LOOP(i, CSQ_PLAYERS) {
        gameClient_t *client = game.clients + i;
        csq_show(i, "0");
        client->mapplayer = NULL, client->connected = false, client->cursor_signal = false;
        client->ps.stats[PLAYERSTATE_OBSERVER] = 0;
        memset(&client->chat, 0, sizeof(client->chat));
    }
    memset(level.alliances, 0, sizeof(level.alliances));
    UI_ResetChatLines();
}

static void csq_say(uint32_t player, cstring_t text) {
    G_ClientCommand(G_GetPlayerEntityByNumber(player), 2, (cstring_t[]){ "say_all", text });
}

/* A private line to Anna. */
static void csq_whisper(uint32_t player, cstring_t text) {
    G_ClientCommand(G_GetPlayerEntityByNumber(player), 3, (cstring_t[]){ "chatto", "player", "0" });
    G_ClientCommand(G_GetPlayerEntityByNumber(player), 2, (cstring_t[]){ "say", text });
}

/* "mute <who> <0|1> <name>", as the player's client says what its list means for this game (client/cl_mute.c). */
static void csq_mute(uint32_t player, cstring_t who, cstring_t on, cstring_t name) {
    G_ClientCommand(G_GetPlayerEntityByNumber(player), 4, (cstring_t[]){ "mute", who, on, name });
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
    csq_whisper(2, "in private");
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
 * from the others', and so they do for one whose chat is not shown at all. The command itself is no chat and no trigger
 * hears it. */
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
    csq_say(0, "/unsquelch foe");
    csq_mute(0, "2", "1", "Foe");
    csq_say(2, "-ap");
    csq_mute(0, "2", "0", "Foe");
    csq_show(0, "2");
    csq_say(2, "-em");
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "csq_check"));
    jass_pushinteger(level.vm, 3);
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

/* A muted player is this game's squelch: the lines of every kind stay off that screen and stand in the history, the
 * signals are hidden, /unsquelch ends it here and nobody else is told. It goes by the player's number, as a map can give
 * the lobby's Ghost the name Foe, and the answer says how to undo it. */
TEST(wc3_chat_mute, a_muted_player_is_squelched_in_the_game) {
    csq_begin();
    csq_mute(0, "2", "1", "Ghost");
    T_STREQ(csq_last(0), "Anyone called Ghost is muted until you type /unmute Ghost.");
    T_ASSERT(!csq_logged(0, "Ghost"));
    csq_say(2, "an insult"), csq_whisper(2, "in private");
    T_ASSERT(csq_reads(0, "Anyone called Ghost"));
    T_ASSERT(csq_logged(0, "an insult") && csq_logged(0, "in private"));
    T_ASSERT(csq_reads(1, "an insult"));
    csq_mute(0, "2", "0", "Ghost");
    T_STREQ(csq_last(0), "Ghost is no longer muted.");
    csq_say(2, "good game");
    T_ASSERT(csq_reads(0, "good game"));
    csq_mute(0, "1", "1", "Ben Two");
    csq_signal(1);
    T_EQ(csq_pings[0], 0);
    T_EQ(csq_pings[1], 1);
    csq_say(0, "/unsquelch Ben Two");
    T_STREQ(csq_last(0), "Fixture Resuming Ben Two.");
    csq_end();
}

/* A name of the list that the lobby does not know may be a computer's or one the map gave out. One that the list does
 * not know either is taken for this game, as /squelch takes it, and an answer says when nobody has it. */
TEST(wc3_chat_mute, a_name_the_lobby_does_not_know) {
    csq_begin();
    csq_mute(0, "-", "1", "Bob");
    T_STREQ(csq_last(0), "Anyone called Bob is muted until you type /unmute Bob.");
    csq_mute(0, "-", "1", "ANNABEL");
    csq_say(3, "from the computer");
    T_STREQ(csq_last(0), "Anyone called ANNABEL is muted until you type /unmute ANNABEL.");
    csq_mute(0, "-", "0", "annabel");
    csq_say(3, "from the computer");
    T_ASSERT(csq_reads(0, "from the computer"));
    csq_mute(0, "?", "1", "foe");
    T_STREQ(csq_last(0), CSQ_IGNORES "Foe.");
    csq_mute(0, "?", "1", "Foes");
    T_STREQ(csq_last(0), "Nobody called Foes is here or muted.");
    csq_mute(0, "?", "1", "");
    T_STREQ(csq_last(0), "Type /mute or /unmute and a player's name.");
    csq_mute(0, "99", "1", "Bob"); /* a number the game does not seat */
    T_STREQ(csq_last(0), "Type /mute or /unmute and a player's name.");
    csq_mute(0, "0", "1", "Anna"); /* one's own */
    csq_say(0, "my own line");
    T_ASSERT(csq_reads(0, "my own line"));
    csq_end();
}

/* Everyone's lines show from the start. With the allies' alone an enemy's stay off, to all or in private, and with
 * nobody's an ally's too. One's own always show, what is hidden stands in the history, and no other screen changes. */
TEST(wc3_chat_from, each_choice_shows_its_lines) {
    static struct { cstring_t from; uint32_t shown; } const choices[] = { /* a bit per player whose lines Anna reads */
        { "0", 1 << 0 | 1 << 1 | 1 << 2 },
        { "1", 1 << 0 | 1 << 1 },
        { "2", 1 << 0 },
        { "9", 1 << 0 }, /* set at the console */
        { "-1", 1 << 0 | 1 << 1 | 1 << 2 },
    };
    char line[64];
    csq_begin();
    FOR_LOOP(k, sizeof(choices) / sizeof(*choices)) {
        csq_show(0, choices[k].from);
        FOR_LOOP(i, CSQ_HUMANS) FOR_LOOP(secret, 2) {
            snprintf(line, sizeof(line), "line %s %u %u", choices[k].from, (unsigned)i, (unsigned)secret);
            if (secret) csq_whisper(i, line);
            else csq_say(i, line);
            T_EQ(csq_reads(0, line), !!(choices[k].shown & (1u << i)));
            T_ASSERT(csq_logged(0, line));
            T_ASSERT(csq_reads(i, line));
            if (!secret) T_ASSERT(csq_reads(1, line) && csq_reads(2, line));
        }
    }
    csq_end();
}

/* An observer has no allies: the choice means the others who watch, whose lines alone an observer's own talk is with. */
TEST(wc3_chat_from, an_observer_s_allies_are_the_observers) {
    csq_begin();
    FOR_LOOP(i, 2) game.clients[1 + i].ps.stats[PLAYERSTATE_OBSERVER] = 1;
    csq_show(2, "1");
    csq_say(1, "from another observer");
    T_ASSERT(csq_reads(2, "from another observer"));
    csq_say(0, "from a player");
    T_ASSERT(!csq_reads(2, "from a player") && csq_reads(1, "from a player"));
    csq_show(2, "2");
    csq_say(1, "again");
    T_ASSERT(!csq_reads(2, "again"));
    csq_end();
}

static uiFrame_t csq_row; /* the first chat row a machine was sent */
static uint32_t csq_rows; /* and how many there were */

static void csq_write(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;
    if (type == PF_UIFRAME && frame && frame->flags.type == FT_TEXT && !csq_rows++) csq_row = *frame;
}

/* The chat rows of one machine of Anna's. */
static uint32_t csq_rows_of(uint32_t view) {
    __typeof__(gi.Write) const saved = gi.Write;
    globals.ClientView(&g_edicts[0], view, CLIENT_VIEW_ENTER);
    csq_rows = 0, gi.Write = csq_write;
    UI_WriteChatLines(g_edicts[0].client);
    gi.Write = saved;
    globals.ClientView(&g_edicts[0], view, CLIENT_VIEW_EXIT);
    return csq_rows;
}

/* Two machines play one co-op player, and each shows the chat its own player chose. A hidden line leaves no gap, and
 * what either types is that player's own, so both show it. */
TEST(wc3_chat_from, a_co_op_partner_chooses_for_one_machine) {
    csq_begin();
    G_ResetClientViews();
    globals.ClientView(&g_edicts[0], 1, CLIENT_VIEW_ENTER);
    csq_show(0, "1");
    globals.ClientView(&g_edicts[0], 1, CLIENT_VIEW_EXIT);
    csq_say(1, "from an ally"), csq_say(2, "an insult");
    T_EQ(csq_rows_of(0), 2);
    T_EQ(csq_rows_of(1), 1);
    T_EQ(csq_row.points.y[FPP_MAX].targetPos, FPP_MAX); /* on the box's own bottom, not above a row */
    globals.ClientView(&g_edicts[0], 1, CLIENT_VIEW_ENTER);
    csq_show(0, "2");
    csq_say(0, "from the partner");
    globals.ClientView(&g_edicts[0], 1, CLIENT_VIEW_EXIT);
    csq_say(1, "from an ally");
    T_EQ(csq_rows_of(0), 4);
    T_EQ(csq_rows_of(1), 2); /* the ally's first line came while the machine still showed it */
    globals.ClientView(&g_edicts[0], 1, CLIENT_VIEW_ENTER);
    csq_show(0, "0");
    globals.ClientView(&g_edicts[0], 1, CLIENT_VIEW_EXIT);
    globals.ClientView(&g_edicts[0], 1, CLIENT_VIEW_GONE);
    G_ResetClientViews();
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

#ifdef BZ_TESTS
/*
 * t_chat_targets.c — who a chat line reaches in a LAN game (issue #571), as 1.29.2 measured it
 * (docs/games/warcraft-3/chat.md): Enter chats to the player's target, allies when it has one, Shift+Enter to
 * everyone, `chatto` picks the target (a player for a private line), an observer reaches only the observers, and each
 * line names its target. The whole path, a 2v2 LAN game whose enemy's client never receives ally chat, is
 * `tools/lan_pair.py --guest native --guest native --chat`.
 */
#include "test.h"
#include "../g_local.h"

void setup_test_world(void);

#define CT_PLAYERS 5 // players; host 0 and ally 1 against human 2 and computer 3, observer 4 watching
#define CT_OBSERVER 4 // player number; the lobby's observer

static mapInfo_t const *ct_saved_mapinfo;
static mapInfo_t ct_info;
static char ct_names[CT_PLAYERS][16] = { "Host", "Ally", "Foe", "Computer", "Obs" };

/* Two humans allied against a human and its computer ally, an observer watching: what a LAN lobby seats. */
static void ct_seat(bool allied) {
    setup_test_world();
    ct_saved_mapinfo = level.mapinfo;
    memset(&ct_info, 0, sizeof(ct_info));
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, CT_PLAYERS) {
        gameClient_t *client = game.clients + i;
        mapPlayer_t *slot = ct_info.players + i;
        slot->used = i != CT_OBSERVER;
        slot->playerType = i == 3 ? kPlayerTypeComputer : i == CT_OBSERVER ? kPlayerTypeNone : kPlayerTypeHuman;
        slot->lobbyObserver = i == CT_OBSERVER;
        memset(&client->message, 0, sizeof(client->message));
        client->mapplayer = ct_info.players + i;
        client->ps.number = i, client->ps.color = i, client->ps.name = ct_names[i];
        client->connected = i != 3;
        client->ps.stats[PLAYERSTATE_OBSERVER] = i == CT_OBSERVER;
    }
    level.mapinfo = &ct_info;
    if (!allied) return;
    FOR_LOOP(a, 4) FOR_LOOP(b, 4) if (a != b && (a < 2) == (b < 2)) level.alliances[a][b] |= 1u << ALLIANCE_PASSIVE;
}

static void ct_end(void) {
    level.mapinfo = ct_saved_mapinfo;
    FOR_LOOP(i, CT_PLAYERS) game.clients[i].ps.stats[PLAYERSTATE_OBSERVER] = 0, game.clients[i].mapplayer = NULL;
    memset(level.alliances, 0, sizeof(level.alliances));
}

/* The newest game message the player's client was given, "" when none. */
static cstring_t ct_last(uint32_t player) {
    messageLine_t const *line = &game.clients[player].message.lines[0];
    return line->inuse ? line->text : "";
}

static void ct_command(uint32_t player, uint32_t argc, cstring_t argv[]) {
    G_ClientCommand(G_GetPlayerEntityByNumber(player), argc, argv);
}

static void ct_say(uint32_t player, cstring_t command, cstring_t text) {
    ct_command(player, 2, (cstring_t[]){ command, text });
}

/* Host's line in Host's colour (player 0, the default palette's red) after the target's tag, as 1.29.2 writes it. */
#define CT_HOST "|cffff0303Host|r"

TEST(wc3_chat_targets, enter_chats_to_allies_and_shift_enter_to_everyone) {
    ct_seat(true);
    ct_say(0, "say", "push mid");
    T_STREQ(ct_last(0), "[Fixture Allies] " CT_HOST ": push mid");
    T_STREQ(ct_last(1), "[Fixture Allies] " CT_HOST ": push mid");
    /* The enemy and the observer are never given an ally line: nothing of it reaches their clients. */
    T_STREQ(ct_last(2), "");
    T_STREQ(ct_last(CT_OBSERVER), "");
    ct_say(0, "say_all", "glhf");
    FOR_LOOP(i, CT_PLAYERS) if (i != 3) T_STREQ(ct_last(i), "[Fixture All] " CT_HOST ": glhf");
    ct_end();
}

/* With no ally Enter chats to everyone, as a free-for-all's player saw "To All:" in 1.29.2; a computer ally counts. */
TEST(wc3_chat_targets, a_player_without_an_ally_chats_to_all) {
    ct_seat(false);
    ct_say(0, "say", "anyone");
    FOR_LOOP(i, CT_PLAYERS) if (i != 3) T_STREQ(ct_last(i), "[Fixture All] " CT_HOST ": anyone");
    ct_seat(true);
    ct_say(2, "say", "with my computer");
    T_STREQ(ct_last(2), "[Fixture Allies] |cff1ce6b9Foe|r: with my computer");
    T_STREQ(ct_last(0), "");
    ct_end();
}

/* chatto player N makes Enter private: the line reaches the sender and that player alone. */
TEST(wc3_chat_targets, a_private_line_reaches_one_player) {
    ct_seat(true);
    ct_command(0, 3, (cstring_t[]){ "chatto", "player", "2" });
    ct_say(0, "say", "psst");
    T_STREQ(ct_last(0), "[Fixture Private] " CT_HOST ": psst");
    T_STREQ(ct_last(2), "[Fixture Private] " CT_HOST ": psst");
    T_STREQ(ct_last(1), "");
    T_STREQ(ct_last(CT_OBSERVER), "");
    /* An observer, the player itself and a computer are no private target; the last good choice stays. */
    ct_command(0, 3, (cstring_t[]){ "chatto", "player", "4" });
    ct_command(0, 3, (cstring_t[]){ "chatto", "player", "0" });
    ct_command(0, 3, (cstring_t[]){ "chatto", "player", "3" });
    ct_say(0, "say", "still you");
    T_STREQ(ct_last(2), "[Fixture Private] " CT_HOST ": still you");
    ct_command(0, 2, (cstring_t[]){ "chatto", "observers" });
    ct_say(0, "say", "hello watchers");
    T_STREQ(ct_last(CT_OBSERVER), "[Fixture Observers] " CT_HOST ": hello watchers");
    T_STREQ(ct_last(1), "");
    ct_end();
}

/* An observer reaches the observers only, with Enter and Shift+Enter alike, and its name is not coloured; it cannot
 * pick another target (1.29.2's chat dialog refuses all but Send to Observers). */
TEST(wc3_chat_targets, an_observer_chats_to_observers_only) {
    ct_seat(true);
    ct_say(CT_OBSERVER, "say", "nice");
    T_STREQ(ct_last(CT_OBSERVER), "[Fixture Observers] Obs: nice");
    FOR_LOOP(i, 3) T_STREQ(ct_last(i), "");
    ct_command(CT_OBSERVER, 2, (cstring_t[]){ "chatto", "all" });
    ct_say(CT_OBSERVER, "say_all", "spoiler");
    T_STREQ(ct_last(CT_OBSERVER), "[Fixture Observers] Obs: spoiler");
    FOR_LOOP(i, 3) T_STREQ(ct_last(i), "");
    ct_end();
}

/* A LAN game whose only other human watches is still a multiplayer game: its host chats as one (1.29.2's host
 * saw "To Allies:" beside an observer), not the single player's "Message:". */
TEST(wc3_chat_targets, an_observer_makes_the_game_multiplayer) {
    ct_seat(true);
    ct_info.players[1].used = false, ct_info.players[1].playerType = kPlayerTypeNone;
    ct_info.players[2].used = false, ct_info.players[2].playerType = kPlayerTypeNone;
    T_ASSERT(!G_IsSinglePlayer());
    ct_info.players[CT_OBSERVER].lobbyObserver = false;
    T_ASSERT(G_IsSinglePlayer());
    ct_end();
}

static char ct_prompt[2][128];
static void ct_write(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;
    if (type != PF_UIFRAME || !frame || frame->flags.type != FT_STRING || frame->stat != UI_STAT_CLIENT_MESSAGE_TEXT ||
        frame->value < 0.0f || frame->value > 1.0f)
        return;
    snprintf(ct_prompt[(uint32_t)frame->value], sizeof(ct_prompt[0]), "%s", frame->text ? frame->text : "");
}
static void ct_unicast(edict_t *ent) { (void)ent; }

/* The chat box's prompts, one per line editor: Enter's target (value 0) and Shift+Enter's, everyone or an observer's
 * observers (value 1, the client's messagemode2); picking a target authors the box again. */
TEST(wc3_chat_targets, the_chat_box_names_each_keys_target) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    ct_seat(true);
    gi.Write = ct_write, gi.unicast = ct_unicast;
    memset(ct_prompt, 0, sizeof(ct_prompt));
    UI_WriteMessageInputLayout(G_GetPlayerEntityByNumber(0));
    T_STREQ(ct_prompt[0], "Fixture To Allies: ");
    T_STREQ(ct_prompt[1], "Fixture To All: ");
    ct_command(0, 3, (cstring_t[]){ "chatto", "player", "1" });
    T_STREQ(ct_prompt[0], "Fixture To Ally: ");
    UI_WriteMessageInputLayout(G_GetPlayerEntityByNumber(CT_OBSERVER));
    T_STREQ(ct_prompt[0], "Fixture To Observers: ");
    T_STREQ(ct_prompt[1], "Fixture To Observers: ");
    gi.Write = old_write, gi.unicast = old_unicast;
    ct_end();
}

/* The target a player picked survives a save (gameClient_t.chat, save version 191). */
TEST(wc3_save, chat_target_round_trips) {
    PATHSTR filename;
    strlcpy(filename, Test_TempPath("wc3-chat-target-save.bin"), sizeof(filename));
    ct_seat(true);
    ct_command(0, 3, (cstring_t[]){ "chatto", "player", "2" });
    T_ASSERT(WriteGame(filename));
    ct_command(0, 2, (cstring_t[]){ "chatto", "all" });
    T_ASSERT(ReadGame(filename));
    /* What the test's world gives each player again after a load: its roster, name and an empty message area. */
    level.mapinfo = &ct_info;
    FOR_LOOP(i, CT_PLAYERS) {
        gameClient_t *client = game.clients + i;
        client->mapplayer = ct_info.players + i, client->ps.name = ct_names[i];
        memset(&client->message, 0, sizeof(client->message));
    }
    ct_say(0, "say", "after load");
    T_STREQ(ct_last(2), "[Fixture Private] " CT_HOST ": after load");
    T_STREQ(ct_last(1), "");
    ct_end();
}
#endif

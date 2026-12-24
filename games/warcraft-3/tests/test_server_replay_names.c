/* test_server_replay_names.c — the name Automatically Save Replays gives a game by its map and its players
 * (Replay_GameName, common/replay_record.c; sv_replay_autosave 2, issue #2971): the sides joined by "vs", observers
 * left out, a co-op partner beside the player they share, a crowd counted, and nothing in it that a file system
 * refuses or that the replay list would take for a way out of its folder. */
#include <stdlib.h>
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "../../../common/net.h"
#include "../../../common/replay.h"

/* A replay's header on `map_name` with the players given, each on the team that stands before the name's '/'. */
static cstring_t srn_name(cstring_t map_name, cstring_t const *players, uint32_t count) {
    static replayHeader_t hdr;
    static char name[192];
    hdr = (replayHeader_t){ .map = "Maps\\(2)Rivercross.w3m", .num_players = count };
    snprintf(hdr.map_name, sizeof(hdr.map_name), "%s", map_name);
    FOR_LOOP(i, count) {
        cstring_t const slash = strchr(players[i], '/');
        hdr.players[i] = (replayPlayer_t){ .type = LOBBY_SLOT_HUMAN, .map_player = i, .team = (uint32_t)atoi(players[i]) };
        snprintf(hdr.players[i].name, sizeof(hdr.players[i].name), "%s", slash + 1);
        if (hdr.players[i].team == LOBBY_TEAM_SHARED) hdr.players[i].map_player = 0; /* shares the first row's player */
    }
    Replay_GameName(&hdr, name, sizeof(name));
    return name;
}

TEST(server_replay_names, a_game_is_its_map_and_its_sides) {
    T_STREQ(srn_name("Twisted Meadows", (cstring_t[]){ "0/Anna", "1/Ben" }, 2), "Twisted Meadows, Anna vs Ben");
    /* team mates stand together, wherever their rows are; who only watched is no side */
    T_STREQ(srn_name("Gnoll Wood", (cstring_t[]){ "0/Anna", "1/Cora", "0/Ben", "255/Eve", "1/Dirk" }, 5),
            "Gnoll Wood, Anna and Ben vs Cora and Dirk");
    T_STREQ(srn_name("Gnoll Wood", (cstring_t[]){ "0/Anna", "0/Ben", "0/Cora", "1/Computer (Insane)" }, 4),
            "Gnoll Wood, Anna, Ben and Cora vs Computer (Insane)");
    /* two play the same player in a co-op campaign */
    T_STREQ(srn_name("Chasing Visions", (cstring_t[]){ "0/Anna", "254/Ben", "1/Computer" }, 3),
            "Chasing Visions, Anna and Ben vs Computer");
}

/* A game started without a lobby has neither a map's name nor players in its header. */
TEST(server_replay_names, a_game_without_a_lobby_is_named_by_its_map_file) {
    T_STREQ(srn_name("", NULL, 0), "(2)Rivercross");
}

/* Windows refuses "*:<>?\| and '/' in a file's name, and drops spaces and dots at its end; the replay list refuses "..".
 * Maps and players write colour codes in their names. */
TEST(server_replay_names, what_no_file_name_may_hold_is_left_out) {
    T_STREQ(srn_name("|cffffcc00Duel|r: A/B?", (cstring_t[]){ "0/An\"na\\", "1/..Ben..", "2/|cff00ff00Co|rra", "3/???" }, 4),
            "Duel A B, An na vs Ben vs Cora vs Player 4");
    T_STREQ(srn_name("*\n*", (cstring_t[]){ "0/J\xc3\xb6rg", "1/a\tb" }, 2), "Unnamed map, J\xc3\xb6rg vs a b");
    T_STREQ(srn_name("One...Two  Three | cut", (cstring_t[]){ "0/|cffZZ" }, 1), "One.Two Three cut, cffZZ");
}

/* Twelve names would fill a file manager's window: more than fit in REPLAY_NAME_SIDES bytes are counted. */
TEST(server_replay_names, a_crowd_is_counted) {
    cstring_t crowd[13];
    FOR_LOOP(i, 12) crowd[i] = i % 2 ? "1/Somebody Else" : "0/Someone Named So";
    crowd[12] = "255/Eve";
    T_STREQ(srn_name("Twisted Meadows", crowd, 13), "Twisted Meadows, 12 players");
}

/* A map's name of any length is cut between two letters, never inside one. */
TEST(server_replay_names, a_long_map_name_is_cut_at_a_whole_letter) {
    replayHeader_t hdr = { .num_players = 0 };
    char name[192];
    strcpy(hdr.map, "Maps\\");
    FOR_LOOP(i, 60) strcat(hdr.map, "\xc3\xa4");
    strcat(hdr.map, ".w3x");
    Replay_GameName(&hdr, name, sizeof(name));
    T_EQ(strlen(name), 78u); /* 39 letters of two bytes in a UINAME */
    T_EQ((unsigned char)name[77], 0xa4);
}

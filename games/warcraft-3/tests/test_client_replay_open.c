/* test_client_replay_open.c — a replay opened by its file (client/cl_replay_open.c, issue #3428): what the menu is told
 * about one that cannot be watched, and where a file dropped on the window goes. */
#include <string.h>

#include "test.h"
#include "../../../client/client.h"
#include "../../../client/cl_replay.h"

#define RPO_FORMAT_AT 4   // byte offset of the header's format version, behind the magic (common/replay.h)
#define RPO_PROTOCOL_AT 8 // byte offset of the header's protocol

cstring_t tcr_write(void); /* test_client_replay.c: a replay of two players on Maps/Replay.w3m */
void test_client_stubs_set_existing_file(cstring_t path);
void test_client_stubs_set_cvar(cstring_t name, cstring_t value);
extern char test_cbuf_last[256], test_started_self[512], test_console_message[MAX_CONSOLE_MESSAGE_LEN];
extern bool test_start_self_fails;

/* That replay with another number at a byte offset. */
static cstring_t rpo_patched(long at, uint32_t number) {
    cstring_t const path = tcr_write();
    FILE *file = fopen(path, "r+b");
    T_ASSERT(file && !fseek(file, at, SEEK_SET) && fwrite(&number, sizeof(number), 1, file) == 1);
    if (file) fclose(file);
    return path;
}

/* The command the client queued while it opened path at the menu, "" for none. */
static cstring_t rpo_open(cstring_t path) {
    CL_ReplayStop();
    cls.state = ca_disconnected;
    test_cbuf_last[0] = '\0';
    CL_ReplayOpen(path);
    return test_cbuf_last;
}

TEST(replay_playback, a_file_that_cannot_be_watched_tells_the_menu_why) {
    test_client_stubs_set_existing_file("Maps/Replay.w3m");
    T_STREQ(rpo_open(tcr_write()), "");
    T_ASSERT(CL_ReplayActive());

    /* the map is not on this computer: it used to start and stand at the loading picture */
    test_client_stubs_set_existing_file("");
    T_STREQ(rpo_open(tcr_write()), "menu_replay_failed map\n");
    T_STREQ(Cvar_String("cl_replay_map", ""), "Maps/Replay.w3m");
    T_ASSERT(!CL_ReplayActive());
    T_EQ(cls.state, ca_disconnected);
    test_client_stubs_set_existing_file("Maps/Replay.w3m");

    /* another version of the game: the format of the file, or what its messages mean */
    T_STREQ(rpo_open(rpo_patched(RPO_PROTOCOL_AT, BZ_PROTOCOL_VERSION - 1)), "menu_replay_failed older\n");
    T_STREQ(rpo_open(rpo_patched(RPO_PROTOCOL_AT, BZ_PROTOCOL_VERSION + 1)), "menu_replay_failed newer\n");
    T_STREQ(rpo_open(rpo_patched(RPO_FORMAT_AT, BZ_REPLAY_VERSION - 1)), "menu_replay_failed older\n");
    T_STREQ(rpo_open(rpo_patched(RPO_FORMAT_AT, BZ_REPLAY_VERSION + 1)), "menu_replay_failed newer\n");
    T_ASSERT(!CL_ReplayActive());

    /* no replay at all, one of another program, and none by that name */
    T_STREQ(rpo_open(rpo_patched(0, 0)), "menu_replay_failed file\n");
    T_STREQ(rpo_open(Test_TempPath("gone.owr")), "menu_replay_failed file\n");
    T_STREQ(rpo_open("No Such Game"), "menu_replay_failed file\n");
    T_STREQ(Cvar_String("cl_replay_map", ""), ""); /* nothing of the last one is left */
    T_STREQ(rpo_open(NULL), "menu_replay_failed file\n"); /* the last game's, and there is none */
}

TEST(replay_playback, opening_a_file_during_a_game_leaves_the_game_alone) {
    cls.state = ca_active;
    test_cbuf_last[0] = '\0';
    CL_ReplayOpen(tcr_write());
    T_STREQ(test_console_message, "Leave the game before watching a replay.");
    T_STREQ(test_cbuf_last, "");
    T_EQ(cls.state, ca_active);
    T_ASSERT(!CL_ReplayActive());
}

TEST(replay_playback, a_file_dropped_on_the_window_opens) {
    cstring_t const file = "/home/anna/My replays/a;quit\".owr";
    test_client_stubs_set_cvar("data", "/games/Warcraft III");
    test_cbuf_last[0] = '\0';
    CL_ReplayDropped(file); /* at the menu, by the command that says why one does not open */
    T_STREQ(test_cbuf_last, "replay </home/anna/My replays/a;quit\".owr>");
    T_STREQ(test_started_self, "");

    /* a game, or another replay, goes on: a second window shows this one, over the same game data and edition */
    test_cbuf_last[0] = '\0';
    cls.state = ca_active;
    CL_ReplayDropped(file);
    T_STREQ(test_started_self, " -play -data /games/Warcraft III -roc /home/anna/My replays/a;quit\".owr");
    test_client_stubs_set_cvar("fs_expansion", "1");
    CL_ReplayDropped(file);
    T_STREQ(test_started_self, " -play -data /games/Warcraft III -tft /home/anna/My replays/a;quit\".owr");
    T_STREQ(test_cbuf_last, "");
    T_STREQ(test_console_message, "");
    T_EQ(cls.state, ca_active);

    test_start_self_fails = true;
    CL_ReplayDropped(file);
    T_STREQ(test_console_message, "Leave the game before watching a replay.");
    test_client_stubs_set_cvar("fs_expansion", "0");
    test_client_stubs_set_cvar("data", "");
}

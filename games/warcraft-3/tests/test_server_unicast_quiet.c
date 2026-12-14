/* test_server_unicast_quiet.c — a message for a player no connection plays (a computer, an empty slot) has no
 * recipient by design and is dropped without a word; the server printed "recipient unavailable" for every unicast and
 * owner-only sound to a computer player, which the editor's Play tab listed as failures (#1346). A player a
 * connection plays but that found no spawned client (still signing on, an identity that did not resolve) is still
 * logged: that line caught the campaign identity mix-up of games/warcraft-3/sounds.md. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "test.h"
#include "common/shared.h"
#include "server/server.h"

#define SUQ_LOG_SIZE 4096 // bytes; room for every line one test's sends print to stderr

static struct game_export suq_ge;
static edict_t suq_edicts[5];
static gameClient_t suq_players[3];
static FILE *suq_log;
static int suq_stderr;

/* Player 0 is the host's, spawned on client 0; player 1 a computer nobody connects as; player 2 a guest's whose
 * client 1 is still signing on. Edicts 0-2 are the players' own, 3 a unit of the computer's, 4 one of the guest's. */
static void suq_setup(void) {
    memset(&svs, 0, sizeof(svs)), memset(&sv, 0, sizeof(sv)), memset(suq_edicts, 0, sizeof(suq_edicts));
    suq_ge = (struct game_export){ .edicts = suq_edicts, .edict_size = sizeof(edict_t) };
    ge = &suq_ge;
    SZ_Init(&sv.multicast, sv.multicast_buf, sizeof(sv.multicast_buf));
    FOR_LOOP(p, 3) suq_players[p] = (gameClient_t){ .ps.number = p }, suq_edicts[p].client = &suq_players[p];
    suq_edicts[3].s.player = 1, suq_edicts[4].s.player = 2;
    svs.num_clients = 2;
    svs.clients[0].state = cs_spawned, svs.clients[0].playernum = 0, svs.clients[0].edict = &suq_edicts[0];
    svs.clients[1].state = cs_connected, svs.clients[1].playernum = 2;
    FOR_LOOP(i, 2) SZ_Init(&svs.clients[i].netchan.message, svs.clients[i].netchan.message_buf, MAX_MSGLEN);
}

/* stderr goes to a scratch file between suq_capture and suq_logged, which returns whether it held needle. */
static void suq_capture(void) {
    fflush(stderr);
    suq_log = tmpfile(), suq_stderr = dup(fileno(stderr));
    dup2(fileno(suq_log), fileno(stderr));
}

static bool suq_logged(cstring_t needle) {
    char text[SUQ_LOG_SIZE] = "";
    fflush(stderr);
    dup2(suq_stderr, fileno(stderr)), close(suq_stderr);
    rewind(suq_log);
    size_t const got = fread(text, 1, sizeof(text) - 1, suq_log);
    fclose(suq_log);
    text[got] = '\0';
    return strstr(text, needle) != NULL;
}

TEST(server_unicast_quiet, a_computer_players_unicast_is_dropped_without_a_word) {
    suq_setup();
    suq_capture();
    MSG_WriteByte(&sv.multicast, svc_layout);
    PF_Unicast(&suq_edicts[1]);
    T_ASSERT(!suq_logged("recipient unavailable"));
    T_EQ(sv.multicast.cursize, 0);
    T_EQ(svs.clients[0].netchan.message.cursize, 0); /* nor routed to the host */
}

TEST(server_unicast_quiet, a_computer_units_owner_sound_is_dropped_without_a_word) {
    suq_setup();
    suq_capture();
    SV_StartSound(NULL, &suq_edicts[3], CHAN_OWNER | CHAN_RELIABLE, 1, 1.0f, 1.0f, 0.0f);
    T_ASSERT(!suq_logged("recipient unavailable"));
    T_EQ(svs.clients[0].netchan.message.cursize, 0);
}

/* A campaign may give the human another game player than its lobby seat (NightElf01 plays game player 1 from seat
 * 0): once signon bound the client's edict, the seat's number no longer claims the computer that holds it. */
TEST(server_unicast_quiet, a_bound_clients_lobby_seat_does_not_claim_the_computer_on_it) {
    suq_setup();
    svs.clients[0].playernum = 1;
    suq_capture();
    MSG_WriteByte(&sv.multicast, svc_layout);
    PF_Unicast(&suq_edicts[1]);
    SV_StartSound(NULL, &suq_edicts[3], CHAN_OWNER | CHAN_RELIABLE, 1, 1.0f, 1.0f, 0.0f);
    T_ASSERT(!suq_logged("recipient unavailable"));
}

TEST(server_unicast_quiet, a_player_a_connection_plays_still_reports_the_missing_client) {
    suq_setup();
    suq_capture();
    MSG_WriteByte(&sv.multicast, svc_layout);
    PF_Unicast(&suq_edicts[2]);
    T_ASSERT(suq_logged("PF_Unicast: recipient unavailable"));
    suq_capture();
    SV_StartSound(NULL, &suq_edicts[4], CHAN_OWNER | CHAN_RELIABLE, 1, 1.0f, 1.0f, 0.0f);
    T_ASSERT(suq_logged("SV_StartSound: recipient unavailable for player=2"));
}

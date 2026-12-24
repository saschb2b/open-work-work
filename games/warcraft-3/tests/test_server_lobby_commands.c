/* test_server_lobby_commands.c — a guest in the lobby does not reach the game. No map is loaded there: no script runs
 * and no player has an entity. "begin" had the game start a script it had not loaded, which ended the host's process,
 * and every signon command gave the guest its player's entity, with which all it sent after that reached the game too.
 * A client sends none of this in a lobby, but the server took it from whoever did. */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "../../../common/net.h"
#include "server/server.h"

static struct game_export slm_ge;
static edict_t slm_edict;
static uint32_t slm_calls; // calls the game received

static edict_t *slm_client_entity(uint32_t playernum) { (void)playernum; slm_calls++; return &slm_edict; }
static void slm_client_begin(edict_t *ent) { (void)ent; slm_calls++; }
static void slm_client_input(edict_t *ent, inputCmd_t const *cmd) { (void)ent; (void)cmd; slm_calls++; }
static void slm_client_text(edict_t *ent, cstring_t text) { (void)ent; (void)text; slm_calls++; }
static void slm_client_command(edict_t *ent, uint32_t argc, cstring_t argv[]) {
    (void)ent; (void)argc; (void)argv;
    slm_calls++;
}
static void slm_drop_packet(NETSOURCE netsrc, int length, void const *data, netadr_t to) {
    (void)netsrc; (void)length; (void)data; (void)to;
}

/* Client 0 has connected and sends one message: a signon command, then all that a client with a player may send. */
static client_t const *slm_send(serverState_t state, cstring_t signon) {
    uint8_t data[128];
    sizeBuf_t msg;
    client_t *cl = &svs.clients[0];
    inputCmd_t const input = { .action = BZ_INPUT_CAMERA_PREFERENCE, .camera_preference = { 1650.0f, 1650.0f } };
    memset(&svs, 0, sizeof(svs)), memset(&sv, 0, sizeof(sv));
    slm_ge = (struct game_export){ .max_clients = 1, .ClientEntity = slm_client_entity, .ClientBegin = slm_client_begin,
                                   .ClientCommand = slm_client_command, .ClientInput = slm_client_input,
                                   .ClientUserText = slm_client_text };
    ge = &slm_ge, slm_calls = 0;
    sv.state = state, sv.loading_released = true;
    svs.num_clients = 1, cl->state = cs_connected, cl->netchan.remote_address.type = NA_LOOPBACK;
    SZ_Init(&cl->netchan.message, cl->netchan.message_buf, MAX_MSGLEN);
    SZ_Init(&msg, data, sizeof(data));
    MSG_WriteByte(&msg, clc_stringcmd), MSG_WriteString(&msg, signon);
    MSG_WriteByte(&msg, clc_user_text), MSG_WriteLong(&msg, 1), MSG_WriteByte(&msg, 'x');
    MSG_WriteByte(&msg, clc_input), MSG_WriteInput(&msg, &input);
    MSG_WriteByte(&msg, clc_stringcmd), MSG_WriteString(&msg, "select 1");
    NET_SetPacketHook(slm_drop_packet);
    SV_ParseClientMessage(&msg, cl);
    NET_SetPacketHook(NULL);
    T_EQ(msg.readcount, msg.cursize);
    ge = NULL;
    return cl;
}

TEST(server_lobby_commands, a_guest_in_the_lobby_does_not_reach_the_game) {
    static cstring_t const signon[] = { "new", "playerinfo", "configstrings", "baselines", "begin" };
    FOR_LOOP(i, sizeof(signon) / sizeof(*signon)) {
        client_t const *cl = slm_send(ss_lobby, signon[i]);
        T_EQ(slm_calls, 0u);
        T_EQ(cl->state, cs_connected);
        T_ASSERT(!cl->edict);
    }
    memset(&svs, 0, sizeof(svs)), memset(&sv, 0, sizeof(sv));
}

TEST(server_lobby_commands, the_same_messages_reach_a_running_game) {
    client_t const *cl = slm_send(ss_game, "begin");
    T_EQ(slm_calls, 5u); /* the player's entity, its begin, the text, the input and the command */
    T_EQ(cl->state, cs_spawned);
    T_ASSERT(cl->edict == &slm_edict);
    memset(&svs, 0, sizeof(svs)), memset(&sv, 0, sizeof(sv));
}

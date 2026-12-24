/* test_server_shared_seat_view.c — each machine on a shared seat keeps its own camera and selection (issue #1318; the
 * co-op campaign, docs/games/warcraft-3/coop-campaign.md). Both machines sat on the one game client with no way for the
 * game to tell them apart, so a pan or a click on one moved the other's view and selection. Each connection is now a
 * view of the client (client_t.view): the server names it to the game (game_export.ClientView) around the calls it
 * makes for that connection and around its snapshot, and the game can address what follows one view's selection to
 * that machine alone (game_import.UnicastView). */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "common/net.h"
#include "server/server.h"
#include "server/game.h"

#define SSV_EVENTS 16 // ClientView calls one test records

void SV_Begin_f(client_t *cl, int argc, cstring_t *argv); /* server/sv_user.c, the "begin" command */

static struct {
    struct game_export ge;
    edict_t edicts[4];
    gameClient_t seat;
    vec3_t camera[2];      /* each view's camera, as the game keeps it */
    int32_t active;        /* the view the game is in, -1 between calls */
    struct { uint32_t view; clientViewEvent_t event; } events[SSV_EVENTS];
    uint32_t num_events, disconnects, begins;
    int32_t input_view;    /* the view an input arrived in */
    int32_t command_view;  /* and a command the game answers */
    int32_t text_view;     /* and a text of the player's own */
} ssv;

static edict_t *ssv_client_entity(uint32_t playernum) { return playernum < 4 ? &ssv.edicts[playernum] : NULL; }
static void ssv_client_disconnect(edict_t *ent) { (void)ent; ssv.disconnects++; }
static void ssv_client_begin(edict_t *ent) { (void)ent; ssv.begins++; }
static void ssv_connection(uint32_t player, playerConnection_t state, uint32_t minutes) { (void)player, (void)state, (void)minutes; }
static void ssv_client_input(edict_t *ent, inputCmd_t const *cmd) { (void)ent, (void)cmd; ssv.input_view = ssv.active; }
static void ssv_client_command(edict_t *ent, uint32_t argc, cstring_t argv[]) { (void)ent, (void)argc, (void)argv; ssv.command_view = ssv.active; }
static void ssv_client_text(edict_t *ent, cstring_t text) { (void)ent, (void)text; ssv.text_view = ssv.active; }
static void ssv_customize(uint32_t player, edict_t const *ent, entityState_t *state) { (void)player, (void)ent, (void)state; }
static uint32_t ssv_datagram(edict_t *ent, uint8_t *data, uint32_t size) { (void)ent, (void)data, (void)size; return 0; }

/* The game's side: entering a view puts its camera into the client's player state, as WC3's g_views.c swaps it. */
static void ssv_client_view(edict_t *ent, uint32_t view, clientViewEvent_t event) {
    T_ASSERT(ent == &ssv.edicts[0]);
    if (ssv.num_events < SSV_EVENTS) ssv.events[ssv.num_events++] = (__typeof__(ssv.events[0])){ view, event };
    if (event == CLIENT_VIEW_ENTER) ssv.active = (int32_t)view, ssv.seat.ps.vieworigin = ssv.camera[view & 1];
    if (event == CLIENT_VIEW_EXIT) ssv.active = -1, ssv.seat.ps.vieworigin = ssv.camera[0];
}

/* A game on map player 0 played by the host (client 0, loopback, view 0) and a LAN guest (client 1, view 1). */
static void ssv_game(void) {
    memset(&ssv, 0, sizeof(ssv)), memset(&sv, 0, sizeof(sv)), memset(&svs, 0, sizeof(svs));
    ssv.active = ssv.input_view = ssv.command_view = ssv.text_view = -1;
    ssv.ge = (struct game_export){ .max_clients = 4, .edicts = ssv.edicts, .edict_size = sizeof(edict_t),
        .num_edicts = 4, .max_edicts = 4, .ClientEntity = ssv_client_entity, .ClientDisconnect = ssv_client_disconnect,
        .ClientBegin = ssv_client_begin, .PlayerConnection = ssv_connection, .ClientInput = ssv_client_input,
        .ClientCommand = ssv_client_command, .ClientView = ssv_client_view, .CustomizeEntity = ssv_customize,
        .WriteClientDatagram = ssv_datagram, .ClientUserText = ssv_client_text };
    ge = &ssv.ge;
    ssv.edicts[0].client = &ssv.seat;
    ssv.camera[0] = (vec3_t){ 256, 512, 0 }, ssv.camera[1] = (vec3_t){ -1024, 2048, 0 };
    ssv.seat.ps.vieworigin = ssv.camera[0];
    sv.state = ss_game, svs.num_clients = 2;
    SZ_Init(&sv.multicast, sv.multicast_buf, sizeof(sv.multicast_buf));
    FOR_LOOP(i, 2) {
        client_t *cl = &svs.clients[i];
        cl->state = cs_spawned, cl->playernum = 0, cl->lobby_slot = i, cl->edict = &ssv.edicts[0], cl->view = i;
        cl->netchan.remote_address.type = i ? NA_IP : NA_LOOPBACK;
        SZ_Init(&cl->netchan.message, cl->netchan.message_buf, MAX_MSGLEN);
    }
    NET_StringToAdr("192.168.7.9", PORT_SERVER, &svs.clients[1].netchan.remote_address);
}

/* The host's machine is view 0 of its player even when a guest has loaded sooner: the game has that view speak under the
 * player's name (G_ClientViewName) and skip a cinematic (player/g_cinematic_skip.c). The first machine to begin took it,
 * so such a guest went by the host's name and could skip the scene. Another player's machine is its own view 0. */
TEST(server_shared_seat_view, each_machine_on_a_seat_begins_as_a_view_of_its_own) {
    ssv_game();
    svs.num_clients = 3;
    FOR_LOOP(i, 3) svs.clients[i].state = cs_connected, svs.clients[i].view = 7, svs.clients[i].edict = NULL;
    svs.clients[2].playernum = 1;
    SV_Begin_f(&svs.clients[1], 1, (cstring_t[]){ "begin" });
    SV_Begin_f(&svs.clients[0], 1, (cstring_t[]){ "begin" });
    SV_Begin_f(&svs.clients[2], 1, (cstring_t[]){ "begin" });
    T_EQ(svs.clients[1].view, 1);
    T_EQ(svs.clients[0].view, 0);
    T_EQ(svs.clients[2].view, 0);
    T_EQ(ssv.begins, 3);
    /* each begin ran in its machine's view, so what the game sends at begin reaches that machine */
    T_EQ(ssv.events[0].view, 1);
    T_EQ(ssv.events[0].event, CLIENT_VIEW_ENTER);
    T_EQ(ssv.events[1].event, CLIENT_VIEW_EXIT);
    T_EQ(ssv.events[2].view, 0);
    T_EQ(ssv.events[2].event, CLIENT_VIEW_ENTER);
}

/* Two guests on a player the host does not play: nobody keeps view 0 free, so it is the first one's to begin. */
TEST(server_shared_seat_view, without_the_host_the_first_machine_to_begin_is_view_0) {
    ssv_game();
    svs.clients[0].netchan.remote_address = svs.clients[1].netchan.remote_address;
    FOR_LOOP(i, 2) svs.clients[i].state = cs_connected, svs.clients[i].view = 7, svs.clients[i].edict = NULL;
    SV_Begin_f(&svs.clients[1], 1, (cstring_t[]){ "begin" });
    SV_Begin_f(&svs.clients[0], 1, (cstring_t[]){ "begin" });
    T_EQ(svs.clients[1].view, 0);
    T_EQ(svs.clients[0].view, 1);
}

/* A client tells the player's preferences before "begin", in one message with it (client/cl_view.c, CL_SendBegin), and
 * they are its own view's already: the camera distance, the CustomKeys.txt, then every option. A connection was numbered
 * only at begin, so a guest's went to the host's view: one that kept its plans to itself (cl_share_plans 0) hid the
 * host's instead, and the first two, told in no view at all, stayed the host's until #3303. */
TEST(server_shared_seat_view, what_a_guest_says_before_begin_is_its_own_views) {
    client_t *guest = &svs.clients[1];
    uint8_t buf[128];
    sizeBuf_t msg;

    FOR_LOOP(first, 2) {
        ssv_game();
        guest->state = cs_connected, guest->view = 2 * first; /* a new connection's, then one it had on the map before */
        if (first) svs.clients[0].state = cs_connected; /* on this one the guest has loaded sooner than the host */
        SZ_Init(&msg, buf, sizeof(buf));
        MSG_WriteByte(&msg, clc_input);
        MSG_WriteInput(&msg, &(inputCmd_t){ .action = BZ_INPUT_CAMERA_PREFERENCE, .camera_preference = { 1650, 3000 } });
        MSG_WriteByte(&msg, clc_user_text), MSG_WriteLong(&msg, 1), MSG_WriteByte(&msg, ';');
        MSG_WriteByte(&msg, clc_stringcmd), MSG_WriteString(&msg, "userinfo cl_share_plans \"0\"");
        MSG_WriteByte(&msg, clc_stringcmd), MSG_WriteString(&msg, "begin");
        SV_ParseClientMessage(&msg, guest);
        T_EQ(guest->state, cs_spawned);
        T_EQ(guest->view, 1);
        T_EQ(ssv.input_view, 1);
        T_EQ(ssv.text_view, 1);
        T_EQ(ssv.command_view, 1);
        T_EQ(ssv.active, -1);
    }
}

/* A pan on the guest's machine reaches the game in the guest's view, and each snapshot carries its own machine's camera:
 * the host's view stays where the host left it. */
TEST(server_shared_seat_view, each_machine_pans_and_sees_its_own_camera) {
    uint8_t buf[64];
    sizeBuf_t msg;

    ssv_game();
    FOR_LOOP(i, 2) {
        SZ_Init(&msg, buf, sizeof(buf));
        MSG_WriteByte(&msg, clc_camera_position);
        MSG_WriteFloat(&msg, 128.0f), MSG_WriteFloat(&msg, 64.0f);
        SV_ParseClientMessage(&msg, &svs.clients[i]);
        T_EQ(ssv.input_view, (int32_t)i);
        T_EQ(ssv.active, -1); /* the game's own frame runs in no machine's view */
    }
    FOR_LOOP(i, 2) {
        SV_BuildClientFrame(&svs.clients[i]);
        T_EQ(svs.clients[i].frames[0].ps.vieworigin.x, ssv.camera[i].x);
        T_EQ(svs.clients[i].frames[0].ps.vieworigin.y, ssv.camera[i].y);
        T_EQ(ssv.active, -1);
    }
}

/* A machine's pointer reaches the game in that machine's view as well: the game keeps one for each of a player's
 * machines (player/g_ally_plans.c), and a guest's told in no view would move the host's. */
TEST(server_shared_seat_view, each_machine_tells_its_own_pointer) {
    uint8_t buf[64];
    sizeBuf_t msg;

    ssv_game();
    FOR_LOOP(i, 2) {
        SZ_Init(&msg, buf, sizeof(buf));
        MSG_WriteByte(&msg, clc_input);
        MSG_WriteInput(&msg, &(inputCmd_t){ .action = BZ_INPUT_POINTER, .pointer = { true, 128, 64 } });
        SV_ParseClientMessage(&msg, &svs.clients[i]);
        T_EQ(ssv.input_view, (int32_t)i);
        T_EQ(ssv.active, -1);
    }
}

/* What follows one machine's selection (its command card, its info panel) reaches that machine only; the player's own
 * messages still reach both. */
TEST(server_shared_seat_view, a_unicast_in_one_view_reaches_only_its_machine) {
    ssv_game();
    sizeBuf_t *const guest = Netchan_Reliable(&svs.clients[1].netchan); /* a HUD layer is resent until the guest has it */
    sv.defer_unicast = true;
    PF_UnicastView(&ssv.edicts[0], 1);
    MSG_WriteByte(&sv.multicast, svc_layout);
    PF_Unicast(&ssv.edicts[0]);
    T_EQ(svs.clients[0].netchan.message.cursize, 0);
    T_EQ(guest->cursize, 1);
    PF_UnicastView(&ssv.edicts[0], -1);
    MSG_WriteByte(&sv.multicast, svc_layout);
    PF_Unicast(&ssv.edicts[0]);
    T_EQ(svs.clients[0].netchan.message.cursize, 1);
    T_EQ(guest->cursize, 2); T_EQ(svs.clients[1].netchan.message.cursize, 0);
}

/* The guest leaving gives up its view only: the game keeps the player and the host's view. */
TEST(server_shared_seat_view, a_guest_leaving_gives_up_its_view) {
    ssv_game();
    SV_DropClient(&svs.clients[1]);
    T_EQ(ssv.disconnects, 0);
    T_EQ(ssv.num_events, 1);
    T_EQ(ssv.events[0].view, 1);
    T_EQ(ssv.events[0].event, CLIENT_VIEW_GONE);
}

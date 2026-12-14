/* test_server_shared_seat_sound.c — a unit's reply to one machine's click or order plays on that machine only (issue
 * #1391, the co-op campaign, docs/games/warcraft-3/coop-campaign.md). Owner sounds went to every connection of a shared
 * seat whatever view the game addressed (game_import.UnicastView), so both machines heard the guest's footman answer
 * the guest's click. An owner sound now follows the addressed view as a unicast does; with no view addressed (the
 * game's own: a unit trained, an error the mission raises) it still reaches both. */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "common/net.h"
#include "server/server.h"
#include "server/game.h"

static edict_t shs_edicts[4];
static gameClient_t shs_seat;
static struct game_export shs_ge;

/* Map player 0 played by the host (client 0, view 0) and a LAN guest (client 1, view 1). */
static void shs_game(void) {
    memset(&sv, 0, sizeof(sv)), memset(&svs, 0, sizeof(svs)), memset(shs_edicts, 0, sizeof(shs_edicts));
    memset(&shs_seat, 0, sizeof(shs_seat));
    shs_edicts[0].client = &shs_seat;
    shs_ge = (struct game_export){ .max_clients = 4, .edicts = shs_edicts, .edict_size = sizeof(edict_t), .num_edicts = 4, .max_edicts = 4 };
    ge = &shs_ge;
    sv.state = ss_game, svs.num_clients = 2;
    SZ_Init(&sv.multicast, sv.multicast_buf, sizeof(sv.multicast_buf));
    FOR_LOOP(i, 2) {
        client_t *cl = &svs.clients[i];
        cl->state = cs_spawned, cl->playernum = 0, cl->edict = &shs_edicts[0], cl->view = i;
        cl->netchan.remote_address.type = i ? NA_IP : NA_LOOPBACK;
        SZ_Init(&cl->netchan.message, cl->netchan.message_buf, MAX_MSGLEN);
    }
    NET_StringToAdr("192.168.7.9", PORT_SERVER, &svs.clients[1].netchan.remote_address);
}

TEST(server_shared_seat_sound, an_owner_sound_follows_the_addressed_view) {
    shs_game();
    shs_edicts[3].s.player = 0; /* the player's footman answering the guest's click */
    PF_UnicastView(&shs_edicts[0], 1);
    SV_StartSound(NULL, &shs_edicts[3], CHAN_VOICE | CHAN_OWNER, 118, 1, 0, 0);
    T_EQ(svs.clients[0].netchan.message.cursize, 0);
    T_ASSERT(svs.clients[1].netchan.message.cursize > 0);
    PF_UnicastView(&shs_edicts[0], 0); /* the host's click: the host's machine */
    SZ_Clear(&svs.clients[1].netchan.message);
    SV_StartSound(NULL, &shs_edicts[3], CHAN_VOICE | CHAN_OWNER, 118, 1, 0, 0);
    T_ASSERT(svs.clients[0].netchan.message.cursize > 0);
    T_EQ(svs.clients[1].netchan.message.cursize, 0);
    PF_UnicastView(&shs_edicts[0], -1); /* the game's own sound: both machines */
    SZ_Clear(&svs.clients[0].netchan.message);
    SV_StartSound(NULL, &shs_edicts[3], CHAN_VOICE | CHAN_OWNER, 118, 1, 0, 0);
    FOR_LOOP(i, 2) T_ASSERT(svs.clients[i].netchan.message.cursize > 0);
}

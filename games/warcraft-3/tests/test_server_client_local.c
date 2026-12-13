/* test_server_client_local.c — gi.ClientIsLocal names the player of the server's own (loopback) client from its connect
 * on, not only once it has spawned. A map script's first frames run before the host's client begins: Troll And Elves
 * asks for the host 0.01 s in (the GetHost game-cache idiom), and every lane answered "not the host" then, so the
 * host's store never landed and the map named nobody its map chooser. */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "server/server.h"

static struct game_export scl_ge;
static edict_t scl_edicts[4];

static edict_t *scl_client_entity(uint32_t playernum) { return playernum < 4 ? &scl_edicts[playernum] : NULL; }

/* Client 0 is the host's own, connected and not yet begun, its edict not assigned yet (signon assigns it), playing
 * player 2; client 1 is a guest on the network playing player 3. */
static void scl_setup(void) {
    memset(&svs, 0, sizeof(svs)), memset(&sv, 0, sizeof(sv));
    scl_ge = (struct game_export){ .ClientEntity = scl_client_entity };
    ge = &scl_ge;
    svs.num_clients = 2;
    svs.clients[0].state = cs_connected, svs.clients[0].playernum = 2;
    svs.clients[0].netchan.remote_address.type = NA_LOOPBACK;
    svs.clients[1].state = cs_spawned, svs.clients[1].playernum = 3, svs.clients[1].edict = &scl_edicts[3];
    svs.clients[1].netchan.remote_address.type = NA_IP;
}

TEST(server_client_local, the_hosts_player_is_local_before_its_client_begins) {
    scl_setup();
    T_ASSERT(SV_ClientIsLocal(&scl_edicts[2]));
    T_ASSERT(!SV_ClientIsLocal(&scl_edicts[3])); /* the guest's */
    T_ASSERT(!SV_ClientIsLocal(&scl_edicts[0])); /* a player nobody plays */
    T_ASSERT(!SV_ClientIsLocal(NULL));
    svs.clients[0].state = cs_spawned, svs.clients[0].edict = &scl_edicts[2];
    T_ASSERT(SV_ClientIsLocal(&scl_edicts[2]));
}

TEST(server_client_local, a_client_that_left_is_nobodys_host) {
    scl_setup();
    svs.clients[0].state = cs_zombie;
    T_ASSERT(!SV_ClientIsLocal(&scl_edicts[2]));
}

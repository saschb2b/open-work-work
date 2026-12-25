/* test_server_lossy_start.c - what a map change, a begin (#2997) and the running game (#3057) keep of a UDP guest that
 * loses packets (docs/architecture/lossy-start.md). The whole start and the clicks of a game, with each packet lost in
 * turn, run in test_map_launch_lan_loss.c; these are the rules they rest on. */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "../../../common/net.h"
#include "server/server.h"
#include "server/sv_reconnect.h"
#include "test_server_guest.h"

void test_client_stubs_clear_cvars(void);

static edict_t sls_edicts[4];
static gameClient_t sls_player;
static struct game_export sls_ge;
static struct { uint32_t notices, packets; } sls_sent;

static cstring_t sls_theme(cstring_t s) { return s; }

static void sls_hook(NETSOURCE netsrc, int length, void const *data, netadr_t to) {
    (void)netsrc, (void)to;
    sls_sent.packets++;
    if (length > 18 && !memcmp(data, "\xff\xff\xff\xff" "client_connect", 18)) sls_sent.notices++;
}

/* A running game with one UDP guest, heard from 30 times and sent 50 packets. */
static client_t *sls_game(void) {
    client_t *cl = &svs.clients[0];
    test_client_stubs_clear_cvars();
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    memset(sls_edicts, 0, sizeof(sls_edicts)); memset(&sls_sent, 0, sizeof(sls_sent));
    sls_ge = (struct game_export){ .max_clients = 4, .max_edicts = 4, .num_edicts = 4, .edict_size = sizeof(edict_t),
                                   .edicts = sls_edicts, .GetThemeValue = sls_theme };
    ge = &sls_ge;
    SZ_Init(&sv.multicast, sv.multicast_buf, sizeof(sv.multicast_buf));
    sv.state = ss_game, svs.num_clients = 1, svs.realtime = 5000;
    sls_edicts[0].client = &sls_player;
    cl->state = cs_spawned, cl->edict = &sls_edicts[0];
    cl->netchan.remote_address = (netadr_t){ .type = NA_IP, .ip = { 127, 0, 0, 1 }, .port = 7 };
    SZ_Init(&cl->netchan.message, cl->netchan.message_buf, MAX_MSGLEN);
    cl->netchan.incoming_sequence = 30, cl->netchan.outgoing_sequence = 50;
    NET_SetPacketHook(sls_hook);
    return cl;
}

static void sls_end(void) {
    NET_SetPacketHook(NULL);
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    ge = NULL;
}

/* A bare packet with these numbers reaches the host's channel; whether it was taken. */
static bool sls_packet(struct netchan *chan, uint32_t sequence, uint32_t ack) {
    uint8_t data[NETCHAN_HEADER_SIZE];
    sizeBuf_t pkt = { .data = data, .maxsize = sizeof(data) };
    MSG_WriteLong(&pkt, (int)sequence), MSG_WriteLong(&pkt, (int)ack);
    return Netchan_Process(chan, &pkt);
}

/* After a map change the host's numbers go on and the guest's start again at 1. A guest that lost the notice answers
 * the new session with its old numbers; it was taken for one that had started again, and was never told. */
TEST(server_lossy_start, a_guest_that_missed_the_restart_is_told_from_one_that_heard_it) {
    client_t *cl = sls_game();
    struct netchan *chan = &cl->netchan;
    Netchan_Restart(chan, 50, 30);
    chan->outgoing_sequence = 53; /* three packets of the new session are out */
    T_ASSERT(!sls_packet(chan, 31, 50)); /* sent before it heard anything new: stale, and no proof of a lost notice */
    T_ASSERT(!chan->peer_behind);
    T_ASSERT(!sls_packet(chan, 32, 52)); /* it has the new session's packets and still counts on from the old one */
    T_ASSERT(chan->peer_behind);
    T_EQ(chan->incoming_sequence, 0);
    chan->peer_behind = false;
    T_ASSERT(sls_packet(chan, 1, 0)); /* its "new", sent as the notice arrived */
    T_ASSERT(sls_packet(chan, 2, 53));
    T_ASSERT(sls_packet(chan, 40, 53)); /* a long session passes the old number with nothing to tell */
    T_ASSERT(!chan->peer_behind);
    Netchan_Reset(chan);
    chan->outgoing_sequence = 3;
    T_ASSERT(sls_packet(chan, 40, 2)); /* a channel nobody restarted has no old session */
    sls_end();
}

/* Two map changes while the guest heard nothing: it is still at the first session's number, which the second save
 * must keep. The notice goes once with the change, again for a packet of a guest that missed it, and then at most
 * once a BZ_RESTART_NOTICE_MSEC, so a notice on its way is not overtaken by five more. */
TEST(server_lossy_start, a_notice_is_repeated_and_survives_a_second_map_change) {
    savedLobbyClient_t saved;
    client_t *cl = sls_game();
    SV_SaveClient(&saved, 0);
    T_EQ(saved.incoming, 30); T_EQ(saved.sequence, 50);
    SV_RestoreLobbyClients(&saved, 1);
    T_EQ(sls_sent.notices, 1);
    cl->netchan.outgoing_sequence = 55;
    SV_SaveClient(&saved, 0);
    T_EQ(saved.incoming, 30); T_EQ(saved.sequence, 55);
    SV_RestoreLobbyClients(&saved, 1);
    T_EQ(sls_sent.notices, 2);
    cl->netchan.outgoing_sequence = 56;
    T_ASSERT(!sls_packet(&cl->netchan, 33, 56)); T_ASSERT(cl->netchan.peer_behind);
    SV_AnnounceRestart(cl); /* a moment after the change: the first notice may still come */
    T_EQ(sls_sent.notices, 2); T_ASSERT(!cl->netchan.peer_behind);
    svs.realtime += BZ_RESTART_NOTICE_MSEC;
    SV_AnnounceRestart(cl), SV_AnnounceRestart(cl);
    T_EQ(sls_sent.notices, 3);
    sls_end();
}

/* The HUD a begin authors is resent until the guest has it. What the game sends meanwhile goes behind it: in the
 * unreliable message it arrived first, and the resend put the older layer back over it. */
TEST(server_lossy_start, a_newer_hud_waits_behind_the_one_of_the_begin) {
    client_t *cl = sls_game();
    struct netchan *chan = &cl->netchan;
    sizeBuf_t *reliable = Netchan_Reliable(chan);
    sv.defer_unicast = true;
    MSG_WriteByte(&sv.multicast, 'A'), PF_Unicast(cl->edict);
    T_EQ(chan->message.cursize, 1);
    SV_StartBurst(cl);
    T_EQ(chan->message.cursize, 0); T_EQ(reliable->cursize, 1);
    Netchan_Transmit(NS_SERVER, chan);
    T_EQ(chan->inflight_length, 1);
    MSG_WriteByte(&sv.multicast, 'B'), PF_Unicast(cl->edict);
    T_EQ(chan->message.cursize, 0); T_EQ(reliable->cursize, 1);
    Netchan_Transmit(NS_SERVER, chan);
    T_EQ(chan->inflight_length, 1); T_EQ(chan->inflight_buf[0], 'A'); /* still the first one on its way */
    test_guest_packet(cl, NULL);
    Netchan_Transmit(NS_SERVER, chan);
    T_EQ(chan->inflight_length, 1); T_EQ(chan->inflight_buf[0], 'B');
    test_guest_packet(cl, NULL);
    MSG_WriteByte(&sv.multicast, 'C'), PF_Unicast(cl->edict); /* the burst is in: as any frame's message again */
    T_EQ(chan->message.cursize, 1); T_EQ(reliable->cursize, 0); T_ASSERT(!cl->start_burst);
    sls_end();
}

/* What the guest shows until the next of its kind is resent: with its packet lost it kept the command card of the unit
 * before (#3057). An effect or a sound is over by then, and the fog and the Hero buttons' bars are told again anyway. */
TEST(server_lossy_start, what_lasts_is_resent_and_what_passes_is_not) {
    static uint8_t const lasting[] = { svc_layout, svc_window, svc_set_selection, svc_cursor, svc_cursor_splat,
                                       svc_console_print, svc_music, svc_sound_bus_gain, svc_ground_image };
    static uint8_t const passing[] = { svc_sound, svc_sound_control, svc_minimap_ping, svc_fogofwar, svc_ui_entity_stats };
    client_t *cl = sls_game();
    sizeBuf_t *reliable = Netchan_Reliable(&cl->netchan), *message = &cl->netchan.message;
    sv.defer_unicast = true;
    FOR_LOOP(i, sizeof(lasting)) {
        MSG_WriteByte(&sv.multicast, lasting[i]), PF_Unicast(cl->edict);
        T_EQ(reliable->cursize, i + 1); T_EQ(message->cursize, 0);
    }
    SZ_Clear(reliable);
    FOR_LOOP(i, sizeof(passing)) {
        MSG_WriteByte(&sv.multicast, passing[i]), PF_Unicast(cl->edict);
        T_EQ(reliable->cursize, 0); T_EQ(message->cursize, i + 1);
    }
    SZ_Clear(message);
    T_EQ(sv.answers, 1); /* the first client is owed the packet */
    /* To everyone alike, and a floating text hangs over the map for as long as the script leaves it there. */
    MSG_WriteByte(&sv.multicast, svc_temp_entity), MSG_WriteByte(&sv.multicast, TE_TEXT_TAG), SV_Multicast(NULL, MULTICAST_ALL);
    T_EQ(reliable->cursize, 2); T_EQ(message->cursize, 0);
    MSG_WriteByte(&sv.multicast, svc_temp_entity), MSG_WriteByte(&sv.multicast, TE_MISSILE), SV_Multicast(NULL, MULTICAST_ALL);
    T_EQ(reliable->cursize, 2); T_EQ(message->cursize, 2);
    SZ_Clear(reliable), SZ_Clear(message);
    cl->state = cs_connected; /* its map is loading: the stream is for its pages, and the begin writes the whole HUD */
    MSG_WriteByte(&sv.multicast, svc_layout), SV_Multicast(NULL, MULTICAST_ALL);
    T_EQ(reliable->cursize, 0); T_EQ(message->cursize, 1);
    cl->state = cs_spawned, cl->netchan.remote_address.type = NA_EOS; /* loses nothing */
    MSG_WriteByte(&sv.multicast, svc_layout), PF_Unicast(cl->edict);
    T_EQ(reliable->cursize, 0); T_EQ(message->cursize, 2);
    sls_end();
}

/* A layer names its images by number, so a name set just before goes in front of it, also behind more HUD than a datagram
 * holds. It was left for the next frame then, and the guest drew the layer without its image until something changed it. */
TEST(server_lossy_start, a_name_goes_in_front_of_the_layer_that_shows_it) {
    client_t *cl = sls_game();
    sizeBuf_t *reliable = Netchan_Reliable(&cl->netchan);
    sv.defer_unicast = true;
    cl->netchan.inflight_length = 1; /* the batch before is on its way, so all of this waits */
    FOR_LOOP(i, NETCHAN_DATAGRAM_SIZE) MSG_WriteByte(&sv.multicast, svc_layout);
    PF_Unicast(cl->edict);
    strlcpy(sv.configstrings[CS_IMAGES + 1], "Icon.blp", sizeof(sv.configstrings[0])), sv.strings_synced = false;
    MSG_WriteByte(&sv.multicast, svc_layout), PF_Unicast(cl->edict);
    T_EQ(reliable->cursize, NETCHAN_DATAGRAM_SIZE + SV_ConfigStringWireSize(CS_IMAGES + 1) + 1);
    T_EQ(reliable->data[NETCHAN_DATAGRAM_SIZE], svc_configstring);
    T_EQ(reliable->data[reliable->cursize - 1], svc_layout);
    T_ASSERT(sv.syncstrings[CS_IMAGES + 1]);
    sls_end();
}

/* A stream without room keeps what it holds, and the new message goes out once: overflowing it dropped both. */
TEST(server_lossy_start, a_full_reliable_stream_leaves_the_message_unreliable) {
    client_t *cl = sls_game();
    sizeBuf_t *reliable = Netchan_Reliable(&cl->netchan);
    reliable->cursize = reliable->maxsize - 1;
    MSG_WriteShort(&cl->netchan.message, 1);
    T_ASSERT(!Netchan_MessageToReliable(&cl->netchan));
    T_EQ(reliable->cursize, reliable->maxsize - 1); T_ASSERT(!reliable->overflowed);
    T_EQ(cl->netchan.message.cursize, 2);
    cl->start_burst = true;
    T_ASSERT(SV_GameMessage(cl, 1) == reliable); T_ASSERT(SV_GameMessage(cl, 2) == &cl->netchan.message);
    cl->netchan.remote_address.type = NA_EOS; /* loses nothing: everything stays in the message */
    reliable->cursize = 0;
    T_ASSERT(Netchan_MessageToReliable(&cl->netchan));
    T_EQ(reliable->cursize, 0); T_EQ(cl->netchan.message.cursize, 2);
    sls_end();
}

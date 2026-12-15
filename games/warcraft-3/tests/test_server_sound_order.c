#include "client/client.h"
#include "server/server.h"
#include "test.h"

static edict_t sso_player;
static struct game_export sso_game;
static uint8_t sso_packet[MAX_MSGLEN];
static struct netchan sso_peer;
extern uint32_t test_sound_packets;
extern soundPlayback_t test_sound_playback;

static cstring_t sso_theme(cstring_t text) { return text; }

static client_t *sso_setup(netadrtype_t transport) {
    memset(&svs, 0, sizeof(svs));
    memset(&sv, 0, sizeof(sv));
    sso_player = (edict_t){0};
    sso_game = (struct game_export){ .edicts = &sso_player, .edict_size = sizeof(sso_player), .GetThemeValue = sso_theme };
    ge = &sso_game;
    sv.state = ss_game;
    SZ_Init(&sv.multicast, sv.multicast_buf, sizeof(sv.multicast_buf));
    svs.num_clients = 1;
    client_t *client = &svs.clients[0];
    client->state = cs_spawned;
    client->edict = &sso_player;
    client->netchan.remote_address.type = transport;
    SZ_Init(&client->netchan.message, client->netchan.message_buf, sizeof(client->netchan.message_buf));
    cl.refresh_prepped = false;
    return client;
}

static void sso_expect_play(sizeBuf_t *msg, uint32_t index, cstring_t path) {
    uint32_t const played = test_sound_packets;
    cl.configstrings[CS_SOUNDS + index][0] = '\0';
    CL_ParseServerMessage(msg);
    T_STREQ(cl.configstrings[CS_SOUNDS + index], path);
    T_EQ(test_sound_packets, played + 1);
}

TEST(server_sound_order, immediate_script_sound_carries_its_new_path) {
    cstring_t const path = "Sound\\Test\\new-broadcast.wav";
    sizeBuf_t msg = { .data = sso_packet, .maxsize = sizeof(sso_packet) };
    netadr_t from;
    sso_setup(NA_LOOPBACK);
    NET_Config(false);
    NET_ClearLoopPackets(NS_CLIENT);
    uint32_t const index = SV_SoundIndex(path);
    T_ASSERT(index > 0);
    T_ASSERT(!sv.syncstrings[CS_SOUNDS + index]);

    SV_StartSound(NULL, NULL, CHAN_RELIABLE, index, 1, 0, 0);
    T_ASSERT(NET_GetPacket(NS_CLIENT, &from, &msg) > 0);
    sso_expect_play(&msg, index, path);
    T_ASSERT(!sv.syncstrings[CS_SOUNDS + index]); /* Other clients still need normal configstring publication. */
}

TEST(server_sound_order, immediate_owner_sound_carries_its_new_aliased_path) {
    cstring_t const path = "Sound\\Test\\new-owner.wav";
    sizeBuf_t msg = { .data = sso_packet, .maxsize = sizeof(sso_packet) };
    netadr_t from;
    sso_setup(NA_LOOPBACK);
    NET_Config(false);
    NET_ClearLoopPackets(NS_CLIENT);
    uint32_t const index = SV_SoundIndexAlias(path, "Test label");
    T_ASSERT(index > 0);

    SV_StartSound(NULL, &sso_player, CHAN_OWNER | CHAN_RELIABLE, index, 1, 0, 0);
    T_ASSERT(NET_GetPacket(NS_CLIENT, &from, &msg) > 0);
    sso_expect_play(&msg, index, path);
}

TEST(server_sound_order, tagged_start_carries_its_file_and_control_identity) {
    cstring_t const path = "Sound\\Test\\new-playback.wav";
    sizeBuf_t msg = { .data = sso_packet, .maxsize = sizeof(sso_packet) };
    netadr_t from;
    sso_setup(NA_LOOPBACK);
    NET_Config(false);
    NET_ClearLoopPackets(NS_CLIENT);
    uint32_t const index = SV_SoundIndex(path);
    soundPlayback_t playback = { 0, 3, 0.5f, SOUND_PLAYBACK_LOOP };
    T_ASSERT(index > 0);
    SV_StartSoundPlayback(NULL, NULL, CHAN_RELIABLE, index, 1, 0, 0, NULL, &playback);
    T_ASSERT(playback.group > 0);
    T_ASSERT(NET_GetPacket(NS_CLIENT, &from, &msg) > 0);
    sso_expect_play(&msg, index, path);
    T_EQ(test_sound_playback.group, playback.group);
    T_EQ(test_sound_playback.sequence, playback.sequence);
    T_EQ(test_sound_playback.flags, playback.flags);
    T_FEQ(test_sound_playback.rate, playback.rate, 0.0001f);
}

TEST(server_sound_order, queued_configstring_cannot_lag_its_udp_sound) {
    cstring_t const path = "Sound\\Test\\new-udp.wav";
    client_t *client = sso_setup(NA_IP);
    sizeBuf_t msg = { .data = sso_packet, .maxsize = sizeof(sso_packet) };
    sso_peer = (struct netchan){0};
    sso_peer.remote_address.type = NA_IP;
    uint32_t const index = SV_SoundIndex(path);
    T_ASSERT(index > 0);

    /* A reliable batch is still in flight, so even a queued configstring can't go in the next datagram. */
    MSG_WriteByte(Netchan_Reliable(&client->netchan), svc_nop);
    T_ASSERT(Netchan_BuildPacket(&client->netchan, sso_packet, sizeof(sso_packet)) > 0);
    SV_QueuePendingConfigStrings();
    T_ASSERT(sv.syncstrings[CS_SOUNDS + index]);
    T_ASSERT(Netchan_Reliable(&client->netchan)->cursize > 0);
    SV_StartSound(NULL, NULL, CHAN_AUTO, index, 1, 0, 0);
    msg.cursize = Netchan_BuildPacket(&client->netchan, sso_packet, sizeof(sso_packet));

    T_ASSERT(Netchan_Process(&sso_peer, &msg));
    sso_expect_play(&msg, index, path);
    T_ASSERT(Netchan_Reliable(&client->netchan)->cursize > 0);
}

TEST(server_sound_order, a_sound_known_from_signon_uses_its_existing_index) {
    client_t *client = sso_setup(NA_LOOPBACK);
    sv.state = ss_loading;
    uint32_t const index = SV_SoundIndex("Sound\\Test\\preloaded.wav");
    sv.state = ss_game;
    T_ASSERT(sv.syncstrings[CS_SOUNDS + index]);

    SV_StartSound(NULL, NULL, CHAN_AUTO, index, 1, 1, 0);
    sizeBuf_t *msg = &client->netchan.message;
    T_EQ(MSG_ReadByte(msg), svc_sound);
    T_EQ(MSG_ReadByte(msg), 0);
    T_EQ(MSG_ReadShort(msg), index);
    T_EQ(msg->readcount, msg->cursize);
}

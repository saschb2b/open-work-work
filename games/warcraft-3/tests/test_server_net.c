#include <zlib.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <fcntl.h>
#include <sys/stat.h>

#include "test.h"

#include "common/shared.h"
#include "../../../common/net.h"
#include "../../../common/online_packet.h"
#include "../../../client/client.h"
#include "server/server.h"
#include "common/server_api.h"
#include "test_server_guest.h"

void test_client_stubs_init(void);
void test_client_stubs_clear_cvars(void);
void test_client_stubs_set_cvar(cstring_t name, cstring_t value);
void test_client_stubs_set_world_bounds(box2_t bounds);
struct game_import gi;
static uint32_t map_defer_count;
static uint32_t cm_loading_frame_calls;
static bool cm_loading;
static uint32_t session_map_loads;
static bool session_queue_from_load, session_fail_load;
void Cbuf_CopyToDefer(void) { T_EQ(sv.state, ss_game); map_defer_count++; }

/* External symbols referenced by sv_init.c but unused in these tests. */
void SV_InitGameProgs(void) {}
void Com_PumpMapPresentation(void) {
    if (cm_loading && !Cvar_Integer("dedicated", 0)) cm_loading_frame_calls++;
}
void Com_CommitLocalCheckpoint(cstring_t name) { (void)name; }
void SV_ClearWorld(void) {}
void CM_LoadMap(cstring_t mapFilename, cmLoadYield_t yield) {
    (void)mapFilename;
    cm_loading = true; yield(); cm_loading = false;
}
uint32_t CM_GetMapChecksum(void) { return 0x1234; }
doodad_t *CM_GetDoodads(void) { return NULL; }
static mapInfo_t *test_mapinfo;
mapInfo_t const *CM_GetMapInfo(void) { return test_mapinfo; }
float CM_GetHeightAtPoint(float x, float y) { (void)x; (void)y; return 0.0f; }
vec2_t CM_GetNormalizedMapPosition(float x, float y) { return (vec2_t){ x, y }; }
vec2_t CM_GetDenormalizedMapPosition(float x, float y) { return (vec2_t){ x, y }; }
/* CM_GetWorldBounds lives in test_client_stubs.c so net and server tests share one map box. */
handle_t FS_FindFirstFile(cstring_t mask, sfileFindData_t *findData) {
    (void)mask;
    (void)findData;
    return NULL;
}
bool FS_FindNextFile(handle_t find, sfileFindData_t *findData) {
    (void)find;
    (void)findData;
    return false;
}
bool FS_FindClose(handle_t find) {
    (void)find;
    return true;
}

static void test_run_frame(void) {
}
static void test_paused_frame(uint32_t msec) { (void)msec; }

static cstring_t test_theme_value(cstring_t filename) {
    return filename;
}

static handle_t test_mem_alloc(long size) {
    return MemAlloc(size);
}

static void test_mem_free(handle_t mem) {
    MemFree(mem);
}

static int test_model_index(cstring_t name) {
    (void)name;
    return 0;
}

static void test_customize_entity(uint32_t player, edict_t const *ent, entityState_t *state) {
    (void)player; (void)ent; (void)state;
}

static bool test_snapshot_priority_entity(uint32_t player, edict_t const *ent) {
    (void)player;
    return ent && ent->s.class_id == MAKEFOURCC('m', 'm', 'c', 't');
}

static int test_image_index(cstring_t name) {
    (void)name;
    return 0;
}

static int test_font_index(cstring_t name, uint32_t fontSize) {
    (void)name;
    (void)fontSize;
    return 0;
}

static int test_register_media(gameMediaRequest_t const *request) {
    switch (request->kind) {
    case GAME_MEDIA_MODEL: return test_model_index(request->name);
    case GAME_MEDIA_IMAGE: return test_image_index(request->name);
    case GAME_MEDIA_FONT: return test_font_index(request->name, request->font_size);
    default: return 0;
    }
}

static void reset_test_gi(void) {
    gi.RegisterMedia = test_register_media;
    memset(&gi, 0, sizeof(gi));
    gi.MemAlloc = test_mem_alloc;
    gi.MemFree = test_mem_free;
    gi.ClearWorld = SV_ClearWorld;
    gi.ApplyLobbySettings = SV_ApplyLobbySettings;
}

TEST(server_net, pause_publishes_client_render_state) {
    test_client_stubs_clear_cvars();
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    SV_SetPaused(true);
    T_ASSERT(sv.paused); T_EQ(Cvar_Integer("paused", 0), 1);
    SV_SetPaused(false);
    T_ASSERT(!sv.paused); T_EQ(Cvar_Integer("paused", 1), 0);
}

TEST(server_net, scheduler_clamps_multi_tick_wall_clock_backlog) {
    T_EQ(SV_ClampSimulationDeadline(3602, 0), 3602);
    T_EQ(SV_ClampSimulationDeadline(220, 100), 220);
    T_EQ(SV_ClampSimulationDeadline(200, 100), 100);
    T_EQ(SV_ClampSimulationDeadline(180, 100), 100);
}

static uint32_t test_speed_frames;
static void test_speed_run_frame(void) { test_speed_frames++; }

/* SV_Frame paces simulation ticks by CS_TICK_MSEC (167 ms Slow, 125 ms Normal, 100 ms Fast), and SV_LobbySetConfig
 * updates sv_game_speed so the lobby's speed reaches game startup (issue #308). */
TEST(server_net, tick_msec_configstring_scales_server_frame_rate_and_lobby_speed) {
    struct game_export speed_ge = { .RunFrame = test_speed_run_frame };
    struct game_export *saved_ge = ge;

    test_client_stubs_clear_cvars();
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    svs.initialized = true;
    sv.state = ss_game;
    ge = &speed_ge;

    /* Normal (0.8x = 125 ms/tick): 1000 real ms advances 8 ticks (800 ms of game time). */
    snprintf(sv.configstrings[CS_TICK_MSEC], sizeof(sv.configstrings[CS_TICK_MSEC]), "125");
    test_speed_frames = 0; sv.framenum = 0; sv.time = 0; svs.realtime = 0; sv.next_frame_msec = 125;
    FOR_LOOP(i, 40) SV_Frame(25);
    T_EQ(test_speed_frames, 8u);
    T_EQ(sv.time, 800u);

    /* Fast (1.0x = 100 ms/tick): 1000 real ms advances 10 ticks (1000 ms of game time). */
    snprintf(sv.configstrings[CS_TICK_MSEC], sizeof(sv.configstrings[CS_TICK_MSEC]), "100");
    test_speed_frames = 0; sv.framenum = 0; sv.time = 0; svs.realtime = 0; sv.next_frame_msec = 100;
    FOR_LOOP(i, 40) SV_Frame(25);
    T_EQ(test_speed_frames, 10u);
    T_EQ(sv.time, 1000u);

    /* Slow (0.6x = 167 ms/tick): 1002 real ms advances 6 ticks (600 ms of game time). */
    snprintf(sv.configstrings[CS_TICK_MSEC], sizeof(sv.configstrings[CS_TICK_MSEC]), "167");
    test_speed_frames = 0; sv.framenum = 0; sv.time = 0; svs.realtime = 0; sv.next_frame_msec = 167;
    FOR_LOOP(i, 1002) SV_Frame(1);
    T_EQ(test_speed_frames, 6u);
    T_EQ(sv.time, 600u);

    /* SV_LobbySetConfig propagates the lobby's chosen speed into sv_game_speed for G_GameSpeedInitMap. */
    svs.lobby.active = true;
    SV_LobbySetConfig(1, 2, "SpeedMap");
    T_EQ(svs.lobby.game_speed, 1u);
    T_EQ(Cvar_Integer("sv_game_speed", 2), 1);

    test_client_stubs_clear_cvars();
    ge = saved_ge;
}

void SV_HandleUnitUIRequest(client_t *client, sizeBuf_t *msg) { (void)client; (void)msg; }

static struct game_export test_ge;
static edict_t test_edicts[MAX_CLIENT_ENTITIES];
static edict_t *test_client_entity(uint32_t playernum) {
    if (playernum) FOR_LOOP(i, MAX_PLAYERS) {
        if (test_edicts[i].client && test_edicts[i].client->ps.number == playernum) return &test_edicts[i];
    }
    return &test_edicts[playernum];
}
static uint32_t test_game_shutdowns;
static uint32_t test_camera_calls;
static edict_t *test_camera_ent;
static vec2_t test_camera_pos;
static inputCmd_t test_camera_cmd;

static void test_set_camera(edict_t *ent, inputCmd_t const *cmd) {
    test_camera_calls++; test_camera_ent = ent; test_camera_cmd = *cmd;
    if (cmd->action == BZ_INPUT_FOCUS) test_camera_pos = cmd->focus;
}

static uint32_t test_disconnect_calls;
static edict_t *test_disconnect_ent;
static void test_client_disconnect(edict_t *ent) { test_disconnect_calls++; test_disconnect_ent = ent; }
static uint32_t test_begin_calls;
static void test_client_begin(edict_t *ent) { (void)ent; test_begin_calls++; }
static uint32_t test_connection_calls[PLAYER_CONNECTION_GONE + 1], test_connection_player, test_connection_hold;
static void test_player_connection(uint32_t player, playerConnection_t state, uint32_t hold_minutes) {
    test_connection_calls[state]++;
    test_connection_player = player;
    test_connection_hold = hold_minutes;
}
/* These games take no late observer (test_server_observer_join.c has one that does). */
static bool test_observer_seat(uint32_t player, cstring_t name, uint32_t *delay) { (void)player, (void)name, (void)delay; return false; }

static void test_spawn_entities(void);

static bool test_prepare_map(cstring_t filename) {
    (void)filename;
    SV_ModelIndex("Loading.mdx");
    SV_ImageIndex("Loading.blp");
    SV_FontIndex("Loading.ttf", 18);
    MSG_WriteByte(&sv.multicast, svc_layout);
    MSG_WriteByte(&sv.multicast, LAYER_LOADING);
    MSG_WriteLong(&sv.multicast, 0); MSG_WriteShort(&sv.multicast, 0);
    return true;
}

static bool test_load_map(cstring_t mapFilename, mapLoadYield_t yield) {
    T_ASSERT(sv.loading.cursize);
    session_map_loads++;
    if (session_queue_from_load) {
        session_queue_from_load = false;
        SV_RequestSession(SESSION_LEVEL, "Next.w3m");
    }
    if (session_fail_load) return false;
    SV_ModelIndex("World.mdx");
    CM_LoadMap(mapFilename, yield);
    SV_ApplyLobbySettings((mapInfo_t *)CM_GetMapInfo());
    SV_ClearWorld();
    test_spawn_entities();
    return true;
}

static void test_spawn_entities(void) {
}

static void test_game_shutdown(void) {
    test_game_shutdowns++;
}

/* A replay STATE holds no state of the test game's own (game_export.WritePlayerState). */
static void test_write_player_state(edict_t *ent) { (void)ent; }

static uint32_t test_write_client_datagram(edict_t *ent, uint8_t *data, uint32_t size) {
    (void)ent;
    if (size < sizeof(uint16_t)) return 0;
    memset(data, 0, sizeof(uint16_t));
    return sizeof(uint16_t);
}

static void reset_server_state(int max_players) {
    SAFE_DELETE(sv.loading.data, MemFree);
    memset(&sv, 0, sizeof(sv));
    memset(&svs, 0, sizeof(svs));
    memset(&test_ge, 0, sizeof(test_ge));
    memset(test_edicts, 0, sizeof(test_edicts));
    test_game_shutdowns = 0;
    /* A packet a test left queued was read by the next test in place of its own (issue #439). */
    NET_ClearLoopPackets(NS_CLIENT); NET_ClearLoopPackets(NS_SERVER);
    SV_ClearSessionRequests();
    session_map_loads = 0;
    session_queue_from_load = session_fail_load = false;
    test_mapinfo = NULL;
    test_client_stubs_set_world_bounds((box2_t){
        .min = { 0, 0 },
        .max = { TILE_SIZE * 4.0f, TILE_SIZE * 3.0f },
    });
    SZ_Init(&sv.multicast, sv.multicast_buf, sizeof(sv.multicast_buf));
    test_ge.max_clients = max_players;
    test_ge.max_edicts = MAX_CLIENT_ENTITIES;
    test_ge.edict_size = sizeof(edict_t);
    test_ge.edicts = test_edicts;
    test_ge.num_edicts = max_players;
    test_ge.RunFrame = test_run_frame;
    test_ge.PausedFrame = test_paused_frame;
    test_ge.ClientEntity = test_client_entity;
    test_ge.ClientInput = test_set_camera;
    test_ge.GetThemeValue = test_theme_value;
    test_ge.PrepareMap = test_prepare_map;
    test_ge.LoadMap = test_load_map;
    test_ge.GetWorldBounds = CM_GetWorldBounds;
    test_ge.Shutdown = test_game_shutdown;
    test_ge.ClientDisconnect = test_client_disconnect;
    test_disconnect_calls = 0; test_disconnect_ent = NULL;
    test_ge.ClientBegin = test_client_begin;
    test_begin_calls = 0;
    test_ge.PlayerConnection = test_player_connection;
    memset(test_connection_calls, 0, sizeof(test_connection_calls));
    test_connection_player = test_connection_hold = MAX_PLAYERS;
    test_ge.ObserverSeat = test_observer_seat;
    test_ge.CustomizeEntity = test_customize_entity;
    test_ge.WriteClientDatagram = test_write_client_datagram;
    test_ge.WritePlayerState = test_write_player_state;
    ge = &test_ge;
    reset_test_gi();
}

TEST(server_net, local_worker_requires_current_spawned_loopback_client) {
    reset_server_state(2);
    svs.num_clients = 2;
    sv.state = ss_loading;
    svs.clients[0].state = cs_spawned;
    svs.clients[0].netchan.remote_address.type = NA_LOOPBACK;
    T_ASSERT(!SV_LocalClientReadyForWorker());

    sv.state = ss_game;
    svs.clients[0].state = cs_connected;
    T_ASSERT(!SV_LocalClientReadyForWorker());
    svs.clients[0].state = cs_spawned;
    T_ASSERT(SV_LocalClientReadyForWorker());
    svs.clients[0].state = cs_connected;
    T_ASSERT(!SV_LocalClientReadyForWorker());

    svs.clients[1].state = cs_spawned;
    svs.clients[1].netchan.remote_address.type = NA_IP;
    T_ASSERT(!SV_LocalClientReadyForWorker());
    svs.clients[1].netchan.remote_address.type = NA_LOOPBACK;
    T_ASSERT(SV_LocalClientReadyForWorker());
    sv.state = ss_lobby;
    T_ASSERT(!SV_LocalClientReadyForWorker());
}

/* The client thread's calls into the server wait for a running server-thread frame first (common/main.c). */
TEST(server_net, main_thread_server_entry_points_wait_for_the_server_thread) {
    extern uint32_t test_server_thread_joins;
    reset_server_state(1);
    sv.state = ss_game;
    test_server_thread_joins = 0;
    SV_SetPaused(true);
    T_EQ(test_server_thread_joins, 1u);
    SV_SetPaused(false);
    SV_RequestSession(SESSION_LOAD, "test-save");
    SV_Shutdown();
    T_EQ(test_server_thread_joins, 4u);
}

TEST(server_net, ready_wait_keeps_handshake_alive_without_advancing_simulation) {
    NET_Shutdown(); reset_server_state(1);
    test_client_stubs_set_cvar("sv_wait_for_begin", "1");
    sv.state = ss_game;
    SV_ClientConnect();
    T_EQ(svs.clients[0].state, cs_connected);
    FOR_LOOP(i, 3) {
        SV_Frame(1000);
        T_EQ(sv.time, 0); T_EQ(sv.framenum, 0);
        T_EQ(sv.next_frame_msec, svs.realtime);
    }
    test_client_stubs_set_cvar("sv_wait_for_begin", "0");
    SV_Shutdown(); NET_Shutdown();
}

/* A host on loopback and a guest over LAN: the host loads first, but nobody plays until the guest is in too. */
static void loading_gate_two_players(void) {
    NET_Shutdown(); reset_server_state(2);
    test_client_stubs_set_cvar("sv_wait_for_begin", "0");
    sv.state = ss_game;
    SV_ClientConnect(); /* slot 0, loopback host */
    svs.num_clients = 2;
    memset(&svs.clients[1], 0, sizeof(svs.clients[1]));
    svs.clients[1].state = cs_connected;
    svs.clients[1].lastframe = (uint32_t)-1;
    svs.clients[1].netchan.remote_address.type = NA_IP;
    SZ_Init(&svs.clients[1].netchan.message, svs.clients[1].netchan.message_buf, MAX_MSGLEN);
    svs.clients[0].state = cs_spawned; /* the host has loaded */
}

TEST(server_net, multiplayer_start_waits_until_every_player_has_loaded) {
    loading_gate_two_players();
    FOR_LOOP(i, 3) {
        SV_Frame(1000);
        T_EQ(sv.framenum, 0);            /* no simulation while the guest loads */
        T_ASSERT(sv.loading_hold);       /* and no snapshot: the host stays on its loading screen */
        T_EQ(svs.clients[0].built_frames, 0);
    }
    svs.clients[1].state = cs_spawned; /* the guest sent begin */
    T_ASSERT(!SV_HoldForLoadingPlayers());
    T_ASSERT(sv.loading_released);
    /* A player who joins later (or rejoins) never pauses the running game. */
    svs.clients[1].state = cs_connected;
    T_ASSERT(!SV_HoldForLoadingPlayers());
    SV_Shutdown(); NET_Shutdown();
}

/* Everyone's loading screen fills each player's row from CS_LOADING_PROGRESS. */
TEST(server_net, loading_progress_lists_every_player) {
    loading_gate_two_players();
    svs.clients[0].playernum = 0;
    svs.clients[1].playernum = 1;
    svs.clients[1].loading_percent = 40;
    SV_PublishLoadingProgress();
    T_STREQ(sv.configstrings[CS_LOADING_PROGRESS], "0:100 1:40");
    svs.clients[1].state = cs_spawned;
    SV_PublishLoadingProgress();
    T_STREQ(sv.configstrings[CS_LOADING_PROGRESS], "0:100 1:100");
    SV_Shutdown(); NET_Shutdown();
}

TEST(server_net, multiplayer_start_gives_up_on_a_player_stuck_loading) {
    loading_gate_two_players();
    test_client_stubs_set_cvar("sv_load_wait_ms", "2000");
    svs.realtime = 5000;
    T_ASSERT(SV_HoldForLoadingPlayers());
    svs.realtime = 6999;
    T_ASSERT(SV_HoldForLoadingPlayers());
    svs.realtime = 7000;
    T_ASSERT(!SV_HoldForLoadingPlayers());
    T_ASSERT(sv.loading_released);
    test_client_stubs_set_cvar("sv_load_wait_ms", "300000");
    SV_Shutdown(); NET_Shutdown();
}

TEST(server_net, single_player_start_does_not_wait_for_loading) {
    NET_Shutdown(); reset_server_state(1);
    test_client_stubs_set_cvar("sv_wait_for_begin", "0");
    sv.state = ss_game;
    SV_ClientConnect(); /* the local player is still loading */
    T_ASSERT(!SV_HoldForLoadingPlayers());
    T_ASSERT(!sv.loading_hold);
    SV_Shutdown(); NET_Shutdown();
}

TEST(server_net, hidden_entity_baseline_matches_what_signon_sends) {
    reset_server_state(3);
    test_edicts[0].s = (entityState_t){ .number = 0, .model = 7, .origin = { 1, 2, 3 } };
    test_edicts[1].s = (entityState_t){ .number = 1, .model = 8, .origin = { 4, 5, 6 } };
    test_edicts[1].svflags = SVF_NOCLIENT | SVF_STATIC_SCENERY;
    test_edicts[2].s = (entityState_t){ .number = 2, .model = 9, .origin = { 7, 8, 9 } };
    test_edicts[0].svflags = test_edicts[2].svflags = SVF_STATIC_SCENERY; /* only scenery has a baseline (#2211) */

    SV_CreateBaseline();

    T_EQ(sv.baselines[0].model, 7);
    T_EQ(sv.baselines[1].model, 0);
    T_FEQ(sv.baselines[1].origin.x, 0, 0.001f);
    T_EQ(sv.baselines[2].model, 9);
    T_EQ(test_edicts[1].s.number, 1);
    MemFree(sv.baselines);
    sv.baselines = NULL;
}

TEST(server_net, entity_recipient_prefers_exact_client_edict_over_player_slot) {
    client_t *client;

    reset_server_state(1);
    svs.num_clients = 1;
    client = &svs.clients[0];
    client->state = cs_spawned;
    client->playernum = 0;
    client->edict = &test_edicts[0];
    test_edicts[0].s.player = 1;

    T_ASSERT(SV_ClientForEntityRecipient(&test_edicts[0]) == client);
}

TEST(server_net, entity_recipient_falls_back_to_world_entity_owner) {
    client_t *client;
    gameClient_t player = { .ps.number = 4 };

    reset_server_state(2);
    svs.num_clients = 2;
    client = &svs.clients[1];
    client->state = cs_spawned;
    client->playernum = 4;
    client->edict = &test_edicts[1];
    client->edict->client = &player;
    test_edicts[5].s.player = 4;

    T_ASSERT(SV_ClientForEntityRecipient(&test_edicts[5]) == client);
}

/* Campaign player identity is assigned by the game, independently of lobby slots. */
TEST(server_net, unit_ack_uses_game_player_identity_after_campaign_begin) {
    gameClient_t players[2] = { { .ps.number = 1 }, { .ps.number = 0 } };
    uint8_t data[32];
    sizeBuf_t msg = { .data = data, .maxsize = sizeof(data) };
    netadr_t from;

    reset_server_state(2);
    svs.num_clients = 2;
    NET_Config(false);
    FOR_LOOP(i, 2) {
        client_t *client = &svs.clients[i];
        client->state = cs_spawned;
        client->playernum = i; /* Opposite to the actual game identities. */
        client->edict = &test_edicts[i];
        client->edict->client = &players[i];
        client->netchan.remote_address.type = NA_LOOPBACK;
        SZ_Init(&client->netchan.message, client->netchan.message_buf, MAX_MSGLEN);
    }
    test_edicts[5].s.player = 1;
    T_ASSERT(SV_ClientForEntityRecipient(&test_edicts[5]) == &svs.clients[0]);
    svs.clients[1].state = cs_connected;
    SV_StartSound(NULL, &test_edicts[5], CHAN_VOICE | CHAN_OWNER | CHAN_RELIABLE, 118, 1, 0, 0);
    T_EQ(NET_GetPacket(NS_CLIENT, &from, &msg), 5);
    T_EQ(MSG_ReadByte(&msg), svc_sound);
    T_EQ(MSG_ReadByte(&msg), SND_ATTENUATION);
    T_EQ(MSG_ReadShort(&msg), 118);
    T_EQ(MSG_ReadByte(&msg), 0);
    T_EQ(svs.clients[1].netchan.message.cursize, 0);
    SZ_Clear(&msg);
    SV_StartSound(NULL, &test_edicts[5], CHAN_OWNER | CHAN_RELIABLE | CHAN_PRIORITY(1731), 118, 1, 0, 0);
    T_EQ(NET_GetPacket(NS_CLIENT, &from, &msg), 7);
    T_EQ(MSG_ReadByte(&msg), svc_sound);
    T_EQ(MSG_ReadByte(&msg), SND_ATTENUATION | SND_PRIORITY);
    T_EQ(MSG_ReadShort(&msg), 118);
    T_EQ(MSG_ReadByte(&msg), 0);
    T_EQ((uint16_t)MSG_ReadShort(&msg), 1731);
    T_EQ(msg.readcount, msg.cursize);
    soundPolicy_t policy = { .priority = 0xf1234567u, .user = 511, .request = 0xfedc1234u, .flags = SOUND_NO_DUPLICATE_USERS | SOUND_CHANNEL_PREEMPT,
        .cooldown_ms = 250, .group = 15, .max_channel = 2, .max_total = 24, .max_duplicates = 4 };
    SZ_Clear(&msg);
    SV_StartSoundPolicy(NULL, &test_edicts[5], CHAN_OWNER | CHAN_RELIABLE, 118, 1, 0, 0, &policy);
    T_EQ(NET_GetPacket(NS_CLIENT, &from, &msg), 25);
    T_EQ(MSG_ReadByte(&msg), svc_sound);
    T_EQ(MSG_ReadByte(&msg), SND_ATTENUATION | SND_POLICY);
    T_EQ(MSG_ReadShort(&msg), 118);
    T_EQ(MSG_ReadByte(&msg), 0);
    T_EQ((uint32_t)MSG_ReadLong(&msg), policy.priority);
    T_EQ((uint32_t)MSG_ReadLong(&msg), policy.user);
    T_EQ((uint32_t)MSG_ReadLong(&msg), policy.request);
    T_EQ((uint16_t)MSG_ReadShort(&msg), policy.flags);
    T_EQ((uint16_t)MSG_ReadShort(&msg), 250);
    T_EQ(MSG_ReadByte(&msg), 15);
    T_EQ(MSG_ReadByte(&msg), 2);
    T_EQ(MSG_ReadByte(&msg), 24);
    T_EQ(MSG_ReadByte(&msg), 4);
    T_EQ(msg.readcount, msg.cursize);
    test_edicts[5].s.player = 0;
    T_NULL(SV_ClientForEntityRecipient(&test_edicts[5]));
    svs.clients[0].edict->client = NULL;
    T_NULL(SV_ClientForEntityRecipient(&test_edicts[5]));
}

/* A sound tied to an entity carries the entity's whole number and its channel. Packed together into one short, the
 * number lost every bit above 8191, so on a map with that many entities (Elder Siege Defense places 16,149 doodads
 * before its first unit) units sounded from another entity's place. */
TEST(server_net, entity_sound_carries_every_entity_number) {
    static uint32_t const numbers[] = { 5, 8191, 8192, 16149, MAX_CLIENT_ENTITIES - 1 };
    sizeBuf_t *msg = &svs.clients[0].netchan.message;

    reset_server_state(1);
    svs.num_clients = 1;
    svs.clients[0].state = cs_spawned;
    svs.clients[0].full_vision = true; /* a full view hears every world sound (SV_ClientHearsSound) */
    SZ_Init(msg, svs.clients[0].netchan.message_buf, MAX_MSGLEN);
    FOR_LOOP(i, sizeof(numbers) / sizeof(*numbers)) {
        SZ_Clear(msg);
        SV_StartSound(NULL, &test_edicts[numbers[i]], CHAN_WEAPON, 118, DEFAULT_SOUND_PACKET_VOLUME, DEFAULT_SOUND_PACKET_ATTENUATION, 0);
        msg->readcount = 0;
        T_EQ(MSG_ReadByte(msg), svc_sound);
        T_EQ(MSG_ReadByte(msg), SND_ENT);
        T_EQ(MSG_ReadShort(msg), 118);
        T_EQ((uint16_t)MSG_ReadShort(msg), numbers[i]);
        T_EQ(MSG_ReadByte(msg), CHAN_WEAPON);
        T_EQ(msg->readcount, msg->cursize);
    }
}

TEST(server_net, edict_recipient_rejects_unowned_edict) {
    client_t *client;
    uint8_t data[16];
    sizeBuf_t msg = { .data = data, .maxsize = sizeof(data) };
    netadr_t from;

    reset_server_state(1);
    svs.num_clients = 1;
    client = &svs.clients[0];
    client->state = cs_spawned;
    client->edict = &test_edicts[0];
    client->netchan.remote_address.type = NA_LOOPBACK;
    SZ_Init(&client->netchan.message, client->netchan.message_buf, MAX_MSGLEN);
    NET_Config(false);

    /* AI/player-slot UI can target an edict with no network client. The
     * unicast path must not fall through to the sole human connection. */
    MSG_WriteByte(&sv.multicast, svc_layout);
    PF_Unicast(&test_edicts[5]);
    T_NULL(SV_ClientForEdictRecipient(&test_edicts[5]));
    T_EQ(client->netchan.message.cursize, 0);
    T_EQ(NET_GetPacket(NS_CLIENT, &from, &msg), 0);
}

TEST(server_net, edict_recipient_unicast_delivers_to_exact_client_edict) {
    uint8_t data[16];
    sizeBuf_t msg = { .data = data, .maxsize = sizeof(data) };
    netadr_t from;
    client_t *target, *other;

    reset_server_state(2);
    svs.num_clients = 2;
    target = &svs.clients[0];
    target->state = cs_spawned;
    target->edict = &test_edicts[0];
    target->netchan.remote_address.type = NA_LOOPBACK;
    SZ_Init(&target->netchan.message, target->netchan.message_buf, MAX_MSGLEN);
    other = &svs.clients[1];
    other->state = cs_spawned;
    other->edict = &test_edicts[1];
    SZ_Init(&other->netchan.message, other->netchan.message_buf, MAX_MSGLEN);

    /* The valid path must transmit the layout to the exact client edict. */
    MSG_WriteByte(&sv.multicast, svc_layout);
    MSG_WriteByte(&sv.multicast, LAYER_INFOPANEL);
    PF_Unicast(target->edict);
    T_EQ(target->netchan.message.cursize, 0);
    T_EQ(other->netchan.message.cursize, 0);
    T_EQ(NET_GetPacket(NS_CLIENT, &from, &msg), 2);
    T_EQ(MSG_ReadByte(&msg), svc_layout);
    T_EQ(MSG_ReadByte(&msg), LAYER_INFOPANEL);
    T_EQ(NET_GetPacket(NS_CLIENT, &from, &msg), 0);
}

static uint32_t test_command_calls, test_command_argc;
static char test_command_name[TOKEN_LEN], test_command_arg[TOKEN_LEN];
static void test_client_command(edict_t *ent, uint32_t argc, cstring_t argv[]) {
    (void)ent;
    test_command_calls++;
    test_command_argc = argc;
    strlcpy(test_command_name, argc ? argv[0] : "", sizeof(test_command_name));
    strlcpy(test_command_arg, argc > 1 ? argv[1] : "", sizeof(test_command_arg));
}

TEST(server_net, chat_stringcmd_is_bounded_and_dispatched_once) {
    uint8_t data[4096];
    char text[1800], command[1900];
    sizeBuf_t msg;
    client_t *client;

    reset_server_state(1);
    client = &svs.clients[0];
    client->state = cs_spawned;
    client->edict = &test_edicts[0];
    test_ge.ClientCommand = test_client_command;
    test_command_calls = 0;
    SZ_Init(&msg, data, sizeof(data));
    MSG_WriteByte(&msg, clc_stringcmd);
    MSG_WriteString(&msg, "say hello; god");
    SV_ParseClientMessage(&msg, client);
    T_EQ(test_command_calls, 1);
    T_STREQ(test_command_name, "say");
    T_ASSERT(test_command_argc >= 2);

    memset(text, 'a', 180); text[180] = 0;
    snprintf(command, sizeof(command), "say %s", text);
    SZ_Clear(&msg); msg.readcount = 0; MSG_WriteByte(&msg, clc_stringcmd); MSG_WriteString(&msg, command);
    SV_ParseClientMessage(&msg, client);
    T_EQ(test_command_calls, 2);
    T_STREQ(test_command_arg, text);

    SZ_Clear(&msg); msg.readcount = 0; MSG_WriteByte(&msg, clc_stringcmd); MSG_WriteString(&msg, "say \320\237\321\200\320\270\320\262\320\265\321\202");
    SV_ParseClientMessage(&msg, client);
    T_EQ(test_command_calls, 3);
    T_STREQ(test_command_arg, "\320\237\321\200\320\270\320\262\320\265\321\202");

    /* A token larger than the parser buffer must not dispatch a partial command. */
    memset(text, 'b', 1500); text[1500] = 0;
    snprintf(command, sizeof(command), "say %s", text);
    SZ_Clear(&msg); msg.readcount = 0; MSG_WriteByte(&msg, clc_stringcmd); MSG_WriteString(&msg, command);
    SV_ParseClientMessage(&msg, client);
    T_EQ(test_command_calls, 3);

    /* An oversized, terminated string is consumed without dispatch. */
    SZ_Clear(&msg); msg.readcount = 0; MSG_WriteByte(&msg, clc_stringcmd);
    memset(data + msg.cursize, 'x', 3000); msg.cursize += 3000;
    MSG_WriteByte(&msg, 0);
    SV_ParseClientMessage(&msg, client);
    T_EQ(test_command_calls, 3);
    T_EQ(msg.readcount, msg.cursize);

    /* Quotes and separators are data to one game command, never a second command. */
    SZ_Clear(&msg); msg.readcount = 0; MSG_WriteByte(&msg, clc_stringcmd);
    MSG_WriteString(&msg, "say \"hello\"; god");
    SV_ParseClientMessage(&msg, client);
    T_EQ(test_command_calls, 4);
    T_STREQ(test_command_name, "say");

    /* Unterminated commands are malformed and consume the rest of the packet. */
    SZ_Clear(&msg); msg.readcount = 0; MSG_WriteByte(&msg, clc_stringcmd); SZ_Write(&msg, "say broken", 10);
    SV_ParseClientMessage(&msg, client);
    T_EQ(test_command_calls, 4);
    T_EQ(msg.readcount, msg.cursize);
}

/* Raw say and say_all payloads must preserve exact spacing, double slashes, and quotes instead of passing through
 * ParserGetToken (#2760). */
TEST(server_net, chat_stringcmd_preserves_spacing_quotes_and_slashes) {
    uint8_t data[2048];
    sizeBuf_t msg;
    client_t *client;
    static struct { cstring_t raw, cmd, expected; } const cases[] = {
        { "say  -tip off", "say", " -tip off" },
        { "say -tip  off", "say", "-tip  off" },
        { "say -tip off ", "say", "-tip off " },
        { "say a//b", "say", "a//b" },
        { "say say \"hi\"", "say", "say \"hi\"" },
        { "say_all -zoom  2500 // keep", "say_all", "-zoom  2500 // keep" },
    };

    reset_server_state(1);
    client = &svs.clients[0];
    client->state = cs_spawned;
    client->edict = &test_edicts[0];
    test_ge.ClientCommand = test_client_command;
    SZ_Init(&msg, data, sizeof(data));
    FOR_LOOP(i, sizeof(cases) / sizeof(cases[0])) {
        test_command_calls = 0;
        SZ_Clear(&msg); msg.readcount = 0;
        MSG_WriteByte(&msg, clc_stringcmd);
        MSG_WriteString(&msg, cases[i].raw);
        SV_ParseClientMessage(&msg, client);
        T_EQ(test_command_calls, 1);
        T_EQ(test_command_argc, 2u);
        T_STREQ(test_command_name, cases[i].cmd);
        T_STREQ(test_command_arg, cases[i].expected);
    }
}

static uint32_t test_resolved_player;
static edict_t *test_resolve_client_entity(uint32_t playernum) {
    test_resolved_player = playernum;
    return &test_edicts[7];
}

TEST(server_net, signon_uses_game_owned_player_mapping) {
    uint8_t data[32];
    sizeBuf_t command = { data, sizeof(data), 0, 0 };
    client_t *client;
    reset_server_state(1);
    sv.state = ss_game;
    client = &svs.clients[0];
    client->state = cs_connected;
    client->playernum = 4;
    client->netchan.remote_address.type = NA_LOOPBACK;
    SZ_Init(&client->netchan.message, client->netchan.message_buf, MAX_MSGLEN);
    test_resolved_player = UINT32_MAX;
    test_ge.ClientEntity = test_resolve_client_entity;
    MSG_WriteString(&command, "configstrings");
    SV_ExecuteUserCommand(&command, client);
    T_EQ(test_resolved_player, 4);
    T_ASSERT(client->edict == &test_edicts[7]);
}

TEST(server_net, camera_packet_waits_for_spawned_client_edict) {
    uint8_t data[16];
    sizeBuf_t msg = { data, sizeof(data), 0, 0 };
    client_t *client;

    reset_server_state(1);
    client = &svs.clients[0]; client->state = cs_connected;
    test_camera_calls = 0; test_camera_ent = NULL; test_camera_pos = MAKE(vec2_t, 0, 0);
    MSG_WriteByte(&msg, clc_camera_position); MSG_WriteFloat(&msg, 12.0f); MSG_WriteFloat(&msg, -34.0f);
    SV_ParseClientMessage(&msg, client);
    T_EQ(test_camera_calls, 0);

    SZ_Clear(&msg); client->state = cs_spawned; client->edict = &test_edicts[0];
    MSG_WriteByte(&msg, clc_camera_position); MSG_WriteFloat(&msg, 12.0f); MSG_WriteFloat(&msg, -34.0f);
    msg.readcount = 0;
    SV_ParseClientMessage(&msg, client);
    T_EQ(test_camera_calls, 1); T_ASSERT(test_camera_ent == &test_edicts[0]);
    T_FEQ(test_camera_pos.x, 12.0f, 0.001f); T_FEQ(test_camera_pos.y, -34.0f, 0.001f);
}

TEST(server_net, typed_input_rejects_truncation_and_waits_for_spawn) {
    uint8_t data[32];
    sizeBuf_t msg;
    inputCmd_t cmd = { .action = BZ_INPUT_FOCUS, .focus = {12, -34} };
    inputCmd_t preference = { .action = BZ_INPUT_CAMERA_PREFERENCE,
        .camera_preference = {2100.0f, 3000.0f} };
    reset_server_state(1);
    client_t *client = &svs.clients[0];
    client->state = cs_connected;
    client->edict = &test_edicts[0];
    test_camera_calls = 0;
    SZ_Init(&msg, data, sizeof(data));
    MSG_WriteByte(&msg, clc_input); MSG_WriteInput(&msg, &cmd);
    SV_ParseClientMessage(&msg, client); T_EQ(test_camera_calls, 0);
    SZ_Clear(&msg); msg.readcount = 0;
    MSG_WriteByte(&msg, clc_input); MSG_WriteInput(&msg, &preference);
    SV_ParseClientMessage(&msg, client); T_EQ(test_camera_calls, 1);
    T_EQ(test_camera_cmd.action, BZ_INPUT_CAMERA_PREFERENCE);
    T_FEQ(test_camera_cmd.camera_preference.default_distance, 2100.0f, 0.001f);
    T_FEQ(test_camera_cmd.camera_preference.maximum_distance, 3000.0f, 0.001f);
    client->state = cs_spawned; client->edict = &test_edicts[0];
    msg.readcount = 0; msg.cursize = 0;
    MSG_WriteByte(&msg, clc_input); MSG_WriteInput(&msg, &cmd);
    SV_ParseClientMessage(&msg, client); T_EQ(test_camera_calls, 2);
    T_FEQ(test_camera_pos.x, 12, 0.001f); T_FEQ(test_camera_pos.y, -34, 0.001f);
    msg.readcount = 0; msg.cursize--;
    SV_ParseClientMessage(&msg, client); T_EQ(test_camera_calls, 2);
}

/* A UDP client sees the Q2 netchan header (sequence, acknowledge, optional compression) in front of every in-game packet; return the decoded payload. */
static int recv_netchan(int sock, uint8_t *buf, size_t size) {
    static struct netchan chan;
    int const bytes = (int)recv(sock, buf, size, 0);
    if (bytes < NETCHAN_HEADER_SIZE) return bytes;
    Netchan_Reset(&chan);
    test_guest_reader(&chan);
    sizeBuf_t msg = { .data = buf, .maxsize = (uint32_t)size, .cursize = (uint32_t)bytes };
    if (!Netchan_Process(&chan, &msg)) return -1;
    uint32_t const payload = msg.cursize - NETCHAN_HEADER_SIZE;
    memmove(buf, buf + NETCHAN_HEADER_SIZE, payload);
    return (int)payload;
}

static int open_client_socket(void) {
    int s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s < 0)
        return -1;
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0;
    if (bind(s, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        close(s);
        return -1;
    }
    return s;
}

/* A UDP port nothing on this machine holds, set as game_port; 0 when none could be had. Fixed test ports were shared
 * by every run at once (worktrees, CI shards, make -j): one run's bind failed, or its datagrams reached another run's
 * server (issue #503). The kernel hands out a free port to a socket bound to port 0, the server binds it right after. */
static unsigned short use_free_game_port(void) {
    struct sockaddr_in addr = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_ANY) };
    socklen_t length = sizeof(addr);
    char text[16];
    int const probe = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);

    if (probe < 0) return 0;
    if (bind(probe, (struct sockaddr *)&addr, sizeof(addr)) < 0 || getsockname(probe, (struct sockaddr *)&addr, &length) < 0)
        addr.sin_port = 0;
    close(probe);
    snprintf(text, sizeof(text), "%u", (unsigned)ntohs(addr.sin_port));
    if (addr.sin_port) test_client_stubs_set_cvar("game_port", text);
    return ntohs(addr.sin_port);
}

/* Opens both UDP sockets, the server's on a free port; returns that port, or 0 when the server socket did not open.
 * Another process can take the free port before the server binds it, so that is tried again with another one. */
unsigned short bind_server_socket(void) { /* also test_server_replay_autosave.c's LAN game */
    FOR_LOOP(attempt, 8) {
        unsigned short const port = use_free_game_port();
        if (!port) continue;
        NET_Config(false);
        NET_Config(true);
        if (NET_IsConfigured(NS_SERVER)) return port;
    }
    return 0;
}

static void send_connect_oob(int sock, unsigned short server_port) {
    enum {
        MAX_CONNECT_DATAGRAM_SIZE = 64,
        OOB_HEADER_SIZE = 4,
        CONNECT_TEXT_SIZE = sizeof("connect " BZ_XSTR(BZ_PROTOCOL_VERSION)) - 1
    };
    uint8_t datagram[MAX_CONNECT_DATAGRAM_SIZE];
    uint32_t msg_len = OOB_HEADER_SIZE + CONNECT_TEXT_SIZE;
    int oob_marker = -1;
    memcpy(datagram, &oob_marker, sizeof(oob_marker));
    memcpy(datagram + 4, "connect " BZ_XSTR(BZ_PROTOCOL_VERSION), CONNECT_TEXT_SIZE);

    struct sockaddr_in to;
    memset(&to, 0, sizeof(to));
    to.sin_family = AF_INET;
    to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    to.sin_port = htons(server_port);

    (void)sendto(sock, datagram, msg_len, 0, (struct sockaddr *)&to, sizeof(to));
}

static void send_info_oob(int sock, unsigned short server_port) {
    enum {
        MAX_INFO_DATAGRAM_SIZE = 64,
        OOB_HEADER_SIZE = 4,
        INFO_TEXT_SIZE = 4
    };
    uint8_t datagram[MAX_INFO_DATAGRAM_SIZE];
    uint32_t msg_len = OOB_HEADER_SIZE + INFO_TEXT_SIZE;
    int oob_marker = -1;
    memcpy(datagram, &oob_marker, sizeof(oob_marker));
    memcpy(datagram + 4, "info", 4);

    struct sockaddr_in to;
    memset(&to, 0, sizeof(to));
    to.sin_family = AF_INET;
    to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    to.sin_port = htons(server_port);

    (void)sendto(sock, datagram, msg_len, 0, (struct sockaddr *)&to, sizeof(to));
}

static bool recv_client_connect_oob(int sock) {
    enum {
        MAX_RECV_RETRIES = 40,
        RECV_POLL_DELAY_US = 5000
    };
    uint8_t datagram[128];
    struct sockaddr_in from;
    socklen_t fromlen = sizeof(from);
    int flags = fcntl(sock, F_GETFL, 0);
    fcntl(sock, F_SETFL, flags | O_NONBLOCK);

    FOR_LOOP(i, MAX_RECV_RETRIES) {
        int r = recvfrom(sock, datagram, sizeof(datagram), 0, (struct sockaddr *)&from, &fromlen);
        if (r > 0) {
            cstring_t reply = "client_connect " BZ_XSTR(BZ_PROTOCOL_VERSION);
            if (r >= 4 + strlen(reply) && memcmp(datagram + 4, reply, strlen(reply)) == 0)
                return true;
            return false;
        }
        usleep(RECV_POLL_DELAY_US);
    }
    return false;
}

static void pump_server_connects(void) {
    enum {
        MAX_PACKETS_PER_PUMP = 64,
        MAX_EMPTY_POLLS = 40,
        RECV_POLL_DELAY_US = 5000,
        MIN_CONNECT_MSG_SIZE = 11
    };
    uint8_t msg_buf[MAX_MSGLEN];
    sizeBuf_t msg = { msg_buf, MAX_MSGLEN, 0, 0 };
    netadr_t from;
    uint32_t empty_polls = 0;
    int r;

    for (uint32_t packets = 0; packets < MAX_PACKETS_PER_PUMP && empty_polls < MAX_EMPTY_POLLS;) {
        r = NET_GetPacket(NS_SERVER, &from, &msg);
        if (!r) {
            empty_polls++;
            usleep(RECV_POLL_DELAY_US);
            continue;
        }
        empty_polls = 0;
        packets++;
        if (r >= MIN_CONNECT_MSG_SIZE) {
            int hdr = 0;
            memcpy(&hdr, msg.data, sizeof(hdr));
            if (hdr == -1 && memcmp(msg.data + 4, "connect", 7) == 0)
                SV_ConnectionlessPacket(&from, &msg);
        }
    }
}

static void pump_server_connectionless(void) {
    enum {
        MAX_PACKETS_PER_PUMP = 64,
        MAX_EMPTY_POLLS = 40,
        RECV_POLL_DELAY_US = 5000,
    };
    uint8_t msg_buf[MAX_MSGLEN];
    sizeBuf_t msg = { msg_buf, MAX_MSGLEN, 0, 0 };
    netadr_t from;
    uint32_t empty_polls = 0;
    int r;

    for (uint32_t packets = 0; packets < MAX_PACKETS_PER_PUMP && empty_polls < MAX_EMPTY_POLLS;) {
        r = NET_GetPacket(NS_SERVER, &from, &msg);
        if (!r) {
            empty_polls++;
            usleep(RECV_POLL_DELAY_US);
            continue;
        }
        empty_polls = 0;
        packets++;
        SV_ConnectionlessPacket(&from, &msg);
    }
}

static bool recv_info_oob(int sock, string_t out, uint32_t out_size) {
    enum {
        MAX_RECV_RETRIES = 40,
        RECV_POLL_DELAY_US = 5000
    };
    uint8_t datagram[512];
    struct sockaddr_in from;
    socklen_t fromlen = sizeof(from);
    int flags = fcntl(sock, F_GETFL, 0);
    fcntl(sock, F_SETFL, flags | O_NONBLOCK);

    if (out && out_size > 0) {
        out[0] = '\0';
    }
    FOR_LOOP(i, MAX_RECV_RETRIES) {
        int r = recvfrom(sock, datagram, sizeof(datagram), 0, (struct sockaddr *)&from, &fromlen);
        if (r > 4) {
            uint32_t len = MIN((uint32_t)(r - 4), out_size ? out_size - 1 : 0);
            if (out && out_size > 0) {
                memcpy(out, datagram + 4, len);
                out[len] = '\0';
            }
            return memcmp(datagram + 4, "info", 4) == 0;
        }
        usleep(RECV_POLL_DELAY_US);
    }
    return false;
}

static void drain_client_packets(void) {
    uint8_t msg_buf[MAX_MSGLEN];
    sizeBuf_t msg = { msg_buf, MAX_MSGLEN, 0, 0 };
    netadr_t from;

    while (NET_GetPacket(NS_CLIENT, &from, &msg)) {
    }
}

TEST(server_net, runtime_configstring_change_marks_value_for_reliable_resync) {
    uint32_t const index = CS_GENERAL + 7;

    reset_server_state(1);
    sv.syncstrings[index] = true;
    SV_SetConfigString(index, "LateRuntimeName", sizeof("LateRuntimeName"));

    T_STREQ(sv.configstrings[index], "LateRuntimeName");
    T_ASSERT(!sv.syncstrings[index]);
}

TEST(server_net, findindex_new_slot_marks_value_for_reliable_resync) {
    int first, second;

    reset_server_state(1);
    first = SV_FontIndex("ReviewFont", 12);
    T_ASSERT(first > 0);
    sv.syncstrings[CS_FONTS + first] = true;
    second = SV_FontIndex("ReviewFontBold", 13);

    T_EQ(second, first + 1);
    T_STREQ(sv.configstrings[CS_FONTS + second], "ReviewFontBold,13");
    T_ASSERT(!sv.syncstrings[CS_FONTS + second]);
}

TEST(server_net, image_registry_exceeds_legacy_255_slot_limit) {
    char name[64];
    int image = 0;

    reset_server_state(1);
    T_ASSERT(MAX_IMAGES > 300);
    for (int i = 1; i <= 300; i++) {
        snprintf(name, sizeof(name), "UI\\CommandButtons\\BTNTest%03d.blp", i);
        image = SV_ImageIndex(name);
        T_EQ(image, i);
    }
    T_ASSERT(image > 255);
    T_STREQ(sv.configstrings[CS_IMAGES + image], "UI\\CommandButtons\\BTNTest300.blp");
}

TEST(server_net, pending_image_configstring_precedes_dependent_payload) {
    uint8_t copy[MAX_MSGLEN];
    char name[MAX_PATHLEN];
    sizeBuf_t msg;
    client_t *client;
    int image;

    reset_server_state(1);
    sv.state = ss_game;
    svs.num_clients = 1;
    client = &svs.clients[0];
    client->state = cs_spawned;
    SZ_Init(&client->netchan.message, client->netchan.message_buf, sizeof(client->netchan.message_buf));
    Netchan_Reliable(&client->netchan)->cursize = 0;

    image = SV_ImageIndex("ReplaceableTextures\\CommandButtons\\BTNFootman.blp");
    T_ASSERT(image > 0);
    T_ASSERT(!sv.syncstrings[CS_IMAGES + image]);

    SV_QueuePendingConfigStrings();
    MSG_WriteByte(&client->netchan.message, svc_layout);

    /* The configstring rides the reliable stream, which the transport puts ahead of the unreliable payload. */
    T_ASSERT(Netchan_Reliable(&client->netchan)->cursize > 0);
    client->netchan.remote_address.type = NA_LOOPBACK;
    NET_Config(false);
    NET_ClearLoopPackets(NS_CLIENT);
    Netchan_Transmit(NS_SERVER, &client->netchan);
    msg = (sizeBuf_t){ .data = copy, .maxsize = sizeof(copy) };
    netadr_t from;
    T_ASSERT(NET_GetPacket(NS_CLIENT, &from, &msg) > 0);
    T_EQ(MSG_ReadByte(&msg), svc_configstring);
    T_EQ(MSG_ReadShort(&msg), CS_IMAGES + image);
    MSG_ReadStringN(&msg, name, sizeof(name));
    T_STREQ(name, "ReplaceableTextures\\CommandButtons\\BTNFootman.blp");
    T_EQ(MSG_ReadByte(&msg), svc_layout);
    T_ASSERT(sv.syncstrings[CS_IMAGES + image]);
}

TEST(server_net, pending_configstrings_flush_before_message_limit) {
    uint8_t packet[MAX_MSGLEN];
    char value[32];
    sizeBuf_t msg = { .data = packet, .maxsize = sizeof(packet) };
    netadr_t from;
    client_t *client;
    uint32_t index;
    int count = 0;

    reset_server_state(1);
    sv.state = ss_game;
    svs.num_clients = 1;
    client = &svs.clients[0];
    client->state = cs_spawned;
    client->netchan.remote_address.type = NA_LOOPBACK;
    SZ_Init(&client->netchan.message, client->netchan.message_buf, 48);
    FOR_LOOP(i, 4) {
        snprintf(value, sizeof(value), "pending-%u", (unsigned)i);
        SV_SetConfigString(CS_GENERAL + i, value, sizeof(value));
    }

    SV_QueuePendingConfigStrings();
    T_ASSERT(!client->netchan.message.overflowed);
    Netchan_Transmit(NS_SERVER, &client->netchan);
    while (NET_GetPacket(NS_CLIENT, &from, &msg)) {
        while (msg.readcount < msg.cursize) {
            T_EQ(MSG_ReadByte(&msg), svc_configstring);
            index = MSG_ReadShort(&msg);
            MSG_ReadStringN(&msg, value, sizeof(value));
            T_EQ(index, CS_GENERAL + count);
            count++;
        }
    }
    T_EQ(count, 4);
    FOR_LOOP(i, 4) T_ASSERT(sv.syncstrings[CS_GENERAL + i]);
}

TEST(server_net, udp_multi_client_connects_register_distinct_slots) {
    int c1 = open_client_socket();
    int c2 = open_client_socket();
    T_ASSERT(c1 >= 0 && c2 >= 0);
    unsigned short const port = bind_server_socket();
    T_ASSERT(port);
    reset_server_state(8);

    send_connect_oob(c1, port);
    send_connect_oob(c2, port);
    pump_server_connects();

    T_EQ(svs.num_clients, 2);
    T_EQ(svs.clients[0].state, cs_connected);
    T_EQ(svs.clients[1].state, cs_connected);
    T_ASSERT(recv_client_connect_oob(c1));
    T_ASSERT(recv_client_connect_oob(c2));

    if (c1 >= 0) close(c1);
    if (c2 >= 0) close(c2);
    NET_Shutdown();
}

TEST(server_net, connectionless_connect_requires_matching_protocol) {
    netadr_t loopback = { .type = NA_LOOPBACK };
    cstring_t requests[] = { "connect\n\\name\\Old", "connect 20\n\\name\\Old", "connect 23\n\\name\\PreVitals",
        "connect " BZ_XSTR(BZ_PROTOCOL_VERSION) "\n\\name\\Player" };
    NET_Init(); reset_server_state(4);
    FOR_LOOP(i, 4) {
        uint8_t bytes[128]; sizeBuf_t msg = { .data = bytes, .maxsize = sizeof(bytes) };
        MSG_WriteLong(&msg, -1); MSG_WriteString(&msg, requests[i]);
        SV_ConnectionlessPacket(&loopback, &msg);
        T_EQ(svs.num_clients, i == 3 ? 1 : 0);
    }
    NET_Shutdown();
}

TEST(server_net, udp_connect_honors_ge_max_clients_limit) {
    int c1 = open_client_socket();
    int c2 = open_client_socket();
    int c3 = open_client_socket();
    T_ASSERT(c1 >= 0 && c2 >= 0 && c3 >= 0);
    unsigned short const port = bind_server_socket();
    T_ASSERT(port);
    reset_server_state(2);

    send_connect_oob(c1, port);
    send_connect_oob(c2, port);
    send_connect_oob(c3, port);
    pump_server_connects();

    T_EQ(svs.num_clients, 2);
    T_ASSERT(recv_client_connect_oob(c1));
    T_ASSERT(recv_client_connect_oob(c2));
    T_ASSERT(!recv_client_connect_oob(c3));

    if (c1 >= 0) close(c1);
    if (c2 >= 0) close(c2);
    if (c3 >= 0) close(c3);
    NET_Shutdown();
}

TEST(server_net, lan_info_query_returns_discoverable_server_metadata) {
    int c1 = open_client_socket();
    char info[512];
    T_ASSERT(c1 >= 0);
    unsigned short const port = bind_server_socket();
    T_ASSERT(port);
    reset_server_state(8);
    sv.state = ss_game;
    /* In a game the reply reads sv_game_speed, which every SV_LobbySetConfig before this test may have changed. */
    test_client_stubs_set_cvar("sv_game_speed", "2");
    snprintf(sv.configstrings[CS_WORLD], sizeof(sv.configstrings[CS_WORLD]),
             "Maps\\Melee\\TwinRivers.w3m");
    svs.num_clients = 1;
    svs.clients[0].state = cs_spawned;

    send_info_oob(c1, port);
    pump_server_connectionless();

    T_ASSERT(recv_info_oob(c1, info, sizeof(info)));
    T_ASSERT(strstr(info, "\\hostname\\OpenWarcraft3") != NULL);
    T_ASSERT(strstr(info, "\\mapname\\Maps/Melee/TwinRivers.w3m") != NULL);
    T_ASSERT(strstr(info, "\\players\\1") != NULL);
    T_ASSERT(strstr(info, "\\maxplayers\\8") != NULL);
    T_ASSERT(strstr(info, "\\speed\\2") != NULL);

    if (c1 >= 0) close(c1);
    NET_Shutdown();
}

TEST(server_net, lan_info_query_returns_lobby_metadata) {
    int c1 = open_client_socket();
    char info[512];
    T_ASSERT(c1 >= 0);
    unsigned short const port = bind_server_socket();
    T_ASSERT(port);
    reset_server_state(8);
    sv.state = ss_lobby;
    snprintf(sv.configstrings[CS_WORLD], sizeof(sv.configstrings[CS_WORLD]),
             "Maps\\Melee\\TwinRivers.w3m");
    svs.num_clients = 1;
    svs.clients[0].state = cs_connected;

    send_info_oob(c1, port);
    pump_server_connectionless();

    T_ASSERT(recv_info_oob(c1, info, sizeof(info)));
    T_ASSERT(strstr(info, "\\mapname\\Maps/Melee/TwinRivers.w3m") != NULL);
    T_ASSERT(strstr(info, "\\players\\1") != NULL);

    if (c1 >= 0) close(c1);
    NET_Shutdown();
}

TEST(server_net, lobby_team_selection_expands_map_forces) {
    mapInfo_t info;
    lobbySlot_t slot;

    reset_server_state(4);
    memset(&info, 0, sizeof(info));
    info.num_teams = 1;
    info.teams = MemAlloc(sizeof(*info.teams));
    memset(info.teams, 0, sizeof(*info.teams));
    info.teams[0].playerMasks = 0x0f;
    FOR_LOOP(i, 4) {
        info.players[i].used = true;
        info.players[i].playerType = kPlayerTypeHuman;
        info.players[i].playerRace = kPlayerRaceHuman;
    }
    test_mapinfo = &info;
    sv.state = ss_lobby;

    memset(&svs.lobby, 0, sizeof(svs.lobby));
    svs.lobby.active = true;
    snprintf(svs.lobby.map_path, sizeof(svs.lobby.map_path), "Maps\\Melee\\Test.w3m");
    SV_LobbySetConfig(2, 2, "Test");
    memset(&slot, 0, sizeof(slot));
    slot.visible = true;
    slot.handicap = 100; /* full hit points; the lobby refuses 0 */
    slot.client = MAX_CLIENTS;
    slot.map_player = 0;
    slot.type = LOBBY_SLOT_HUMAN;
    slot.race = kPlayerRaceOrc;
    slot.team = 0;
    slot.color = 4;
    snprintf(slot.name, sizeof(slot.name), "Host");
    SV_LobbySetSlot(0, &slot);
    svs.lobby.slots[0].occupied = true;
    svs.lobby.slots[0].client = 0;
    slot.map_player = 1;
    slot.type = LOBBY_SLOT_COMPUTER;
    slot.race = kPlayerRaceUndead;
    slot.team = 3;
    slot.color = 7;
    snprintf(slot.name, sizeof(slot.name), "Computer");
    SV_LobbySetSlot(1, &slot);

    SV_Map("Maps\\Melee\\Test.w3m");

    T_EQ(info.num_teams, 4);
    T_ASSERT((info.teams[0].playerMasks & (1u << 0)) != 0);
    T_ASSERT((info.teams[0].playerMasks & (1u << 1)) == 0);
    T_ASSERT((info.teams[3].playerMasks & (1u << 1)) != 0);
    T_EQ(info.players[0].playerRace, kPlayerRaceOrc);
    T_EQ(info.players[1].playerType, kPlayerTypeComputer);
    T_EQ(info.players[1].playerRace, kPlayerRaceUndead);
    T_EQ(info.players[1].color, 7);
    T_STREQ(info.players[0].playerName, "Host");

    SV_Shutdown();
    SAFE_DELETE(info.teams, MemFree);
    test_mapinfo = NULL;
}

/* G_RunMapConfig keeps the lobby's controller only for slots the resolver
 * marked for this load; every other player keeps its config() controller. */
static void lobby_launch_map_info(mapInfo_t *info) {
    memset(info, 0, sizeof(*info));
    info->num_teams = 1;
    info->teams = MemAlloc(sizeof(*info->teams));
    memset(info->teams, 0, sizeof(*info->teams));
    info->teams[0].playerMasks = 0x1f;
    FOR_LOOP(i, 5) {
        info->players[i].used = true;
        info->players[i].playerType = i < 4 ? kPlayerTypeHuman : kPlayerTypeNeutral;
        info->players[i].playerRace = kPlayerRaceHuman;
    }
}

TEST(server_net, lobby_launch_marks_only_resolved_slots) {
    static lobbySlotType_t const types[] = {
        LOBBY_SLOT_HUMAN, LOBBY_SLOT_COMPUTER, LOBBY_SLOT_CLOSED, LOBBY_SLOT_OPEN,
    };
    mapInfo_t info;
    lobbySlot_t slot;

    reset_server_state(4);
    lobby_launch_map_info(&info);
    /* A stale flag from an earlier load must not survive the resolver. */
    info.players[4].lobbyResolved = true;
    test_mapinfo = &info;
    sv.state = ss_lobby;
    memset(&svs.lobby, 0, sizeof(svs.lobby));
    svs.lobby.active = true;
    snprintf(svs.lobby.map_path, sizeof(svs.lobby.map_path), "Maps\\Melee\\Test.w3m");
    SV_LobbySetConfig(4, 4, "Test");
    FOR_LOOP(i, 4) {
        memset(&slot, 0, sizeof(slot));
        slot.visible = true;
        slot.handicap = 100; /* full hit points; the lobby refuses 0 */
        slot.client = MAX_CLIENTS;
        slot.map_player = i;
        slot.type = types[i];
        slot.race = kPlayerRaceHuman;
        SV_LobbySetSlot(i, &slot);
    }
    svs.lobby.slots[0].occupied = true;
    svs.lobby.slots[0].client = 0;

    SV_Map("Maps\\Melee\\Test.w3m");

    T_EQ(info.players[0].playerType, kPlayerTypeHuman);
    T_EQ(info.players[1].playerType, kPlayerTypeComputer);
    T_EQ(info.players[2].playerType, kPlayerTypeNone);
    T_EQ(info.players[3].playerType, kPlayerTypeNone);
    T_EQ(info.players[4].playerType, kPlayerTypeNeutral);
    FOR_LOOP(i, 4) T_ASSERT(info.players[i].lobbyResolved);
    T_ASSERT(!info.players[4].lobbyResolved);

    SV_Shutdown();
    SAFE_DELETE(info.teams, MemFree);
    FOR_LOOP(i, 5) SAFE_DELETE(info.players[i].playerName, MemFree);
    test_mapinfo = NULL;
}

TEST(server_net, direct_launch_resolves_no_lobby_slots) {
    mapInfo_t info;

    reset_server_state(4);
    lobby_launch_map_info(&info);
    FOR_LOOP(i, 5) info.players[i].lobbyResolved = true;
    test_mapinfo = &info;

    SV_Map("Maps\\Melee\\Test.w3m");

    FOR_LOOP(i, 4) T_EQ(info.players[i].playerType, kPlayerTypeHuman);
    T_EQ(info.players[4].playerType, kPlayerTypeNeutral);
    FOR_LOOP(i, 5) T_ASSERT(!info.players[i].lobbyResolved);

    SV_Shutdown();
    SAFE_DELETE(info.teams, MemFree);
    test_mapinfo = NULL;
}

TEST(server_net, local_map_uses_loopback_without_udp) {
    mapInfo_t info;

    NET_Shutdown();
    reset_server_state(4);
    memset(&info, 0, sizeof(info));
    test_mapinfo = &info;

    SV_Map("Maps\\Melee\\Test.w3m");

    T_EQ(sv.state, ss_game);
    T_STREQ(sv.configstrings[CS_MAXCLIENTS], "4");
    T_STREQ(sv.configstrings[CS_MAPCHECKSUM], "4660");
    T_EQ(svs.num_clients, 1);
    T_EQ(svs.clients[0].netchan.remote_address.type, NA_LOOPBACK);
    T_ASSERT(!NET_IsConfigured(NS_CLIENT));
    T_ASSERT(!NET_IsConfigured(NS_SERVER));

    SV_Shutdown();
    test_mapinfo = NULL;
}

/* Q2 CL_Disconnect always tells its server, and a dead server never reads its queue (SV_Frame
 * needs svs.initialized), so the farewell outlives SV_Shutdown. The next local client is admitted
 * directly into slot 0 rather than through a handshake queued behind it, so it must not get it. */
TEST(server_net, stale_loopback_disconnect_does_not_drop_next_local_session) {
    static struct netchan client;
    mapInfo_t info;

    NET_Shutdown(); reset_server_state(4);
    memset(&info, 0, sizeof(info)); test_mapinfo = &info;
    SV_Map("Maps\\Melee\\Test.w3m"); drain_client_packets();
    T_EQ(svs.clients[0].state, cs_connected);

    memset(&client, 0, sizeof(client));
    client.remote_address.type = NA_LOOPBACK;
    SZ_Init(&client.message, client.message_buf, MAX_MSGLEN);
    MSG_WriteByte(&client.message, clc_stringcmd);
    MSG_WriteString(&client.message, "disconnect");
    Netchan_Transmit(NS_CLIENT, &client);
    SV_Shutdown();

    SV_Map("Maps\\Melee\\Test.w3m"); drain_client_packets();
    T_EQ(svs.clients[0].state, cs_connected);
    SV_Frame(FRAMETIME);
    T_EQ(svs.clients[0].state, cs_connected);
    T_EQ(svs.clients[0].netchan.remote_address.type, NA_LOOPBACK);

    /* The new session's own commands still arrive: only the dead session's queue is discarded. */
    MSG_WriteByte(&client.message, clc_stringcmd);
    MSG_WriteString(&client.message, "disconnect");
    Netchan_Transmit(NS_CLIENT, &client);
    SV_Frame(FRAMETIME);
    T_EQ(svs.clients[0].state, cs_free);
    SV_Shutdown(); test_mapinfo = NULL;
}

TEST(server_net, duplicate_loopback_connect_replies_without_allocating_client) {
    uint8_t data[MAX_MSGLEN];
    sizeBuf_t msg = { data, sizeof(data), 0, 0 };
    netadr_t loopback = { .type = NA_LOOPBACK }, from;

    NET_Shutdown(); reset_server_state(1); SV_ClientConnect(); drain_client_packets();
    SV_DirectConnect(&loopback, "\\name\\Player", 0);
    T_EQ(svs.num_clients, 1); T_ASSERT(NET_GetPacket(NS_CLIENT, &from, &msg));
    cstring_t reply = "client_connect " BZ_XSTR(BZ_PROTOCOL_VERSION);
    T_EQ(*(int *)msg.data, -1); T_EQ(msg.cursize, 4 + strlen(reply));
    T_ASSERT(!memcmp(msg.data + 4, reply, strlen(reply)));
    SV_Shutdown(); NET_Shutdown();
}

TEST(server_net, find_client_by_loopback_skips_free_slot) {
    netadr_t loopback = { .type = NA_LOOPBACK };

    reset_server_state(2);
    svs.num_clients = 2;
    svs.clients[0].state = cs_free;
    svs.clients[1].state = cs_connected;
    svs.clients[1].netchan.remote_address = loopback;

    T_ASSERT(SV_FindClientByAddr(&loopback) == &svs.clients[1]);
}

TEST(server_net, server_snapshot_ring_scales_to_client_capacity) {
    reset_server_state(4);

    SV_InitGame();
    /* History is required; the old test omitted it before the per-frame packet budget was reduced. */
    T_EQ(svs.num_client_entities, (uint32_t)(MAX(test_ge.max_clients * SNAPSHOT_RING_ENTITIES_PER_CLIENT,
                                                 2 * MAX_PACKET_ENTITIES) * UPDATE_BACKUP));
    T_ASSERT(svs.num_client_entities < (uint32_t)(UPDATE_BACKUP * test_ge.max_clients * MAX_GAME_ENTITIES));
    T_ASSERT(svs.client_entities != NULL);
}

TEST(server_net, snapshot_overflow_keeps_nearest_entities_in_wire_order) {
    static struct client_s game_client;
    client_t *client;
    clientFrame_t *frame;

    reset_server_state(1);
    SV_InitGame();
    client = &svs.clients[0]; frame = &client->frames[0];
    memset(&game_client, 0, sizeof(game_client));
    test_edicts[0].client = &game_client; client->edict = &test_edicts[0];
    test_ge.num_edicts = MAX_PACKET_ENTITIES + 3;
    for (int i = 1; i < test_ge.num_edicts; i++) {
        test_edicts[i].inuse = true;
        test_edicts[i].s.number = i; test_edicts[i].s.model = 1;
        test_edicts[i].s.player = 1;
        /* Half a unit apart, so all of them stay inside the fallback visibility range (VISUAL_DISTANCE). */
        test_edicts[i].s.origin.x = 0.5f * (float)(test_ge.num_edicts - i);
    }

    SV_BuildClientFrame(client);

    T_EQ(frame->num_entities, MAX_PACKET_ENTITIES);
    FOR_LOOP(i, frame->num_entities)
        T_EQ(svs.client_entities[frame->first_entity + i].number, i + 3);
    SV_Shutdown();
}

/* The survivors of an overflow come back in edict order however the heap left them (#1269): here every other edict,
 * across many 64-bit words of the sort's marks, and again in a second snapshot, which must not see the first's. */
TEST(server_net, snapshot_overflow_puts_scattered_survivors_in_wire_order) {
    static struct client_s game_client;
    client_t *client;

    reset_server_state(1);
    SV_InitGame();
    client = &svs.clients[0];
    memset(&game_client, 0, sizeof(game_client));
    test_edicts[0].client = &game_client; client->edict = &test_edicts[0];
    test_ge.num_edicts = 2 * MAX_PACKET_ENTITIES + 70;
    for (int i = 1; i < test_ge.num_edicts; i++) {
        test_edicts[i].inuse = true;
        test_edicts[i].s.number = i; test_edicts[i].s.model = 1;
        test_edicts[i].s.player = 1;
        /* Even edicts nearer the further their number, odd ones beyond every even one, all inside VISUAL_DISTANCE. */
        test_edicts[i].s.origin.x = i % 2 ? 1100.0f + 0.05f * (float)i : 0.25f * (float)i;
    }
    FOR_LOOP(pass, 2) {
        clientFrame_t const *frame;
        SV_BuildClientFrame(client);
        frame = &client->frames[(client->built_frames - 1) & UPDATE_MASK];
        T_EQ(frame->num_entities, MAX_PACKET_ENTITIES);
        FOR_LOOP(i, frame->num_entities)
            T_EQ(svs.client_entities[(frame->first_entity + i) % svs.num_client_entities].number, 2 * (i + 1));
    }
    SV_Shutdown();
}

/* The merge used 9999 as its "list exhausted" sentinel while entity numbers go up to MAX_GAME_ENTITIES: a delta
 * whose lists ended in entities above 9999 looped forever or dereferenced a missing entity. Spawn maps reach those
 * numbers (docs/games/warcraft-3/long-spawn-games.md). */
void SV_EmitPacketEntities(clientFrame_t const *from, clientFrame_t const *to, sizeBuf_t *msg);

TEST(server_net, snapshot_delta_handles_entity_numbers_above_9999) {
    static uint8_t buffer[65536];
    clientFrame_t from = { 0 }, to = { 0 };
    sizeBuf_t msg;
    uint32_t const old_numbers[] = { 10, 10500, 15000 }, new_numbers[] = { 10, 12000, 15999 };

    reset_server_state(1);
    SV_InitGame();
    from.first_entity = 0; from.num_entities = 3;
    to.first_entity = 3; to.num_entities = 3;
    FOR_LOOP(i, 3) {
        entityState_t *old = &svs.client_entities[from.first_entity + i], *new = &svs.client_entities[to.first_entity + i];
        memset(old, 0, sizeof(*old)); memset(new, 0, sizeof(*new));
        old->number = old_numbers[i]; old->model = 1;
        new->number = new_numbers[i]; new->model = 1; new->origin.x = 64.0f;
    }
    SZ_Init(&msg, buffer, sizeof(buffer));
    SV_EmitPacketEntities(&from, &to, &msg);
    T_ASSERT(!msg.overflowed);
    T_ASSERT(msg.cursize > 0 && msg.cursize < 1024); /* three changes, not a runaway stream of removes */
    SZ_Init(&msg, buffer, sizeof(buffer));
    SV_EmitPacketEntities(&to, &from, &msg); /* and back: the new list ends first */
    T_ASSERT(!msg.overflowed);
    T_ASSERT(msg.cursize > 0 && msg.cursize < 1024);
    SV_Shutdown();
}

/* An entity new to a client's snapshot is listed even when nothing changed since its signon baseline, as Quake II
 * forces it: the client starts a full snapshot from an empty table, so an unlisted entity is one it must not draw. */
TEST(server_net, new_snapshot_entity_unchanged_since_its_baseline_is_still_listed) {
    static uint8_t buffer[1024];
    clientFrame_t const to = { .first_entity = 0, .num_entities = 1 };
    sizeBuf_t msg;
    uint32_t bits = 1;

    reset_server_state(1);
    SV_InitGame();
    test_edicts[5].s = (entityState_t){ .number = 5, .model = 3, .origin = { 64, 0, 0 } };
    test_edicts[5].svflags = SVF_STATIC_SCENERY; /* only scenery has a baseline (#2211) */
    test_ge.num_edicts = 6;
    SV_CreateBaseline();
    svs.client_entities[0] = test_edicts[5].s;
    SZ_Init(&msg, buffer, sizeof(buffer));
    SV_EmitPacketEntities(NULL, &to, &msg);
    msg.readcount = 0;
    T_EQ(MSG_ReadByte(&msg), svc_packetentities);
    T_EQ(MSG_ReadEntityBits(&msg, &bits), 5);
    T_EQ(bits, 0);
    T_EQ(MSG_ReadEntityBits(&msg, &bits), 0); /* the end of the list */
    T_EQ(bits, 0);
    SV_Shutdown();
}

TEST(server_net, snapshot_overflow_retains_game_prioritized_minimap_contact) {
    static struct client_s game_client;
    client_t *client;
    clientFrame_t *frame;
    uint32_t contact_number = MAX_PACKET_ENTITIES + 1;
    bool contact_retained = false;

    reset_server_state(1);
    SV_InitGame();
    client = &svs.clients[0]; frame = &client->frames[0];
    memset(&game_client, 0, sizeof(game_client));
    test_edicts[0].client = &game_client; client->edict = &test_edicts[0];
    game_client.ps.number = 0;
    test_ge.IsSnapshotPriorityEntity = test_snapshot_priority_entity;
    test_ge.num_edicts = MAX_PACKET_ENTITIES + 2;
    for (int i = 1; i < test_ge.num_edicts; i++) {
        test_edicts[i].inuse = true;
        test_edicts[i].s.number = i; test_edicts[i].s.model = 1;
        test_edicts[i].s.player = 2;
        test_edicts[i].s.origin.x = 1200.0f;
    }
    test_edicts[contact_number].s.class_id = MAKEFOURCC('m', 'm', 'c', 't');
    test_edicts[contact_number].s.origin.x = 1200.0f;

    SV_BuildClientFrame(client);

    T_EQ(frame->num_entities, MAX_PACKET_ENTITIES);
    FOR_LOOP(i, frame->num_entities)
        if (svs.client_entities[frame->first_entity + i].number == contact_number) contact_retained = true;
    T_ASSERT(contact_retained);
    SV_Shutdown();
}

TEST(server_net, snapshot_owner_only_entity_reaches_only_owner) {
    static struct client_s game_clients[2];
    client_t *owner, *other;
    clientFrame_t *frame;

    reset_server_state(2);
    SV_InitGame();
    owner = &svs.clients[0]; other = &svs.clients[1];
    memset(game_clients, 0, sizeof(game_clients));
    test_edicts[0].client = &game_clients[0]; owner->edict = &test_edicts[0];
    test_edicts[1].client = &game_clients[1]; other->edict = &test_edicts[1];
    game_clients[0].ps.number = 0; game_clients[1].ps.number = 1;
    test_ge.num_edicts = 3;
    test_edicts[2].inuse = true; test_edicts[2].s.number = 2; test_edicts[2].s.model = 1;
    test_edicts[2].s.player = 0; test_edicts[2].svflags = SVF_OWNER_ONLY;

    SV_BuildClientFrame(owner);
    frame = &owner->frames[0];
    T_EQ(frame->num_entities, 1);
    T_EQ(svs.client_entities[frame->first_entity].number, 2);
    SV_BuildClientFrame(other);
    T_EQ(other->frames[0].num_entities, 0);
    SV_Shutdown();
}

TEST(server_net, lobby_start_preserves_connected_clients) {
    mapInfo_t info;
    lobbySlot_t slot;
    netadr_t remote = { NA_IP, { 127, 0, 0, 1 }, { 0 }, htons(PORT_SERVER + 13) };

    NET_Shutdown();
    T_ASSERT(use_free_game_port());
    reset_server_state(4);
    memset(&info, 0, sizeof(info));
    test_mapinfo = &info;

    SV_StartLobby("Maps\\Melee\\Test.w3m");
    T_EQ(sv.state, ss_lobby);
    T_EQ(svs.num_clients, 1);
    T_ASSERT(!NET_IsConfigured(NS_CLIENT));
    T_ASSERT(NET_IsConfigured(NS_SERVER));
    SV_LobbySetConfig(2, 2, "Test");
    memset(&slot, 0, sizeof(slot));
    slot.visible = true;
    slot.handicap = 100; /* full hit points; the lobby refuses 0 */
    slot.client = MAX_CLIENTS;
    slot.map_player = 0;
    slot.type = LOBBY_SLOT_HUMAN;
    slot.race = kPlayerRaceHuman;
    slot.team = 0;
    slot.color = 0;
    snprintf(slot.name, sizeof(slot.name), "Host");
    SV_LobbySetSlot(0, &slot);
    slot.type = LOBBY_SLOT_OPEN;
    slot.map_player = 1;
    slot.race = kPlayerRaceOrc;
    slot.team = 1;
    slot.color = 1;
    snprintf(slot.name, sizeof(slot.name), "Open");
    SV_LobbySetSlot(1, &slot);
    SV_DirectConnect(&remote, "\\name\\Remote", 0);
    T_EQ(svs.num_clients, 2);
    T_EQ(svs.clients[1].playernum, 1);

    /* The host waits for every joined player's copy of the map. */
    SV_Map("Maps\\Melee\\Test.w3m");
    T_EQ(sv.state, ss_lobby);
    SV_LobbyUpdateWaiting();
    T_STREQ(Cvar_String("sv_lobby_waiting", ""), "1");
    snprintf(svs.clients[1].map_ready_path, sizeof(svs.clients[1].map_ready_path), "Maps\\Melee\\Test.w3m");
    SV_LobbyUpdateWaiting();
    T_STREQ(Cvar_String("sv_lobby_waiting", ""), "0");

    SV_Map("Maps\\Melee\\Test.w3m");

    T_EQ(sv.state, ss_game);
    T_EQ(svs.num_clients, 2);
    T_EQ(test_game_shutdowns, 0);
    T_EQ(svs.clients[0].state, cs_connected);
    T_EQ(svs.clients[0].netchan.remote_address.type, NA_LOOPBACK);
    T_EQ(svs.clients[1].state, cs_connected);
    T_EQ(svs.clients[1].netchan.remote_address.type, NA_IP);
    T_EQ(svs.clients[1].netchan.remote_address.port, remote.port);
    T_EQ(svs.clients[1].playernum, 1);
    T_STREQ(svs.clients[1].name, "Remote");

    SV_Shutdown();
    NET_Shutdown();
    test_mapinfo = NULL;
}

TEST(server_net, lobby_start_same_map_is_noop) {
    mapInfo_t info;
    lobbySlot_t slot;
    netadr_t remote = { NA_IP, { 127, 0, 0, 1 }, { 0 }, htons(PORT_SERVER + 14) };

    NET_Shutdown();
    T_ASSERT(use_free_game_port());
    reset_server_state(4);
    memset(&info, 0, sizeof(info));
    test_mapinfo = &info;

    SV_StartLobby("Maps\\Melee\\Test.w3m");
    SV_LobbySetConfig(2, 2, "Test");
    memset(&slot, 0, sizeof(slot));
    slot.visible = true;
    slot.handicap = 100; /* full hit points; the lobby refuses 0 */
    slot.client = MAX_CLIENTS;
    slot.map_player = 0;
    slot.type = LOBBY_SLOT_HUMAN;
    slot.race = kPlayerRaceHuman;
    snprintf(slot.name, sizeof(slot.name), "Host");
    SV_LobbySetSlot(0, &slot);
    slot.type = LOBBY_SLOT_OPEN;
    slot.map_player = 1;
    slot.race = kPlayerRaceOrc;
    snprintf(slot.name, sizeof(slot.name), "Open");
    SV_LobbySetSlot(1, &slot);
    SV_DirectConnect(&remote, "\\name\\Remote", 0);
    T_EQ(svs.num_clients, 2);

    SV_StartLobby("Maps\\Melee\\Test.w3m");

    T_EQ(sv.state, ss_lobby);
    T_STREQ(sv.configstrings[CS_WORLD], "Maps\\Melee\\Test.w3m");
    T_EQ(svs.num_clients, 2);
    T_EQ(svs.clients[1].state, cs_connected);
    T_EQ(svs.clients[1].netchan.remote_address.port, remote.port);

    SV_Shutdown();
    NET_Shutdown();
    test_mapinfo = NULL;
}

TEST(server_net, local_lobby_start_discards_same_map_lan_guests) {
    mapInfo_t info;
    lobbySlot_t slot;
    netadr_t remote = { NA_IP, { 127, 0, 0, 1 }, { 0 }, htons(PORT_SERVER + 14) };

    NET_Shutdown();
    T_ASSERT(use_free_game_port());
    reset_server_state(4);
    memset(&info, 0, sizeof(info));
    test_mapinfo = &info;

    SV_StartLobby("Maps\\Melee\\Test.w3m");
    SV_LobbySetConfig(2, 2, "Test");
    memset(&slot, 0, sizeof(slot));
    slot.visible = true;
    slot.handicap = 100; /* full hit points; the lobby refuses 0 */
    slot.client = MAX_CLIENTS;
    slot.map_player = 0;
    slot.type = LOBBY_SLOT_HUMAN;
    slot.race = kPlayerRaceHuman;
    snprintf(slot.name, sizeof(slot.name), "Host");
    SV_LobbySetSlot(0, &slot);
    slot.type = LOBBY_SLOT_OPEN;
    slot.map_player = 1;
    slot.race = kPlayerRaceOrc;
    snprintf(slot.name, sizeof(slot.name), "Open");
    SV_LobbySetSlot(1, &slot);
    SV_DirectConnect(&remote, "\\name\\Remote", 0);
    T_EQ(svs.num_clients, 2);

    T_ASSERT(SV_StartLocalLobby("Maps\\Melee\\Test.w3m"));
    T_EQ(sv.state, ss_lobby);
    T_EQ(svs.num_clients, 1);
    T_ASSERT(!NET_IsConfigured(NS_SERVER));

    SV_LobbySetConfig(2, 2, "Test");
    slot.type = LOBBY_SLOT_HUMAN;
    slot.map_player = 0;
    SV_LobbySetSlot(0, &slot);
    T_EQ(svs.clients[0].lobby_slot, 0);
    SV_Map("Maps\\Melee\\Test.w3m");
    T_EQ(sv.state, ss_game);
    T_EQ(svs.num_clients, 1);
    T_EQ(svs.clients[0].netchan.remote_address.type, NA_LOOPBACK);

    SV_Shutdown();
    NET_Shutdown();
    test_mapinfo = NULL;
}

TEST(server_net, lobby_map_transition_preserves_client_indices_with_holes) {
    mapInfo_t info = { 0 };
    lobbySlot_t slot = { 0 };
    netadr_t remote_a = { NA_IP, { 127, 0, 0, 1 }, { 0 }, htons(PORT_SERVER + 32) };
    netadr_t remote_b = { NA_IP, { 127, 0, 0, 1 }, { 0 }, htons(PORT_SERVER + 33) };

    NET_Shutdown();
    T_ASSERT(use_free_game_port());
    reset_server_state(4);
    test_mapinfo = &info;
    SV_StartLobby("Maps\\Melee\\Before.w3m");
    SV_LobbySetConfig(4, 4, "Before");
    slot.visible = true;
    slot.handicap = 100; /* full hit points; the lobby refuses 0 */
    slot.client = MAX_CLIENTS;
    slot.type = LOBBY_SLOT_OPEN;
    slot.map_player = 0;
    SV_LobbySetSlot(0, &slot);
    slot.map_player = 1;
    SV_LobbySetSlot(1, &slot);
    slot.map_player = 2;
    SV_LobbySetSlot(2, &slot);
    slot.type = LOBBY_SLOT_HUMAN;
    slot.map_player = 0;
    SV_LobbySetSlot(0, &slot);
    SV_DirectConnect(&remote_a, "\\name\\A", 0);
    SV_DirectConnect(&remote_b, "\\name\\B", 0);
    T_EQ(svs.num_clients, 3);
    T_EQ(svs.lobby.slots[2].client, 2);

    SV_DropClient(&svs.clients[1]);
    svs.realtime += BZ_CLIENT_ZOMBIE_MSEC;
    SV_ReapZombieClients();
    T_EQ(svs.clients[1].state, cs_free);
    T_EQ(svs.clients[2].state, cs_connected);

    SV_Map("Maps\\Melee\\After.w3m");

    T_EQ(svs.num_clients, 3);
    T_EQ(svs.clients[1].state, cs_free);
    T_EQ(svs.clients[2].state, cs_connected);
    T_EQ(svs.clients[2].netchan.remote_address.port, remote_b.port);
    T_EQ(svs.lobby.slots[2].client, 2);
    T_EQ(svs.lobby.slots[2].occupied, true);

    SV_Shutdown();
    NET_Shutdown();
    test_mapinfo = NULL;
}

TEST(server_net, lobby_rejects_remote_when_slots_full) {
    mapInfo_t info;
    lobbySlot_t slot;
    netadr_t remote = { NA_IP, { 127, 0, 0, 1 }, { 0 }, htons(PORT_SERVER + 15) };

    NET_Shutdown();
    T_ASSERT(use_free_game_port());
    reset_server_state(4);
    memset(&info, 0, sizeof(info));
    test_mapinfo = &info;

    SV_StartLobby("Maps\\Melee\\Test.w3m");
    SV_LobbySetConfig(2, 1, "Test");
    memset(&slot, 0, sizeof(slot));
    slot.visible = true;
    slot.handicap = 100; /* full hit points; the lobby refuses 0 */
    slot.client = MAX_CLIENTS;
    slot.map_player = 0;
    slot.type = LOBBY_SLOT_HUMAN;
    slot.race = kPlayerRaceHuman;
    snprintf(slot.name, sizeof(slot.name), "Host");
    SV_LobbySetSlot(0, &slot);

    T_EQ(svs.num_clients, 1);
    SV_DirectConnect(&remote, "\\name\\Remote", 0);
    T_EQ(svs.num_clients, 1);

    SV_Shutdown();
    NET_Shutdown();
    test_mapinfo = NULL;
}

TEST(server_net, lobby_setup_message_round_trips_slot_table) {
    uint8_t msg_buf[MAX_MSGLEN];
    sizeBuf_t msg = { msg_buf, MAX_MSGLEN, 0, 0 };
    client_t *cl;
    char text[128];

    reset_server_state(4);
    sv.state = ss_lobby;
    svs.num_clients = 1;
    cl = &svs.clients[0];
    cl->state = cs_connected;
    cl->lobby_slot = 1;
    SZ_Init(&cl->netchan.message, cl->netchan.message_buf, MAX_MSGLEN);
    memset(&svs.lobby, 0, sizeof(svs.lobby));
    svs.lobby.active = true;
    snprintf(svs.lobby.map_path, sizeof(svs.lobby.map_path), "Maps\\Melee\\Test.w3m");
    snprintf(svs.lobby.map_name, sizeof(svs.lobby.map_name), "Test Map");
    svs.lobby.game_speed = 3;
    svs.lobby.options = 0x80000648u; /* the top bit proves all 32 travel */
    svs.lobby.slot_count = 2;
    svs.lobby.revision = 7;
    svs.lobby.teams = 4;
    svs.lobby.slots[1].visible = true;
    svs.lobby.slots[1].occupied = true;
    svs.lobby.slots[1].client = 0;
    svs.lobby.slots[1].map_player = 4;
    svs.lobby.slots[1].type = LOBBY_SLOT_HUMAN;
    svs.lobby.slots[1].race = kPlayerRaceNightElf;
    svs.lobby.slots[1].team = 2;
    svs.lobby.slots[1].color = 6;
    svs.lobby.slots[1].difficulty = 2;
    svs.lobby.slots[1].handicap = 70;
    svs.lobby.slots[1].picks = LOBBY_PICK_RACE | LOBBY_PICK_HANDICAP;
    snprintf(svs.lobby.slots[1].name, sizeof(svs.lobby.slots[1].name), "Remote");

    SV_LobbyWriteSetup(cl);
    msg.data = cl->netchan.message.data;
    msg.cursize = cl->netchan.message.cursize;
    msg.readcount = 0;

    T_EQ(MSG_ReadByte(&msg), svc_lobby_setup);
    MSG_ReadString(&msg, text);
    T_STREQ(text, "Maps\\Melee\\Test.w3m");
    MSG_ReadString(&msg, text);
    T_STREQ(text, "Test Map");
    T_EQ(MSG_ReadByte(&msg), 3);
    T_EQ((uint32_t)MSG_ReadLong(&msg), 0x80000648u); /* the host's options, v45 */
    T_EQ(MSG_ReadByte(&msg), 2);
    T_EQ(MSG_ReadByte(&msg), 1);
    T_EQ(MSG_ReadLong(&msg), 7);
    T_EQ(MSG_ReadByte(&msg), 0); /* not starting */
    T_EQ(MSG_ReadByte(&msg), 0); /* no countdown line */
    T_EQ(MSG_ReadByte(&msg), 4); /* teams a player may pick from */
    FOR_LOOP(i, 1) {
        T_EQ(MSG_ReadByte(&msg), 0);
        T_EQ(MSG_ReadByte(&msg), 0);
        T_EQ(MSG_ReadByte(&msg), 255);
        T_EQ(MSG_ReadByte(&msg), 255);
        T_EQ(MSG_ReadByte(&msg), 0);
        T_EQ(MSG_ReadByte(&msg), 0);
        T_EQ(MSG_ReadByte(&msg), 0);
        T_EQ(MSG_ReadByte(&msg), 0);
        T_EQ(MSG_ReadByte(&msg), 0); /* difficulty */
        T_EQ(MSG_ReadByte(&msg), 0); /* handicap */
        T_EQ(MSG_ReadByte(&msg), 0); /* picks */
        MSG_ReadString(&msg, text);
        T_STREQ(text, "");
    }
    T_EQ(MSG_ReadByte(&msg), 1);
    T_EQ(MSG_ReadByte(&msg), 1);
    T_EQ(MSG_ReadByte(&msg), 0);
    T_EQ(MSG_ReadByte(&msg), 4);
    T_EQ(MSG_ReadByte(&msg), LOBBY_SLOT_HUMAN);
    T_EQ(MSG_ReadByte(&msg), kPlayerRaceNightElf);
    T_EQ(MSG_ReadByte(&msg), 2);
    T_EQ(MSG_ReadByte(&msg), 6);
    T_EQ(MSG_ReadByte(&msg), 2);
    T_EQ(MSG_ReadByte(&msg), 70);
    T_EQ(MSG_ReadByte(&msg), LOBBY_PICK_RACE | LOBBY_PICK_HANDICAP);
    MSG_ReadString(&msg, text);
    T_STREQ(text, "Remote");
}

/* A slot's AI level and handicap reach its map player when the game starts; a player no slot names keeps 0, the
 * game's own defaults. A handicap outside 1..100 would give the units no hit points (or more than their type's), so
 * such a slot is refused and keeps its settings. */
TEST(server_net, lobby_slot_difficulty_and_handicap_reach_the_map_player) {
    mapInfo_t info = { 0 };
    lobbySlot_t slot = { .visible = true, .client = MAX_CLIENTS, .map_player = 1, .type = LOBBY_SLOT_COMPUTER,
                         .race = kPlayerRaceOrc, .team = 1, .color = 1, .difficulty = 2, .handicap = 70 };

    reset_server_state(1);
    FOR_LOOP(i, 3) info.players[i].used = true, info.players[i].playerType = kPlayerTypeHuman;
    test_mapinfo = &info;
    sv.state = ss_lobby;
    memset(&svs.lobby, 0, sizeof(svs.lobby));
    svs.lobby.active = true;
    SV_LobbySetConfig(2, 2, "Test");
    SV_LobbySetSlot(1, &slot);
    T_EQ(svs.lobby.slots[1].difficulty, 2);
    T_EQ(svs.lobby.slots[1].handicap, 70);
    FOR_LOOP(i, 2) {
        lobbySlot_t bad = slot;
        bad.difficulty = 0;
        bad.handicap = i ? 101 : 0;
        SV_LobbySetSlot(1, &bad);
        T_EQ(svs.lobby.slots[1].difficulty, 2);
        T_EQ(svs.lobby.slots[1].handicap, 70);
    }
    info.players[2].handicap = 55; /* left from an earlier load */
    SV_ApplyLobbySettings(&info);
    T_EQ(info.players[1].playerType, kPlayerTypeComputer);
    T_EQ(info.players[1].difficulty, 2);
    T_EQ(info.players[1].handicap, 70);
    T_EQ(info.players[2].handicap, 0);
    T_EQ(info.players[2].difficulty, 0);
    SAFE_DELETE(info.players[1].playerName, MemFree);
    SAFE_DELETE(info.teams, MemFree);
    svs.lobby.active = false;
    test_mapinfo = NULL;
}

TEST(server_net, multicast_syncs_updates_to_all_connected_clients) {
    uint8_t payload[] = { 0x11, 0x22, 0x33, 0x44 };
    vec3_t origin = { 0, 0, 0 };
    reset_server_state(4);
    SZ_Init(&sv.multicast, sv.multicast_buf, sizeof(sv.multicast_buf));
    FOR_LOOP(i, 3) {
        svs.clients[i].state = cs_connected;
        SZ_Init(&svs.clients[i].netchan.message,
                svs.clients[i].netchan.message_buf, MAX_MSGLEN);
    }
    svs.num_clients = 3;

    SZ_Write(&sv.multicast, payload, sizeof(payload));
    SV_Multicast(&origin, MULTICAST_ALL_R);

    FOR_LOOP(i, 3) {
        T_EQ(svs.clients[i].netchan.message.cursize, (int)sizeof(payload));
        T_ASSERT(memcmp(svs.clients[i].netchan.message.data, payload, sizeof(payload)) == 0);
    }
    T_EQ(sv.multicast.cursize, 0);
}

TEST(server_net, lobby_chat_broadcasts_to_connected_clients) {
    uint8_t msg_buf[MAX_MSGLEN];
    sizeBuf_t msg = { msg_buf, MAX_MSGLEN, 0, 0 };
    netadr_t from;
    char text[512];

    NET_Shutdown();
    reset_server_state(4);
    drain_client_packets();
    sv.state = ss_lobby;
    svs.num_clients = 2;
    FOR_LOOP(i, svs.num_clients) {
        svs.clients[i].state = cs_connected;
        svs.clients[i].netchan.remote_address.type = NA_LOOPBACK;
        SZ_Init(&svs.clients[i].netchan.message,
                svs.clients[i].netchan.message_buf,
                MAX_MSGLEN);
    }

    SV_LobbyBroadcastChatFrom(0, "Host", "hello team");

    FOR_LOOP(i, svs.num_clients) {
        T_ASSERT(NET_GetPacket(NS_CLIENT, &from, &msg));
        T_EQ(MSG_ReadByte(&msg), svc_lobby_chat);
        T_EQ(MSG_ReadByte(&msg), i == 0 ? 1 : 0);
        MSG_ReadString(&msg, text);
        T_STREQ(text, "Host: hello team");
    }
    /* The real client command must use the same name as its lobby slot. */
    uint8_t command_buf[128];
    sizeBuf_t command = { .data = command_buf, .maxsize = sizeof(command_buf) };
    strlcpy(svs.clients[1].name, "Guest Player", sizeof(svs.clients[1].name));
    MSG_WriteString(&command, "lobby_say guest ready");
    SV_ExecuteUserCommand(&command, &svs.clients[1]);
    FOR_LOOP(i, svs.num_clients) {
        T_ASSERT(NET_GetPacket(NS_CLIENT, &from, &msg));
        T_EQ(MSG_ReadByte(&msg), svc_lobby_chat);
        T_EQ(MSG_ReadByte(&msg), i == 1 ? 1 : 0);
        MSG_ReadString(&msg, text);
        T_STREQ(text, "Guest Player: guest ready");
    }

    /* Local host lobby_say uses client 0's player name rather than hardcoded "Player". */
    strlcpy(svs.clients[0].name, "Arthas", sizeof(svs.clients[0].name));
    SV_LobbySayHost("host ready");
    FOR_LOOP(i, svs.num_clients) {
        T_ASSERT(NET_GetPacket(NS_CLIENT, &from, &msg));
        T_EQ(MSG_ReadByte(&msg), svc_lobby_chat);
        T_EQ(MSG_ReadByte(&msg), i == 0 ? 1 : 0);
        MSG_ReadString(&msg, text);
        T_STREQ(text, "Arthas: host ready");
    }

    /* System/status notices with no sender arrive unprefixed so UI styles them separately from player chat. */
    SV_LobbyBroadcastChat(NULL, "Guest Player has the map.");
    FOR_LOOP(i, svs.num_clients) {
        T_ASSERT(NET_GetPacket(NS_CLIENT, &from, &msg));
        T_EQ(MSG_ReadByte(&msg), svc_lobby_chat);
        T_EQ(MSG_ReadByte(&msg), 0);
        MSG_ReadString(&msg, text);
        T_STREQ(text, "Guest Player has the map.");
    }
}

/* Early and late clients receive the same loading resources, before any world-only configstrings. */
TEST(server_net, loading_batch_precedes_world_and_retains_resource_indices) {
    mapInfo_t info = { 0 };
    bool model = false, image = false, font = false;
    uint8_t buf[MAX_MSGLEN], packed[4096] = { 0 }, layout[256];
    sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf) };
    netadr_t from;
    NET_Shutdown(); reset_server_state(1); test_mapinfo = &info;
    uint32_t before = map_defer_count;
    uint32_t loading_before = cm_loading_frame_calls;
    SV_Map("Test.w3m");
    T_EQ(map_defer_count, before + 1);
    T_EQ(cm_loading_frame_calls, loading_before + 1);
    drain_client_packets();
    /* A connection after world loading must still receive only the original loading dependencies. */
    SV_SendLoadingScreen(&svs.clients[0]);
    T_ASSERT(NET_GetPacket(NS_CLIENT, &from, &msg));
    uint32_t bytes = 0;
    while (msg.readcount < msg.cursize) {
        int op = MSG_ReadByte(&msg);
        if (op == svc_loading_screen) {
            T_ASSERT(model && image && font);
            T_EQ(MSG_ReadLong(&msg), sv.loading.cursize);
            T_EQ(MSG_ReadLong(&msg), 0);
            bytes = MSG_ReadLong(&msg);
            T_EQ(bytes, sv.loading.cursize);
            T_ASSERT(MSG_Read(&msg, packed, bytes));
        } else {
            T_EQ(op, svc_configstring);
            int index = MSG_ReadShort(&msg);
            cstring_t name = MSG_ReadString2(&msg);
            T_EQ(bytes, 0);
            if (index == CS_MODELS + 1) { T_STREQ(name, "Loading.mdx"); model = true; }
            if (index == CS_IMAGES + 1) { T_STREQ(name, "Loading.blp"); image = true; }
            if (index == CS_FONTS + 1) { T_STREQ(name, "Loading.ttf,18"); font = true; }
            T_ASSERT(index != CS_MODELS + 2);
        }
    }
    T_EQ(bytes, sv.loading.cursize);
    uLongf size = sizeof(layout);
    T_EQ(uncompress(layout, &size, packed, bytes), Z_OK);
    T_EQ(size, 7); T_EQ(layout[0], LAYER_LOADING);
    T_EQ(memcmp(packed, sv.loading.data, bytes), 0);
    T_STREQ(sv.configstrings[CS_MODELS + 2], "World.mdx");
    SV_Shutdown(); test_mapinfo = NULL;
}

/* Dedicated startup must not defer commands on behalf of a nonexistent local client. */
TEST(server_net, dedicated_map_does_not_defer_operator_commands_for_a_local_client) {
    mapInfo_t info = { 0 };
    NET_Shutdown(); reset_server_state(1); test_mapinfo = &info;
    uint32_t before = map_defer_count;
    test_client_stubs_set_cvar("dedicated", "1");
    SV_Map("Test.w3m");
    T_EQ(map_defer_count, before);
    SV_Shutdown(); test_mapinfo = NULL;
    test_client_stubs_set_cvar("dedicated", "0");
}

TEST(server_net, listen_session_takes_the_latest_transition_outside_the_frame) {
    sessionRequest_t pending;
    NET_Shutdown(); reset_server_state(1);
    test_client_stubs_set_cvar("dedicated", "0");
    SV_RequestSession(SESSION_LEVEL, "Old.w3m");
    SV_RequestSession(SESSION_LEVEL, "Test.w3m");
    SV_Frame(FRAMETIME);
    /* The listen host must take it outside SV_Frame so it can show the map's
     * scenes before applying the same server transition as dedicated. */
    T_EQ(session_map_loads, 0);
    T_ASSERT(SV_TakeSessionTransition(&pending)); T_EQ(pending.type, SESSION_LEVEL);
    T_STREQ(pending.arg, "Test.w3m");
    T_ASSERT(!SV_TakeSessionTransition(&pending));
    SV_Shutdown();
}

/* A host with guests ends their game before it watches the map's scenes; its own client is no guest, nor is one whose
 * connection is over. */
TEST(server_net, a_guest_is_another_machine_that_is_still_here) {
    reset_server_state(2);
    svs.num_clients = 2;
    svs.clients[0].state = cs_spawned;
    svs.clients[0].netchan.remote_address.type = NA_LOOPBACK;
    svs.clients[1].state = cs_zombie;
    svs.clients[1].netchan.remote_address.type = NA_IP;
    T_ASSERT(!SV_HasGuests());
    svs.clients[1].state = cs_connected; /* still loading */
    T_ASSERT(SV_HasGuests());
    svs.clients[1].state = cs_spawned;
    T_ASSERT(SV_HasGuests());
    reset_server_state(1);
}

TEST(server_net, dedicated_applies_only_the_transitions_of_maps) {
    sessionRequest_t pending;
    mapInfo_t info = { 0 };
    NET_Shutdown(); reset_server_state(1); test_mapinfo = &info;
    test_client_stubs_set_cvar("dedicated", "1");
    uint32_t const local_pumps = cm_loading_frame_calls;
    SV_RequestSession(SESSION_LOAD, "chapter-01");
    SV_RequestSession(SESSION_MENU, "menu_main");
    T_ASSERT(!SV_TakeSessionTransition(&pending));
    SV_RequestSession(SESSION_LEVEL, "Test.w3m");
    session_queue_from_load = true;
    SV_Frame(FRAMETIME);
    T_EQ(session_map_loads, 1);
    T_STREQ(sv.configstrings[CS_WORLD], "Test.w3m");
    SV_Frame(FRAMETIME);
    T_EQ(session_map_loads, 2);
    T_STREQ(sv.configstrings[CS_WORLD], "Next.w3m");
    T_EQ(cm_loading_frame_calls, local_pumps);
    SV_Shutdown(); test_mapinfo = NULL;
    test_client_stubs_set_cvar("dedicated", "0");
}

TEST(server_net, failed_dedicated_transition_discards_requests_from_failed_map) {
    sessionRequest_t pending;
    mapInfo_t info = { 0 };
    NET_Shutdown(); reset_server_state(1); test_mapinfo = &info;
    test_client_stubs_set_cvar("dedicated", "1");
    SV_RequestSession(SESSION_LEVEL, "Fails.w3m");
    session_queue_from_load = session_fail_load = true;
    SV_Frame(FRAMETIME);
    T_EQ(session_map_loads, 1);
    T_EQ(sv.state, ss_dead);
    T_ASSERT(!SV_TakeSessionTransition(&pending));
    SV_Frame(FRAMETIME);
    T_EQ(session_map_loads, 1);
    SV_Shutdown(); test_mapinfo = NULL;
    test_client_stubs_set_cvar("dedicated", "0");
}

/* Chunk framing preserves binary bytes while respecting the real UDP signon budget. */
TEST(server_net, loading_screen_chunks_fit_udp) {
    uint8_t buf[MAX_MSGLEN], data[4096];
    sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf) };
    uint32_t bytes = 0, chunks = 0;
    NET_Shutdown(); reset_server_state(1);
    unsigned short const port = bind_server_socket();
    T_ASSERT(port);
    int sock = open_client_socket();
    T_ASSERT(sock >= 0);
    struct timeval timeout = { .tv_sec = 1 };
    T_EQ(setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)), 0);
    send_connect_oob(sock, port); pump_server_connects();
    T_ASSERT(recv_client_connect_oob(sock));
    fcntl(sock, F_SETFL, fcntl(sock, F_GETFL, 0) & ~O_NONBLOCK);
    FOR_LOOP(i, sizeof(data)) data[i] = (uint8_t)i;
    SZ_Init(&sv.loading, MemAlloc(sizeof(data)), sizeof(data));
    MSG_Write(&sv.loading, data, sizeof(data));
    SV_SendLoadingScreen(&svs.clients[0]);
    while (bytes < sizeof(data)) {
        int size = recv_netchan(sock, buf, sizeof(buf));
        T_ASSERT(size > 0 && size <= BZ_SIGNON_SIZE);
        if (size <= 0 || size > BZ_SIGNON_SIZE) break;
        msg.cursize = size; msg.readcount = 0;
        while (msg.readcount < msg.cursize) {
            int op = MSG_ReadByte(&msg);
            if (op == svc_configstring) {
                T_EQ(bytes, 0);
                MSG_ReadShort(&msg); MSG_ReadString2(&msg);
                continue;
            }
            T_EQ(op, svc_loading_screen);
            T_EQ(MSG_ReadLong(&msg), sizeof(data));
            T_EQ(MSG_ReadLong(&msg), bytes);
            uint32_t len = MSG_ReadLong(&msg);
            T_ASSERT(len && len <= sizeof(data) - bytes && len <= msg.cursize - msg.readcount);
            T_EQ(memcmp(msg.data + msg.readcount, data + bytes, len), 0);
            msg.readcount += len; bytes += len; chunks++;
        }
    }
    T_EQ(bytes, sizeof(data)); T_ASSERT(chunks > 1);
    SAFE_DELETE(sv.loading.data, MemFree);
    close(sock); NET_Shutdown();
}

/* Even the maximum compressed stream must leave room for framing below the loopback reader's limit. */
TEST(server_net, loading_screen_maximum_stream_splits_loopback) {
    uint8_t buf[MAX_MSGLEN];
    sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf) };
    netadr_t from;
    uint32_t bytes = 0, chunks = 0;
    NET_Shutdown(); reset_server_state(1);
    SV_ClientConnect(); drain_client_packets();
    SZ_Init(&sv.loading, MemAlloc(MAX_MSGLEN), MAX_MSGLEN);
    sv.loading.cursize = MAX_MSGLEN;
    FOR_LOOP(i, MAX_MSGLEN) sv.loading.data[i] = (uint8_t)i;
    SV_SendLoadingScreen(&svs.clients[0]);
    while (NET_GetPacket(NS_CLIENT, &from, &msg)) {
        T_ASSERT(msg.cursize < MAX_MSGLEN);
        while (msg.readcount < msg.cursize) {
            int op = MSG_ReadByte(&msg);
            if (op == svc_configstring) {
                MSG_ReadShort(&msg); MSG_ReadString2(&msg);
                continue;
            }
            T_EQ(op, svc_loading_screen);
            T_EQ(MSG_ReadLong(&msg), MAX_MSGLEN); T_EQ(MSG_ReadLong(&msg), bytes);
            uint32_t len = MSG_ReadLong(&msg);
            T_ASSERT(len && len <= MAX_MSGLEN - bytes && len <= msg.cursize - msg.readcount);
            T_EQ(memcmp(msg.data + msg.readcount, sv.loading.data + bytes, len), 0);
            msg.readcount += len; bytes += len; chunks++;
        }
    }
    T_EQ(bytes, MAX_MSGLEN); T_EQ(chunks, 2);
    SAFE_DELETE(sv.loading.data, MemFree);
    NET_Shutdown();
}

/* Layouts larger than the old slot budget retain every authored text byte and animation directive. */
TEST(server_net, loading_screen_preserves_full_text_and_geometry) {
    uint8_t raw[MAX_MSGLEN];
    char text[4096];
    uint32_t seed = 1;
    uiFrame_t empty = { .tex.coord = { 0, 255, 0, 255 } };
    uiFrame_t frame = { .number = 1, .flags.type = FT_STRING, .size = { .width = 321, .height = 123 }, .tex.coord = { 0, 255, 0, 255 } };
    reset_server_state(1);
    FOR_LOOP(i, sizeof(text) - 1) {
        seed = seed * 1664525u + 1013904223u;
        text[i] = ' ' + (seed >> 24) % 95;
    }
    text[sizeof(text) - 1] = 0; frame.text = text;
    SZ_Init(&sv.multicast, sv.multicast_buf, sizeof(sv.multicast_buf));
    MSG_WriteByte(&sv.multicast, svc_layout); MSG_WriteByte(&sv.multicast, LAYER_LOADING);
    MSG_WriteDeltaUIFrame(&sv.multicast, &empty, &frame, true); MSG_WriteByte(&sv.multicast, 0);
    frame.number = 2; frame.flags.type = FT_SPRITE; frame.text = "#!123";
    MSG_WriteDeltaUIFrame(&sv.multicast, &empty, &frame, true); MSG_WriteByte(&sv.multicast, 0);
    MSG_WriteLong(&sv.multicast, 0); MSG_WriteShort(&sv.multicast, 0);
    T_ASSERT(SV_BuildLoadingScreen());
    T_ASSERT(sv.loading.cursize > 2048);
    uLongf size = sizeof(raw);
    T_EQ(uncompress(raw, &size, sv.loading.data, sv.loading.cursize), Z_OK);
    sizeBuf_t msg = { .data = raw, .cursize = size, .maxsize = sizeof(raw) };
    T_EQ(MSG_ReadByte(&msg), LAYER_LOADING);
    uint32_t bits, number = MSG_ReadEntityBits(&msg, &bits);
    frame = empty;
    MSG_ReadDeltaUIFrame(&msg, &frame, number, bits);
    T_EQ(frame.tex.coord[1], 255); T_EQ(frame.tex.coord[3], 255);
    T_STREQ(frame.text, text);
    T_FEQ(frame.size.width, 321, 0.001f); T_FEQ(frame.size.height, 123, 0.001f);
    T_EQ(MSG_ReadByte(&msg), 0);
    number = MSG_ReadEntityBits(&msg, &bits);
    MSG_ReadDeltaUIFrame(&msg, &frame, number, bits);
    T_EQ(frame.flags.type, FT_SPRITE); T_STREQ(frame.text, "#!123");
    SAFE_DELETE(sv.loading.data, MemFree);
}

/* An idle lobby must keep both loopback and UDP peers alive without advancing simulation or rebuilding UI. */
TEST(server_net, idle_lobby_sends_keepalives_without_simulating) {
    uint8_t buf[MAX_MSGLEN];
    sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf) };
    netadr_t from;
    NET_Shutdown(); reset_server_state(2);
    unsigned short const port = bind_server_socket();
    T_ASSERT(port);
    int sock = open_client_socket();
    T_ASSERT(sock >= 0);
    send_connect_oob(sock, port); pump_server_connects();
    T_ASSERT(recv_client_connect_oob(sock));
    fcntl(sock, F_SETFL, fcntl(sock, F_GETFL, 0) & ~O_NONBLOCK);
    SV_ClientConnect(); drain_client_packets();
    sv.state = ss_lobby;
    FOR_LOOP(i, 20) {
        SV_Frame(1000);
        T_ASSERT(NET_GetPacket(NS_CLIENT, &from, &msg));
        T_EQ(msg.cursize, 1); T_EQ(MSG_ReadByte(&msg), svc_nop);
        T_EQ(recv_netchan(sock, buf, sizeof(buf)), 1); T_EQ(buf[0], svc_nop);
        T_EQ(sv.framenum, 0); T_EQ(sv.time, 0); T_EQ(svs.num_clients, 2);
    }
    close(sock); NET_Shutdown();
}

/* A host lobby with an Open slot 1 for one real UDP guest; returns the guest socket, joined and drained, and the
 * server's port in *port. */
static int start_lobby_with_udp_guest(unsigned short *port) {
    lobbySlot_t slot = { .visible = true, .handicap = 100, .client = MAX_CLIENTS, .type = LOBBY_SLOT_HUMAN, .race = kPlayerRaceHuman };
    static mapInfo_t info;
    int sock;

    NET_Shutdown();
    if (!(*port = use_free_game_port())) return -1;
    reset_server_state(4);
    memset(&info, 0, sizeof(info));
    test_mapinfo = &info;
    SV_StartLobby("Maps\\Melee\\Test.w3m");
    SV_LobbySetConfig(2, 2, "Test");
    SV_LobbySetSlot(0, &slot);
    slot.type = LOBBY_SLOT_OPEN, slot.map_player = 1, slot.race = kPlayerRaceOrc;
    SV_LobbySetSlot(1, &slot);
    sock = open_client_socket();
    if (sock < 0) return -1;
    send_connect_oob(sock, *port); pump_server_connects();
    fcntl(sock, F_SETFL, fcntl(sock, F_GETFL, 0) | O_NONBLOCK);
    return sock;
}

/* Read every datagram waiting on a guest socket; returns how many arrived, the last payload is left in buf. */
static int drain_guest(int sock, uint8_t *buf, size_t size, int *last) {
    int count = 0, r;
    while ((r = (int)recv(sock, buf, size, 0)) > 0) count++, *last = r;
    return count;
}

/* Send one sequenced client packet (header + payload) to the server's UDP port. */
static void send_guest_packet(int sock, unsigned short port, uint32_t sequence, uint32_t ack, sizeBuf_t const *payload) {
    uint8_t data[MAX_MSGLEN];
    sizeBuf_t pkt = { data, sizeof(data), 0, 0 };
    struct sockaddr_in to = { .sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
    MSG_WriteLong(&pkt, (int)sequence); MSG_WriteLong(&pkt, (int)ack);
    if (payload) SZ_Write(&pkt, payload->data, payload->cursize);
    (void)sendto(sock, pkt.data, pkt.cursize, 0, (struct sockaddr *)&to, sizeof(to));
}

/* A guest that was killed only goes silent over UDP; its lobby slot used to stay taken forever. Retail 1.29 drops it
 * after about 45 s, tells it so, and opens the slot again. */
TEST(server_net, silent_udp_lobby_guest_times_out_and_frees_its_slot) {
    uint8_t buf[MAX_MSGLEN];
    unsigned short port;
    int last = 0, sock = start_lobby_with_udp_guest(&port);
    T_ASSERT(sock >= 0);
    T_EQ(svs.clients[0].netchan.remote_address.type, NA_LOOPBACK); /* the host's own client */
    T_EQ(svs.clients[1].state, cs_connected); T_EQ(svs.lobby.slots[1].occupied, true);
    FOR_LOOP(i, BZ_LOBBY_TIMEOUT_MSEC / 1000) SV_Frame(1000), drain_client_packets();
    T_EQ(svs.clients[1].state, cs_connected); /* exactly at the limit it is still waited for */
    T_EQ(svs.lobby.slots[1].occupied, true);
    drain_guest(sock, buf, sizeof(buf), &last);
    SV_Frame(1);
    T_EQ(svs.clients[1].state, cs_zombie);
    T_EQ(svs.lobby.slots[1].occupied, false);
    usleep(20000);
    T_ASSERT(drain_guest(sock, buf, sizeof(buf), &last) > 0);
    T_ASSERT(last > NETCHAN_HEADER_SIZE); T_EQ(buf[last - 1], svc_disconnect);
    SV_Frame(BZ_CLIENT_ZOMBIE_MSEC); drain_client_packets();
    T_EQ(svs.clients[1].state, cs_free);
    T_EQ(svs.clients[0].state, cs_connected); /* the silent loopback host stays */
    close(sock); SV_Shutdown(); NET_Shutdown(); test_mapinfo = NULL;
}

/* A live guest acknowledges every keepalive, so a long idle lobby must not drop it. */
TEST(server_net, udp_lobby_guest_that_acknowledges_keepalives_stays) {
    uint8_t buf[MAX_MSGLEN];
    unsigned short port;
    int last = 0, sock = start_lobby_with_udp_guest(&port);
    uint32_t seq = 0;
    T_ASSERT(sock >= 0);
    FOR_LOOP(i, 120) {
        SV_Frame(1000);
        usleep(2000);
        if (drain_guest(sock, buf, sizeof(buf), &last) && last >= NETCHAN_HEADER_SIZE) {
            sizeBuf_t in = { buf, sizeof(buf), (uint32_t)last, 0 };
            send_guest_packet(sock, port, ++seq, (uint32_t)MSG_ReadLong(&in), NULL); /* a bare acknowledge */
        }
    }
    SV_Frame(1);
    T_ASSERT(seq >= 100);
    T_EQ(svs.clients[1].state, cs_connected); T_EQ(svs.lobby.slots[1].occupied, true);
    close(sock); SV_Shutdown(); NET_Shutdown(); test_mapinfo = NULL;
}

/* In a game a client that is still loading the map is waited for, however long it is silent: a big map can keep it
 * busy for longer than any timeout. Only a playing client is timed out, and then its slot is held for a rejoin
 * (server_net.silent_playing_guest_times_out_and_its_slot_is_held). The paused server only sends messages, so the
 * guest stays silent for well past both limits. */
TEST(server_net, silent_udp_client_in_game_is_not_timed_out) {
    uint8_t buf[MAX_MSGLEN];
    unsigned short port;
    int last = 0, sock = start_lobby_with_udp_guest(&port);
    T_ASSERT(sock >= 0);
    T_EQ(svs.clients[1].state, cs_connected);
    sv.state = ss_game;
    sv.paused = true;
    FOR_LOOP(i, 2 * BZ_LOBBY_TIMEOUT_MSEC / 1000) SV_Frame(1000), drain_client_packets(), drain_guest(sock, buf, sizeof(buf), &last);
    T_EQ(svs.clients[1].state, cs_connected);
    sv.paused = false; sv.state = ss_lobby;
    close(sock); SV_Shutdown(); NET_Shutdown(); test_mapinfo = NULL;
}

/* A guest that leaves sends "disconnect": its slot opens at once and the same address can join again. */
TEST(server_net, udp_lobby_guest_disconnect_frees_slot_and_rejoins) {
    uint8_t data[64];
    sizeBuf_t cmd = { data, sizeof(data), 0, 0 };
    unsigned short port;
    int sock = start_lobby_with_udp_guest(&port);
    T_ASSERT(sock >= 0);
    MSG_WriteByte(&cmd, clc_stringcmd); MSG_WriteString(&cmd, "disconnect");
    send_guest_packet(sock, port, 1, 0, &cmd);
    usleep(20000);
    SV_Frame(1);
    T_EQ(svs.clients[1].state, cs_zombie); T_EQ(svs.lobby.slots[1].occupied, false);
    SV_Frame(BZ_CLIENT_ZOMBIE_MSEC);
    send_connect_oob(sock, port); pump_server_connects();
    T_EQ(svs.clients[1].state, cs_connected); T_EQ(svs.lobby.slots[1].occupied, true);
    close(sock); SV_Shutdown(); NET_Shutdown(); test_mapinfo = NULL;
}

/* Map creation populates the signon table; replaying it as a live multicast bypassed UDP paging. */
TEST(server_net, loading_configstrings_do_not_queue_duplicate_live_updates) {
    NET_Shutdown(); reset_server_state(1);
    sv.state = ss_loading;
    SV_SetConfigString(CS_MODELS + 1, "Initial.mdx", sizeof("Initial.mdx"));
    T_ASSERT(sv.syncstrings[CS_MODELS + 1]);
    sv.state = ss_game;
    SV_SetConfigString(CS_MODELS + 1, "Changed.mdx", sizeof("Changed.mdx"));
    T_ASSERT(!sv.syncstrings[CS_MODELS + 1]);
}

/* Exercise the real command dispatcher over UDP with enough startup data to exceed the old datagram limit. */
TEST(server_net, udp_signon_pages_preserve_complete_configstrings_and_baselines) {
    uint8_t buf[MAX_MSGLEN];
    sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf) };
    entityState_t baselines[200];
    char next[64] = "configstrings";
    uint32_t strings = 0, bases = 0, pages = 0;
    NET_Shutdown(); reset_server_state(2);
    unsigned short const port = bind_server_socket();
    T_ASSERT(port);
    int sock = open_client_socket();
    T_ASSERT(sock >= 0);
    struct timeval timeout = { .tv_sec = 1 };
    T_EQ(setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)), 0);
    send_connect_oob(sock, port); pump_server_connects();
    T_ASSERT(recv_client_connect_oob(sock));
    fcntl(sock, F_SETFL, fcntl(sock, F_GETFL, 0) & ~O_NONBLOCK);
    sv.state = ss_game;
    FOR_LOOP(i, 200) {
        memset(sv.configstrings[CS_MODELS + i + 1], 'a' + i % 26, MAX_PATHLEN - 1);
        baselines[i] = (entityState_t){ .number = i, .model = i + 1, .origin = { i, i + 1, i + 2 } };
        /* A live entity can change after map baselines were captured but before a
         * client finishes signon. Snapshot additions are still encoded against
         * sv.baselines, so signon must give the client that same starting state. */
        test_edicts[i].s = (entityState_t){ .number = i, .model = i + 1000, .origin = { i + 1000, i + 1001, i + 1002 } };
    }
    sv.baselines = baselines;
    ge->num_edicts = 200;
    while (strcmp(next, "precache")) {
        T_ASSERT(pages++ < 300);
        test_guest_packet(&svs.clients[0], next); /* the request acknowledges the page before */
        int size = recv_netchan(sock, buf, sizeof(buf));
        T_ASSERT(size > 0 && size <= BZ_SIGNON_SIZE);
        if (size <= 0 || size > BZ_SIGNON_SIZE) break;
        msg.cursize = size; msg.readcount = 0; next[0] = 0;
        while (msg.readcount < msg.cursize) {
            int op = MSG_ReadByte(&msg);
            if (op == svc_configstring) {
                int index = MSG_ReadShort(&msg);
                T_EQ(index, CS_MODELS + ++strings);
                T_STREQ(MSG_ReadString2(&msg), sv.configstrings[index]);
            } else if (op == svc_spawnbaseline) {
                uint32_t bits;
                entityState_t ent = { 0 };
                int num = MSG_ReadEntityBits(&msg, &bits);
                MSG_ReadDeltaEntity(&msg, &ent, num, bits);
                T_EQ(num, bases); T_EQ(ent.model, bases + 1); T_FEQ(ent.origin.x, bases, 0.01f);
                bases++;
            } else {
                T_EQ(op, svc_mirror);
                MSG_ReadStringN(&msg, next, sizeof(next));
            }
        }
        T_ASSERT(next[0]);
        T_EQ(svs.clients[0].state, cs_connected);
    }
    T_EQ(strings, 200); T_EQ(bases, 200); T_ASSERT(pages > 2);
    sv.baselines = NULL;
    close(sock); NET_Shutdown();
}

/* An edict spawned after SV_CreateBaseline keeps a zeroed baseline whose number is 0. Signon must still
 * address that empty baseline to the edict's own slot, or it overwrites entity 0's baseline on the client. */
TEST(server_net, udp_signon_addresses_late_entity_baseline_to_its_own_slot) {
    uint8_t buf[MAX_MSGLEN];
    sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf) };
    entityState_t baselines[3] = { { .number = 0, .model = 7 }, { .number = 1, .model = 8 } };
    uint32_t bases = 0;
    NET_Shutdown(); reset_server_state(2);
    unsigned short const port = bind_server_socket();
    T_ASSERT(port);
    int sock = open_client_socket();
    T_ASSERT(sock >= 0);
    struct timeval timeout = { .tv_sec = 1 };
    T_EQ(setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)), 0);
    send_connect_oob(sock, port); pump_server_connects();
    T_ASSERT(recv_client_connect_oob(sock));
    fcntl(sock, F_SETFL, fcntl(sock, F_GETFL, 0) & ~O_NONBLOCK);
    sv.state = ss_game;
    FOR_LOOP(i, 3) test_edicts[i].s = (entityState_t){ .number = i, .model = i + 100 };
    sv.baselines = baselines;
    ge->num_edicts = 3;
    MSG_WriteString(&msg, "baselines");
    SV_ExecuteUserCommand(&msg, &svs.clients[0]);
    int size = recv_netchan(sock, buf, sizeof(buf));
    T_ASSERT(size > 0);
    msg.cursize = MAX(size, 0); msg.readcount = 0;
    while (msg.readcount < msg.cursize) {
        int op = MSG_ReadByte(&msg);
        if (op == svc_spawnbaseline) {
            uint32_t bits;
            entityState_t ent = { 0 };
            int num = MSG_ReadEntityBits(&msg, &bits);
            MSG_ReadDeltaEntity(&msg, &ent, num, bits);
            T_EQ(num, bases); T_EQ(ent.model, baselines[bases].model);
            bases++;
        } else {
            T_EQ(op, svc_mirror);
            T_STREQ(MSG_ReadString2(&msg), "precache");
        }
    }
    T_EQ(bases, 3);
    sv.baselines = NULL;
    close(sock); NET_Shutdown();
}

/* Quake 2 contract: a spawned client that leaves is reported to the game exactly once, a client that never
 * reached begin is not, and the client's own "disconnect" stringcmd is a server command rather than game input. */
TEST(server_net, dropped_spawned_client_notifies_game_once) {
    uint8_t buf[64];
    sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf) };
    netadr_t remote_a = { NA_IP, { 127, 0, 0, 1 }, { 0 }, htons(PORT_SERVER + 40) };
    netadr_t remote_b = { NA_IP, { 127, 0, 0, 1 }, { 0 }, htons(PORT_SERVER + 41) };
    netadr_t local = { .type = NA_LOOPBACK };

    NET_Shutdown(); reset_server_state(3);
    SV_DirectConnect(&remote_a, "\\name\\A", 0);
    SV_DirectConnect(&remote_b, "\\name\\B", 0);
    T_EQ(svs.num_clients, 2);
    svs.clients[0].state = cs_spawned; svs.clients[0].edict = &test_edicts[0];
    svs.clients[1].edict = &test_edicts[1];

    SV_DropClient(&svs.clients[1]);
    T_EQ(test_disconnect_calls, 0);
    T_EQ(svs.clients[1].state, cs_zombie);

    MSG_WriteString(&msg, "disconnect");
    SV_ExecuteUserCommand(&msg, &svs.clients[0]);
    T_EQ(test_disconnect_calls, 1);
    T_ASSERT(test_disconnect_ent == &test_edicts[0]);
    T_EQ(svs.clients[0].state, cs_zombie);
    T_NULL(svs.clients[0].edict);
    SV_DropClient(&svs.clients[0]);
    T_EQ(test_disconnect_calls, 1);

    /* Loopback has no stale datagrams to absorb, so its slot is reusable at once. */
    svs.clients[2] = (client_t){ .state = cs_spawned, .edict = &test_edicts[2] };
    svs.clients[2].netchan.remote_address = local;
    SZ_Init(&svs.clients[2].netchan.message, svs.clients[2].netchan.message_buf, MAX_MSGLEN);
    svs.num_clients = 3;
    SV_DropClient(&svs.clients[2]);
    T_EQ(test_disconnect_calls, 2);
    T_EQ(svs.clients[2].state, cs_free);
    SV_Shutdown(); NET_Shutdown();
}

TEST(server_net, udp_connect_retry_preserves_existing_session) {
    netadr_t const remote = { .type = NA_IP, .ip = { 127, 0, 0, 1 }, .port = 0x1234 };
    NET_Shutdown();
    reset_server_state(3);

    SV_DirectConnect(&remote, "\\name\\Remote", 42);
    client_t *client = SV_FindClientByAddr(&remote);
    T_ASSERT(client);
    client->netchan.incoming_sequence = 11;
    client->netchan.outgoing_sequence = 17;

    SV_DirectConnect(&remote, "\\name\\Remote", 42);
    T_EQ(client->netchan.incoming_sequence, 11);
    T_EQ(client->netchan.outgoing_sequence, 17);
    SV_DirectConnect(&remote, "\\name\\Remote", 43);
    T_EQ(client->netchan.incoming_sequence, 0);
    T_EQ(client->netchan.outgoing_sequence, 0);

    SV_Shutdown();
    NET_Shutdown();
}

TEST(server_net, udp_signon_without_baselines_disconnects_client) {
    uint8_t buf[MAX_MSGLEN];
    sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf) };
    netadr_t remote;
    NET_Shutdown(); reset_server_state(3);
    unsigned short const port = bind_server_socket();
    T_ASSERT(port);
    int sock = open_client_socket();
    int other_sock = open_client_socket();
    T_ASSERT(sock >= 0);
    T_ASSERT(other_sock >= 0);
    struct timeval timeout = { .tv_sec = 1 };
    T_EQ(setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)), 0);
    T_EQ(setsockopt(other_sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)), 0);
    send_connect_oob(sock, port); pump_server_connects();
    T_ASSERT(recv_client_connect_oob(sock));
    send_connect_oob(other_sock, port); pump_server_connects();
    T_ASSERT(recv_client_connect_oob(other_sock));
    T_EQ(svs.clients[1].state, cs_connected);
    fcntl(sock, F_SETFL, fcntl(sock, F_GETFL, 0) & ~O_NONBLOCK);

    T_EQ(svs.clients[0].state, cs_connected);
    remote = svs.clients[0].netchan.remote_address;
    sv.state = ss_game;
    SZ_Clear(&msg);
    MSG_WriteString(&msg, "baselines");
    SV_ExecuteUserCommand(&msg, &svs.clients[0]);
    FOR_LOOP(copy, 3) { /* nobody asks for a goodbye again, so it comes three times (#3240) */
        int size = recv_netchan(sock, buf, sizeof(buf));
        T_EQ(size, 1);
        if (size == 1) T_EQ(buf[0], svc_disconnect);
    }
    T_EQ(svs.clients[0].state, cs_zombie);
    T_EQ(svs.clients[1].state, cs_connected);

    SV_DirectConnect(&remote, "\\name\\TooSoon", 0);
    T_EQ(svs.num_clients, 2);
    T_EQ(svs.clients[0].state, cs_zombie);
    svs.realtime += BZ_CLIENT_ZOMBIE_MSEC;
    SV_ReapZombieClients();
    T_EQ(svs.num_clients, 2);
    T_EQ(svs.clients[0].state, cs_free);
    MSG_WriteByte(&sv.multicast, svc_nop);
    SV_Multicast(NULL, MULTICAST_ALL_R);
    T_EQ(svs.clients[0].netchan.message.cursize, 0);
    T_EQ(svs.clients[1].netchan.message.cursize, 1);
    SZ_Clear(&svs.clients[1].netchan.message);
    SV_DirectConnect(&remote, "\\name\\Reconnected", 0);
    T_EQ(svs.num_clients, 2);
    T_EQ(svs.clients[0].state, cs_connected);
    T_EQ(svs.clients[1].state, cs_connected);
    T_EQ(svs.clients[0].netchan.remote_address.port, remote.port);
    T_ASSERT(recv_client_connect_oob(sock));

    close(sock); close(other_sock); NET_Shutdown();
}

/* A spawn map: the player's own units, far from the camera, outnumber the snapshot; the enemies on screen must still
 * arrive (they used to lose to every owned unit, wherever it stood). */
TEST(server_net, snapshot_keeps_enemies_on_screen_over_distant_own_units) {
    static struct client_s game_client;
    client_t *client;
    clientFrame_t *frame;
    uint32_t enemies = 0;

    reset_server_state(1);
    SV_InitGame();
    client = &svs.clients[0]; frame = &client->frames[0];
    memset(&game_client, 0, sizeof(game_client));
    test_edicts[0].client = &game_client; client->edict = &test_edicts[0];
    game_client.ps.number = 0;
    test_ge.CanSeeEntity = NULL;
    test_ge.num_edicts = MAX_PACKET_ENTITIES + 101;
    for (int i = 1; i < test_ge.num_edicts; i++) {
        bool const enemy = i <= 100;
        test_edicts[i].inuse = true;
        test_edicts[i].s.number = i; test_edicts[i].s.model = 1;
        test_edicts[i].s.player = enemy ? 2 : 0;
        /* Own units farther from the camera than the enemies (the fallback visibility range is 1500). */
        test_edicts[i].s.origin.x = enemy ? 600.0f : 1400.0f + 0.01f * (float)i;
        test_edicts[i].s.origin.y = enemy ? 0.0f : 1450.0f;
    }

    SV_BuildClientFrame(client);

    T_EQ(frame->num_entities, MAX_PACKET_ENTITIES);
    FOR_LOOP(i, frame->num_entities) enemies += svs.client_entities[frame->first_entity + i].number <= 100;
    T_EQ(enemies, 100u);
    SV_Shutdown();
}

/* Review regression: minimap decoration must not remove nearby world presentation. */
TEST(server_net, review_snapshot_keeps_nearby_world_entity_among_distant_contacts) {
    static struct client_s game_client;
    reset_server_state(1);
    SV_InitGame();
    client_t *client = &svs.clients[0];
    clientFrame_t *frame = &client->frames[0];
    memset(&game_client, 0, sizeof(game_client));
    test_edicts[0].client = &game_client; client->edict = &test_edicts[0];
    test_ge.IsSnapshotPriorityEntity = test_snapshot_priority_entity;
    test_ge.num_edicts = MAX_PACKET_ENTITIES + 2;
    for (int i = 1; i < test_ge.num_edicts; i++) {
        test_edicts[i].inuse = true;
        test_edicts[i].s.number = i; test_edicts[i].s.model = 1;
        test_edicts[i].s.player = 2;
        test_edicts[i].s.class_id = MAKEFOURCC('m','m','c','t');
        test_edicts[i].s.origin.x = 1200.0f;
    }
    /* A local projectile/destructable has presentation, but no minimap contact. */
    test_edicts[1].s.class_id = 0;
    test_edicts[1].s.origin.x = 0.0f;
    SV_BuildClientFrame(client);
    bool found = false;
    FOR_LOOP(i, frame->num_entities)
        if (svs.client_entities[frame->first_entity + i].number == 1) found = true;
    T_ASSERT(found);
    SV_Shutdown();
}

TEST(server_net, eos_clients_compare_complete_identity_and_skip_free_slots) {
    netadr_t first, second;
    T_ASSERT(NET_StringToAdr("eos:0123456789abcdef0123456789abcdef", 0, &first));
    T_ASSERT(NET_StringToAdr("eos:0123456789abcdef0123456789abcde0", 0, &second));
    reset_server_state(4); svs.num_clients = 3;
    svs.clients[0].state = cs_free;
    svs.clients[0].netchan.remote_address = first;
    svs.clients[1].state = cs_connected;
    svs.clients[1].netchan.remote_address = first;
    svs.clients[2].state = cs_connected;
    svs.clients[2].netchan.remote_address = second;
    T_ASSERT(SV_FindClientByAddr(&first) == &svs.clients[1]);
    T_ASSERT(SV_FindClientByAddr(&second) == &svs.clients[2]);
}

TEST(server_net, eos_game_rejects_new_connections_after_match_start) {
    netadr_t remote;
    T_ASSERT(NET_StringToAdr("eos:0123456789abcdef0123456789abcdef", 0, &remote));
    reset_server_state(4); sv.state = ss_game;
    SV_DirectConnect(&remote, "\\name\\Late", 0);
    T_EQ(svs.num_clients, 0);
}

/* ---------------------------------------------------------------------------
 * A scripted UDP client on a real socket that speaks the netchan and, as CL_ConnectionlessPacket does, restarts it
 * at every client_connect.
 * ------------------------------------------------------------------------- */
typedef struct {
    struct netchan chan;
    uint8_t packet[MAX_MSGLEN];
} testPeer_t;

static testPeer_t *test_peer_create(void) {
    testPeer_t *peer = calloc(1, sizeof(*peer));
    if (!peer) return NULL;
    peer->chan.remote_address.type = NA_IP;
    SZ_Init(&peer->chan.message, peer->chan.message_buf, sizeof(peer->chan.message_buf));
    return peer;
}

static void peer_send(int sock, testPeer_t *peer, unsigned short port, cstring_t command) {
    struct sockaddr_in to = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK), .sin_port = htons(port) };
    if (command) { MSG_WriteByte(&peer->chan.message, clc_stringcmd); MSG_WriteString(&peer->chan.message, command); }
    uint32_t const size = Netchan_BuildPacket(&peer->chan, peer->packet, MAX_MSGLEN);
    if (size) (void)sendto(sock, peer->packet, size, 0, (struct sockaddr *)&to, sizeof(to));
    usleep(20000); /* let the datagram reach the server socket before the caller runs SV_Frame */
}

typedef struct { uint32_t connects, accepted, stale; bool found, offered; } peerDrain_t;

/* Read everything the server has sent; found is set when an accepted packet contains the string `expect`, offered when
 * one ends with the offer of the game's start data. */
static peerDrain_t peer_drain(int sock, testPeer_t *peer, cstring_t expect) {
    static uint8_t buf[MAX_MSGLEN];
    peerDrain_t out = { 0 };
    int bytes;
    while ((bytes = (int)recv(sock, buf, sizeof(buf), 0)) > 0) {
        sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf), .cursize = (uint32_t)bytes };
        if (bytes >= 4 && !memcmp(buf, "\xff\xff\xff\xff", 4)) {
            if (bytes > 18 && !memcmp(buf + 4, "client_connect", 14)) { Netchan_Reset(&peer->chan); out.connects++; }
            continue;
        }
        if (!Netchan_Process(&peer->chan, &msg)) { out.stale++; continue; }
        out.accepted++;
        out.offered |= msg.cursize - msg.readcount >= 13 && buf[msg.cursize - 13] == svc_start_data; /* and three longs */
        if (expect && memmem(buf + msg.readcount, msg.cursize - msg.readcount, expect, strlen(expect) + 1)) out.found = true;
    }
    return out;
}

static int open_peer_socket(void) {
    int const sock = open_client_socket();
    struct timeval timeout = { .tv_usec = 100000 };
    if (sock >= 0) setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    return sock;
}

/* Lobby traffic is sequenced too. Starting the game rebuilds every client slot, so its netchan restarts at sequence 0;
 * the client restarts its own on the client_connect that follows, and the startup exchange carries on. */
TEST(server_net, udp_lobby_to_game_restarts_both_netchans) {
    mapInfo_t info = { 0 };
    testPeer_t *peer = test_peer_create();
    peerDrain_t got;

    NET_Shutdown();
    unsigned short const port = use_free_game_port();
    T_ASSERT(port);
    reset_server_state(4);
    test_mapinfo = &info;
    SV_StartLobby("Maps\\Melee\\Test.w3m");
    SV_LobbySetConfig(2, 2, "Test");
    SV_LobbySetSlot(0, &(lobbySlot_t){ .visible = true, .handicap = 100, .client = MAX_CLIENTS, .type = LOBBY_SLOT_HUMAN, .name = "Host" });
    SV_LobbySetSlot(1, &(lobbySlot_t){ .visible = true, .handicap = 100, .client = MAX_CLIENTS, .map_player = 1, .type = LOBBY_SLOT_OPEN,
                                       .team = 1, .color = 1, .name = "Open" });
    int const sock = open_peer_socket();
    T_ASSERT(sock >= 0); T_NOT_NULL(peer);
    send_connect_oob(sock, port); pump_server_connects();
    got = peer_drain(sock, peer, NULL);
    T_EQ(got.connects, 1); T_EQ(got.stale, 0);
    T_EQ(svs.num_clients, 2);
    FOR_LOOP(i, 3) { /* lobby session: the setup is re-requested and every packet is acknowledged */
        peer_send(sock, peer, port, "new");
        SV_Frame(1000); drain_client_packets();
        got = peer_drain(sock, peer, NULL);
        T_ASSERT(got.accepted > 0); T_EQ(got.stale, 0);
    }
    T_ASSERT(svs.clients[1].netchan.incoming_sequence >= 3);

    /* The peer stands for a joiner that already confirmed the map ("mapready"). */
    snprintf(svs.clients[1].map_ready_path, sizeof(svs.clients[1].map_ready_path), "Maps\\Melee\\Test.w3m");
    SV_Map("Maps\\Melee\\Test.w3m");
    T_EQ(sv.state, ss_game);
    drain_client_packets();
    got = peer_drain(sock, peer, NULL);
    T_EQ(got.connects, 1); T_EQ(got.stale, 0);
    peer_send(sock, peer, port, "new");
    SV_Frame(FRAMETIME); drain_client_packets();
    T_EQ(svs.clients[1].netchan.incoming_sequence, 1); /* the server accepted "new" */
    got = peer_drain(sock, peer, NULL);
    T_ASSERT(got.offered); T_EQ(got.stale, 0);

    free(peer); close(sock);
    SV_Shutdown(); NET_Shutdown();
    test_mapinfo = NULL;
}

/* A guest that joined just before the start (#3020): its last lobby acknowledgement waits in the host's socket while the
 * host restarts the connection and pushes the loading screen. Once the host had pushed as many packets as the guest had
 * got in the lobby, it took that acknowledgement for the new connection's, dropped the guest's "new" as a duplicate and
 * left it on the loading screen. */
TEST(server_net, lobby_packet_read_after_the_start_does_not_strand_a_guest) {
    mapInfo_t info = { 0 };
    testPeer_t *peer = test_peer_create();
    peerDrain_t got;

    NET_Shutdown();
    unsigned short const port = use_free_game_port();
    T_ASSERT(port);
    reset_server_state(4);
    test_mapinfo = &info;
    SV_StartLobby("Maps\\Melee\\Test.w3m");
    SV_LobbySetConfig(2, 2, "Test");
    SV_LobbySetSlot(0, &(lobbySlot_t){ .visible = true, .handicap = 100, .client = MAX_CLIENTS, .type = LOBBY_SLOT_HUMAN, .name = "Host" });
    SV_LobbySetSlot(1, &(lobbySlot_t){ .visible = true, .handicap = 100, .client = MAX_CLIENTS, .map_player = 1, .type = LOBBY_SLOT_OPEN,
                                       .team = 1, .color = 1, .name = "Open" });
    int const sock = open_peer_socket();
    T_ASSERT(sock >= 0); T_NOT_NULL(peer);
    send_connect_oob(sock, port); pump_server_connects();
    T_ASSERT(peer_drain(sock, peer, NULL).accepted > 0); /* the lobby's setup */
    uint32_t const lobby_packets = peer->chan.incoming_sequence;
    peer_send(sock, peer, port, NULL); /* waits in the socket: no server frame reads it before the start */

    snprintf(svs.clients[1].map_ready_path, sizeof(svs.clients[1].map_ready_path), "Maps\\Melee\\Test.w3m");
    SV_Map("Maps\\Melee\\Test.w3m");
    T_EQ(sv.state, ss_game);
    T_ASSERT(svs.clients[1].netchan.outgoing_sequence >= lobby_packets); /* else the old check would do */
    got = peer_drain(sock, peer, NULL);
    T_EQ(got.connects, 1); T_EQ(got.stale, 0);
    peer_send(sock, peer, port, "new");
    SV_Frame(FRAMETIME); drain_client_packets();
    got = peer_drain(sock, peer, NULL);
    T_ASSERT(got.offered); T_EQ(got.stale, 0);

    free(peer); close(sock);
    SV_Shutdown(); NET_Shutdown();
    test_mapinfo = NULL;
}

/* A client that reconnects from the same address gets client_connect again and restarts its netchan; the server must
 * restart the slot's netchan with it, and forget which snapshots the old session acknowledged. */
TEST(server_net, udp_same_port_reconnect_restarts_server_netchan) {
    testPeer_t *peer = test_peer_create();
    peerDrain_t got;

    NET_Shutdown(); reset_server_state(2);
    unsigned short const port = bind_server_socket();
    T_ASSERT(port);
    int const sock = open_peer_socket();
    T_ASSERT(sock >= 0); T_NOT_NULL(peer);
    send_connect_oob(sock, port); pump_server_connects();
    T_EQ(peer_drain(sock, peer, NULL).connects, 1);
    sv.state = ss_game;
    FOR_LOOP(i, 3) { /* keepalives and their acknowledgements advance both sequences */
        SV_Frame(1000);
        T_ASSERT(peer_drain(sock, peer, NULL).accepted > 0);
        peer_send(sock, peer, port, NULL);
    }
    SV_Frame(1000);
    peer_drain(sock, peer, NULL);
    T_ASSERT(svs.clients[0].netchan.incoming_sequence >= 3);
    svs.clients[0].lastframe = 7;
    FOR_LOOP(i, 8) svs.clients[0].sent_frames[i + 1] = (typeof(*svs.clients[0].sent_frames)){ .sequence = i + 1, .framenum = 7 };

    send_connect_oob(sock, port); pump_server_connects(); /* same address, new session */
    T_EQ(svs.num_clients, 1);
    T_EQ(peer_drain(sock, peer, NULL).connects, 1);
    T_EQ(svs.clients[0].lastframe, (uint32_t)-1);
    peer_send(sock, peer, port, "configstrings");
    SV_Frame(1000);
    got = peer_drain(sock, peer, "baselines");
    T_ASSERT(got.found); T_EQ(got.stale, 0);
    peer_send(sock, peer, port, NULL); /* acknowledges the new session's packets */
    SV_Frame(1000);
    T_ASSERT(svs.clients[0].netchan.incoming_acknowledged > 0);
    T_EQ(svs.clients[0].lastframe, (uint32_t)-1); /* old-session packets carried frame 7; these did not */

    free(peer); close(sock); NET_Shutdown();
}

/* ---------------------------------------------------------------------------
 * LAN rejoin (docs/architecture/network.md, "LAN rejoin"): a playing guest that vanishes keeps its slot, and only a
 * connect with this game's id, its token and its name takes the slot back.
 * ------------------------------------------------------------------------- */

/* A connect request with userinfo, as CL_SendConnectRequest sends it over UDP. */
static void send_connect_userinfo(int sock, unsigned short port, uint32_t attempt, cstring_t userinfo) {
    uint8_t datagram[512];
    struct sockaddr_in to = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK), .sin_port = htons(port) };
    int const length = snprintf((char *)datagram + 4, sizeof(datagram) - 4, "connect %d %u\n%s", BZ_PROTOCOL_VERSION,
                                (unsigned)attempt, userinfo);
    memset(datagram, 0xff, 4);
    (void)sendto(sock, datagram, 4 + (size_t)length, 0, (struct sockaddr *)&to, sizeof(to));
    usleep(20000);
}

/* The userinfo of a rejoin: the name, then this game's id and the player's token, as CL_RejoinUserinfo writes it. */
static void rejoin_userinfo(string_t out, uint32_t size, cstring_t name, uint64_t game, uint64_t token) {
    snprintf(out, size, "\\name\\%s\\game\\%016llx\\rejoin\\%016llx", name, (unsigned long long)game,
             (unsigned long long)token);
}

/* The first connectionless reply on a socket that starts with prefix; the text after its newline goes to out. */
static bool recv_oob_reply(int sock, cstring_t prefix, string_t out, uint32_t size) {
    uint8_t datagram[512];
    int bytes;
    FOR_LOOP(i, 20) {
        while ((bytes = (int)recv(sock, datagram, sizeof(datagram) - 1, MSG_DONTWAIT)) > 0) {
            datagram[bytes] = 0;
            bool const oob = bytes >= 4 && !memcmp(datagram, "\xff\xff\xff\xff", 4);
            if (!oob || strncmp((char *)datagram + 4, prefix, strlen(prefix))) continue;
            cstring_t text = strchr((char *)datagram + 4, '\n');
            if (out) snprintf(out, size, "%s", text ? text + 1 : "");
            return true;
        }
        usleep(5000);
    }
    return false;
}

static struct client_s rejoin_game_clients[2];

/* A LAN game on map player 1 for a UDP guest named "Guest" that has begun: returns its socket, peer holds its
 * netchan and *port the server's port. The host's own loopback client stays connected in slot 0. */
static int start_game_with_udp_guest(unsigned short *port, testPeer_t *peer) {
    static mapInfo_t info;
    int sock;

    NET_Shutdown();
    if (!(*port = use_free_game_port())) return -1;
    test_client_stubs_set_cvar("sv_rejoin_minutes", BZ_XSTR(BZ_REJOIN_MINUTES));
    reset_server_state(4);
    memset(&info, 0, sizeof(info));
    test_mapinfo = &info;
    memset(rejoin_game_clients, 0, sizeof(rejoin_game_clients));
    FOR_LOOP(i, 2) test_edicts[i].client = &rejoin_game_clients[i], rejoin_game_clients[i].ps.number = i;
    SV_StartLobby("Maps\\Melee\\Test.w3m");
    SV_LobbySetConfig(2, 2, "Test");
    SV_LobbySetSlot(0, &(lobbySlot_t){ .visible = true, .handicap = 100, .client = MAX_CLIENTS, .type = LOBBY_SLOT_HUMAN, .name = "Host" });
    SV_LobbySetSlot(1, &(lobbySlot_t){ .visible = true, .handicap = 100, .client = MAX_CLIENTS, .map_player = 1, .type = LOBBY_SLOT_OPEN,
                                       .team = 1, .color = 1, .name = "Open" });
    if ((sock = open_peer_socket()) < 0) return -1;
    send_connect_userinfo(sock, *port, 1, "\\name\\Guest");
    pump_server_connects();
    peer_drain(sock, peer, NULL);
    snprintf(svs.clients[1].map_ready_path, sizeof(svs.clients[1].map_ready_path), "Maps\\Melee\\Test.w3m");
    SV_Map("Maps\\Melee\\Test.w3m");
    drain_client_packets();
    peer_drain(sock, peer, NULL); /* client_connect: the game's netchan session */
    peer_send(sock, peer, *port, "begin");
    /* A running game: the host's own loopback client never sends begin in this harness, and a real start would hold
     * until it had (SV_HoldForLoadingPlayers). */
    sv.loading_released = true;
    SV_Frame(FRAMETIME);
    drain_client_packets();
    return sock;
}

/* The full-or-delta base of the svc_frame for sv.framenum in what the peer receives next; -2 when none arrived. */
static int64_t peer_frame_delta(int sock, testPeer_t *peer) {
    static uint8_t buf[MAX_MSGLEN];
    uint8_t header[5] = { svc_frame, (uint8_t)sv.framenum, (uint8_t)(sv.framenum >> 8), (uint8_t)(sv.framenum >> 16),
                          (uint8_t)(sv.framenum >> 24) };
    int64_t delta = -2;
    int bytes;
    while ((bytes = (int)recv(sock, buf, sizeof(buf), 0)) > 0) {
        sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf), .cursize = (uint32_t)bytes };
        uint8_t const *frame;
        if (bytes >= 4 && !memcmp(buf, "\xff\xff\xff\xff", 4)) continue;
        if (!Netchan_Process(&peer->chan, &msg)) continue;
        frame = memmem(buf + msg.readcount, msg.cursize - msg.readcount, header, sizeof(header));
        if (frame && frame + 13 <= buf + msg.cursize) {
            sizeBuf_t base = { .data = (uint8_t *)frame + 9, .maxsize = 4, .cursize = 4 };
            delta = (int32_t)MSG_ReadLong(&base); /* svc_frame: byte, long frame, long time, long delta base */
        }
    }
    return delta;
}

/* A playing guest that goes silent (its game crashed, its PC died) is timed out after BZ_GAME_TIMEOUT_MSEC, but its
 * slot is held: no defeat, no leave event, the game told LOST once. It used to stay "playing" forever, and a restarted
 * game could not get back in. */
TEST(server_net, silent_playing_guest_times_out_and_its_slot_is_held) {
    testPeer_t *peer = test_peer_create();
    char info[512], token[24];
    unsigned short port;
    int sock;

    T_NOT_NULL(peer);
    sock = start_game_with_udp_guest(&port, peer);
    T_ASSERT(sock >= 0);
    T_EQ(svs.clients[1].state, cs_spawned); T_EQ(test_begin_calls, 1);
    T_ASSERT(svs.rejoin.game != 0);
    T_ASSERT(svs.rejoin.players[1].token != 0); T_STREQ(svs.rejoin.players[1].name, "Guest");
    snprintf(token, sizeof(token), "%016llx", (unsigned long long)svs.rejoin.players[1].token);
    T_ASSERT(peer_drain(sock, peer, token).found); /* svc_rejoin reached the guest on the reliable stream */
    T_EQ(svs.rejoin.players[0].token, 0); /* the host's loopback player needs none */

    FOR_LOOP(i, BZ_GAME_TIMEOUT_MSEC / 1000) SV_Frame(1000), drain_client_packets(), peer_drain(sock, peer, NULL);
    T_EQ(svs.clients[1].state, cs_spawned); /* exactly at the limit it is still waited for */
    SV_Frame(1);
    T_EQ(svs.clients[1].state, cs_zombie);
    T_EQ(test_disconnect_calls, 1);
    T_EQ(test_connection_calls[PLAYER_CONNECTION_LOST], 1); T_EQ(test_connection_player, 1);
    T_EQ(test_connection_hold, BZ_REJOIN_MINUTES);
    T_EQ(test_connection_calls[PLAYER_CONNECTION_GONE], 0);
    T_ASSERT(svs.rejoin.players[1].away); T_EQ(svs.rejoin.players[1].client, MAX_CLIENTS);
    T_EQ(svs.clients[0].state, cs_connected); /* the silent loopback host stays */

    /* LAN discovery still answers, and names the running game and its waiting slot. */
    usleep(20000); peer_drain(sock, peer, NULL); /* the svc_disconnect the drop sent */
    send_info_oob(sock, port); pump_server_connectionless();
    T_ASSERT(recv_info_oob(sock, info, sizeof(info)));
    snprintf(token, sizeof(token), "\\game\\%016llx", (unsigned long long)svs.rejoin.game);
    T_NOT_NULL(strstr(info, token)); T_NOT_NULL(strstr(info, "\\away\\1"));
    free(peer); close(sock); SV_Shutdown(); NET_Shutdown(); test_mapinfo = NULL;
    T_EQ(svs.rejoin.game, 0);
}

/* The guest restarts its game before the host noticed it was gone, from a new port: the token takes its slot back.
 * The old connection gives way, the new one gets a fresh netchan and the ordinary signon, and its first frame is a
 * full one, not a delta against what the dead game held. */
TEST(server_net, rejoin_with_token_restores_slot_netchan_and_full_frame) {
    testPeer_t *peer = test_peer_create(), *again = test_peer_create();
    char userinfo[256];
    unsigned short port;
    int sock, sock2;
    client_t *cl;

    T_NOT_NULL(peer); T_NOT_NULL(again);
    sock = start_game_with_udp_guest(&port, peer);
    T_ASSERT(sock >= 0);
    FOR_LOOP(i, 5) SV_Frame(FRAMETIME), drain_client_packets(), peer_send(sock, peer, port, NULL);
    T_ASSERT(peer_drain(sock, peer, NULL).accepted > 0);
    svs.clients[1].lastframe = sv.framenum; /* as if the dead game had acknowledged frames to delta against */

    sock2 = open_peer_socket();
    T_ASSERT(sock2 >= 0);
    rejoin_userinfo(userinfo, sizeof(userinfo), "Guest", svs.rejoin.game, svs.rejoin.players[1].token);
    send_connect_userinfo(sock2, port, 7, userinfo);
    pump_server_connects();
    T_EQ(test_disconnect_calls, 1); /* the old, still "playing" connection was dropped first */
    T_EQ(test_connection_calls[PLAYER_CONNECTION_LOST], 1);
    T_EQ(svs.clients[1].state, cs_zombie);
    T_ASSERT(svs.rejoin.players[1].client < MAX_CLIENTS);
    cl = &svs.clients[svs.rejoin.players[1].client];
    T_EQ(cl->state, cs_connected); T_EQ(cl->playernum, 1); T_EQ(cl->lobby_slot, 1); T_STREQ(cl->name, "Guest");
    T_EQ(cl->lastframe, (uint32_t)-1);
    T_EQ(cl->netchan.incoming_sequence, 0); T_EQ(cl->netchan.outgoing_sequence, 0);
    T_EQ(peer_drain(sock2, again, NULL).connects, 1);

    /* A lost reply: the same attempt again only repeats it; no second slot, the session stays. */
    send_connect_userinfo(sock2, port, 7, userinfo);
    pump_server_connects();
    T_EQ(peer_drain(sock2, again, NULL).connects, 1);
    T_ASSERT(cl == &svs.clients[svs.rejoin.players[1].client]);

    peer_send(sock2, again, port, "new");
    SV_Frame(FRAMETIME); drain_client_packets();
    peerDrain_t const got = peer_drain(sock2, again, NULL);
    T_ASSERT(got.offered); T_EQ(got.stale, 0); /* the loading screen and the start data's offer, on the new netchan */
    T_ASSERT(svs.rejoin.players[1].away); /* away until it has begun */
    peer_send(sock2, again, port, "begin");
    SV_Frame(FRAMETIME); drain_client_packets();
    T_EQ(cl->state, cs_spawned); T_EQ(test_begin_calls, 2);
    T_EQ(test_connection_calls[PLAYER_CONNECTION_RETURNED], 1); T_EQ(test_connection_player, 1);
    T_ASSERT(!svs.rejoin.players[1].away);
    SV_Frame(FRAMETIME); drain_client_packets();
    T_EQ(peer_frame_delta(sock2, again), -1); /* a full frame */
    T_EQ(test_connection_calls[PLAYER_CONNECTION_GONE], 0);
    free(peer); free(again); close(sock); close(sock2); SV_Shutdown(); NET_Shutdown(); test_mapinfo = NULL;
}

/* Only the player that held the slot gets it back: a wrong token, another name or another game's id is refused with
 * a reason, and the slot keeps waiting. A rejoin from the very address of the old connection replaces its zombie. */
TEST(server_net, rejoin_with_wrong_token_name_or_game_is_refused) {
    testPeer_t *peer = test_peer_create(), *again = test_peer_create();
    char userinfo[256], reason[256];
    unsigned short port;
    int sock;
    uint32_t clients;

    T_NOT_NULL(peer); T_NOT_NULL(again);
    sock = start_game_with_udp_guest(&port, peer);
    T_ASSERT(sock >= 0);
    peer_send(sock, peer, port, "disconnect"); /* it quit; the slot waits all the same */
    SV_Frame(1); drain_client_packets(); peer_drain(sock, peer, NULL);
    T_EQ(svs.clients[1].state, cs_zombie); T_ASSERT(svs.rejoin.players[1].away);
    T_EQ(test_connection_calls[PLAYER_CONNECTION_LOST], 1);
    clients = svs.num_clients;

    rejoin_userinfo(userinfo, sizeof(userinfo), "Guest", svs.rejoin.game, svs.rejoin.players[1].token ^ 1);
    send_connect_userinfo(sock, port, 3, userinfo); pump_server_connects();
    T_ASSERT(recv_oob_reply(sock, "client_reject " BZ_XSTR(BZ_PROTOCOL_VERSION) " 3", reason, sizeof(reason)));
    T_STREQ(reason, "The host does not know this player in this game.");
    rejoin_userinfo(userinfo, sizeof(userinfo), "Mallory", svs.rejoin.game, svs.rejoin.players[1].token);
    send_connect_userinfo(sock, port, 4, userinfo); pump_server_connects();
    T_ASSERT(recv_oob_reply(sock, "client_reject", reason, sizeof(reason)));
    T_STREQ(reason, "The host does not know this player in this game.");
    rejoin_userinfo(userinfo, sizeof(userinfo), "Guest", svs.rejoin.game + 1, svs.rejoin.players[1].token);
    send_connect_userinfo(sock, port, 5, userinfo); pump_server_connects();
    T_ASSERT(recv_oob_reply(sock, "client_reject", reason, sizeof(reason)));
    T_STREQ(reason, "This game has ended.");
    T_EQ(svs.num_clients, clients); T_EQ(svs.clients[1].state, cs_zombie);
    T_ASSERT(svs.rejoin.players[1].away); T_EQ(svs.rejoin.players[1].client, MAX_CLIENTS);
    T_EQ(test_connection_calls[PLAYER_CONNECTION_RETURNED], 0);

    /* The right token from the old address: the zombie there must not shadow the new connection. */
    rejoin_userinfo(userinfo, sizeof(userinfo), "Guest", svs.rejoin.game, svs.rejoin.players[1].token);
    send_connect_userinfo(sock, port, 6, userinfo); pump_server_connects();
    T_EQ(peer_drain(sock, again, NULL).connects, 1);
    peer_send(sock, again, port, "begin");
    SV_Frame(FRAMETIME); drain_client_packets();
    T_EQ(svs.clients[svs.rejoin.players[1].client].state, cs_spawned);
    T_EQ(test_connection_calls[PLAYER_CONNECTION_RETURNED], 1);
    free(peer); free(again); close(sock); SV_Shutdown(); NET_Shutdown(); test_mapinfo = NULL;
}

/* A restarted game can get the old connection's port again. The host has not noticed the old game is dead, so it
 * drops that connection for the rejoin, but without svc_disconnect: the new game, listening there, would take it for
 * its own and give up before the host's client_connect arrives. */
TEST(server_net, rejoin_from_the_old_port_gets_no_disconnect_meant_for_the_old_game) {
    testPeer_t *peer = test_peer_create();
    char userinfo[256];
    peerDrain_t got;
    unsigned short port;
    int sock;

    T_NOT_NULL(peer);
    sock = start_game_with_udp_guest(&port, peer);
    T_ASSERT(sock >= 0);
    peer_drain(sock, peer, NULL);
    T_EQ(svs.clients[1].state, cs_spawned);
    rejoin_userinfo(userinfo, sizeof(userinfo), "Guest", svs.rejoin.game, svs.rejoin.players[1].token);
    send_connect_userinfo(sock, port, 2, userinfo);
    pump_server_connects();
    got = peer_drain(sock, peer, NULL);
    T_EQ(got.connects, 1); T_EQ(got.accepted, 0); T_EQ(got.stale, 0); /* no svc_disconnect before client_connect */
    T_EQ(test_disconnect_calls, 1); T_EQ(test_connection_calls[PLAYER_CONNECTION_LOST], 1);
    T_ASSERT(svs.rejoin.players[1].client < MAX_CLIENTS);
    T_EQ(svs.clients[svs.rejoin.players[1].client].state, cs_connected);
    T_EQ(svs.num_clients, 2); /* the old slot was reused, not shadowed by a zombie at the same address */
    peer_send(sock, peer, port, "begin");
    SV_Frame(FRAMETIME); drain_client_packets();
    T_EQ(test_connection_calls[PLAYER_CONNECTION_RETURNED], 1);
    free(peer); close(sock); SV_Shutdown(); NET_Shutdown(); test_mapinfo = NULL;
}

/* A slot nobody reclaims within sv_rejoin_minutes is given up: the game hears GONE once (the map's leave rules), a
 * later rejoin is refused, and a rejoin still loading at that moment comes too late. With 0 minutes it is at once. */
TEST(server_net, unclaimed_slot_is_given_up_after_sv_rejoin_minutes) {
    testPeer_t *peer = test_peer_create(), *again = test_peer_create();
    char userinfo[256], reason[256];
    unsigned short port;
    int sock, sock2;
    uint32_t claimer;

    T_NOT_NULL(peer); T_NOT_NULL(again);
    sock = start_game_with_udp_guest(&port, peer);
    T_ASSERT(sock >= 0);
    test_client_stubs_set_cvar("sv_rejoin_minutes", "1");
    peer_send(sock, peer, port, "disconnect");
    SV_Frame(1); drain_client_packets();
    T_EQ(test_connection_calls[PLAYER_CONNECTION_LOST], 1); T_EQ(test_connection_hold, 1);
    FOR_LOOP(i, 59) SV_Frame(1000), drain_client_packets();
    /* A rejoin that starts loading but never begins (it crashed again) restarts the hold once. */
    sock2 = open_peer_socket();
    T_ASSERT(sock2 >= 0);
    rejoin_userinfo(userinfo, sizeof(userinfo), "Guest", svs.rejoin.game, svs.rejoin.players[1].token);
    send_connect_userinfo(sock2, port, 9, userinfo); pump_server_connects();
    T_EQ(peer_drain(sock2, again, NULL).connects, 1);
    claimer = svs.rejoin.players[1].client;
    T_ASSERT(claimer < MAX_CLIENTS);
    FOR_LOOP(i, 60) SV_Frame(1000), drain_client_packets();
    T_EQ(test_connection_calls[PLAYER_CONNECTION_GONE], 0); /* exactly one minute after the claim */
    SV_Frame(1000); drain_client_packets();
    T_EQ(test_connection_calls[PLAYER_CONNECTION_GONE], 1); T_EQ(test_connection_player, 1);
    T_ASSERT(svs.rejoin.players[1].gone); T_ASSERT(!svs.rejoin.players[1].away);
    T_EQ(svs.clients[claimer].state, cs_zombie); /* the rejoin that never began was dropped */
    T_EQ(test_connection_calls[PLAYER_CONNECTION_RETURNED], 0);

    send_connect_userinfo(sock2, port, 10, userinfo); pump_server_connects();
    T_ASSERT(recv_oob_reply(sock2, "client_reject", reason, sizeof(reason)));
    T_STREQ(reason, "The host gave up your slot; the game went on without you.");
    SV_Frame(1000);
    T_EQ(test_connection_calls[PLAYER_CONNECTION_GONE], 1); /* once */
    free(peer); free(again); close(sock); close(sock2); SV_Shutdown(); NET_Shutdown(); test_mapinfo = NULL;

    peer = test_peer_create();
    T_NOT_NULL(peer);
    sock = start_game_with_udp_guest(&port, peer);
    T_ASSERT(sock >= 0);
    test_client_stubs_set_cvar("sv_rejoin_minutes", "0");
    peer_send(sock, peer, port, "disconnect");
    SV_Frame(1); drain_client_packets();
    T_EQ(test_connection_calls[PLAYER_CONNECTION_LOST], 0);
    T_EQ(test_connection_calls[PLAYER_CONNECTION_GONE], 1); /* retail: the leave rules apply at once */
    T_ASSERT(svs.rejoin.players[1].gone);
    test_client_stubs_set_cvar("sv_rejoin_minutes", BZ_XSTR(BZ_REJOIN_MINUTES));
    free(peer); close(sock); SV_Shutdown(); NET_Shutdown(); test_mapinfo = NULL;
}

/* A guest whose game dies while loading the map at the start has no token yet and can never come back: its slot is
 * given up at once instead of "playing" forever. The host's own loopback player is never held or given up. */
TEST(server_net, guest_lost_before_it_began_leaves_at_once) {
    static mapInfo_t info;
    testPeer_t *peer = test_peer_create();
    int sock;

    T_NOT_NULL(peer);
    NET_Shutdown();
    unsigned short const port = use_free_game_port();
    T_ASSERT(port);
    reset_server_state(4);
    memset(&info, 0, sizeof(info));
    test_mapinfo = &info;
    SV_StartLobby("Maps\\Melee\\Test.w3m");
    SV_LobbySetConfig(2, 2, "Test");
    SV_LobbySetSlot(0, &(lobbySlot_t){ .visible = true, .handicap = 100, .client = MAX_CLIENTS, .type = LOBBY_SLOT_HUMAN, .name = "Host" });
    SV_LobbySetSlot(1, &(lobbySlot_t){ .visible = true, .handicap = 100, .client = MAX_CLIENTS, .map_player = 1, .type = LOBBY_SLOT_OPEN,
                                       .name = "Open" });
    sock = open_peer_socket();
    T_ASSERT(sock >= 0);
    send_connect_userinfo(sock, port, 1, "\\name\\Guest"); pump_server_connects();
    snprintf(svs.clients[1].map_ready_path, sizeof(svs.clients[1].map_ready_path), "Maps\\Melee\\Test.w3m");
    SV_Map("Maps\\Melee\\Test.w3m");
    drain_client_packets(); peer_drain(sock, peer, NULL);
    T_EQ(svs.clients[1].state, cs_connected); T_EQ(svs.clients[1].playernum, 1);
    peer_send(sock, peer, port, "disconnect");
    SV_Frame(1); drain_client_packets();
    T_EQ(test_disconnect_calls, 0); /* it never began */
    T_EQ(test_connection_calls[PLAYER_CONNECTION_GONE], 1); T_EQ(test_connection_player, 1);
    SV_DropClient(&svs.clients[0]); /* the host's loopback client */
    T_EQ(test_connection_calls[PLAYER_CONNECTION_GONE], 1);
    T_EQ(test_connection_calls[PLAYER_CONNECTION_LOST], 0);
    free(peer); close(sock); SV_Shutdown(); NET_Shutdown(); test_mapinfo = NULL;
}

static void stress_server_client(client_t *client) {
    client->state = cs_spawned;
    client->netchan.remote_address.type = NA_LOOPBACK;
    SZ_Init(&client->netchan.message, client->netchan.message_buf, MAX_MSGLEN);
}

/* ---------------------------------------------------------------------------
 * Netchan: Quake 2 sequencing, acknowledgement and the reliable stream (NA_IP only)
 * ------------------------------------------------------------------------- */

/* Build the peer's next datagram into out; returns a message positioned at the start of the packet, or size 0. */
static sizeBuf_t test_peer_send(testPeer_t *peer, uint8_t *out) {
    uint32_t const size = Netchan_BuildPacket(&peer->chan, out, MAX_MSGLEN);
    return (sizeBuf_t){ .data = out, .maxsize = MAX_MSGLEN, .cursize = size };
}

TEST(netchan, reliable_stream_is_resent_until_acknowledged) {
    testPeer_t *server = test_peer_create(), *client = test_peer_create();
    static uint8_t buf[MAX_MSGLEN];
    uint32_t reliable_arrivals = 0, drops = 0;

    T_NOT_NULL(server); T_NOT_NULL(client);
    if (!server || !client) { free(server); free(client); return; }
    MSG_WriteByte(Netchan_Reliable(&server->chan), 0xA1);
    MSG_WriteByte(Netchan_Reliable(&server->chan), 0xA2);
    for (int tick = 0; tick < 12 && (!reliable_arrivals || server->chan.inflight_length); tick++) {
        MSG_WriteByte(&server->chan.message, svc_nop);
        sizeBuf_t packet = test_peer_send(server, buf);
        T_ASSERT(packet.cursize > 0);
        if (drops < 3) { drops++; continue; } /* the first three server packets never arrive */
        T_ASSERT(Netchan_Process(&client->chan, &packet));
        if (MSG_ReadByte(&packet) == 0xA1) { T_EQ(MSG_ReadByte(&packet), 0xA2); reliable_arrivals++; }
        sizeBuf_t ack = test_peer_send(client, buf); /* bare acknowledge back */
        T_ASSERT(ack.cursize == NETCHAN_HEADER_SIZE);
        T_ASSERT(Netchan_Process(&server->chan, &ack));
    }
    T_EQ(reliable_arrivals, 1);
    T_EQ(server->chan.inflight_length, 0);
    T_EQ(client->chan.dropped, 0); /* only the packet after the gap sees the gap */
    free(server); free(client);
}

TEST(netchan, stale_duplicate_and_unsent_acknowledgements_are_rejected) {
    testPeer_t *server = test_peer_create(), *client = test_peer_create();
    static uint8_t bufs[3][MAX_MSGLEN];
    sizeBuf_t p[3];

    T_NOT_NULL(server); T_NOT_NULL(client);
    if (!server || !client) { free(server); free(client); return; }
    FOR_LOOP(i, 3) {
        MSG_WriteByte(&server->chan.message, svc_nop);
        p[i] = test_peer_send(server, bufs[i]);
    }
    T_ASSERT(Netchan_Process(&client->chan, &p[0]));
    T_ASSERT(Netchan_Process(&client->chan, &p[2]));
    T_EQ(client->chan.dropped, 1);
    T_ASSERT(!Netchan_Process(&client->chan, &p[1])); /* overtaken by packet 3 */
    T_ASSERT(!Netchan_Process(&client->chan, &p[2])); /* duplicate */
    T_EQ(client->chan.incoming_sequence, 3);

    sizeBuf_t forged = { .data = bufs[0], .maxsize = MAX_MSGLEN };
    MSG_WriteLong(&forged, 1); MSG_WriteLong(&forged, 99); /* acknowledges packets the client never sent */
    T_ASSERT(!Netchan_Process(&client->chan, &forged));
    free(server); free(client);
}

TEST(netchan, bare_acknowledge_is_never_acknowledged_back) {
    testPeer_t *server = test_peer_create(), *client = test_peer_create();
    static uint8_t buf[MAX_MSGLEN];

    T_NOT_NULL(server); T_NOT_NULL(client);
    if (!server || !client) { free(server); free(client); return; }
    MSG_WriteByte(&server->chan.message, svc_nop);
    sizeBuf_t packet = test_peer_send(server, buf);
    T_ASSERT(Netchan_Process(&client->chan, &packet));
    sizeBuf_t ack = test_peer_send(client, buf);
    T_EQ(ack.cursize, NETCHAN_HEADER_SIZE);
    T_ASSERT(Netchan_Process(&server->chan, &ack));
    T_EQ(test_peer_send(server, buf).cursize, 0); /* no reply storm */
    free(server); free(client);
}

static struct { uint32_t count, size[4]; uint8_t data[4][16]; } captured;

static void capture_hook(NETSOURCE netsrc, int length, void const *data, netadr_t to) {
    (void)netsrc; (void)to;
    if (captured.count < 4) {
        captured.size[captured.count] = (uint32_t)length;
        memcpy(captured.data[captured.count], data, MIN((size_t)length, sizeof(*captured.data)));
    }
    captured.count++;
}

/* Loopback and EOS have no packet header. When the reliable stream and the message do not fit one packet together
 * they go as two, reliable first, instead of neither (which grew the message until it overflowed). */
TEST(netchan, lossless_streams_too_large_for_one_packet_go_as_two) {
    testPeer_t *peer = test_peer_create();
    T_NOT_NULL(peer);
    if (!peer) return;
    peer->chan.remote_address.type = NA_LOOPBACK;
    sizeBuf_t *reliable = Netchan_Reliable(&peer->chan);
    memset(SZ_GetSpace(reliable, 8 * 1024), 0xA1, 8 * 1024);
    memset(SZ_GetSpace(&peer->chan.message, MAX_MSGLEN - 4 * 1024), 0xB2, MAX_MSGLEN - 4 * 1024);
    memset(&captured, 0, sizeof(captured));
    NET_SetPacketHook(capture_hook);
    Netchan_Transmit(NS_SERVER, &peer->chan);
    NET_SetPacketHook(NULL);
    T_EQ(captured.count, 2);
    T_EQ(captured.size[0], 8 * 1024); T_EQ(captured.data[0][0], 0xA1);
    T_EQ(captured.size[1], MAX_MSGLEN - 4 * 1024); T_EQ(captured.data[1][0], 0xB2);
    T_EQ(reliable->cursize, 0); T_EQ(peer->chan.message.cursize, 0);
    free(peer);
}

/* Every datagram a test transmits, kept in send order so the test can drop, reorder or repeat them on delivery. */
#define WIRE_MAX_DATAGRAMS 256 // datagrams; every fragment of a largest packet and a reliable one, or of two 100 KB
static struct {
    uint32_t count, oversized; // datagrams kept; datagrams over NETCHAN_DATAGRAM_SIZE (or past capacity), not kept
    uint32_t size[WIRE_MAX_DATAGRAMS];
    uint8_t data[WIRE_MAX_DATAGRAMS][NETCHAN_DATAGRAM_SIZE];
} wire;

static void wire_hook(NETSOURCE netsrc, int length, void const *data, netadr_t to) {
    (void)netsrc; (void)to;
    if ((uint32_t)length > NETCHAN_DATAGRAM_SIZE || wire.count == WIRE_MAX_DATAGRAMS) {
        wire.oversized++;
        return;
    }
    memcpy(wire.data[wire.count], data, (size_t)length);
    wire.size[wire.count++] = (uint32_t)length;
}

/* Send everything queued on chan onto the wire; returns how many datagrams that took. */
static uint32_t wire_transmit(struct netchan *chan) {
    uint32_t const first = wire.count;
    NET_SetPacketHook(wire_hook);
    Netchan_Transmit(NS_SERVER, chan);
    NET_SetPacketHook(NULL);
    return wire.count - first;
}

/* Hand datagram i to chan as the socket would; true when it completed a packet, which msg then holds. */
static bool wire_deliver(struct netchan *chan, uint32_t i, sizeBuf_t *msg) {
    static uint8_t buf[MAX_MSGLEN];
    memcpy(buf, wire.data[i], wire.size[i]);
    *msg = (sizeBuf_t){ .data = buf, .maxsize = sizeof(buf), .cursize = wire.size[i] };
    return Netchan_Process(chan, msg);
}

/* True for a sequenced datagram that is one fragment of a larger packet (an out-of-band one starts with -1). */
static bool is_fragment(void const *datagram, uint32_t length) {
    uint32_t sequence = 0;
    if (length >= sizeof(sequence)) memcpy(&sequence, datagram, sizeof(sequence));
    return sequence != (uint32_t)-1 && sequence & NETCHAN_FRAGMENT_BIT;
}

static bool wire_is_fragment(uint32_t i) { return is_fragment(wire.data[i], wire.size[i]); }

/* Incompressible payload bytes that differ at every fragment boundary and between seeds, so fragmentation boundary
 * tests exercise exact datagram sizes (1400, 1401, 2*1384, 100 KB) even with netchan deflate compression enabled. */
static uint8_t pattern_byte(uint32_t i, uint32_t seed) {
    uint32_t x = (i + 1u) ^ (seed * 0x9e3779b9u);
    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
    return (uint8_t)x;
}

static void fill_message(struct netchan *chan, uint32_t size, uint32_t seed) {
    uint8_t *data = SZ_GetSpace(&chan->message, size);
    FOR_LOOP(i, size) data[i] = pattern_byte(i, seed);
}

/* True when the accepted msg holds exactly the size bytes fill_message wrote with seed. */
static bool message_matches(sizeBuf_t const *msg, uint32_t size, uint32_t seed) {
    if (msg->cursize - msg->readcount != size) return false;
    FOR_LOOP(i, size) if (msg->data[msg->readcount + i] != pattern_byte(i, seed)) return false;
    return true;
}

/* The unreliable message (a snapshot) is never dropped to make room for the reliable stream: the reliable message
 * waits for the next packet, which goes straight after. Both packets are larger than a datagram, so both go as
 * fragments, and the reliable bit of the second survives reassembly. */
TEST(netchan, snapshot_is_never_dropped_for_the_reliable_stream) {
    testPeer_t *peer = test_peer_create(), *client = test_peer_create();
    uint32_t packets = 0, size[2] = { 0 }, first[2] = { 0 };
    sizeBuf_t msg;
    T_NOT_NULL(peer); T_NOT_NULL(client);
    if (!peer || !client) { free(peer); free(client); return; }
    memset(SZ_GetSpace(Netchan_Reliable(&peer->chan), 12 * 1024), 0xA1, 12 * 1024);
    memset(SZ_GetSpace(&peer->chan.message, MAX_MSGLEN - 6 * 1024), 0xB2, MAX_MSGLEN - 6 * 1024);
    wire.count = wire.oversized = 0;
    wire_transmit(&peer->chan);
    T_EQ(wire.oversized, 0);
    FOR_LOOP(i, wire.count) {
        if (!wire_deliver(&client->chan, i, &msg)) continue;
        if (packets < 2) size[packets] = msg.cursize, first[packets] = msg.data[msg.readcount];
        packets++;
    }
    T_EQ(packets, 2);
    T_EQ(size[0], NETCHAN_HEADER_SIZE + MAX_MSGLEN - 6 * 1024); T_EQ(first[0], 0xB2);
    T_EQ(size[1], NETCHAN_HEADER_SIZE + 12 * 1024); T_EQ(first[1], 0xA1);
    T_EQ(client->chan.incoming_reliable_sequence, 1);
    T_EQ(peer->chan.unreliable_sequence, 1);
    T_EQ(peer->chan.last_reliable_sequence, 2);
    free(peer); free(client);
}

/* A 100 KB packet, the full snapshot of a LAN game with hundreds of units, leaves as fragments of at most
 * NETCHAN_DATAGRAM_SIZE bytes and arrives byte for byte, handed on only with its last fragment. It used to leave as
 * one datagram, which sendto refused (EMSGSIZE). */
TEST(netchan, large_packet_goes_as_small_fragments_and_reassembles_exactly) {
    enum { SIZE = 100 * 1024 };
    testPeer_t *server = test_peer_create(), *client = test_peer_create();
    uint32_t completed = 0;
    sizeBuf_t msg;
    T_NOT_NULL(server); T_NOT_NULL(client);
    if (!server || !client) { free(server); free(client); return; }
    wire.count = wire.oversized = 0;
    fill_message(&server->chan, SIZE, 1);
    T_EQ(wire_transmit(&server->chan), (SIZE + NETCHAN_FRAGMENT_SIZE - 1) / NETCHAN_FRAGMENT_SIZE);
    T_EQ(wire.oversized, 0);
    FOR_LOOP(i, wire.count) {
        T_ASSERT(wire_is_fragment(i));
        bool const done = wire_deliver(&client->chan, i, &msg);
        T_EQ(done, i + 1 == wire.count);
        if (!done) continue;
        completed++;
        T_ASSERT(message_matches(&msg, SIZE, 1));
    }
    T_EQ(completed, 1);
    T_EQ(client->chan.incoming_sequence, 1);
    T_ASSERT(client->chan.ack_owed);
    free(server); free(client);
}

/* Losing one fragment loses its packet and nothing else: the packet with the hole is never handed on, the next one
 * arrives whole and counts the lost one as dropped, and the lost fragment arriving late is stale. */
TEST(netchan, lost_fragment_drops_only_its_packet) {
    enum { SIZE = 100 * 1024 };
    testPeer_t *server = test_peer_create(), *client = test_peer_create();
    uint32_t accepted = 0;
    sizeBuf_t msg;
    T_NOT_NULL(server); T_NOT_NULL(client);
    if (!server || !client) { free(server); free(client); return; }
    wire.count = wire.oversized = 0;
    fill_message(&server->chan, SIZE, 1);
    uint32_t const first = wire_transmit(&server->chan), lost = first / 2;
    fill_message(&server->chan, SIZE, 2);
    T_EQ(wire_transmit(&server->chan), first);
    T_ASSERT(first > 2);
    if (first <= 2) { free(server); free(client); return; }
    FOR_LOOP(i, wire.count) {
        if (i == lost || !wire_deliver(&client->chan, i, &msg)) continue;
        accepted++;
        T_ASSERT(message_matches(&msg, SIZE, 2));
    }
    T_EQ(accepted, 1);
    T_EQ(client->chan.incoming_sequence, 2);
    T_EQ(client->chan.dropped, 1);
    T_ASSERT(!wire_deliver(&client->chan, lost, &msg));
    free(server); free(client);
}

/* Fragments that overtake each other and arrive twice still make one exact packet. A repeated fragment is not
 * counted twice, and a fragment of an older packet that turns up in the middle neither disturbs the newer packet
 * nor restarts the older one. */
TEST(netchan, reordered_and_duplicated_fragments_reassemble_once) {
    enum { SIZE = 100 * 1024 };
    testPeer_t *server = test_peer_create(), *client = test_peer_create();
    uint32_t completed = 0;
    sizeBuf_t msg;
    T_NOT_NULL(server); T_NOT_NULL(client);
    if (!server || !client) { free(server); free(client); return; }
    wire.count = wire.oversized = 0;
    fill_message(&server->chan, SIZE, 1);
    uint32_t const first = wire_transmit(&server->chan);
    fill_message(&server->chan, SIZE, 2);
    T_EQ(wire_transmit(&server->chan), first);
    T_ASSERT(first > 2);
    if (first <= 2) { free(server); free(client); return; }
    T_ASSERT(!wire_deliver(&client->chan, first - 1, &msg)); /* packet 1 begins with its last fragment... */
    for (uint32_t i = wire.count; i-- > first;) { /* ...then packet 2 arrives backwards, every fragment twice */
        if (wire_deliver(&client->chan, i, &msg)) {
            completed++;
            T_EQ(i, first);
            T_ASSERT(message_matches(&msg, SIZE, 2));
        }
        T_ASSERT(!wire_deliver(&client->chan, i, &msg));
        if (i == first + (wire.count - first) / 2) T_ASSERT(!wire_deliver(&client->chan, 0, &msg));
    }
    T_EQ(completed, 1);
    T_EQ(client->chan.incoming_sequence, 2);
    FOR_LOOP(i, first) T_ASSERT(!wire_deliver(&client->chan, i, &msg)); /* the rest of packet 1 is stale now */
    free(server); free(client);
}

/* A packet of exactly NETCHAN_DATAGRAM_SIZE bytes goes whole, without a fragment header. One byte more goes as a full
 * fragment and one carrying the remainder; a payload of exactly two fragments needs no empty third one. */
TEST(netchan, packets_around_the_datagram_size) {
    enum { WHOLE = NETCHAN_DATAGRAM_SIZE - NETCHAN_HEADER_SIZE, TWO = 2 * NETCHAN_FRAGMENT_SIZE };
    testPeer_t *server = test_peer_create(), *client = test_peer_create();
    sizeBuf_t msg;
    T_NOT_NULL(server); T_NOT_NULL(client);
    if (!server || !client) { free(server); free(client); return; }
    wire.count = wire.oversized = 0;
    fill_message(&server->chan, WHOLE, 3);
    T_EQ(wire_transmit(&server->chan), 1);
    T_EQ(wire.size[0], NETCHAN_DATAGRAM_SIZE); T_ASSERT(!wire_is_fragment(0));
    T_ASSERT(wire_deliver(&client->chan, 0, &msg)); T_ASSERT(message_matches(&msg, WHOLE, 3));
    fill_message(&server->chan, WHOLE + 1, 4);
    T_EQ(wire_transmit(&server->chan), 2);
    T_EQ(wire.size[1], NETCHAN_DATAGRAM_SIZE); T_ASSERT(wire_is_fragment(1));
    T_EQ(wire.size[2], NETCHAN_FRAGMENT_HEADER_SIZE + WHOLE + 1 - NETCHAN_FRAGMENT_SIZE); T_ASSERT(wire_is_fragment(2));
    T_ASSERT(!wire_deliver(&client->chan, 1, &msg));
    T_ASSERT(wire_deliver(&client->chan, 2, &msg)); T_ASSERT(message_matches(&msg, WHOLE + 1, 4));
    fill_message(&server->chan, TWO, 5);
    T_EQ(wire_transmit(&server->chan), 2);
    T_EQ(wire.size[3], NETCHAN_DATAGRAM_SIZE); T_EQ(wire.size[4], NETCHAN_DATAGRAM_SIZE);
    T_ASSERT(!wire_deliver(&client->chan, 3, &msg));
    T_ASSERT(wire_deliver(&client->chan, 4, &msg)); T_ASSERT(message_matches(&msg, TWO, 5));
    T_EQ(client->chan.incoming_sequence, 3); T_EQ(wire.oversized, 0);
    free(server); free(client);
}

/* The 100 KB packet through the real UDP sockets on 127.0.0.1 (NET_SendUDPPacket, NET_GetUDPPacket): every datagram
 * fits, so sendto no longer fails with EMSGSIZE, and the receiving channel puts the packet back together. */
TEST(netchan, fragments_cross_a_real_udp_socket) {
    enum { SIZE = 100 * 1024, FRAGMENTS = (SIZE + NETCHAN_FRAGMENT_SIZE - 1) / NETCHAN_FRAGMENT_SIZE };
    testPeer_t *server = test_peer_create(), *client = test_peer_create();
    static uint8_t buf[MAX_MSGLEN];
    sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf) };
    netadr_t from;
    bool done = false;
    T_NOT_NULL(server); T_NOT_NULL(client);
    if (!server || !client) { free(server); free(client); return; }
    unsigned short const port = bind_server_socket();
    T_ASSERT(port);
    T_ASSERT(NET_StringToAdr("127.0.0.1", port, &client->chan.remote_address));
    NET_ClearLoopPackets(NS_SERVER);
    fill_message(&client->chan, SIZE, 6);
    T_EQ(Netchan_Transmit(NS_CLIENT, &client->chan), SIZE + FRAGMENTS * NETCHAN_FRAGMENT_HEADER_SIZE);
    T_EQ(client->chan.unreliable_sequence, 1);
    for (uint32_t idle = 0; !done && idle < 500;) {
        int const bytes = NET_GetPacket(NS_SERVER, &from, &msg);
        if (!bytes) {
            idle++, usleep(1000);
            continue;
        }
        T_EQ(from.type, NA_IP); T_ASSERT(bytes <= NETCHAN_DATAGRAM_SIZE);
        done = Netchan_Process(&server->chan, &msg);
    }
    T_ASSERT(done);
    T_ASSERT(message_matches(&msg, SIZE, 6));
    NET_Config(false);
    free(server); free(client);
}

/* ---------------------------------------------------------------------------
 * Slow-link simulation (suite stress_net). The server talks to a modelled client over a 33.6 kbps link that adds
 * latency and jitter (so packets overtake each other) and drops packets, using the real server code and netchan.
 * Skipped by the default `*` run; run with `make test-stress`.
 * ------------------------------------------------------------------------- */
#define MODEM_BYTES_PER_SEC 4200u // 33.6 kbps
#define MODEM_LATENCY_MS 150u
#define MODEM_JITTER_MS 120u
#define MODEM_LOSS_PERCENT 8u
#define SIM_FRAME_MS 100u
#define SIM_MAX_PACKETS 4096
#define SIM_FRAME_HISTORY 8192

typedef struct { uint8_t *data; uint32_t size, at_ms; bool to_server; } simPacket_t;

static struct {
    simPacket_t packets[SIM_MAX_PACKETS];
    uint32_t now_ms, wire_free_ms[2], seed, loss_percent;
    uint32_t sent, lost, overtaken, last_delivered_seq, server_bytes;
    testPeer_t *client;
    char names[CS_MAX_NAMES / ENT_NAMES_PER_CS][MAX_PATHLEN];
    uint32_t names_set;
    bool got_frame[SIM_FRAME_HISTORY];
    uint32_t frames_received, full_frames, bad_bases, dropped_by_netchan, largest_server_packet, server_fragments;
} sim;

static uint32_t sim_random(void) { sim.seed = sim.seed * 1664525u + 1013904223u; return sim.seed >> 8; }

static void sim_send_hook(NETSOURCE netsrc, int length, void const *data, netadr_t to) {
    bool const to_server = netsrc == NS_CLIENT;
    uint32_t const tx_ms = (uint32_t)((uint64_t)length * 1000 / MODEM_BYTES_PER_SEC);
    (void)to;
    sim.sent++;
    if (!to_server) sim.server_bytes += length, sim.largest_server_packet = MAX(sim.largest_server_packet, (uint32_t)length);
    if (!to_server && is_fragment(data, (uint32_t)length)) sim.server_fragments++;
    if (sim_random() % 100 < sim.loss_percent) { sim.lost++; return; }
    FOR_LOOP(i, SIM_MAX_PACKETS) {
        simPacket_t *slot = &sim.packets[i];
        if (slot->data) continue;
        uint32_t const start = MAX(sim.now_ms, sim.wire_free_ms[to_server]);
        sim.wire_free_ms[to_server] = start + tx_ms;
        slot->data = malloc(length);
        memcpy(slot->data, data, length);
        slot->size = length;
        slot->to_server = to_server;
        slot->at_ms = sim.wire_free_ms[to_server] + MODEM_LATENCY_MS + sim_random() % MODEM_JITTER_MS;
        return;
    }
    T_ASSERT(false); /* simulated link is full */
}

static void sim_client_receive(simPacket_t const *packet) {
    uint8_t copy[MAX_MSGLEN];
    sizeBuf_t msg = { .data = copy, .maxsize = sizeof(copy), .cursize = packet->size };
    memcpy(copy, packet->data, packet->size);
    if (!Netchan_Process(&sim.client->chan, &msg)) { sim.dropped_by_netchan++; return; }
    while (msg.readcount < msg.cursize) {
        int const op = MSG_ReadByte(&msg);
        if (op == svc_configstring) {
            uint32_t const index = (uint32_t)MSG_ReadShort(&msg) - CS_GENERAL;
            char value[MAX_PATHLEN];
            MSG_ReadStringN(&msg, value, sizeof(value));
            if (index < (sizeof(sim.names) / sizeof(*sim.names))) {
                if (!sim.names[index][0]) sim.names_set++;
                memcpy(sim.names[index], value, sizeof(value));
            }
        } else if (op == svc_frame) {
            uint32_t const frame = (uint32_t)MSG_ReadLong(&msg);
            MSG_ReadLong(&msg);
            int const base = MSG_ReadLong(&msg);
            /* The Quake 2 invariant: a delta is only ever against a frame this client actually holds. */
            if (base == -1) sim.full_frames++;
            else if ((uint32_t)base >= SIM_FRAME_HISTORY || !sim.got_frame[base]) sim.bad_bases++;
            if (frame < SIM_FRAME_HISTORY) sim.got_frame[frame] = true;
            sim.frames_received++;
            break;
        } else break;
    }
    Netchan_Transmit(NS_CLIENT, &sim.client->chan); /* acknowledge */
}

/* Advance the link to now_ms: deliver everything due, in arrival order (which may differ from send order). */
static void sim_deliver(client_t *server_side) {
    for (;;) {
        simPacket_t *next = NULL;
        FOR_LOOP(i, SIM_MAX_PACKETS) {
            simPacket_t *p = &sim.packets[i];
            if (p->data && p->at_ms <= sim.now_ms && (!next || p->at_ms < next->at_ms)) next = p;
        }
        if (!next) return;
        if (next->to_server) {
            uint8_t copy[MAX_MSGLEN];
            sizeBuf_t msg = { .data = copy, .maxsize = sizeof(copy), .cursize = next->size };
            memcpy(copy, next->data, next->size);
            if (Netchan_Process(&server_side->netchan, &msg)) SV_AcknowledgeFrames(server_side);
        } else sim_client_receive(next);
        free(next->data);
        *next = (simPacket_t){ 0 };
    }
}

static void sim_begin(uint32_t units, uint32_t loss_percent, char const *rate) {
    static gameClient_t player;
    memset(&sim, 0, sizeof(sim));
    sim.seed = 0x5eed;
    sim.loss_percent = loss_percent;
    sim.client = test_peer_create();
    T_NOT_NULL(sim.client);
    player = (gameClient_t){ .ps.number = 0 };
    reset_server_state(1);
    sv.state = ss_game;
    svs.num_clients = 1;
    svs.num_client_entities = MAX_PACKET_ENTITIES * UPDATE_BACKUP;
    svs.client_entities = MemAlloc(sizeof(entityState_t) * svs.num_client_entities);
    client_t *client = &svs.clients[0];
    stress_server_client(client);
    client->netchan.remote_address.type = NA_IP;
    client->edict = &test_edicts[0];
    client->edict->client = &player;
    client->edict->inuse = true;
    client->lastframe = (uint32_t)-1;
    test_ge.num_edicts = units + 1;
    test_client_stubs_set_cvar("sv_rate", rate);
    NET_SetPacketHook(sim_send_hook);
}

static void sim_end(void) {
    NET_SetPacketHook(NULL);
    test_client_stubs_clear_cvars();
    FOR_LOOP(i, SIM_MAX_PACKETS) free(sim.packets[i].data);
    SAFE_DELETE(svs.client_entities, MemFree);
    free(sim.client);
    sim.client = NULL;
}

/* One server tick: advance the frame, queue pending configstrings, send a snapshot unless the modem is still busy. */
static void sim_server_tick(void) {
    sv.framenum++;
    sv.time += SIM_FRAME_MS;
    svs.realtime = sim.now_ms;
    SV_QueuePendingConfigStrings();
    SV_SendClientDatagram(&svs.clients[0]);
}

/* Deterministic and quick enough for the default run: over a link that loses 30% of packets, every snapshot delta
 * is against a frame the client holds and every live configstring still arrives. */
TEST(server_net, udp_deltas_use_acknowledged_frames_and_configstrings_survive_loss) {
    enum { UNITS = 20, TICKS = 120 };
    sim_begin(UNITS, 30, "0");
    SV_SetConfigString(CS_GENERAL, "AllHeroes", sizeof("AllHeroes"));
    for (sim.now_ms = 0; sim.now_ms < TICKS * SIM_FRAME_MS; sim.now_ms += 10) {
        sim_deliver(&svs.clients[0]);
        if (sim.now_ms % SIM_FRAME_MS) continue;
        FOR_LOOP(i, UNITS) {
            test_edicts[i + 1].inuse = true;
            test_edicts[i + 1].s = (entityState_t){ .number = i + 1, .model = 1, .origin = { 64.0f + i * 32, 64.0f + sim.now_ms / 100, 0 } };
        }
        sim_server_tick();
    }
    T_EQ(sim.bad_bases, 0);
    T_ASSERT(sim.lost > 0);
    T_ASSERT(sim.frames_received > TICKS / 2);
    T_ASSERT(sim.full_frames < sim.frames_received / 4); /* mostly small deltas, not a full resend per packet */
    T_STREQ(sim.names[0], "AllHeroes");
    sim_end();
}

static void sim_run_until(uint32_t until_ms, bool ticks) {
    for (; sim.now_ms < until_ms; sim.now_ms += 10) {
        sim_deliver(&svs.clients[0]);
        if (ticks && sim.now_ms % SIM_FRAME_MS == 0) sim_server_tick();
    }
}

static void sim_command(client_t *client, cstring_t command) {
    uint8_t buf[64];
    sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf) };
    MSG_WriteString(&msg, command);
    SV_ExecuteUserCommand(&msg, client);
}

static void sim_spawn_units(uint32_t units) {
    FOR_LOOP(i, units) {
        test_edicts[i + 1].inuse = true;
        test_edicts[i + 1].s = (entityState_t){ .number = i + 1, .model = 1, .origin = { 64.0f + i * 32, 64, 0 } };
    }
}

/* A client that cannot decode a delta asks for "nodelta": the next snapshot goes in full, and acknowledgements of
 * packets sent before the request (whose snapshots the client may have discarded) no longer name a delta base. */
TEST(server_net, nodelta_request_sends_full_frame_and_forgets_earlier_frames) {
    client_t *client = &svs.clients[0];
    sim_begin(4, 0, "0");
    sim_spawn_units(4);
    sim_run_until(1000, true);
    T_ASSERT(client->lastframe != (uint32_t)-1);
    sim_server_tick(); /* a delta, still in flight */
    sim_command(client, "nodelta");
    T_EQ(client->lastframe, (uint32_t)-1);
    uint32_t const full = sim.full_frames;
    sim_run_until(sim.now_ms + 1000, false); /* that delta arrives and is acknowledged */
    T_EQ(client->lastframe, (uint32_t)-1);
    sim_server_tick();
    sim_run_until(sim.now_ms + 1000, false);
    T_EQ(sim.full_frames, full + 1);
    T_ASSERT(client->lastframe != (uint32_t)-1); /* the full frame's acknowledgement is the new base */
    T_EQ(sim.bad_bases, 0);
    sim_end();
}

/* A snapshot that overflowed the message is never transmitted, so it can never become a delta base. */
TEST(server_net, overflowed_frame_is_not_sent_or_used_as_delta_base) {
    client_t *client = &svs.clients[0];
    sim_begin(4, 0, "0");
    sim_spawn_units(4);
    memset(SZ_GetSpace(&client->netchan.message, MAX_MSGLEN - 16), svc_nop, MAX_MSGLEN - 16);
    sim_server_tick();
    T_EQ(client->netchan.message.cursize, 0);
    sim_run_until(500, false);
    MSG_WriteByte(&sim.client->chan.message, clc_stringcmd); /* the client's next command acknowledges that packet */
    MSG_WriteString(&sim.client->chan.message, "playerinfo");
    Netchan_Transmit(NS_CLIENT, &sim.client->chan);
    sim_run_until(1000, false);
    T_EQ(client->netchan.incoming_acknowledged, client->netchan.outgoing_sequence);
    T_EQ(sim.frames_received, 0);
    T_EQ(client->lastframe, (uint32_t)-1);
    sim_run_until(2000, true);
    T_ASSERT(sim.frames_received > 0);
    T_EQ(sim.bad_bases, 0);
    sim_end();
}

/* A snapshot whose packet the transport refused (here the socket is closed; before fragments, sendto refused every
 * full snapshot of a big game) is not recorded as sent, so not even an acknowledgement of that sequence could make it
 * a delta base. It used to be recorded like a frame that went out. The next frame that does go out is recorded. */
TEST(server_net, unsent_frame_is_not_recorded_as_a_delta_base) {
    client_t *client = &svs.clients[0];
    size_t const ring = sizeof(client->sent_frames) / sizeof(*client->sent_frames);
    sim_begin(4, 0, "0");
    sim_spawn_units(4);
    NET_SetPacketHook(NULL);
    NET_Config(false); /* real routing without a socket: the send fails */
    sim_server_tick();
    T_EQ(client->netchan.outgoing_sequence, 1);
    T_EQ(client->netchan.unreliable_sequence, 0);
    T_ASSERT(client->sent_frames[1 % ring].sequence != 1);
    client->netchan.incoming_acknowledged = 1;
    SV_AcknowledgeFrames(client);
    T_EQ(client->lastframe, (uint32_t)-1);
    NET_SetPacketHook(sim_send_hook);
    sim_server_tick();
    T_EQ(client->netchan.unreliable_sequence, 2);
    T_EQ(client->sent_frames[2 % ring].sequence, 2);
    sim_run_until(1000, false);
    T_ASSERT(sim.frames_received > 0);
    T_EQ(client->lastframe, sv.framenum);
    T_EQ(sim.bad_bases, 0);
    sim_end();
}

/* A startup reply shares its datagram with any reliable message (live configstrings) due in the same packet; the
 * two together, with the netchan header, must stay within BZ_SIGNON_SIZE. Every datagram is that small since
 * protocol 28, so the check is that the netchan never had to fragment the reply. */
TEST(server_net, udp_signon_reply_and_reliable_stream_fit_one_datagram) {
    client_t *client = &svs.clients[0];
    char value[MAX_PATHLEN];
    sim_begin(0, 0, "0");
    client->state = cs_connected;
    FOR_LOOP(i, 20) {
        snprintf(value, sizeof(value), "Units\\Human\\Footman\\Footman%02u_With_A_Long_Skin_Path.mdx", (unsigned)i);
        SV_SetConfigString(CS_MODELS + 1 + i, value, (uint32_t)strlen(value) + 1);
    }
    SV_QueuePendingConfigStrings();
    T_ASSERT(client->netchan.reliable.cursize > BZ_SIGNON_SIZE / 2);
    sim_command(client, "configstrings");
    T_ASSERT(sim.sent > 0);
    T_ASSERT(sim.largest_server_packet <= BZ_SIGNON_SIZE);
    T_EQ(sim.server_fragments, 0);
    sim_end();
}

/* sv_rate charges the link for every byte the snapshot packet carried, the reliable stream included. */
TEST(server_net, rate_charges_reliable_bytes) {
    client_t *client = &svs.clients[0];
    char value[MAX_PATHLEN];
    sim_begin(2, 0, "1000");
    sim_spawn_units(2);
    FOR_LOOP(i, 10) {
        snprintf(value, sizeof(value), "Units\\Orc\\Grunt\\Grunt%02u.mdx", (unsigned)i);
        SV_SetConfigString(CS_MODELS + 1 + i, value, (uint32_t)strlen(value) + 1);
    }
    sim_server_tick();
    T_ASSERT(client->netchan.inflight_length > 0);
    T_EQ(client->rate_clear_msec, sim.server_bytes); /* 1000 bytes/s: one millisecond per byte */
    sim_end();
}

TEST(stress_net, every_unit_name_survives_map_start_over_lossy_modem) {
    enum { SLOTS = CS_MAX_NAMES / ENT_NAMES_PER_CS };
    char expected[CS_MAX_NAMES][64], pool[MAX_PATHLEN];

    sim_begin(0, MODEM_LOSS_PERCENT, "4200");
    /* Mirror G_UnitNameConfigstring: every name rewrites its packed slot, and the whole table fills at map start. */
    FOR_LOOP(i, CS_MAX_NAMES) {
        uint32_t const slot = i / ENT_NAMES_PER_CS, sub = i % ENT_NAMES_PER_CS;
        snprintf(expected[i], sizeof(expected[i]), "Hero %03u of the Vanguard", (unsigned)i);
        entity_name_pool_prepare(pool, sub ? sv.configstrings[CS_GENERAL + slot] : NULL);
        entity_name_slot_store(pool, sub, expected[i]);
        SV_SetConfigString(CS_GENERAL + slot, pool, sizeof(pool));
    }
    uint32_t done_ms = 0;
    for (sim.now_ms = 0; sim.now_ms < 120000 && !done_ms; sim.now_ms += 10) {
        sim_deliver(&svs.clients[0]);
        if (sim.now_ms % SIM_FRAME_MS == 0) sim_server_tick();
        if (sim.names_set == SLOTS) done_ms = sim.now_ms;
    }
    T_ASSERT(done_ms > 0);
    FOR_LOOP(i, CS_MAX_NAMES) {
        char names[MAX_PATHLEN];
        memcpy(names, sim.names[i / ENT_NAMES_PER_CS], sizeof(names));
        entity_name_pool_decode(names);
        T_ASSERT(entity_name_slot_equals(names + (i % ENT_NAMES_PER_CS) * ENT_NAME_SLOT_SIZE, expected[i]));
    }
    T_EQ(sim.bad_bases, 0);
    T_ASSERT(sim.lost > 0); /* the link really was lossy */
    T_ASSERT(done_ms < 60000);
    printf("[STRESS] %u names over a %u%% lossy 33.6 kbps link: complete after %u ms (%u packets sent, %u lost, %u stale or partial)\n",
           (unsigned)CS_MAX_NAMES, MODEM_LOSS_PERCENT, (unsigned)done_ms, (unsigned)sim.sent, (unsigned)sim.lost,
           (unsigned)sim.dropped_by_netchan);
    sim_end();
}

TEST(stress_net, mass_spawn_deltas_stay_decodable_over_lossy_modem) {
    enum { UNITS = 900, SECONDS = 90 };
    sim_begin(UNITS, MODEM_LOSS_PERCENT, "4200");

    /* Buildings and units appear in waves (as a JASS trigger spawning them would), then everything keeps moving. */
    for (sim.now_ms = 0; sim.now_ms <= SECONDS * 1000; sim.now_ms += 10) {
        sim_deliver(&svs.clients[0]);
        if (sim.now_ms % SIM_FRAME_MS) continue;
        uint32_t const tick = sim.now_ms / SIM_FRAME_MS, alive = MIN((uint32_t)UNITS, (tick + 1) * (UNITS / 60));
        FOR_LOOP(i, alive) {
            edict_t *unit = &test_edicts[i + 1];
            unit->inuse = true;
            unit->s = (entityState_t){ .number = i + 1, .class_id = MAKEFOURCC('h','f','o','o'), .model = 1 + i % 40,
                                       .origin = { 64.0f + (i % 30) * 48.0f + tick, 64.0f + (i / 30) * 48.0f, 0 } };
        }
        sim_server_tick();
    }
    T_EQ(sim.bad_bases, 0);                  /* never a delta against a frame the client does not hold */
    T_ASSERT(sim.frames_received > 0);
    T_ASSERT(sim.lost > 0);
    /* sv_rate bounds the modem's load: everything sent fits the link (plus the last in-flight snapshot). */
    T_ASSERT(sim.server_bytes <= (uint64_t)MODEM_BYTES_PER_SEC * (SECONDS + 1) + 64 * 1024);
    printf("[STRESS] %u units over %us on a %u%% lossy 33.6 kbps link: %u snapshots delivered (%u full), %u bytes sent, %u lost, %u stale or partial\n",
           (unsigned)UNITS, (unsigned)SECONDS, MODEM_LOSS_PERCENT, (unsigned)sim.frames_received, (unsigned)sim.full_frames,
           (unsigned)sim.server_bytes, (unsigned)sim.lost, (unsigned)sim.dropped_by_netchan);
    sim_end();
}

/* These engine operations are injected at the executable boundary, as are the
 * existing loading/filesystem stubs above. Exercise scheduling through SV_Frame. */
static uint32_t test_external_quits;
void Com_Quit(void) { test_external_quits++; }
bool Com_ResolveMapArgument(cstring_t input, string_t output, uint32_t size) {
    if (!input || !*input || strlen(input) >= size) return false;
    strlcpy(output, input, size);
    return true;
}

static uint32_t test_external_budget, test_external_frames, test_external_completed, test_external_stop;
static bool test_external_enabled(void) { return true; }
static uint32_t test_external_poll(void) {
    uint32_t const budget = test_external_budget;
    test_external_budget = 0;
    return budget;
}
static void test_external_frame(void) { test_external_frames++; }
static bool test_external_can_advance(void) { return !test_external_stop || test_external_frames < test_external_stop; }
static void test_external_complete(uint32_t frames) { test_external_completed = frames; }

TEST(server_net, external_controller_keeps_polling_without_an_initial_map) {
    reset_server_state(0);
    T_ASSERT(!SV_NeedsFrame());
    test_ge.ExternalActive = test_external_enabled;
    T_ASSERT(SV_NeedsFrame());
    T_ASSERT(!SV_IsActive());
}

TEST(server_net, external_step_budget_uses_server_clock_and_stops_at_terminal_state) {
    reset_server_state(0);
    svs.initialized = true;
    sv.state = ss_game;
    test_ge.ExternalActive = test_external_enabled;
    test_ge.ExternalOwnsClock = test_external_enabled;
    test_ge.ExternalFrame = test_external_poll;
    test_ge.ExternalCanAdvance = test_external_can_advance;
    test_ge.ExternalStepComplete = test_external_complete;
    test_ge.RunFrame = test_external_frame;
    test_external_frames = test_external_completed = test_external_stop = 0;
    test_external_budget = 5;
    SV_Frame(0);
    T_EQ(test_external_frames, 5);
    T_EQ(test_external_completed, 5);
    T_EQ(sv.framenum, 5);
    T_EQ(sv.time, 5 * FRAMETIME);
    SV_Frame(100000);
    T_EQ(test_external_frames, 5); /* Wall clock cannot spend an absent budget. */
    test_external_stop = 8;
    test_external_budget = 10;
    SV_Frame(0);
    T_EQ(test_external_frames, 8);
    T_EQ(test_external_completed, 3);
    T_EQ(sv.time, 8 * FRAMETIME);
    svs.initialized = false;
}

/* =========================================================================
 * LAN map transfer. One process is host and joiner: the hook queues every out-of-band datagram, and the test hands
 * it to the other machine's real entry point (SV_ConnectionlessPacket, CL_MapTransferPacket). Each machine reads and
 * writes files only in its own folder (test_client_stubs_set_fs_root).
 * ========================================================================= */
void test_client_stubs_set_fs_root(cstring_t root);

#define XFER_SLOTS (BZ_MAPXFER_WINDOW_EOS / BZ_MAPXFER_CHUNK_EOS + 2) // datagrams in flight; the largest window (EOS) and the request after it
#define XFER_DATAGRAM (4 + BZ_MAPXFER_HEADER + BZ_MAPXFER_CHUNK) // bytes; the out-of-band marker and a full mapdata
#define XFER_BIG_MAP ((128u << 20) + 3 * BZ_MAPXFER_CHUNK + 7) // bytes; past the old 128 MiB limit; a short last piece
#define XFER_BURST (BZ_MAPXFER_BURST * BZ_MAPXFER_CHUNK) // bytes one "getmap" request is answered with
#define XFER_MAP "Maps\\Download\\Big Map.w3x" /* the host's map path, which the joiner stores the map under */

static struct {
    uint32_t head, count, delivered, other;   /* the queue; datagrams handed over; sequenced ones, not queued */
    uint32_t packets;                         /* EOS P2P packets the datagrams took (online_packet.c fragments) */
    NETSOURCE src[XFER_SLOTS];
    uint32_t size[XFER_SLOTS];
    uint8_t data[XFER_SLOTS][XFER_DATAGRAM];
    PATHSTR host, joiner;                     /* each machine's folder */
    netadr_t host_adr, joiner_adr;
} xfer;

static void xfer_hook(NETSOURCE netsrc, int length, void const *data, netadr_t to) {
    int32_t marker = 0;
    (void)to;
    if (length >= 4) memcpy(&marker, data, sizeof(marker));
    if (marker != -1 || length > XFER_DATAGRAM || xfer.count == XFER_SLOTS) {
        xfer.other++;
        return;
    }
    uint32_t const i = (xfer.head + xfer.count++) % XFER_SLOTS;
    xfer.src[i] = netsrc, xfer.size[i] = (uint32_t)length, memcpy(xfer.data[i], data, (size_t)length);
}

/* Over EOS a datagram travels as online_packet.c fragments of at most ONLINE_FRAGMENT_SIZE bytes, the P2P packet
 * limit, and is reassembled on the other side, as Online_Send and Online_Receive do. */
static void xfer_eos_carry(sizeBuf_t *msg, uint8_t const *data, uint32_t size) {
    static uint32_t id;
    onlineAssembly_t assembly = { 0 };
    uint8_t fragment[ONLINE_FRAGMENT_SIZE];
    int done = 0;
    id++;
    for (uint32_t at = 0, n; at < size && !done; at += n - ONLINE_FRAGMENT_HEADER, xfer.packets++) {
        T_ASSERT((n = Online_WriteFragment(fragment, id, size, at, data)) > ONLINE_FRAGMENT_HEADER);
        T_ASSERT((done = Online_ReadFragment(&assembly, fragment, n, msg)) >= 0);
        if (n <= ONLINE_FRAGMENT_HEADER || done < 0) break;
    }
    T_EQ(done, (int)size);
    Online_ClearAssembly(&assembly);
}

/* Hand every queued datagram to the other machine, in order, until none is left. */
static void xfer_pump(void) {
    static uint8_t copy[XFER_DATAGRAM];
    while (xfer.count) {
        uint32_t const i = xfer.head;
        NETSOURCE const src = xfer.src[i];
        sizeBuf_t msg = { .data = copy, .maxsize = sizeof(copy), .cursize = xfer.size[i] };
        if (xfer.host_adr.type == NA_EOS) xfer_eos_carry(&msg, xfer.data[i], xfer.size[i]);
        else memcpy(copy, xfer.data[i], xfer.size[i]);
        xfer.head = (xfer.head + 1) % XFER_SLOTS, xfer.count--, xfer.delivered++;
        if (src == NS_CLIENT) test_client_stubs_set_fs_root(xfer.host), SV_ConnectionlessPacket(&xfer.joiner_adr, &msg);
        else test_client_stubs_set_fs_root(xfer.joiner), (void)CL_MapTransferPacket(&xfer.host_adr, &msg);
    }
}

/* <machine>/Maps/Download/Big Map.w3x<suffix> on disk. */
static void xfer_file(cstring_t machine, cstring_t suffix, string_t out) {
    /* checked: an unchecked snprintf failed the -O2 -Werror build of this suite (format-truncation) */
    T_ASSERT(snprintf(out, MAX_PATHLEN, "%s/Maps/Download/Big Map.w3x%s", machine, suffix) < MAX_PATHLEN);
}

/* The host's map: every byte depends on its offset, so a piece stored at the wrong place changes the CRC. */
static uint32_t xfer_write_map(uint32_t size) {
    static uint8_t block[65536];
    PATHSTR path;
    uint32_t crc = (uint32_t)crc32(0, NULL, 0);
    FILE *f;
    xfer_file(xfer.host, "", path);
    T_NOT_NULL(f = fopen(path, "wb"));
    for (uint32_t at = 0, n; f && at < size; at += n) {
        n = MIN((uint32_t)sizeof(block), size - at);
        FOR_LOOP(i, n) block[i] = (uint8_t)(((at + i) * 2654435761u) >> 24);
        T_EQ(fwrite(block, 1, n, f), n);
        crc = (uint32_t)crc32(crc, block, n);
    }
    if (f) fclose(f);
    return crc;
}

/* A host lobby on XFER_MAP with the joiner connected through the real connect path over a LAN (NA_IP) or an
 * Internet game (NA_EOS, two Product User IDs); the hook is in place and each machine has an empty Maps/Download.
 * Returns the client_t the host keeps for the joiner. */
static client_t *xfer_begin(netadrtype_t transport) {
    lobbySlot_t slot = { .visible = true, .handicap = 100, .client = MAX_CLIENTS, .type = LOBBY_SLOT_HUMAN, .race = kPlayerRaceHuman };
    static mapInfo_t info;
    static char const connect[] = "\xff\xff\xff\xff" "connect " BZ_XSTR(BZ_PROTOCOL_VERSION);
    uint8_t buf[sizeof(connect)];
    sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf), .cursize = sizeof(connect) - 1 };
    client_t *joiner = NULL;

    memset(&xfer, 0, sizeof(xfer));
    snprintf(xfer.host, sizeof(xfer.host), "%s", Test_TempPath("mapxfer-host"));
    snprintf(xfer.joiner, sizeof(xfer.joiner), "%s", Test_TempPath("mapxfer-joiner"));
    FOR_LOOP(i, 2) {
        char dir[MAX_PATHLEN + 16];
        cstring_t const machine = i ? xfer.joiner : xfer.host;
        mkdir(machine, 0755);
        snprintf(dir, sizeof(dir), "%s/Maps", machine), mkdir(dir, 0755);
        snprintf(dir, sizeof(dir), "%s/Maps/Download", machine), mkdir(dir, 0755);
    }
    xfer.host_adr = (netadr_t){ .type = NA_IP, .ip = { 192, 168, 1, 10 }, .port = htons(6112) };
    xfer.joiner_adr = (netadr_t){ .type = NA_IP, .ip = { 192, 168, 1, 11 }, .port = htons(6113) };
    if (transport == NA_EOS) {
        T_ASSERT(NET_StringToAdr("eos:0002aaaaaaaaaaaaaaaaaaaaaaaaaaaa", 0, &xfer.host_adr));
        T_ASSERT(NET_StringToAdr("eos:0002bbbbbbbbbbbbbbbbbbbbbbbbbbbb", 0, &xfer.joiner_adr));
    }
    NET_Shutdown();
    T_ASSERT(use_free_game_port());
    reset_server_state(4);
    memset(&info, 0, sizeof(info));
    test_mapinfo = &info;
    SV_StartLobby(XFER_MAP);
    SV_LobbySetConfig(2, 2, "Test");
    SV_LobbySetSlot(0, &slot);
    slot.type = LOBBY_SLOT_OPEN, slot.map_player = 1, slot.race = kPlayerRaceOrc;
    SV_LobbySetSlot(1, &slot);
    NET_SetPacketHook(xfer_hook);
    memcpy(buf, connect, sizeof(connect));
    SV_ConnectionlessPacket(&xfer.joiner_adr, &msg);
    FOR_LOOP(i, svs.num_clients)
        if (svs.clients[i].state >= cs_connected &&
            NET_CompareAdr(&svs.clients[i].netchan.remote_address, &xfer.joiner_adr))
            joiner = &svs.clients[i];
    CL_MapTransferReset();
    cls.state = ca_connected;
    cls.netchan.remote_address = xfer.host_adr;
    SZ_Init(&cls.netchan.message, cls.netchan.message_buf, MAX_MSGLEN);
    return joiner;
}

static void xfer_end(void) {
    PATHSTR path;
    test_client_stubs_set_fs_root(xfer.joiner);
    CL_MapTransferReset();
    SV_MapTransferReset(); /* as SV_Shutdown does: the next test's host map has the same path and other bytes */
    NET_SetPacketHook(NULL);
    test_client_stubs_set_fs_root(NULL);
    test_client_stubs_clear_cvars();
    xfer_file(xfer.host, "", path), remove(path);
    xfer_file(xfer.joiner, "", path), remove(path);
    xfer_file(xfer.joiner, ".part", path), remove(path);
    cls.state = ca_disconnected;
    NET_Shutdown();
}

/* A joiner without the lobby map gets one larger than 128 MiB from the host: every byte in order, renamed into place,
 * and the host accepts its copy. Both sides used to refuse anything over 128 MiB ("SV_MapTransfer: cannot serve",
 * "the host cannot send"), which stopped a LAN game on a 177 MB map. */
TEST(server_net, lan_map_transfer_sends_a_map_larger_than_128_mib) {
    client_t *joiner = xfer_begin(NA_IP);
    PATHSTR part;
    fsStream_t got;
    uint32_t crc, got_crc = 0;

    T_NOT_NULL(joiner);
    if (!joiner) {
        xfer_end();
        return;
    }
    crc = xfer_write_map(XFER_BIG_MAP);
    test_client_stubs_set_fs_root(xfer.joiner);
    CL_MapTransferLobby(XFER_MAP);
    xfer_pump();
    /* every burst answered one request and nothing came twice: the connect reply, the pieces and the requests */
    T_EQ(xfer.delivered, 1 + (XFER_BIG_MAP + BZ_MAPXFER_CHUNK - 1) / BZ_MAPXFER_CHUNK +
                         (XFER_BIG_MAP + XFER_BURST - 1) / XFER_BURST);
    test_client_stubs_set_fs_root(xfer.joiner);
    T_ASSERT(FS_OpenStream(XFER_MAP, &got));
    T_EQ(got.size, XFER_BIG_MAP);
    T_ASSERT(FS_CrcStream(&got, &got_crc));
    T_EQ(got_crc, crc);
    FS_CloseStream(&got);
    xfer_file(xfer.joiner, ".part", part);
    T_ASSERT(access(part, F_OK) != 0);
    /* the joiner's progress and "mapready" go through the host's real command path, which takes this copy */
    test_client_stubs_set_fs_root(xfer.host);
    sizeBuf_t *sent = Netchan_Reliable(&cls.netchan); /* resent until the host has it (#2997) */
    sent->readcount = 0;
    SV_ParseClientMessage(sent, joiner);
    T_STREQ(joiner->map_ready_path, XFER_MAP);
    T_EQ(joiner->map_percent, 100);
    xfer_end();
}

/* A size no map has (past BZ_MAPXFER_MAX_SIZE) is garbage: the joiner stops before it writes a byte, and a piece
 * after that is not taken either. */
TEST(server_net, lan_map_transfer_refuses_a_size_no_map_has) {
    client_t *joiner = xfer_begin(NA_IP);
    uint8_t packet[XFER_DATAGRAM] = { 0xff, 0xff, 0xff, 0xff };
    uint8_t *in = packet + 4 + BZ_MAPXFER_TAG_SIZE;
    sizeBuf_t msg = { .data = packet, .maxsize = sizeof(packet), .cursize = 4 + BZ_MAPXFER_HEADER + 16 };
    PATHSTR part;

    T_NOT_NULL(joiner);
    test_client_stubs_set_fs_root(xfer.joiner);
    CL_MapTransferLobby(XFER_MAP);
    T_EQ(xfer.count, 2u); /* the connect reply and the joiner's first "getmap" */
    memcpy(packet + 4, BZ_MAPXFER_TAG, BZ_MAPXFER_TAG_SIZE);
    FOR_LOOP(i, 4) in[i] = (uint8_t)((BZ_MAPXFER_MAX_SIZE + 1u) >> (8 * i)); /* size; CRC and offset stay 0 */
    in[12] = 16;                                                              /* length */
    T_ASSERT(CL_MapTransferPacket(&xfer.host_adr, &msg));
    xfer_file(xfer.joiner, ".part", part);
    T_ASSERT(access(part, F_OK) != 0);
    in[3] = 0, in[2] = 0, in[1] = 0, in[0] = 64; /* a plausible 64-byte map now: no transfer is running to take it */
    T_ASSERT(CL_MapTransferPacket(&xfer.host_adr, &msg));
    T_ASSERT(access(part, F_OK) != 0);
    T_EQ(cls.netchan.message.cursize, 0u); /* no "mapready" for a map that never came */
    xfer_end();
}

/* An Internet guest without the lobby map gets it from the host over EOS P2P, as a LAN joiner does: the same
 * "getmap" and "mapdata" datagrams, each through online_packet.c's fragments, every byte in order, and the host takes
 * the copy. Each piece is cut to fit one 1170-byte P2P packet whole; LAN's 1200-byte pieces took two each. */
TEST(server_net, eos_map_transfer_sends_the_map_one_p2p_packet_per_piece) {
    client_t *joiner = xfer_begin(NA_EOS);
    uint32_t const size = (1u << 20) + 7;
    fsStream_t got;
    uint32_t crc, got_crc = 0;

    T_NOT_NULL(joiner);
    if (!joiner) {
        xfer_end();
        return;
    }
    crc = xfer_write_map(size);
    test_client_stubs_set_fs_root(xfer.host);
    T_ASSERT(!SV_LobbyMapsReady()); /* the host's Start waits for the Internet guest too */
    test_client_stubs_set_fs_root(xfer.joiner);
    CL_MapTransferLobby(XFER_MAP);
    xfer_pump();
    T_EQ(xfer.packets, xfer.delivered); /* no datagram needed a second P2P packet */
    T_EQ(xfer.delivered, 1 + (size + BZ_MAPXFER_CHUNK_EOS - 1) / BZ_MAPXFER_CHUNK_EOS +
                         (size + BZ_MAPXFER_WINDOW_EOS - 1) / BZ_MAPXFER_WINDOW_EOS);
    test_client_stubs_set_fs_root(xfer.joiner);
    T_ASSERT(FS_OpenStream(XFER_MAP, &got));
    T_EQ(got.size, size);
    T_ASSERT(FS_CrcStream(&got, &got_crc));
    T_EQ(got_crc, crc);
    FS_CloseStream(&got);
    test_client_stubs_set_fs_root(xfer.host);
    cls.netchan.message.readcount = 0;
    SV_ParseClientMessage(&cls.netchan.message, joiner);
    T_STREQ(joiner->map_ready_path, XFER_MAP);
    T_ASSERT(SV_LobbyMapsReady());
    /* A guest whose session restarted confirms the map it now has again: news to the lobby only when the first
     * confirmation was lost with the old session. */
    FOR_LOOP(heard, 2) {
        if (!heard) joiner->map_ready_path[0] = '\0';
        test_client_stubs_set_fs_root(xfer.joiner);
        SZ_Clear(&cls.netchan.message);
        CL_MapTransferSession();
        CL_MapTransferLobby(XFER_MAP);
        test_client_stubs_set_fs_root(xfer.host);
        cls.netchan.message.readcount = 0;
        xfer.other = 0;
        SV_ParseClientMessage(&cls.netchan.message, joiner);
        T_STREQ(joiner->map_ready_path, XFER_MAP);
        T_EQ(xfer.other > 0, !heard);
    }
    xfer_end();
}

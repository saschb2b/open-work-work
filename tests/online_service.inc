/* The EOS adapter's offline tests (test-eos-service), included by common/online_eos.c under BZ_TESTS: they
 * reach its file-static state, so they cannot live in a test file of their own. */
#include <SDL2/SDL.h>
#include "shared/test.h"
#include "server/server.h"
static bool online_test_sdk;
static void Online_TestSDKShutdown(void) {
    if (online_test_sdk && !online.initialized) EOS_Shutdown();
}
static bool Online_TestSDK(void) {
    if (online.initialized || online_test_sdk) return true;
    EOS_InitializeOptions init = { .ApiVersion = EOS_INITIALIZE_API_LATEST,
        .ProductName = "Open Work Work Tests", .ProductVersion = "1" };
    EOS_EResult result = EOS_Initialize(&init);
    T_EQ(result, EOS_Success);
    if (result != EOS_Success) return false;
    /* The native SDK owns one lifetime per process, shared by offline tests. */
    online_test_sdk = true; atexit(Online_TestSDKShutdown);
    return true;
}
TEST(online_service, lost_guest_releases_server_slot_without_dropping_host) {
    void *saved = malloc(sizeof(online));
    client_t *clients = malloc(2 * sizeof(*clients));
    T_NOT_NULL(saved); T_NOT_NULL(clients);
    if (!saved || !clients) { free(saved); free(clients); return; }
    if (!Online_TestSDK()) { free(saved); free(clients); return; }
    memcpy(saved, &online, sizeof(online)); memset(&online, 0, sizeof(online));
    memcpy(clients, svs.clients, 2 * sizeof(*clients));
    lobbyState_t lobby = svs.lobby;
    uint32_t count = svs.num_clients, realtime = svs.realtime;
    serverState_t state = sv.state;
    sv.state = ss_dead; svs.num_clients = 2; svs.realtime = 100;
    memset(svs.clients, 0, 2 * sizeof(*clients)); memset(&svs.lobby, 0, sizeof(svs.lobby));
    svs.lobby.active = true; svs.lobby.slot_count = 2;
    svs.lobby.slots[1] = (lobbySlot_t){ .visible = true, .occupied = true, .client = 1, .type = LOBBY_SLOT_HUMAN };
    svs.clients[0].state = svs.clients[1].state = cs_connected;
    svs.clients[0].netchan.remote_address.type = NA_LOOPBACK;
    svs.clients[1].netchan.remote_address.type = NA_EOS;
    strlcpy(svs.clients[1].netchan.remote_address.peer, "0123456789abcdef0123456789abcde2", sizeof(svs.clients[1].netchan.remote_address.peer));
    SZ_Init(&svs.clients[1].netchan.message, svs.clients[1].netchan.message_buf, MAX_MSGLEN);
    online.user = EOS_ProductUserId_FromString("0123456789abcdef0123456789abcde1");
    online.hosting = true; online.num_peers = 1;
    online.peers[0].user = EOS_ProductUserId_FromString(svs.clients[1].netchan.remote_address.peer);
    strlcpy(online.lobby, "test-room", sizeof(online.lobby)); strlcpy(online.socket.SocketName, "OpenWorkWork", sizeof(online.socket.SocketName));
    /* A member waiting for its first connection is not a lost connection. */
    T_ASSERT(!Online_ConnectionLost(NS_SERVER, &svs.clients[1].netchan.remote_address));
    SV_ReapZombieClients(); T_EQ(svs.clients[1].state, cs_connected);
    EOS_P2P_OnRemoteConnectionClosedInfo closed = { .LocalUserId = online.user,
        .RemoteUserId = online.peers[0].user, .SocketId = &online.socket, .Reason = EOS_CCR_ConnectionClosed };
    Online_ConnectionClosed(&closed);
    T_ASSERT(Online_ConnectionLost(NS_SERVER, &svs.clients[1].netchan.remote_address));
    SV_ReapZombieClients();
    T_EQ(svs.clients[0].state, cs_connected); T_EQ(svs.clients[1].state, cs_zombie);
    T_ASSERT(!svs.lobby.slots[1].occupied); T_EQ(svs.lobby.slots[1].type, LOBBY_SLOT_OPEN);
    svs.realtime += BZ_CLIENT_ZOMBIE_MSEC;
    SV_ReapZombieClients(); T_EQ(svs.clients[1].state, cs_free); T_EQ(svs.num_clients, 1);
    svs.num_clients = 2; svs.clients[1].state = cs_connected;
    T_ASSERT(SV_LobbyAssignClient(1, false)); T_ASSERT(svs.lobby.slots[1].occupied);
    memcpy(&online, saved, sizeof(online)); free(saved);
    memcpy(svs.clients, clients, 2 * sizeof(*clients)); free(clients);
    svs.lobby = lobby; svs.num_clients = count; svs.realtime = realtime; sv.state = state;
}
TEST(online_service, lost_host_connection_clears_guest_room_and_partial_packets) {
    void *saved = malloc(sizeof(online));
    T_NOT_NULL(saved); if (!saved) return;
    memcpy(saved, &online, sizeof(online)); memset(&online, 0, sizeof(online));
    /* Opaque identities are compared only; this callback test needs no SDK login. */
    EOS_ProductUserId local = (EOS_ProductUserId)(uintptr_t)1;
    EOS_ProductUserId owner = (EOS_ProductUserId)(uintptr_t)2;
    EOS_ProductUserId other = (EOS_ProductUserId)(uintptr_t)3;
    EOS_P2P_SocketId socket = { .ApiVersion = EOS_P2P_SOCKETID_API_LATEST };
    snprintf(socket.SocketName, sizeof(socket.SocketName), "OpenWorkWork");
    online.socket = socket; online.user = local; online.owner = owner;
    online.enabled = online.ready = online.connecting = true;
    snprintf(online.lobby, sizeof(online.lobby), "test-room");
    online.peers[0].user = owner; online.num_peers = 1;
    online.peers[0].assembly[NS_CLIENT].data = malloc(32);
    T_NOT_NULL(online.peers[0].assembly[NS_CLIENT].data);
    EOS_P2P_OnRemoteConnectionClosedInfo closed = { .LocalUserId = local,
        .RemoteUserId = other, .SocketId = &socket, .Reason = EOS_CCR_ConnectionClosed };
    Online_ConnectionClosed(&closed); T_ASSERT(Online_InLobby());
    closed.RemoteUserId = owner; closed.LocalUserId = other;
    Online_ConnectionClosed(&closed); T_ASSERT(Online_InLobby());
    closed.LocalUserId = local; snprintf(socket.SocketName, sizeof(socket.SocketName), "Foreign");
    Online_ConnectionClosed(&closed); T_ASSERT(Online_InLobby());
    socket = online.socket; closed.Reason = EOS_CCR_ClosedByLocalUser;
    Online_ConnectionClosed(&closed); T_ASSERT(Online_InLobby());
    closed.Reason = EOS_CCR_ConnectionClosed;
    Online_ConnectionClosed(&closed);
    T_ASSERT(!Online_InLobby()); T_ASSERT(!Online_Ready());
    T_ASSERT(!online.connecting); T_NULL(online.owner); T_EQ(online.num_peers, 0);
    T_NULL(online.peers[0].assembly[NS_CLIENT].data);
    T_STREQ(Online_Status(), "Connection to the Internet host has closed.");
    Online_ClearPeers();
    memcpy(&online, saved, sizeof(online)); free(saved);
}

TEST(online_service, departing_guest_does_not_close_host_or_other_peer_assembly) {
    void *saved = malloc(sizeof(online));
    T_NOT_NULL(saved); if (!saved) return;
    memcpy(saved, &online, sizeof(online)); memset(&online, 0, sizeof(online));
    online.user = online.owner = (EOS_ProductUserId)(uintptr_t)1;
    online.hosting = online.enabled = online.ready = online.published = true;
    snprintf(online.lobby, sizeof(online.lobby), "test-room");
    snprintf(online.socket.SocketName, sizeof(online.socket.SocketName), "OpenWorkWork");
    online.peers[0].user = (EOS_ProductUserId)(uintptr_t)2;
    online.peers[1].user = (EOS_ProductUserId)(uintptr_t)3;
    online.num_peers = 2;
    for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) {
        online.peers[i].assembly[j].data = malloc(32);
        T_NOT_NULL(online.peers[i].assembly[j].data);
    }
    EOS_P2P_OnPeerConnectionEstablishedInfo established = { .LocalUserId = online.user,
        .RemoteUserId = online.peers[0].user, .SocketId = &online.socket,
        .NetworkType = EOS_NCT_RelayedConnection };
    Online_ConnectionEstablished(&established);
    T_EQ(online.peers[0].network_type, EOS_NCT_RelayedConnection);
    EOS_P2P_OnRemoteConnectionClosedInfo closed = { .LocalUserId = online.user,
        .RemoteUserId = online.peers[0].user, .SocketId = &online.socket, .Reason = EOS_CCR_ConnectionClosed };
    Online_ConnectionClosed(&closed);
    T_ASSERT(Online_InLobby()); T_ASSERT(Online_HostReady());
    T_EQ(online.peers[0].network_type, EOS_NCT_NoConnection);
    T_ASSERT(online.peers[0].closed); T_ASSERT(!online.peers[1].closed);
    for (int i = 0; i < 2; i++) {
        T_NULL(online.peers[0].assembly[i].data);
        T_NOT_NULL(online.peers[1].assembly[i].data);
    }
    established.ConnectionType = EOS_CET_Reconnection;
    established.NetworkType = EOS_NCT_DirectConnection;
    Online_ConnectionEstablished(&established);
    T_EQ(online.peers[0].network_type, EOS_NCT_DirectConnection);
    T_ASSERT(!online.peers[0].closed);
    Online_ClearPeers();
    memcpy(&online, saved, sizeof(online)); free(saved);
}

TEST(online_service, departure_failures_remain_visible_until_the_batch_finishes) {
    void *saved = malloc(sizeof(online));
    T_NOT_NULL(saved); if (!saved) return;
    memcpy(saved, &online, sizeof(online)); memset(&online, 0, sizeof(online));
    online.leave_pending = 2;
    EOS_Lobby_DestroyLobbyCallbackInfo destroyed = { .ResultCode = EOS_UnexpectedError };
    Online_Destroyed(&destroyed);
    T_EQ(online.leave_pending, 1); T_ASSERT(online.departure_failed);
    EOS_Lobby_LeaveLobbyCallbackInfo left = { .ResultCode = EOS_Success };
    Online_Left(&left);
    T_EQ(online.leave_pending, 0); T_ASSERT(online.departure_failed);
    T_STREQ(Online_Status(), "destroy lobby: EOS_UnexpectedError");
    online.departure_failed = false; online.leave_pending = 1;
    left.ResultCode = EOS_NotFound;
    Online_Left(&left);
    T_EQ(online.leave_pending, 0); T_ASSERT(!online.departure_failed);
    memcpy(&online, saved, sizeof(online)); free(saved);
}

TEST(online_service, cancel_waits_for_late_create_and_update_callbacks) {
    void *saved = malloc(sizeof(online));
    T_NOT_NULL(saved); if (!saved) return;
    memcpy(saved, &online, sizeof(online)); memset(&online, 0, sizeof(online));
    online.epoch = 40; online.enabled = online.hosting = online.ready = online.published = true;
    T_ASSERT(Online_HostReady());
    online.host_dirty = true; T_ASSERT(!Online_HostReady()); online.host_dirty = false;
    online.operation_pending = online.updating = true;
    T_ASSERT(!Online_HostReady());
    void *old_context = Online_Context();
    Online_Leave();
    T_ASSERT(!online.enabled && !online.hosting && !online.connecting);
    T_ASSERT(online.operation_pending && online.updating); T_ASSERT(!Online_HostReady());
    /* Another cancellation must not permit a new operation while the old one is live. */
    Online_Leave(); T_ASSERT(online.operation_pending && online.updating);
    EOS_Lobby_CreateLobbyCallbackInfo created = { .ClientData = old_context, .ResultCode = EOS_UnexpectedError };
    Online_Created(&created);
    T_ASSERT(!online.operation_pending); T_ASSERT(!online.lobby[0]);
    EOS_Lobby_UpdateLobbyCallbackInfo updated = { .ClientData = old_context, .ResultCode = EOS_Success };
    Online_HostUpdated(&updated);
    T_ASSERT(!online.updating && !online.published);
    memcpy(&online, saved, sizeof(online)); free(saved);
}

TEST(online_service, canceled_search_cannot_replace_results_or_status) {
    void *saved = malloc(sizeof(online));
    T_NOT_NULL(saved); if (!saved) return;
    memcpy(saved, &online, sizeof(online)); memset(&online, 0, sizeof(online));
    online.epoch = 11; online.operation_pending = true;
    void *old_context = Online_Context();
    Online_Leave();
    char status[sizeof(online.status)]; snprintf(status, sizeof(status), "%s", online.status);
    EOS_LobbySearch_FindCallbackInfo found = { .ClientData = old_context, .ResultCode = EOS_Success };
    Online_Found(&found);
    T_ASSERT(!online.operation_pending); T_EQ(online.num_games, 0); T_STREQ(online.status, status);
    memcpy(&online, saved, sizeof(online)); free(saved);
}

TEST(online_service, server_and_client_admit_only_their_lobby_peers) {
    void *saved = malloc(sizeof(online));
    T_NOT_NULL(saved); if (!saved) return;
    if (!Online_TestSDK()) { free(saved); return; }
    memcpy(saved, &online, sizeof(online)); memset(&online, 0, sizeof(online));
    EOS_ProductUserId local = EOS_ProductUserId_FromString("0123456789abcdef0123456789abcde1");
    EOS_ProductUserId owner = EOS_ProductUserId_FromString("0123456789abcdef0123456789abcde2");
    EOS_ProductUserId other = EOS_ProductUserId_FromString("0123456789abcdef0123456789abcde3");
    T_NOT_NULL(local); T_NOT_NULL(owner); T_NOT_NULL(other);
    online.user = local; online.owner = owner; snprintf(online.lobby, sizeof(online.lobby), "test-room");
    online.peers[0].user = owner; online.peers[1].user = other; online.num_peers = 2;
    T_NOT_NULL(Online_Peer(owner, NS_CLIENT));
    T_NULL(Online_Peer(other, NS_CLIENT)); T_NULL(Online_Peer(local, NS_CLIENT));
    T_NULL(Online_Peer(owner, NS_SERVER));
    online.hosting = true; online.owner = local;
    T_NOT_NULL(Online_Peer(owner, NS_SERVER)); T_NOT_NULL(Online_Peer(other, NS_SERVER));
    T_NULL(Online_Peer(local, NS_SERVER)); T_NULL(Online_Peer(owner, NS_CLIENT));
    online.num_peers = 1;
    T_NULL(Online_Peer(other, NS_SERVER)); /* departed member */
    online.lobby[0] = 0; T_NULL(Online_Peer(owner, NS_SERVER));
    memcpy(&online, saved, sizeof(online)); free(saved);
}

/* The live rejoin check kills a guest and starts it again. Both processes need one home, the SDK's Device ID in it
 * included, or the second signs in as a stranger the host never admits; and a stranger is named at sign-in. */
static bool Online_LiveHome(void);
static bool Online_LiveSameGuest(bool returning);
TEST(online_service, restarted_live_guest_keeps_its_home_and_identity) {
    PATHSTR old_home, home, old_data;
    cstring_t const data = SDL_getenv("XDG_DATA_HOME");
    EOS_ProductUserId const user = online.user;
    if (!Online_TestSDK()) return;
    strlcpy(old_home, FS_HomePath(), sizeof(old_home));
    strlcpy(old_data, data ? data : "", sizeof(old_data));
    strlcpy(home, Test_TempPath("eos-guest"), sizeof(home));
    T_EQ(Test_FreshDir(home), 0);
    SDL_setenv("OWW_EOS_TEST_HOME", "", 1);
    T_ASSERT(!Online_LiveHome()); /* no worker, no shared home */
    SDL_setenv("OWW_EOS_TEST_HOME", home, 1);
    T_ASSERT(Online_LiveHome());
    T_STREQ(FS_HomePath(), home); T_STREQ(SDL_getenv("XDG_DATA_HOME"), home);
    online.user = EOS_ProductUserId_FromString("0123456789abcdef0123456789abcde1");
    T_ASSERT(!Online_LiveSameGuest(true)); /* nothing kept yet */
    T_ASSERT(Online_LiveSameGuest(false)); T_ASSERT(Online_LiveSameGuest(true));
    online.user = EOS_ProductUserId_FromString("0123456789abcdef0123456789abcde2");
    T_ASSERT(!Online_LiveSameGuest(true));
    online.user = user;
    SDL_setenv("OWW_EOS_TEST_HOME", "", 1); SDL_setenv("XDG_DATA_HOME", old_data, 1);
    FS_SetHomeDirectory(old_home);
}

/* Online_Join refuses a guest whose installed copy of the lobby map differs from the host's, and a map path the
 * download would not store, before it asks EOS for anything (docs/architecture/epic-online-services.md, "Maps"). */
TEST(online_service, join_refuses_a_different_installed_map_and_an_unsafe_path) {
    void *saved = malloc(sizeof(online));
    uint32_t crc = 0;
    T_NOT_NULL(saved); if (!saved) return;
    memcpy(saved, &online, sizeof(online)); memset(&online, 0, sizeof(online));
    T_ASSERT(Online_MapCrc("Maps/Transport.w3m", &crc));
    online.enabled = online.ready = true; online.num_games = 1;
    snprintf(online.games[0].game.mapname, sizeof(online.games[0].game.mapname), "Maps/Transport.w3m");
    online.games[0].game.crc = crc ^ 1;
    Online_Join(0);
    T_ASSERT(!online.operation_pending); T_STREQ(online.status, "The installed map differs from the host's map.");
    snprintf(online.games[0].game.mapname, sizeof(online.games[0].game.mapname), "Scripts\\Absent.w3x");
    Online_Join(0);
    T_ASSERT(!online.operation_pending); T_STREQ(online.status, "The host's map cannot be downloaded.");
    memcpy(&online, saved, sizeof(online)); free(saved);
}

/* test_server_lan_session.c — LAN server session IDs, socket teardown and post-start admission (issue #2780).
 * A LAN lobby publishes a unique 64-bit \session\<hex> key so multi-homed hosts deduplicate in the browser, keeps it
 * across lobby-to-game start so a running-game reply from any interface evicts the lobby row, closes the server UDP
 * socket on SV_Shutdown and online_mode, drops previous lobby guests on map change, and refuses plain remote connects
 * once a lobby has started. */
#include <ctype.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#include "test.h"
#include "common/shared.h"
#include "../../../common/net.h"
#include "server/server.h"

void test_client_stubs_clear_cvars(void);
void test_client_stubs_set_cvar(cstring_t name, cstring_t value);

#define SLS_MAP "Maps\\Melee\\Test.w3m"

static edict_t sls_edicts[4];
static struct game_export sls_ge;

static cstring_t sls_theme(cstring_t s) { return s; }
static bool sls_prepare_map(cstring_t path) {
    (void)path;
    SZ_Clear(&sv.multicast);
    MSG_WriteByte(&sv.multicast, svc_layout);
    MSG_WriteByte(&sv.multicast, LAYER_LOADING);
    MSG_WriteLong(&sv.multicast, 1);
    MSG_WriteLong(&sv.multicast, 0);
    return true;
}
static bool sls_load_map(cstring_t path, void (*yield)(void)) { (void)path; (void)yield; return true; }
static edict_t *sls_client_entity(uint32_t player) { return &sls_edicts[player < 4 ? player : 0]; }
static void sls_run_frame(void) {}
static void sls_paused_frame(uint32_t msec) { (void)msec; }
static bool sls_observer_seat(uint32_t player, cstring_t name, uint32_t *delay) {
    (void)player; (void)name; (void)delay;
    return false;
}

static unsigned short sls_free_port(void) {
    struct sockaddr_in addr = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_ANY) };
    socklen_t len = sizeof(addr);
    char text[16];
    int const probe = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (probe < 0) return 0;
    if (bind(probe, (struct sockaddr *)&addr, sizeof(addr)) < 0 || getsockname(probe, (struct sockaddr *)&addr, &len) < 0)
        addr.sin_port = 0;
    close(probe);
    if (!addr.sin_port) return 0;
    snprintf(text, sizeof(text), "%u", (unsigned)ntohs(addr.sin_port));
    test_client_stubs_set_cvar("game_port", text);
    return ntohs(addr.sin_port);
}

static bool sls_key(cstring_t info, cstring_t key, char *out, size_t out_size) {
    char needle[32];
    cstring_t at, val, end;
    size_t len;
    out[0] = '\0';
    snprintf(needle, sizeof(needle), "\\%s\\", key);
    if (!(at = strstr(info, needle))) return false;
    val = at + strlen(needle);
    end = strchr(val, '\\');
    len = end ? (size_t)(end - val) : strlen(val);
    if (len >= out_size) len = out_size - 1;
    memcpy(out, val, len);
    out[len] = '\0';
    return true;
}

static bool sls_is_hex16(cstring_t s) {
    bool nonzero = false;
    if (!s || strlen(s) != 16) return false;
    FOR_LOOP(i, 16) {
        if (!isxdigit((unsigned char)s[i])) return false;
        if (s[i] != '0') nonzero = true;
    }
    return nonzero;
}

static void sls_setup(void) {
    NET_Shutdown();
    test_client_stubs_clear_cvars();
    memset(&sv, 0, sizeof(sv));
    memset(&svs, 0, sizeof(svs));
    memset(&sls_ge, 0, sizeof(sls_ge));
    memset(sls_edicts, 0, sizeof(sls_edicts));
    NET_ClearLoopPackets(NS_CLIENT);
    NET_ClearLoopPackets(NS_SERVER);
    sls_ge = (struct game_export){
        .max_clients = 4, .max_edicts = 4, .edict_size = sizeof(edict_t), .edicts = sls_edicts, .num_edicts = 4,
        .GetThemeValue = sls_theme, .PrepareMap = sls_prepare_map, .LoadMap = sls_load_map,
        .ClientEntity = sls_client_entity, .RunFrame = sls_run_frame, .PausedFrame = sls_paused_frame,
        .ObserverSeat = sls_observer_seat,
    };
    ge = &sls_ge;
}

static void sls_configure_two_slots(void) {
    lobbySlot_t slot = { .visible = true, .handicap = 100, .client = MAX_CLIENTS, .type = LOBBY_SLOT_HUMAN, .name = "Host" };
    SV_LobbySetConfig(2, 2, "Test");
    SV_LobbySetSlot(0, &slot);
    slot.map_player = 1, slot.type = LOBBY_SLOT_OPEN;
    snprintf(slot.name, sizeof(slot.name), "Open");
    SV_LobbySetSlot(1, &slot);
}

static int sls_guest_socket(netadr_t *adr) {
    struct sockaddr_in addr = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
    socklen_t len = sizeof(addr);
    int const sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock < 0) return -1;
    if (bind(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0 || getsockname(sock, (struct sockaddr *)&addr, &len) < 0)
        return close(sock), -1;
    fcntl(sock, F_SETFL, fcntl(sock, F_GETFL, 0) | O_NONBLOCK);
    *adr = (netadr_t){ .type = NA_IP, .ip = { 127, 0, 0, 1 }, .port = addr.sin_port };
    return sock;
}

static bool sls_recv_oob(int sock, char *out, size_t size) {
    uint8_t buf[512];
    FOR_LOOP(i, 40) {
        int const n = (int)recv(sock, buf, sizeof(buf) - 1, 0);
        if (n > 4 && *(int32_t *)buf == -1) {
            size_t const len = MIN((size_t)(n - 4), size - 1);
            memcpy(out, buf + 4, len);
            out[len] = '\0';
            return true;
        }
        usleep(5000);
    }
    return false;
}

TEST(server_lan_session, lobby_info_carries_unique_session_id_and_shutdown_closes_server_port) {
    char info[512], first[24], second[24];

    sls_setup();
    T_ASSERT(sls_free_port() != 0);
    SV_StartLobby(SLS_MAP);
    T_ASSERT(NET_IsConfigured(NS_SERVER));
    SV_LanInfoText(info, sizeof(info));
    T_ASSERT(sls_key(info, "session", first, sizeof(first)));
    T_ASSERT(sls_is_hex16(first));

    SV_Shutdown();
    T_ASSERT(!NET_IsConfigured(NS_SERVER));

    SV_StartLobby(SLS_MAP);
    T_ASSERT(NET_IsConfigured(NS_SERVER));
    SV_LanInfoText(info, sizeof(info));
    T_ASSERT(sls_key(info, "session", second, sizeof(second)));
    T_ASSERT(sls_is_hex16(second));
    T_ASSERT(strcmp(first, second) != 0);

    SV_Shutdown();
    NET_Shutdown();
}

TEST(server_lan_session, online_mode_closes_udp_port_and_ignores_lan_info) {
    netadr_t guest;
    char reply[512];
    uint8_t query[32];
    sizeBuf_t msg = { .data = query, .maxsize = sizeof(query) };

    sls_setup();
    T_ASSERT(sls_free_port() != 0);
    SV_StartLobby(SLS_MAP);
    T_ASSERT(NET_IsConfigured(NS_SERVER));

    /* Switching to an Internet lobby closes any leftover LAN server socket. */
    test_client_stubs_set_cvar("online_mode", "1");
    SV_StartLobby("Maps\\Melee\\Other.w3m");
    T_ASSERT(!NET_IsConfigured(NS_SERVER));

    /* Even if a socket is opened externally, online_mode must not answer LAN UDP info queries. */
    NET_ConfigSource(NS_SERVER, true);
    int const sock = sls_guest_socket(&guest);
    T_ASSERT(sock >= 0);
    MSG_WriteLong(&msg, -1);
    MSG_WriteString(&msg, "info");
    SV_ConnectionlessPacket(&guest, &msg);
    T_ASSERT(!sls_recv_oob(sock, reply, sizeof(reply)));

    close(sock);
    SV_Shutdown();
    NET_Shutdown();
    test_client_stubs_clear_cvars(); /* online_mode left on had a later test's server refuse its UDP guests */
}

TEST(server_lan_session, started_lobby_refuses_ordinary_remote_connect_and_keeps_session_id) {
    netadr_t late;
    char info[512], lobby_id[24], game_id[24], reply[256];

    sls_setup();
    T_ASSERT(sls_free_port() != 0);
    SV_StartLobby(SLS_MAP);
    sls_configure_two_slots();
    SV_LanInfoText(info, sizeof(info));
    T_ASSERT(sls_key(info, "session", lobby_id, sizeof(lobby_id)));
    T_ASSERT(sls_is_hex16(lobby_id));

    SV_Map(SLS_MAP);
    T_EQ(sv.state, ss_game);
    SV_LanInfoText(info, sizeof(info));
    T_ASSERT(sls_key(info, "session", game_id, sizeof(game_id)));
    T_STREQ(game_id, lobby_id);

    int const sock = sls_guest_socket(&late);
    T_ASSERT(sock >= 0);
    SV_DirectConnect(&late, "\\name\\LateGuest", 9);
    T_EQ(svs.num_clients, 1u);
    T_ASSERT(sls_recv_oob(sock, reply, sizeof(reply)));
    T_NOT_NULL(strstr(reply, "client_reject"));

    close(sock);
    SV_Shutdown();
    NET_Shutdown();
}

TEST(server_lan_session, rehosting_different_map_disconnects_previous_lobby_guests) {
    netadr_t guest;
    struct netchan chan = { 0 };
    uint8_t buf[MAX_MSGLEN];
    bool got_disconnect = false;

    sls_setup();
    T_ASSERT(sls_free_port() != 0);
    SV_StartLobby(SLS_MAP);
    sls_configure_two_slots();
    int const sock = sls_guest_socket(&guest);
    T_ASSERT(sock >= 0);
    chan.remote_address = guest;
    SV_DirectConnect(&guest, "\\name\\Guest", 5);
    T_EQ(svs.num_clients, 2u);
    /* Drain initial client_connect and lobby setup packets. */
    usleep(20000);
    while (recv(sock, buf, sizeof(buf), 0) > 0) {}
    chan.incoming_sequence = 0;

    SV_StartLobby("Maps\\Melee\\Other.w3m");
    T_EQ(svs.num_clients, 1u);
    FOR_LOOP(i, 40) {
        int const n = (int)recv(sock, buf, sizeof(buf), 0);
        if (n > NETCHAN_HEADER_SIZE && *(int32_t *)buf != -1) {
            sizeBuf_t pkt = { .data = buf, .maxsize = sizeof(buf), .cursize = (uint32_t)n };
            if (Netchan_Process(&chan, &pkt) && MSG_ReadByte(&pkt) == svc_disconnect) {
                got_disconnect = true;
                break;
            }
        }
        usleep(5000);
    }
    T_ASSERT(got_disconnect);

    close(sock);
    SV_Shutdown();
    NET_Shutdown();
}

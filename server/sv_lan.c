#include "server.h"

#include <stdlib.h>

static uint32_t SV_LanPlayerCount(void) {
    uint32_t count = 0;
    FOR_LOOP(i, svs.num_clients) {
        if (svs.clients[i].state == cs_connected || svs.clients[i].state == cs_spawned) {
            count++;
        }
    }
    return count;
}

static void SV_LanSanitizeValue(cstring_t in, string_t out, size_t out_size) {
    size_t write = 0;

    if (!out || out_size == 0) {
        return;
    }
    out[0] = '\0';
    if (!in) {
        return;
    }

    for (; *in && write + 1 < out_size; in++) {
        char c = *in;
        if (c == '\\') {
            c = '/';
        } else if (c == '\n' || c == '\r') {
            c = ' ';
        }
        out[write++] = c;
    }
    out[write] = '\0';
}

static void SV_LanInfo(netadr_t const *from) {
    char mapname[80];
    char hostname[80];
    char speed[16];
    char slots[16];

    if ((sv.state != ss_lobby && sv.state != ss_game) || !from) {
        if (from) {
            fprintf(stderr,
                    "SV_LanInfo: ignoring info query from %s while server state=%d\n",
                    NET_AdrToString(from),
                    sv.state);
        }
        return;
    }
    if (svs.lobby.active) {
        SV_LanSanitizeValue(svs.lobby.map_path, mapname, sizeof(mapname));
        SV_LanSanitizeValue(svs.lobby.map_name, hostname, sizeof(hostname));
        snprintf(speed, sizeof(speed), "%u", (unsigned)svs.lobby.game_speed);
        snprintf(slots, sizeof(slots), "%u", (unsigned)svs.lobby.slot_count);
    } else {
        SV_LanSanitizeValue(sv.configstrings[CS_WORLD], mapname, sizeof(mapname));
        SV_LanSanitizeValue(Cvar_String("sv_hostname", "OpenWarcraft3"), hostname, sizeof(hostname));
        SV_LanSanitizeValue(Cvar_String("sv_game_speed", "2"), speed, sizeof(speed));
        snprintf(slots, sizeof(slots), "%u", (unsigned)(ge ? ge->max_clients : MAX_CLIENTS));
    }
    Netchan_OutOfBandPrint(NS_SERVER,
                           *from,
                           "info\n\\hostname\\%s\\mapname\\%s\\players\\%u\\maxplayers\\%u\\speed\\%s\\slots\\%s",
                           hostname[0] ? hostname : "OpenWarcraft3",
                           mapname,
                           (unsigned)SV_LanPlayerCount(),
                           (unsigned)(ge ? ge->max_clients : MAX_CLIENTS),
                           speed,
                           slots);
}

void SV_ConnectionlessPacket(netadr_t const *from, sizeBuf_t *msg) {
    char payload[256];
    char command[32] = { 0 };
    char *status;
    uint32_t length;
    int protocol = 0;
    unsigned attempt = 0;

    if (!msg || msg->cursize <= 4) {
        return;
    }

    length = msg->cursize - 4;
    if (length >= sizeof(payload)) {
        length = sizeof(payload) - 1;
    }
    memcpy(payload, msg->data + 4, length);
    payload[length] = '\0';

    status = strchr(payload, '\n');
    if (status) {
        *status++ = '\0';
    }
    sscanf(payload, "%31s %d %u", command, &protocol, &attempt);
    if (!strcmp(command, "connect")) {
        if (protocol != BZ_PROTOCOL_VERSION) {
            fprintf(stderr, "SV_ConnectionlessPacket: client protocol %d does not match %d\n", protocol, BZ_PROTOCOL_VERSION);
            return;
        }
        fprintf(stderr,
                "SV_ConnectionlessPacket: connect from %s\n",
                from ? NET_AdrToString(from) : "unknown");
        SV_DirectConnect(from, status, from && from->type == NA_IP ? attempt : 0);
    } else if (!strcmp(command, "info")) {
        SV_LanInfo(from);
    } else if (!strcmp(command, "getmap") && protocol == BZ_PROTOCOL_VERSION) {
        SV_MapTransferRequest(from, attempt);
    }
}

/* =========================================================================
 * LAN map transfer (host side). Only the current lobby or game map is ever served, and only to connected clients.
 * ========================================================================= */

#include <zlib.h>

static struct {
    PATHSTR path;
    uint8_t *data;
    uint32_t size, crc;
} sv_mapxfer;

void SV_MapTransferReset(void) {
    if (sv_mapxfer.data) FS_FreeFile(sv_mapxfer.data);
    memset(&sv_mapxfer, 0, sizeof(sv_mapxfer));
}

static cstring_t SV_MapTransferPath(void) {
    if (sv.state == ss_lobby && svs.lobby.active) return svs.lobby.map_path;
    return sv.configstrings[CS_WORLD];
}

/* Read and checksum the map once per lobby map; the host's copy is what every joiner must match. */
static bool SV_MapTransferLoad(void) {
    cstring_t path = SV_MapTransferPath();
    uint32_t size = 0;
    handle_t data;

    if (!path || !*path) return false;
    if (sv_mapxfer.data && !strcasecmp(sv_mapxfer.path, path)) return true;
    SV_MapTransferReset();
    data = FS_ReadFile(path, &size);
    if (!data || !size || size > BZ_MAPXFER_MAX_SIZE) {
        if (data) FS_FreeFile(data);
        fprintf(stderr, "SV_MapTransfer: cannot serve %s\n", path);
        return false;
    }
    snprintf(sv_mapxfer.path, sizeof(sv_mapxfer.path), "%s", path);
    sv_mapxfer.data = data;
    sv_mapxfer.size = size;
    sv_mapxfer.crc = (uint32_t)crc32(0, data, (uInt)size);
    fprintf(stderr, "SV_MapTransfer: serving %s (%u bytes, crc %08x)\n", path, (unsigned)size, (unsigned)sv_mapxfer.crc);
    return true;
}

static client_t *SV_ClientForAddress(netadr_t const *from) {
    FOR_LOOP(i, svs.num_clients) {
        client_t *client = &svs.clients[i];
        if (client->state >= cs_connected && NET_CompareAdr(from, &client->netchan.remote_address)) return client;
    }
    return NULL;
}

static void SV_PutLong(uint8_t *out, uint32_t value) {
    out[0] = (uint8_t)value; out[1] = (uint8_t)(value >> 8); out[2] = (uint8_t)(value >> 16); out[3] = (uint8_t)(value >> 24);
}

void SV_MapTransferRequest(netadr_t const *from, uint32_t offset) {
    uint8_t packet[BZ_MAPXFER_HEADER + BZ_MAPXFER_CHUNK];

    if (!from || !SV_ClientForAddress(from)) return;
    if (!SV_MapTransferLoad()) {
        /* A zero size tells the joiner that this host cannot send the map. */
        memcpy(packet, BZ_MAPXFER_TAG, BZ_MAPXFER_TAG_SIZE);
        memset(packet + BZ_MAPXFER_TAG_SIZE, 0, 14);
        Netchan_OutOfBand(NS_SERVER, *from, BZ_MAPXFER_HEADER, packet);
        return;
    }
    for (uint32_t sent = 0; sent < BZ_MAPXFER_BURST && offset < sv_mapxfer.size; sent++) {
        uint32_t length = MIN(BZ_MAPXFER_CHUNK, sv_mapxfer.size - offset);
        memcpy(packet, BZ_MAPXFER_TAG, BZ_MAPXFER_TAG_SIZE);
        SV_PutLong(packet + BZ_MAPXFER_TAG_SIZE, sv_mapxfer.size);
        SV_PutLong(packet + BZ_MAPXFER_TAG_SIZE + 4, sv_mapxfer.crc);
        SV_PutLong(packet + BZ_MAPXFER_TAG_SIZE + 8, offset);
        packet[BZ_MAPXFER_TAG_SIZE + 12] = (uint8_t)length;
        packet[BZ_MAPXFER_TAG_SIZE + 13] = (uint8_t)(length >> 8);
        memcpy(packet + BZ_MAPXFER_HEADER, sv_mapxfer.data + offset, length);
        Netchan_OutOfBand(NS_SERVER, *from, BZ_MAPXFER_HEADER + length, packet);
        offset += length;
    }
}

static void SV_MapTransferAnnounce(client_t const *client, cstring_t text) {
    char line[256];
    snprintf(line, sizeof(line), "%s %s", client->name[0] ? client->name : "A player", text);
    fprintf(stderr, "SV_MapTransfer: %s\n", line);
    SV_LobbyBroadcastChatFrom(0, "Host", line);
}

/* "mapready <crc> <path>": the client holds the lobby map; it counts only when it is the host's map and copy. */
void SV_MapReady_f(client_t *client, int argc, cstring_t *argv) {
    uint32_t crc;

    if (!client || argc < 3) return;
    crc = (uint32_t)strtoul(argv[1], NULL, 16);
    if (strcasecmp(argv[2], SV_MapTransferPath()) || !SV_MapTransferLoad()) return;
    if (crc != sv_mapxfer.crc) {
        client->map_ready_path[0] = '\0';
        SV_MapTransferAnnounce(client, "has a different version of this map and cannot join the game.");
        return;
    }
    snprintf(client->map_ready_path, sizeof(client->map_ready_path), "%s", argv[2]);
    client->map_percent = 100;
    SV_MapTransferAnnounce(client, "has the map.");
    SV_LobbyBroadcastSetup(); /* lets the host's Start button come on */
}

/* "mapprogress <percent>": announced in 25% steps so the lobby shows who the host is waiting for. */
void SV_MapProgress_f(client_t *client, int argc, cstring_t *argv) {
    uint32_t percent;
    char text[96];

    if (!client || argc < 2) return;
    percent = (uint32_t)MIN(100, MAX(0, atoi(argv[1])));
    if (percent / 25 == client->map_percent / 25 && client->map_percent) return;
    client->map_percent = percent;
    snprintf(text, sizeof(text), "is downloading the map: %u%%", (unsigned)percent);
    SV_MapTransferAnnounce(client, text);
}

static bool SV_ClientLacksLobbyMap(client_t const *client, cstring_t path) {
    return client->state >= cs_connected && client->netchan.remote_address.type != NA_LOOPBACK &&
           strcasecmp(client->map_ready_path, path);
}

/* sv_lobby_waiting counts joined players without the lobby map; the host's setup screen keeps Start disabled
 * while it is above zero. Refreshed before every lobby broadcast, so the host's screen re-reads it right away. */
void SV_LobbyUpdateWaiting(void) {
    char text[16];
    uint32_t waiting = 0;
    cstring_t path = SV_MapTransferPath();

    if (sv.state == ss_lobby && svs.lobby.active) {
        FOR_LOOP(i, svs.num_clients) {
            if (SV_ClientLacksLobbyMap(&svs.clients[i], path)) waiting++;
        }
    }
    snprintf(text, sizeof(text), "%u", (unsigned)waiting);
    Cvar_Set("sv_lobby_waiting", text);
}

/* The host may start only when every joined player has confirmed the lobby map, as in the original LAN game. */
bool SV_LobbyMapsReady(void) {
    bool ready = true;
    cstring_t path = SV_MapTransferPath();

    if (!(sv.state == ss_lobby && svs.lobby.active)) return true;
    FOR_LOOP(i, svs.num_clients) {
        client_t *client = &svs.clients[i];
        if (SV_ClientLacksLobbyMap(client, path)) {
            SV_MapTransferAnnounce(client, "does not have the map yet; the game starts when everyone has it.");
            ready = false;
        }
    }
    return ready;
}

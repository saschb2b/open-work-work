#ifndef test_server_handover_h
#define test_server_handover_h

/* test_server_handover.h — the stand-in game and the machines of test_server_handover.c and test_server_takeover.c.
 * Player 0 hosts, and players 1 to 3 are LAN guests. A packet hook reads what this machine's server sends to the others,
 * as their clients would. Each file that includes this has its own. */
#include <arpa/inet.h>
#include <string.h>
#include <sys/stat.h>

#include "test.h"
#include "common/shared.h"
#include "../../../common/net.h"
#include "common/host_transfer.h"
#include "server/server.h"
#include "server/game.h"
#include "test_server_guest.h"

void test_client_stubs_clear_cvars(void);
void test_client_stubs_set_cvar(cstring_t name, cstring_t value);
extern double test_monotonic_msec; /* Com_MonotonicMilliseconds (test_client_stubs.c) */

#define SHV_PLAYERS 4                 // the host and up to three guests
#define SHV_STEP 50                   // ms of a server frame here: half a game frame
#define SHV_HEARD 200                 // ms in which every guest has read a message: it takes two or three steps, as it falls
#define SHV_GAME 0xaaull              // the game's id
#define SHV_TOKEN 0xa00ull            // guest n's token is this + n
#define SHV_SAVE "the game as a save" // what the stand-in game writes
#define SHV_MAP "Maps\\Download\\Two Rivers.w3x"

/* Another machine, and what the server of this one told it. */
typedef struct {
    netadr_t address;
    struct netchan rx;
    uint32_t holders, place; /* HOST_TRANSFER_HOLDERS as it heard it last */
    uint32_t takes, moved;   /* HOST_TRANSFER_TAKE's count; 1 + the player HOST_TRANSFER_MOVED named */
    uint32_t offers, saves;  /* copies of the game offered to it, and other files */
    xferPack_t pack;         /* the last offer's sizes and CRC-32 */
    uint8_t piece[BZ_MAPXFER_CHUNK]; /* the last piece of a file it asked for */
    uint32_t piece_size;
    uint32_t calls;          /* "hosting" datagrams, the last of them: */
    char call[96];
} shvMachine_t;

static struct {
    struct game_export ge;
    edict_t edicts[SHV_PLAYERS + 1];
    gameClient_t clients[SHV_PLAYERS];
    uint32_t frames, paused, commands;   /* game frames, ms told to PausedFrame, commands that reached the game */
    uint32_t copies, loads;              /* CopyGame's and LoadMap's calls */
    bool no_copy, no_lobby, no_load;     /* the game fails to write its copy, to read its lobby, to load it */
    char loaded[64];                     /* the save LoadGame read */
    uint32_t unfit;                      /* players whose machines may not host, one bit each */
    struct { uint32_t count; hostTransferEvent_t event; uint32_t player, value; } news; /* HostTransfer's last call */
    uint32_t lost, returned, gone;       /* PlayerConnection's, one bit each player */
    uint32_t silent;                     /* guests that answer nothing any more */
    shvMachine_t guest[SHV_PLAYERS];
} shv;

static inline cstring_t shv_name(uint32_t player) { return (cstring_t[SHV_PLAYERS]){ "Host", "Guest1", "Guest2", "Guest3" }[player]; }
static inline edict_t *shv_client_entity(uint32_t player) { return &shv.edicts[player < SHV_PLAYERS ? player + 1 : 0]; }
static inline void shv_run_frame(void) { shv.frames++; }
static inline void shv_paused_frame(uint32_t msec) { shv.paused += msec; }
static inline void shv_command(edict_t *ent, uint32_t argc, cstring_t argv[]) { (void)ent, (void)argc, (void)argv; shv.commands++; }
static inline void shv_ent(edict_t *ent) { (void)ent; }
static inline void shv_storage(edict_t *ent, gameStorageKind_t kind) { (void)ent, (void)kind; }
static inline void shv_view(edict_t *ent, uint32_t view, clientViewEvent_t event) { (void)ent, (void)view, (void)event; }
static inline cstring_t shv_theme(cstring_t value) { return value; }
static inline void shv_customize(uint32_t player, edict_t const *ent, entityState_t *state) { (void)player, (void)ent, (void)state; }
static inline uint32_t shv_datagram(edict_t *ent, uint8_t *data, uint32_t size) { (void)ent, (void)data, (void)size; return 0; }
static inline void shv_connection(uint32_t player, playerConnection_t state, uint32_t minutes) {
    uint32_t *const bits[] = { &shv.lost, &shv.returned, &shv.gone };
    (void)minutes;
    *bits[state] |= 1u << player;
}
static inline bool shv_can_host(edict_t *ent) { return !(shv.unfit & (1u << (ent - shv.edicts - 1))); }
static inline bool shv_copy_game(cstring_t path) {
    FILE *f = shv.no_copy ? NULL : fopen(path, "wb");
    shv.copies++;
    if (f) fputs(SHV_SAVE, f);
    return f && !fclose(f);
}
static inline void shv_host_transfer(hostTransferEvent_t event, uint32_t player, uint32_t value) {
    shv.news.count++, shv.news.event = event, shv.news.player = player, shv.news.value = value;
}
/* A loading screen of one empty layout. */
static inline bool shv_prepare_map(cstring_t map) {
    (void)map;
    SZ_Clear(&sv.multicast);
    MSG_WriteByte(&sv.multicast, svc_layout), MSG_WriteByte(&sv.multicast, LAYER_LOADING);
    MSG_WriteLong(&sv.multicast, 1), MSG_WriteLong(&sv.multicast, 0);
    return true;
}
/* A second of loading, in which the map yields twice. */
static inline bool shv_load_map(cstring_t map, mapLoadYield_t yield) {
    (void)map;
    shv.loads++;
    FOR_LOOP(i, 2) test_monotonic_msec += BZ_HOST_CALL_MSEC, yield();
    return true;
}
static inline bool shv_load_game(cstring_t path) {
    FILE *f = shv.no_load ? NULL : fopen(path, "rb");
    size_t const size = f ? fread(shv.loaded, 1, sizeof(shv.loaded) - 1, f) : 0;
    shv.loaded[size] = '\0';
    if (f) fclose(f);
    return size != 0;
}
/* The saved game's lobby: the four players' rows and a computer's. */
static inline bool shv_save_lobby(cstring_t path, saveLobby_t *out) {
    (void)path;
    if (shv.no_lobby) return false;
    memset(out, 0, sizeof(*out));
    strlcpy(out->map, SHV_MAP, sizeof(out->map));
    out->count = SHV_PLAYERS + 1;
    FOR_LOOP(i, out->count)
        out->slots[i] = (lobbySlot_t){ .visible = true, .client = MAX_CLIENTS, .map_player = i, .team = i,
                                       .handicap = 100, .type = i < SHV_PLAYERS ? LOBBY_SLOT_HUMAN : LOBBY_SLOT_COMPUTER };
    return true;
}

/* What the host tells a guest's client; a snapshot ends the packet it is in, and a goodbye the session. */
static inline void shv_parse(shvMachine_t *guest, sizeBuf_t *msg) {
    char text[64];
    int op;
    while (msg->readcount < msg->cursize && (op = MSG_ReadByte(msg)) != svc_frame && op != svc_disconnect) {
        if (op == svc_host_transfer) {
            int const kind = MSG_ReadByte(msg), a = MSG_ReadByte(msg), b = MSG_ReadByte(msg);
            if (kind == HOST_TRANSFER_HOLDERS) guest->holders = (uint32_t)a, guest->place = (uint32_t)b;
            else if (kind == HOST_TRANSFER_TAKE) guest->takes++;
            else guest->moved = 1 + (uint32_t)a;
        } else if (op == svc_save_offer) {
            if (MSG_ReadByte(msg) == GAME_STORAGE_HOST_COPY) guest->offers++;
            else guest->saves++;
            MSG_ReadStringN(msg, text, sizeof(text));
            guest->pack.size = (uint32_t)MSG_ReadLong(msg), guest->pack.raw = (uint32_t)MSG_ReadLong(msg);
            guest->pack.crc = (uint32_t)MSG_ReadLong(msg);
        } else {
            T_EQ(op, svc_nop); /* nothing else is sent to a guest here */
            if (op != svc_nop) return;
        }
    }
}

/* Server packets to the other machines. A machine that has only been called (test_server_takeover.c) reads no more. */
static inline void shv_hook(NETSOURCE netsrc, int length, void const *data, netadr_t to) {
    static uint8_t buf[MAX_MSGLEN];
    sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf), .cursize = (uint32_t)length };
    if (netsrc != NS_SERVER || to.type != NA_IP || length < 4) return;
    FOR_LOOP(p, SHV_PLAYERS) {
        shvMachine_t *guest = &shv.guest[p];
        if (!NET_CompareAdr(&to, &guest->address)) continue;
        memcpy(buf, data, (size_t)length);
        if (*(int32_t const *)data != -1) {
            if (guest->rx.remote_address.type == NA_IP && Netchan_Process(&guest->rx, &msg)) shv_parse(guest, &msg);
        } else if (!strncmp((char const *)buf + 4, BZ_HOST_CALL_TAG " ", sizeof(BZ_HOST_CALL_TAG))) {
            snprintf(guest->call, sizeof(guest->call), "%.*s", length - 4, (char const *)buf + 4);
            guest->calls++;
        } else if (!strncmp((char const *)buf + 4, BZ_SAVEXFER_TAG, BZ_MAPXFER_TAG_SIZE)) {
            guest->piece_size = (uint32_t)length - 4 - BZ_MAPXFER_HEADER;
            memcpy(guest->piece, buf + 4 + BZ_MAPXFER_HEADER, guest->piece_size);
        }
    }
}

/* This machine's server as a crash leaves it: gone without a word to anyone. */
static inline void shv_crash(void) {
    SV_HandoverReset(), SV_StorageTransferReset();
    SAFE_DELETE(sv.loading.data, MemFree);
    SAFE_DELETE(sv.baselines, MemFree);
    SAFE_DELETE(svs.client_entities, MemFree);
    memset(&sv, 0, sizeof(sv)), memset(&svs, 0, sizeof(svs));
}

/* The game's callbacks and an empty server. */
static inline void shv_reset(void) {
    PATHSTR home;
    test_client_stubs_clear_cvars();
    shv_crash();
    memset(&shv, 0, sizeof(shv));
    FS_UserPath("", home, sizeof(home)), mkdir(home, 0755);
    shv.ge = (struct game_export){ .max_clients = SHV_PLAYERS, .max_edicts = SHV_PLAYERS + 1, .edict_size = sizeof(edict_t),
        .edicts = shv.edicts, .num_edicts = SHV_PLAYERS + 1, .RunFrame = shv_run_frame, .PausedFrame = shv_paused_frame,
        .ClientEntity = shv_client_entity, .ClientBegin = shv_ent, .ClientDisconnect = shv_ent, .ClientCommand = shv_command,
        .ClientView = shv_view, .ClientStorageReady = shv_storage, .PlayerConnection = shv_connection,
        .GetThemeValue = shv_theme, .CustomizeEntity = shv_customize, .WriteClientDatagram = shv_datagram,
        .WritePlayerState = shv_ent, .PrepareMap = shv_prepare_map, .LoadMap = shv_load_map, .LoadGame = shv_load_game,
        .GetSaveLobby = shv_save_lobby, .CanHost = shv_can_host, .CopyGame = shv_copy_game, .HostTransfer = shv_host_transfer };
    ge = &shv.ge;
    FOR_LOOP(i, SHV_PLAYERS) {
        shv.clients[i].ps.number = i;
        shv.edicts[i + 1].client = &shv.clients[i], shv.edicts[i + 1].inuse = true;
        shv.guest[i].address = (netadr_t){ .type = NA_IP, .ip = { 192, 168, 1, (uint8_t)(10 + i) }, .port = htons(6112) };
    }
    SZ_Init(&sv.multicast, sv.multicast_buf, sizeof(sv.multicast_buf));
    svs.realtime = 1000;
    NET_SetPacketHook(shv_hook);
}

/* A running game hosted here with so many guests, who hold their slots' tokens. */
static inline void shv_begin(uint32_t guests) {
    shv_reset();
    svs.initialized = true, sv.state = ss_game, sv.loading_released = true;
    svs.num_client_entities = MAX_PACKET_ENTITIES * 4;
    svs.client_entities = MemAlloc(sizeof(entityState_t) * svs.num_client_entities);
    SV_RejoinReset(false);
    svs.rejoin.game = SHV_GAME, svs.num_clients = guests + 1;
    FOR_LOOP(i, svs.num_clients) {
        client_t *cl = &svs.clients[i];
        cl->state = cs_spawned, cl->playernum = cl->lobby_slot = i, cl->edict = shv_client_entity(i);
        cl->lastframe = (uint32_t)-1, cl->lastmessage = svs.realtime;
        cl->netchan.remote_address = i ? shv.guest[i].address : (netadr_t){ .type = NA_LOOPBACK };
        SZ_Init(&cl->netchan.message, cl->netchan.message_buf, MAX_MSGLEN);
        strlcpy(cl->name, shv_name(i), sizeof(cl->name));
        if (!i) continue;
        shv.guest[i].rx.remote_address = shv.guest[i].address;
        test_guest_reader(&shv.guest[i].rx);
        svs.rejoin.players[i] = (rejoinSlot_t){ .token = SHV_TOKEN + i, .lobby_slot = i, .client = i, .address = shv.guest[i].address };
        strlcpy(svs.rejoin.players[i].name, shv_name(i), sizeof(svs.rejoin.players[i].name));
    }
}

/* This machine's frames and what the other machines' clients do in them: all but the silent ones answer. */
static inline void shv_run(uint32_t msec) {
    for (uint32_t const end = svs.realtime + msec; svs.realtime < end;) {
        test_monotonic_msec += SHV_STEP;
        SV_Frame(SHV_STEP);
        FOR_LOOP(i, svs.num_clients) {
            client_t *cl = &svs.clients[i];
            if (cl->state < cs_connected || !Netchan_IsSequenced(&cl->netchan) || shv.silent & (1u << cl->playernum)) continue;
            test_guest_packet(cl, NULL);
            cl->lastmessage = svs.realtime; /* SV_ProcessPacket's */
        }
    }
}

static inline void shv_end(void) {
    NET_SetPacketHook(NULL);
    shv_crash();
    NET_ClearLoopPackets(NS_CLIENT), NET_ClearLoopPackets(NS_SERVER);
    test_client_stubs_clear_cvars();
    test_monotonic_msec = 0;
    ge = NULL;
}

#endif

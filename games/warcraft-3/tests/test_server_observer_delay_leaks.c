/* test_server_observer_delay_leaks.c — what reached a delayed late observer around its broadcast delay (#2210, #2138,
 * docs/architecture/fog-leaks.md). Configstrings went onto its netchan live while its snapshots and messages waited
 * the delay, so a model, icon or hero name registered now reached it a minute early; and a multiplayer save, the whole
 * world as it is now, was offered to it at once. */
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "test.h"
#include "common/shared.h"
#include "../../../common/net.h"
#include "server/server.h"

void test_client_stubs_clear_cvars(void);
void test_client_stubs_set_fs_root(cstring_t root);

#define ODL_GAME 0xd2ull       // the running game's id
#define ODL_DELAY 10           // seconds; the host's choice of delay
#define ODL_OBSERVER 2         // the map player the game seats the late observer on
#define ODL_PORT 28310         // the observer's UDP port as the server sees it
#define ODL_INDEX (CS_MODELS + 7) // the configstring the game registers during the game
#define ODL_SET_FRAME 5        // server frames after begin at which it registers it
#define ODL_MODEL "units\\new\\unit.mdl"

static edict_t odl_edicts[16];
static gameClient_t odl_players[4];
static struct game_export odl_ge;

/* What the observer's client got: snapshots, the frame number of the last one, and the snapshot count at which the
 * registered configstring arrived (0: not yet). */
static struct {
    struct netchan rx;
    uint32_t frames, framenum, cs_at_frames, offers;
    bool cs_seen;
} odl_seen;

static bool odl_observer_seat(uint32_t player, cstring_t name, uint32_t *delay) {
    (void)name;
    if (player < ODL_OBSERVER) return false;
    if (delay) *delay = ODL_DELAY;
    return true;
}

static void odl_run_frame(void) {}
static edict_t *odl_client_ent(uint32_t playernum) { return &odl_edicts[playernum + 1]; }
static void odl_customize(uint32_t player, edict_t const *ent, entityState_t *state) { (void)player, (void)ent, (void)state; }
static uint32_t odl_datagram(edict_t *ent, uint8_t *data, uint32_t size) { (void)ent, (void)data, (void)size; return 0; }
static cstring_t odl_theme(cstring_t s) { return s; }
static void odl_ent(edict_t *ent) { (void)ent; }
static void odl_connection(uint32_t playernum, playerConnection_t state, uint32_t hold) { (void)playernum, (void)state, (void)hold; }

/* One packet the observer's client receives, read as cl_parse.c reads it. */
static void odl_parse(sizeBuf_t *msg) {
    char text[MAX_PATHLEN];
    while (msg->readcount < msg->cursize) {
        int const cmd = MSG_ReadByte(msg);
        if (cmd == svc_nop || cmd == svc_disconnect) continue;
        if (cmd == svc_rejoin) {
            FOR_LOOP(i, 3) MSG_ReadStringN(msg, text, sizeof(text));
        } else if (cmd == svc_configstring) {
            uint32_t const index = (uint32_t)MSG_ReadShort(msg);
            MSG_ReadStringN(msg, text, sizeof(text));
            if (index == ODL_INDEX && !odl_seen.cs_seen) odl_seen.cs_seen = true, odl_seen.cs_at_frames = odl_seen.frames;
        } else if (cmd == svc_save_offer) {
            MSG_ReadByte(msg), MSG_ReadStringN(msg, text, sizeof(text));
            FOR_LOOP(i, 3) MSG_ReadLong(msg);
            odl_seen.offers++;
        } else if (cmd == svc_frame) {
            player_t ps = { 0 };
            uint32_t bits;
            odl_seen.framenum = (uint32_t)MSG_ReadLong(msg);
            MSG_ReadLong(msg), MSG_ReadLong(msg);
            T_EQ(MSG_ReadByte(msg), svc_playerinfo);
            int const number = MSG_ReadPlayerBits(msg, &bits);
            MSG_ReadDeltaPlayerState(msg, &ps, number, (int)bits);
            T_EQ(MSG_ReadByte(msg), svc_packetentities);
            for (;;) {
                entityState_t ent = { 0 };
                int const n = MSG_ReadEntityBits(msg, &bits);
                if (!n && !bits) break;
                MSG_ReadDeltaEntity(msg, &ent, n, (int)bits);
            }
            odl_seen.frames++;
        } else {
            T_EQ(cmd, svc_frame); /* nothing else is sent to the observer */
            return;
        }
    }
}

static void odl_hook(NETSOURCE netsrc, int length, void const *data, netadr_t to) {
    static uint8_t buf[MAX_MSGLEN];
    sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf), .cursize = (uint32_t)length };
    (void)netsrc;
    if (to.type != NA_IP || to.port != ODL_PORT || length < 4 || *(int32_t const *)data == -1) return;
    memcpy(buf, data, (size_t)length);
    if (Netchan_Process(&odl_seen.rx, &msg)) odl_parse(&msg);
}

/* A running game: the host on loopback (player 0) and a late observer who connected to watch and began. */
static client_t *odl_game(void) {
    netadr_t const from = { .type = NA_IP, .ip = { 127, 0, 0, 1 }, .port = ODL_PORT };
    uint8_t cmd_buf[16];
    sizeBuf_t cmd = { .data = cmd_buf, .maxsize = sizeof(cmd_buf) };
    client_t *cl;

    test_client_stubs_clear_cvars();
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs)); memset(&odl_seen, 0, sizeof(odl_seen));
    memset(odl_edicts, 0, sizeof(odl_edicts)); memset(odl_players, 0, sizeof(odl_players));
    SZ_Init(&sv.multicast, sv.multicast_buf, sizeof(sv.multicast_buf));
    svs.initialized = true, sv.state = ss_game, sv.loading_released = true;
    svs.num_client_entities = MAX_PACKET_ENTITIES * 4;
    svs.client_entities = MemAlloc(sizeof(entityState_t) * svs.num_client_entities);
    odl_ge = (struct game_export){ .max_clients = 4, .max_edicts = 16, .edict_size = sizeof(edict_t), .edicts = odl_edicts,
                                   .num_edicts = 8, .RunFrame = odl_run_frame, .ClientBegin = odl_ent,
                                   .ClientEntity = odl_client_ent, .CustomizeEntity = odl_customize,
                                   .WriteClientDatagram = odl_datagram, .GetThemeValue = odl_theme,
                                   .WritePlayerState = odl_ent, .ClientDisconnect = odl_ent,
                                   .PlayerConnection = odl_connection, .ObserverSeat = odl_observer_seat };
    ge = &odl_ge;
    FOR_LOOP(i, 4) odl_players[i].ps.number = i, odl_edicts[i + 1].client = &odl_players[i], odl_edicts[i + 1].inuse = true;
    SV_RejoinReset(false);
    svs.rejoin.game = ODL_GAME, svs.num_clients = 1;
    cl = &svs.clients[0];
    cl->state = cs_spawned, cl->lastframe = (uint32_t)-1, cl->edict = odl_client_ent(0);
    cl->netchan.remote_address = (netadr_t){ .type = NA_LOOPBACK };
    SZ_Init(&cl->netchan.message, cl->netchan.message_buf, MAX_MSGLEN);
    odl_seen.rx.remote_address = from;
    NET_SetPacketHook(odl_hook);
    SV_ObserveConnect(&from, "\\name\\Watcher\\game\\00000000000000d2\\observe\\1", 7);
    cl = SV_FindClientByAddr(&from);
    T_NOT_NULL(cl);
    if (!cl) return NULL;
    MSG_WriteString(&cmd, "begin");
    SV_ExecuteUserCommand(&cmd, cl);
    T_ASSERT(SV_Delayed(cl));
    return cl;
}

/* One server frame. The observer's client is heard from and acknowledges what it got, as its next packet would: the
 * reliable message in flight is taken as received, so the next reliable batch may go. */
static void odl_frame(client_t *cl) {
    cl->lastmessage = svs.realtime;
    SV_Frame(FRAMETIME);
    cl->netchan.inflight_length = 0;
}

static void odl_teardown(void) {
    FOR_LOOP(i, svs.num_clients) if (svs.clients[i].state == cs_spawned) SV_DropClient(&svs.clients[i]);
    SV_StorageTransferReset();
    NET_SetPacketHook(NULL);
    test_client_stubs_set_fs_root(NULL);
    SAFE_DELETE(svs.client_entities, MemFree);
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    ge = NULL;
}

/* A configstring the game registers during the delay reaches the observer with the snapshots of its time, not at once:
 * it arrives after the snapshot of the frame before it was set and no later than the one after. */
TEST(server_observer_delay_leaks, a_configstring_waits_the_delay) {
    client_t *cl = odl_game();
    uint32_t set_framenum = 0;
    if (!cl) return odl_teardown();
    FOR_LOOP(i, ODL_DELAY * 1000 / FRAMETIME + ODL_SET_FRAME + 5) {
        if (i == ODL_SET_FRAME) SV_SetConfigString(ODL_INDEX, ODL_MODEL, sizeof(ODL_MODEL)), set_framenum = sv.framenum;
        odl_frame(cl);
        if (i == ODL_DELAY * 1000 / FRAMETIME - 1) T_ASSERT(!odl_seen.cs_seen); /* it came a delay early */
    }
    T_ASSERT(odl_seen.cs_seen);
    T_ASSERT(odl_seen.frames >= ODL_SET_FRAME);
    T_ASSERT(odl_seen.cs_at_frames + 2 >= ODL_SET_FRAME && odl_seen.cs_at_frames <= ODL_SET_FRAME + 2);
    T_ASSERT(odl_seen.framenum > set_framenum);
    odl_teardown();
}

/* A multiplayer save is the world as it is now: a delayed observer is offered none. */
TEST(server_observer_delay_leaks, a_delayed_observer_is_offered_no_save) {
    PATHSTR root, path;
    char dir[MAX_PATHLEN + 32];
    FILE *f;
    client_t *cl = odl_game();
    if (!cl) return odl_teardown();
    snprintf(root, sizeof(root), "%s", Test_TempPath("odl-host"));
    mkdir(root, 0755);
    snprintf(dir, sizeof(dir), "%s/saves", root), mkdir(dir, 0755);
    snprintf(dir, sizeof(dir), "%s/saves/multiplayer", root), mkdir(dir, 0755);
    test_client_stubs_set_fs_root(root);
    T_ASSERT(snprintf(path, sizeof(path), "%s/saves/multiplayer/odl.sav", root) < (int)sizeof(path));
    T_NOT_NULL(f = fopen(path, "wb"));
    if (f) fputs("the whole world", f), fclose(f);
    T_EQ(SV_SendStorage(GAME_STORAGE_MULTIPLAYER_SAVE, "odl", 1u << (cl - svs.clients)), 0u);
    FOR_LOOP(i, ODL_DELAY * 1000 / FRAMETIME + 5) odl_frame(cl);
    T_EQ(odl_seen.offers, 0u);
    remove(path);
    odl_teardown();
}

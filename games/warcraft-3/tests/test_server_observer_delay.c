/* test_server_observer_delay.c — the broadcast delay of an observer who joined a running game (issue #1261, beyond
 * 1.29.2). The game says how far behind the game a late observer watches (ge->ObserverSeat's delay); the server sends
 * that observer, from its begin on, the snapshots and messages it built that long ago, through the real frame path
 * (SV_Frame, SV_SendClientMessages), so it cannot relay what the players do now. Its own camera stays live. */
#include <stdlib.h>
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "../../../common/net.h"
#include "server/server.h"
#include "test_server_guest.h"

void test_client_stubs_clear_cvars(void);

#define SOD_GAME 0xd1ull     // the running game's id
#define SOD_DELAY 60         // seconds; the host's choice of one minute
#define SOD_OBSERVER 2       // the map player the game seats the late observer on
#define SOD_UNIT 8           // the edict of the unit that walks one unit east every game frame
#define SOD_PORT 28300       // the observer's UDP port as the server sees it

static edict_t sod_edicts[16];
static gameClient_t sod_players[4];
static struct game_export sod_ge;

/* What the observer's client got: the last snapshot's header, the unit's x and the camera in it, the last "chat" and the
 * last console line, with the snapshot it came in front of. */
static struct {
    struct netchan rx;
    uint32_t packets, frames, framenum, time, chat, line_after;
    float unit_x, view_y;
    char line[16];
} sod_seen;

static bool sod_observer_seat(uint32_t player, cstring_t name, uint32_t *delay) {
    (void)name;
    if (player < SOD_OBSERVER) return false;
    if (delay) *delay = SOD_DELAY;
    return true;
}

/* Every game frame the unit moves and a player "chats": a multicast carrying the frame number every client gets. */
static void sod_run_frame(void) {
    sod_edicts[SOD_UNIT].s.origin.x = (float)sv.framenum;
    MSG_WriteByte(&sv.multicast, svc_ui_entity_stats);
    MSG_WriteByte(&sv.multicast, (int)(sv.framenum & 0xff));
    MSG_WriteByte(&sv.multicast, (int)(sv.framenum >> 8));
    SV_Multicast(NULL, MULTICAST_ALL);
}

static edict_t *sod_client_ent(uint32_t playernum) { return &sod_edicts[playernum + 1]; }
static void sod_customize(uint32_t player, edict_t const *ent, entityState_t *state) { (void)player, (void)ent, (void)state; }
static uint32_t sod_datagram(edict_t *ent, uint8_t *data, uint32_t size) { (void)ent, (void)data, (void)size; return 0; }
static cstring_t sod_theme(cstring_t s) { return s; }
static void sod_ent(edict_t *ent) { (void)ent; }
static void sod_connection(uint32_t playernum, playerConnection_t state, uint32_t hold) { (void)playernum, (void)state, (void)hold; }

/* One snapshot or keepalive the observer's client receives, read as the client reads it (cl_parse.c). Each snapshot
 * goes in full: the test's client acknowledges nothing, so the server has no delta base. */
static void sod_parse(sizeBuf_t *msg) {
    char text[64];
    sod_seen.packets++;
    while (msg->readcount < msg->cursize) {
        int const cmd = MSG_ReadByte(msg);
        if (cmd == svc_nop || cmd == svc_disconnect) continue; /* a keepalive; the teardown's goodbye */
        if (cmd == svc_ui_entity_stats) {
            sod_seen.chat = (uint32_t)MSG_ReadByte(msg);
            sod_seen.chat |= (uint32_t)MSG_ReadByte(msg) << 8;
        } else if (cmd == svc_console_print) {
            MSG_ReadStringN(msg, sod_seen.line, sizeof(sod_seen.line));
            sod_seen.line_after = sod_seen.framenum;
        } else if (cmd == svc_rejoin) {
            FOR_LOOP(i, 3) MSG_ReadStringN(msg, text, sizeof(text));
        } else if (cmd == svc_frame) {
            player_t ps = { 0 };
            uint32_t bits;
            sod_seen.framenum = (uint32_t)MSG_ReadLong(msg), sod_seen.time = (uint32_t)MSG_ReadLong(msg);
            T_EQ((uint32_t)MSG_ReadLong(msg), (uint32_t)-1); /* in full */
            T_EQ(MSG_ReadByte(msg), svc_playerinfo);
            int const number = MSG_ReadPlayerBits(msg, &bits);
            MSG_ReadDeltaPlayerState(msg, &ps, number, (int)bits);
            sod_seen.view_y = ps.vieworigin.y;
            T_EQ(MSG_ReadByte(msg), svc_packetentities);
            for (;;) {
                entityState_t ent = { 0 };
                int const number = MSG_ReadEntityBits(msg, &bits);
                if (!number && !bits) break;
                MSG_ReadDeltaEntity(msg, &ent, number, (int)bits);
                if (number == SOD_UNIT) sod_seen.unit_x = ent.origin.x;
            }
            sod_seen.frames++;
        } else {
            T_EQ(cmd, svc_frame); /* nothing else is sent to the observer */
            return;
        }
    }
}

static void sod_hook(NETSOURCE netsrc, int length, void const *data, netadr_t to) {
    static uint8_t buf[MAX_MSGLEN];
    sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf), .cursize = (uint32_t)length };
    (void)netsrc;
    if (to.type != NA_IP || to.port != SOD_PORT || length < 4 || *(int32_t const *)data == -1) return;
    memcpy(buf, data, (size_t)length);
    if (Netchan_Process(&sod_seen.rx, &msg)) sod_parse(&msg);
}

/* A running game: the host on loopback (player 0), its unit, and a late observer who connected to watch and began. */
static client_t *sod_game(void) {
    netadr_t const from = { .type = NA_IP, .ip = { 127, 0, 0, 1 }, .port = SOD_PORT };
    uint8_t cmd_buf[16];
    sizeBuf_t cmd = { .data = cmd_buf, .maxsize = sizeof(cmd_buf) };
    client_t *cl;

    test_client_stubs_clear_cvars();
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs)); memset(&sod_seen, 0, sizeof(sod_seen));
    memset(sod_edicts, 0, sizeof(sod_edicts)); memset(sod_players, 0, sizeof(sod_players));
    memset(&sod_ge, 0, sizeof(sod_ge));
    SZ_Init(&sv.multicast, sv.multicast_buf, sizeof(sv.multicast_buf));
    svs.initialized = true, sv.state = ss_game, sv.loading_released = true;
    svs.num_client_entities = MAX_PACKET_ENTITIES * 4;
    svs.client_entities = MemAlloc(sizeof(entityState_t) * svs.num_client_entities);
    sod_ge = (struct game_export){ .max_clients = 4, .max_edicts = 16, .edict_size = sizeof(edict_t), .edicts = sod_edicts,
                                   .num_edicts = SOD_UNIT + 1, .RunFrame = sod_run_frame, .ClientBegin = sod_ent,
                                   .ClientEntity = sod_client_ent, .CustomizeEntity = sod_customize,
                                   .WriteClientDatagram = sod_datagram, .GetThemeValue = sod_theme,
                                   .WritePlayerState = sod_ent, .ClientDisconnect = sod_ent,
                                   .PlayerConnection = sod_connection, .ObserverSeat = sod_observer_seat };
    ge = &sod_ge;
    FOR_LOOP(i, 4) sod_players[i].ps.number = i, sod_edicts[i + 1].client = &sod_players[i], sod_edicts[i + 1].inuse = true;
    sod_edicts[SOD_UNIT] = (edict_t){ .inuse = true, .s = { .number = SOD_UNIT, .model = 1 } };
    SV_RejoinReset(false);
    svs.rejoin.game = SOD_GAME, svs.num_clients = 1;
    cl = &svs.clients[0];
    cl->state = cs_spawned, cl->lastframe = (uint32_t)-1, cl->edict = sod_client_ent(0);
    cl->netchan.remote_address = (netadr_t){ .type = NA_LOOPBACK };
    SZ_Init(&cl->netchan.message, cl->netchan.message_buf, MAX_MSGLEN);
    sod_seen.rx.remote_address = from;
    test_guest_reader(&sod_seen.rx);
    NET_SetPacketHook(sod_hook);
    SV_ObserveConnect(&from, "\\name\\Watcher\\game\\00000000000000d1\\observe\\1", 7);
    cl = SV_FindClientByAddr(&from);
    T_NOT_NULL(cl);
    if (!cl) return NULL;
    T_EQ(cl->playernum, SOD_OBSERVER);
    MSG_WriteString(&cmd, "begin");
    SV_ExecuteUserCommand(&cmd, cl);
    T_EQ(cl->state, cs_spawned);
    return cl;
}

/* One server frame; the observer's client has been heard from, as a playing client is ten times a second. */
static void sod_frame(client_t *cl) {
    cl->lastmessage = svs.realtime;
    test_guest_packet(cl, NULL);
    SV_Frame(FRAMETIME);
}

static void sod_teardown(void) {
    FOR_LOOP(i, svs.num_clients) if (svs.clients[i].state == cs_spawned) SV_DropClient(&svs.clients[i]);
    NET_SetPacketHook(NULL);
    SAFE_DELETE(svs.client_entities, MemFree);
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    ge = NULL;
}

/* Under a one-minute delay the observer gets no snapshot for the first minute, only keepalives; then each snapshot
 * names the frame and game time of a minute ago, holds the unit where it stood then, and comes with that frame's
 * chat. The camera it moves now is the one in the snapshot, or its view would jump back a minute. */
TEST(server_observer_delay, a_late_observer_sees_the_game_as_it_was_a_minute_ago) {
    client_t *cl = sod_game();
    if (!cl) return sod_teardown();
    FOR_LOOP(i, SOD_DELAY * 1000 / FRAMETIME) sod_frame(cl); /* the first record is a frame after begin */
    T_EQ(sod_seen.frames, 0u);
    T_ASSERT(sod_seen.packets >= SOD_DELAY / 2); /* kept alive: a client gives up after 10 s of silence */
    FOR_LOOP(i, 20) {
        sod_players[SOD_OBSERVER].ps.vieworigin.y = (float)(100 + i);
        sod_frame(cl);
        /* the first record holds the HUD of its begin, resent until it is in (#2997); later messages go once */
        T_EQ(cl->netchan.inflight_length != 0, i == 0);
        T_EQ(sod_seen.time, sv.time - SOD_DELAY * 1000);
        T_EQ(sod_seen.framenum, sv.framenum - SOD_DELAY * 1000 / FRAMETIME);
        T_EQ((uint32_t)sod_seen.unit_x, sod_seen.framenum);
        T_EQ(sod_seen.chat, sod_seen.framenum);
        T_EQ((uint32_t)sod_seen.view_y, (uint32_t)(100 + i));
    }
    T_ASSERT(sod_seen.frames >= 19u);
    sod_teardown();
}

/* A message the game says once, to the observer alone; returns the game frame whose record takes it. */
static uint32_t sod_say(client_t *cl, cstring_t line) {
    MSG_WriteByte(&sv.multicast, svc_console_print), MSG_WriteString(&sv.multicast, line);
    PF_Unicast(cl->edict);
    return sv.framenum + 1;
}

/* What lasts, such as a HUD layer, comes out with its frame onto the reliable stream. It went out once, and a lost packet
 * left the observer without it until the game wrote the next (#3057). While that stream has no room, because the
 * observer has not answered for long, the record stays in the line with all it holds: it overflowed the stream, which
 * drops everything waiting there. */
TEST(server_observer_delay, what_lasts_comes_out_for_certain_and_waits_for_room) {
    client_t *cl = sod_game();
    if (!cl) return sod_teardown();
    sizeBuf_t *reliable = Netchan_Reliable(&cl->netchan);
    FOR_LOOP(i, SOD_DELAY * 1000 / FRAMETIME + 3) sod_frame(cl);
    uint32_t const first = sod_say(cl, "first");
    T_EQ(cl->netchan.inflight_length, 0); T_EQ(reliable->cursize, 0); /* nothing of it goes out now */
    sod_frame(cl);
    uint32_t const second = sod_say(cl, "second");
    FOR_LOOP(i, SOD_DELAY * 1000 / FRAMETIME - 1) sod_frame(cl);
    T_STREQ(sod_seen.line, "");
    sod_frame(cl);
    T_STREQ(sod_seen.line, "first");
    T_EQ(sod_seen.line_after, first - 1); T_EQ(sod_seen.framenum, first); /* in front of its own frame's snapshot */
    T_ASSERT(cl->netchan.inflight_length > 0); /* resent until the observer has it */

    reliable->cursize = reliable->maxsize; /* it answers nothing, and what it missed fills the stream */
    FOR_LOOP(i, 3) cl->lastmessage = svs.realtime, SV_Frame(FRAMETIME);
    T_EQ(sod_seen.framenum, first); T_STREQ(sod_seen.line, "first");
    T_EQ(reliable->cursize, reliable->maxsize); T_ASSERT(!reliable->overflowed);
    SZ_Clear(reliable);
    sod_frame(cl);
    T_STREQ(sod_seen.line, "second");
    T_EQ(sod_seen.framenum, second);
    sod_teardown();
}

/* The delay belongs to the observer's map player, not to one connection: beginning again there, as a rejoin does,
 * waits the whole minute once more instead of watching live. */
TEST(server_observer_delay, beginning_again_on_the_seat_is_delayed_again) {
    uint8_t cmd_buf[16];
    sizeBuf_t cmd = { .data = cmd_buf, .maxsize = sizeof(cmd_buf) };
    client_t *cl = sod_game();
    if (!cl) return sod_teardown();
    FOR_LOOP(i, SOD_DELAY * 1000 / FRAMETIME + 5) sod_frame(cl);
    T_ASSERT(sod_seen.frames > 0u);
    sod_seen.frames = 0;
    cl->state = cs_connected;
    MSG_WriteString(&cmd, "begin");
    SV_ExecuteUserCommand(&cmd, cl);
    FOR_LOOP(i, SOD_DELAY * 1000 / FRAMETIME) sod_frame(cl); /* the first record is a frame after begin */
    T_EQ(sod_seen.frames, 0u);
    sod_frame(cl);
    T_EQ(sod_seen.frames, 1u);
    T_EQ(sod_seen.time, sv.time - SOD_DELAY * 1000);
    sod_teardown();
}

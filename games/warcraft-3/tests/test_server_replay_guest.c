/* test_server_replay_guest.c — a LAN guest records its own replay (issue #637, docs/architecture/replays.md). A game
 * runs on the host through the real server frame (SV_Frame) for a guest on the LAN: every packet crosses a simulated
 * link into the guest's real netchan and parser, one in a while is lost, and the guest acknowledges what it got, now
 * and then in vain, so the host deltas against older frames as over UDP. The guest's recorder writes LastReplay.owr
 * from what its client received. That file must hold the guest's perspective with its fog alone, load, and decode at
 * each time sought, through the same parser on a cleared client, to what the guest's client held then: never the enemy
 * the host kept in the guest's fog. */
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include <arpa/inet.h>
#include <sys/stat.h>
#include <zlib.h>

#include "test.h"
#include "common/shared.h"
#include "../../../common/net.h"
#include "../../../client/client.h"
#include "../../../client/cl_replay.h"
#include "../../../client/cl_statistics.h"
#include "server/server.h"

void test_client_stubs_clear_cvars(void);
void test_client_stubs_set_cvar(cstring_t name, cstring_t value);
void test_client_stubs_set_fs_root(cstring_t root);
extern char test_console_message[MAX_CONSOLE_MESSAGE_LEN];

#define SRG_EDICTS 8      // edicts of the test game: 0 world, 1 the guest's player, 2 a walker, 3 an enemy in its fog
#define SRG_WALK 10.0f    // world units the walker moves per server frame
#define SRG_TICKS 240     // server frames played: the guest's keyframes fall about 10 s apart
#define SRG_LOSS 23       // every this many host packets one is lost on the link
#define SRG_ACK_LOSS 7    // every this many guest packets one is lost: the host then deltas against an older frame
#define SRG_MARKS 4       // ticks at which the guest's world is kept for comparison
#define SRG_SLOTS 64      // datagrams the simulated link holds between two deliveries
#define SRG_LINES 16      // lines the host keeps, as the game does: a frame it may still go by names its own

/* What the guest's client holds: the entities of its snapshot, its player state and the last console line. */
typedef struct {
    bool live[SRG_EDICTS];
    float x[SRG_EDICTS];
    int32_t stat, time;
    char print[MAX_CONSOLE_MESSAGE_LEN], line[32];
} srgWorld_t;

static char srg_lines[SRG_LINES][32]; // what a transmission says, a new line every third frame
static edict_t srg_edicts[SRG_EDICTS];
static gameClient_t srg_player;
static struct game_export srg_ge;
static srgWorld_t srg_marks[SRG_MARKS];
static uint32_t const srg_mark_ticks[SRG_MARKS] = { 50, 120, 175, 235 };

/* The LAN between the host and the guest: datagrams in flight, each machine's address. */
static struct {
    uint32_t count, sent, lost;
    NETSOURCE src[SRG_SLOTS];
    uint32_t size[SRG_SLOTS];
    uint8_t data[SRG_SLOTS][NETCHAN_DATAGRAM_SIZE];
    netadr_t host, guest;
} srg_link;

/* The replay folder is test_server_replay.c's (FS_UserPath, FS_CreateDirectoryPath): one machine's home in this
 * process, where the host records nothing (its recorder is not armed) and the guest's file goes. */
/* The map load the loading screen starts (client/cl_configstrings.c, which loads models through the renderer). */
void CL_PrepLoading(void) { cl.refresh_prepped = true; }
void CL_UpdateConfigString(uint32_t index, cstring_t olds) { (void)index; (void)olds; }
void CL_LoadNamed(uint32_t index) { cl.named[index] = false; }
/* What client/cl_main.c, the sound, music and statistics modules and common.c do here; this suite links none. */
void CL_ClearState(void) { CL_RecordStop(); memset(&cl, 0, sizeof(cl)); CL_ResetFrameHistory(); }
void CL_StatisticsEvent(statsEvent_t event) { (void)event; }
void S_StopAllSounds(void) {}
void CL_MusicReset(void) {}
void CL_ClearTEnts(void) {}
void Cmd_ExecuteString(cstring_t text) { (void)text; }
bool CL_ScreenshotReady(void) { return false; }
uint32_t FS_ListUserFiles(cstring_t rel, cstring_t ext, string_t out, uint32_t out_size) {
    (void)rel, (void)ext, (void)out_size;
    return out[0] = '\0', 0;
}
bool FS_ReplayDirectory(cstring_t dir, string_t rel, uint32_t size) { (void)dir; (void)rel; (void)size; return false; }
void FS_SavePath(cstring_t rel, string_t out, uint32_t out_size) { snprintf(out, out_size, "%s", Test_TempPath(rel)); }

static void srg_hook(NETSOURCE netsrc, int length, void const *data, netadr_t to) {
    int32_t marker = 0;
    if (length >= 4) memcpy(&marker, data, sizeof(marker));
    if (marker == -1) return; /* connectionless: the replay transfer's request, which this test does not answer */
    T_ASSERT(srg_link.count < SRG_SLOTS && length <= NETCHAN_DATAGRAM_SIZE);
    if (srg_link.count == SRG_SLOTS || length > NETCHAN_DATAGRAM_SIZE) return;
    T_ASSERT(NET_CompareAdr(&to, netsrc == NS_SERVER ? &srg_link.guest : &srg_link.host));
    srg_link.src[srg_link.count] = netsrc, srg_link.size[srg_link.count] = (uint32_t)length;
    memcpy(srg_link.data[srg_link.count++], data, (size_t)length);
}

/* Hand every datagram in flight to the other machine: the guest parses the host's, the host takes the guest's
 * acknowledgements. Every SRG_LOSS-th whole packet of the host's is lost (all of its fragments), and every
 * SRG_ACK_LOSS-th of the guest's. */
static void srg_deliver(void) {
    static uint8_t buf[MAX_MSGLEN];
    FOR_LOOP(i, srg_link.count) {
        sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf), .cursize = srg_link.size[i] };
        uint32_t sequence;
        memcpy(buf, srg_link.data[i], srg_link.size[i]);
        memcpy(&sequence, buf, sizeof(sequence));
        if (srg_link.src[i] == NS_CLIENT) {
            client_t *host = &svs.clients[0];
            if ((sequence & NETCHAN_SEQUENCE_MASK) % SRG_ACK_LOSS == 0) continue;
            if (Netchan_Process(&host->netchan, &msg)) SV_AcknowledgeFrames(host), host->lastmessage = svs.realtime;
        } else if ((sequence & NETCHAN_SEQUENCE_MASK) % SRG_LOSS == 0) {
            srg_link.lost++;
        } else if (Netchan_Process(&cls.netchan, &msg)) {
            CL_ParseServerMessage(&msg);
        }
    }
    srg_link.count = 0;
}

static cstring_t srg_line(player_t const *ps) {
    return ps->texts[PLAYERTEXT_DIALOGUE] ? ps->texts[PLAYERTEXT_DIALOGUE] : "";
}

/* The guest's client: the entities its last snapshot left in the table, its player state and its last line. */
static void srg_capture(srgWorld_t *w) {
    memset(w, 0, sizeof(*w));
    FOR_LOOP(i, cl.num_active) {
        uint32_t const n = cl.active_entities[i];
        if (n < SRG_EDICTS) w->live[n] = true, w->x[n] = cl.ents[n].current.origin.x;
    }
    w->stat = (int32_t)cl.playerstate.stats[0], w->time = cl.frame.servertime;
    snprintf(w->print, sizeof(w->print), "%s", test_console_message);
    snprintf(w->line, sizeof(w->line), "%s", srg_line(&cl.playerstate));
}

static bool srg_can_see(uint32_t player, edict_t const *ent) { return ent->s.number != 3 || player >= MAX_PLAYERS; }
static void srg_customize(uint32_t player, edict_t const *ent, entityState_t *state) { (void)player; (void)ent; (void)state; }
static uint32_t srg_datagram(edict_t *ent, uint8_t *data, uint32_t size) { (void)ent; (void)size; data[0] = data[1] = 0; return 2; }
static cstring_t srg_theme(cstring_t s) { return s; }
static void srg_write_state(edict_t *ent) { (void)ent; } /* a STATE holds no state of the test game's own */
/* Every frame the walker walks, and the guest is told which frame it is. A transmission says a new line every third. */
static void srg_run_frame(void) {
    char line[32];
    srg_edicts[2].s.origin.x += SRG_WALK;
    srg_player.ps.stats[0] = sv.framenum;
    if (sv.framenum % 3 == 0) {
        char *said = srg_lines[sv.framenum / 3 % SRG_LINES];
        snprintf(said, sizeof(srg_lines[0]), "line %u", sv.framenum);
        srg_player.ps.texts[PLAYERTEXT_DIALOGUE] = said;
    }
    snprintf(line, sizeof(line), "frame %u", sv.framenum);
    MSG_WriteByte(&sv.multicast, svc_console_print);
    MSG_WriteString(&sv.multicast, line);
    PF_Unicast(&srg_edicts[1]);
}

/* A loading screen as the server keeps it: one LAYER_LOADING frame, deflated. */
static void srg_loading(void) {
    static uint8_t raw[64], packed[128];
    uiFrame_t const none = { 0 }, frame = { .number = 1 };
    sizeBuf_t msg;
    uLongf size = sizeof(packed);
    SZ_Init(&msg, raw, sizeof(raw));
    MSG_WriteByte(&msg, LAYER_LOADING);
    MSG_WriteDeltaUIFrame(&msg, &none, &frame, true);
    MSG_WriteByte(&msg, 0);
    MSG_WriteEntityBits(&msg, 0, 0);
    T_EQ(compress(packed, &size, raw, msg.cursize), Z_OK);
    SZ_Init(&sv.loading, packed, sizeof(packed)), sv.loading.cursize = (uint32_t)size;
}

/* The host's game with the guest on the LAN (client 0), and the guest's client connected to it, the map not loaded. */
static void srg_setup(void) {
    test_client_stubs_clear_cvars();
    memset(&sv, 0, sizeof(sv)), memset(&svs, 0, sizeof(svs)), memset(&srg_link, 0, sizeof(srg_link));
    memset(srg_edicts, 0, sizeof(srg_edicts)), memset(&srg_player, 0, sizeof(srg_player));
    srg_link.host = (netadr_t){ .type = NA_IP, .ip = { 192, 168, 1, 10 }, .port = htons(6112) };
    srg_link.guest = (netadr_t){ .type = NA_IP, .ip = { 192, 168, 1, 11 }, .port = htons(6113) };
    SZ_Init(&sv.multicast, sv.multicast_buf, sizeof(sv.multicast_buf));
    srg_ge = (struct game_export){ .max_clients = 1, .max_edicts = SRG_EDICTS, .edict_size = sizeof(edict_t),
                                   .edicts = srg_edicts, .num_edicts = 5, .RunFrame = srg_run_frame,
                                   .CanSeeEntity = srg_can_see, .CustomizeEntity = srg_customize,
                                   .WriteClientDatagram = srg_datagram, .GetThemeValue = srg_theme,
                                   .WritePlayerState = srg_write_state };
    ge = &srg_ge;
    FOR_LOOP(i, 5) srg_edicts[i] = (edict_t){ .inuse = i > 0, .s = { .number = i, .model = i > 1 ? i : 0 } };
    srg_edicts[1].client = &srg_player;
    srg_edicts[3].s.origin = (vec3_t){ 500, 500, 0 };
    srg_edicts[4].s.origin = (vec3_t){ -300, 200, 0 };
    svs.initialized = true, svs.num_clients = 1;
    svs.num_client_entities = MAX_PACKET_ENTITIES * 4;
    svs.client_entities = MemAlloc(sizeof(entityState_t) * svs.num_client_entities);
    sv.baselines = MemAlloc(sizeof(entityState_t) * SRG_EDICTS);
    FOR_LOOP(i, SRG_EDICTS) sv.baselines[i] = srg_edicts[i].s;
    strlcpy(sv.configstrings[CS_WORLD], "Maps/Guest.w3m", sizeof(sv.configstrings[CS_WORLD]));
    strlcpy(sv.configstrings[CS_MODELS + 2], "Walker.mdx", sizeof(sv.configstrings[CS_MODELS + 2]));
    sv.later[CS_MODELS + 2] = true;
    entity_name_pool_prepare(sv.configstrings[CS_GENERAL], NULL);
    entity_name_slot_store(sv.configstrings[CS_GENERAL], 0, "Uther");
    entity_name_slot_store(sv.configstrings[CS_GENERAL], 1, "Foe");
    sv.state = ss_game, sv.loading_released = true;
    srg_loading();
    client_t *host = &svs.clients[0];
    *host = (client_t){ .state = cs_spawned, .lastframe = (uint32_t)-1, .edict = &srg_edicts[1], .name = "Guest" };
    host->netchan.remote_address = srg_link.guest;
    SZ_Init(&host->netchan.message, host->netchan.message_buf, MAX_MSGLEN);
    /* The guest's client: connected to the host over the LAN, nothing of the game yet. */
    CL_RecordStop(), CL_ResetFrameHistory();
    memset(&cl, 0, sizeof(cl)), test_console_message[0] = '\0';
    memset(&cls.netchan, 0, sizeof(cls.netchan));
    cls.netchan.remote_address = srg_link.host, cls.state = ca_connected;
    SZ_Init(&cls.netchan.message, cls.netchan.message_buf, MAX_MSGLEN);
    NET_SetPacketHook(srg_hook);
}

static void srg_teardown(void) {
    CL_RecordStop();
    CL_MapTransferReset();
    NET_SetPacketHook(NULL);
    SAFE_DELETE(svs.client_entities, MemFree);
    SAFE_DELETE(sv.baselines, MemFree);
    cls.state = ca_disconnected, cls.netchan.remote_address = (netadr_t){ .type = NA_LOOPBACK };
    memset(&sv, 0, sizeof(sv)), memset(&svs, 0, sizeof(svs));
}

/* The host's signon: the configstrings, the loading screen and the baselines; the guest loads the map under it. */
static void srg_signon(void) {
    client_t *host = &svs.clients[0];
    entityState_t const empty = { 0 };
    SV_WriteConfigString(&host->netchan.message, CS_MODELS + 2);
    SV_WriteConfigString(&host->netchan.message, CS_GENERAL);
    SV_SendLoadingScreen(host);
    FOR_LOOP(i, 5) {
        MSG_WriteByte(&host->netchan.message, svc_spawnbaseline);
        MSG_WriteDeltaEntity(&host->netchan.message, &empty, &sv.baselines[i], true);
    }
    Netchan_Transmit(NS_SERVER, &host->netchan);
    srg_deliver();
    T_ASSERT(cl.refresh_prepped);
}

/* Play `ticks` host frames; the guest acknowledges each packet it parsed. The guest's world is kept at the marks. In
 * every frame that arrives the guest reads the host's line, whatever frame it is told against. */
static void srg_play(uint32_t ticks) {
    FOR_LOOP(t, ticks) {
        SV_Frame(FRAMETIME);
        srg_deliver();
        if (cl.frame.serverframe == (int)sv.framenum) T_STREQ(srg_line(&cl.playerstate), srg_line(&srg_player.ps));
        MSG_WriteByte(&cls.netchan.message, clc_bad); /* a packet to acknowledge with; the host does not parse it */
        Netchan_Transmit(NS_CLIENT, &cls.netchan);
        srg_deliver();
        FOR_LOOP(m, SRG_MARKS) if (sv.framenum == srg_mark_ticks[m]) srg_capture(&srg_marks[m]);
    }
}

static cstring_t srg_last_replay(void) {
    static PATHSTR path;
    PATHSTR dir;
    FS_UserPath(BZ_REPLAY_DIR, dir, sizeof(dir));
    T_ASSERT(snprintf(path, sizeof(path), "%s/%s", dir, BZ_REPLAY_LAST) < (int)sizeof(path));
    return path;
}

static void srg_visit(replayEntry_t const *entry, uint8_t const *data, void *ctx) {
    sizeBuf_t msg = { .data = (uint8_t *)data, .maxsize = entry->size, .cursize = entry->size };
    (void)ctx;
    CL_ParseServerMessage(&msg);
}

/* A viewer: a cleared client connected to nothing applies what Replay_Seek visits for the guest's fog at `time`. */
static void srg_seek(replay_t const *rp, uint32_t time, srgWorld_t *w) {
    CL_ResetFrameHistory();
    memset(&cl, 0, sizeof(cl)), test_console_message[0] = '\0';
    cls.netchan.remote_address = (netadr_t){ .type = NA_LOOPBACK }, cls.state = ca_connected;
    T_ASSERT(Replay_Seek(rp, 0, REPLAY_VIEW_FOG, time, srg_visit, NULL) > 0);
    T_ASSERT(cl.refresh_prepped); /* the signon's loading screen loaded the map */
    srg_capture(w);
}

/* In how many places the replay's deltas tell the line `text`. */
static uint32_t srg_told(replay_t const *rp, cstring_t text) {
    uint32_t const size = (uint32_t)strlen(text) + 1;
    uint32_t told = 0;
    FOR_EACH_ARRAY(replayEntry_t, e, rp->entries) {
        if (e->type != REPLAY_REC_FRAME) continue;
        for (uint32_t i = 0; i + size <= e->size; i++) told += !memcmp(rp->data + e->offset + i, text, size);
    }
    return told;
}

TEST(server_replay_guest, the_guest_records_what_it_saw_and_its_replay_shows_it) {
    replay_t rp;
    srgWorld_t w;
    uint32_t full = 0, frames = 0;
    srg_setup();
    remove(srg_last_replay());
    srg_signon();
    srg_play(SRG_TICKS);
    T_ASSERT(srg_link.lost > 5);
    T_ASSERT(CL_RecordActive());
    T_ASSERT(!srg_marks[0].live[3] && srg_marks[0].live[2]); /* the host kept the enemy in the guest's fog */
    /* The host's replay ended with its score screen: its offer ends the guest's recording, which becomes LastReplay. */
    MSG_WriteByte(&svs.clients[0].netchan.message, svc_save_offer);
    MSG_WriteByte(&svs.clients[0].netchan.message, GAME_STORAGE_REPLAY);
    MSG_WriteString(&svs.clients[0].netchan.message, "LastReplay");
    SV_XferOffer(&svs.clients[0].netchan.message, &(xferPack_t){ .size = 64, .raw = 64, .crc = 1 });
    Netchan_Transmit(NS_SERVER, &svs.clients[0].netchan);
    srg_deliver();
    T_ASSERT(!CL_RecordActive());
    srg_play(5); /* the score screen goes on: nothing more is recorded */
    T_ASSERT(!CL_RecordActive());

    T_ASSERT(Replay_Load(&rp, srg_last_replay()));
    T_ASSERT(rp.header.flags & REPLAY_FLAG_COMPLETE);
    T_ASSERT(rp.header.flags & REPLAY_FLAG_GUEST);
    T_STREQ(rp.header.map, "Maps/Guest.w3m");
    T_EQ(rp.header.num_perspectives, 1u);
    T_EQ(rp.header.perspectives[0].player, 0u);
    T_ASSERT(rp.header.duration >= (srg_mark_ticks[SRG_MARKS - 1] - srg_mark_ticks[0]) * FRAMETIME);
    FOR_EACH_ARRAY(replayEntry_t, e, rp.entries) {
        if (e->type == REPLAY_REC_FRAME || e->type == REPLAY_REC_KEYFRAME) frames++, full += e->view != REPLAY_VIEW_FOG;
        T_EQ(e->perspective, 0u);
    }
    T_ASSERT(frames > SRG_TICKS / 2);
    T_EQ(full, 0u); /* the guest's client never saw more than its fog */
    /* Forward, back, then forward again: each seek decodes to what the guest's client held then. */
    uint32_t const order[] = { 1, 0, 3, 2 };
    FOR_LOOP(k, SRG_MARKS) {
        srgWorld_t const *want = &srg_marks[order[k]];
        srg_seek(&rp, (uint32_t)want->time, &w);
        T_EQ(w.time, want->time);
        T_EQ(w.stat, want->stat);
        T_STREQ(w.print, want->print);
        T_STREQ(w.line, want->line); /* the lines changed between two keyframes too */
        T_ASSERT(srg_told(&rp, want->line) <= 1); /* told once, not in each of the frames it lasts */
        FOR_LOOP(i, SRG_EDICTS) {
            T_EQ(w.live[i], want->live[i]);
            if (w.live[i]) T_FEQ(w.x[i], want->x[i], 0.001f);
        }
        T_ASSERT(!w.live[3]); /* the guest's fog: the enemy the host never sent it is not in its replay */
        /* The strings as the host sent them. The client keeps a pool's names apart by NULs, and the recorded string ended
         * at the first of them: a replay showed one name of eight. */
        T_STREQ(cl.configstrings[CS_GENERAL], "Uther");
        T_STREQ(cl.configstrings[CS_GENERAL] + ENT_NAME_SLOT_SIZE, "Foe");
        T_STREQ(cl.configstrings[CS_MODELS + 2], "Walker.mdx");
        T_ASSERT(cl.later[CS_MODELS + 2] && !cl.later[CS_GENERAL]);
    }
    Replay_Free(&rp);
    srg_teardown();
}

/* The host's option: with Record Replays off (sv_replay 0) the guest records nothing either. */
TEST(server_replay_guest, replays_off_records_nothing_on_the_guest) {
    FILE *f;
    srg_setup();
    test_client_stubs_set_cvar("sv_replay", "0");
    remove(srg_last_replay());
    srg_signon();
    srg_play(20);
    T_ASSERT(!CL_RecordActive());
    srg_teardown();
    T_ASSERT(!(f = fopen(srg_last_replay(), "rb")));
    if (f) fclose(f);
}

/* A guest that leaves the game before its end keeps what it recorded: leaving clears the client (CL_ClearState). */
TEST(server_replay_guest, a_guest_leaving_early_keeps_its_replay) {
    replay_t rp;
    srg_setup();
    remove(srg_last_replay());
    srg_signon();
    srg_play(30);
    T_ASSERT(CL_RecordActive());
    CL_RecordStop(); /* what CL_ClearState does first */
    T_ASSERT(Replay_Load(&rp, srg_last_replay()));
    T_ASSERT((rp.header.flags & (REPLAY_FLAG_COMPLETE | REPLAY_FLAG_GUEST)) == (REPLAY_FLAG_COMPLETE | REPLAY_FLAG_GUEST));
    T_ASSERT(rp.header.duration >= 20 * FRAMETIME);
    Replay_Free(&rp);
    srg_teardown();
}

static void srg_run_silent_frame(void) { srg_player.ps.texts[PLAYERTEXT_DIALOGUE] = ""; }

/* A full snapshot leaves an empty text out, so the client has none after it. The recorder read through that NULL when
 * the snapshot before still had a line. */
TEST(server_replay_guest, a_full_snapshot_after_the_last_line_is_recorded) {
    replay_t rp;
    uint32_t frames = 0;
    srg_setup();
    remove(srg_last_replay());
    srg_signon();
    srg_play(30);
    T_ASSERT(*srg_line(&cl.playerstate));
    srg_ge.RunFrame = srg_run_silent_frame;
    svs.clients[0].lastframe = (uint32_t)-1; /* the guest asked for it ("nodelta") */
    srg_play(5);
    T_ASSERT(!*srg_line(&cl.playerstate));
    CL_RecordStop();
    T_ASSERT(Replay_Load(&rp, srg_last_replay()));
    FOR_EACH_ARRAY(replayEntry_t, e, rp.entries)
        frames += e->type == REPLAY_REC_FRAME || e->type == REPLAY_REC_KEYFRAME;
    T_ASSERT(frames > 30);
    Replay_Free(&rp);
    srg_teardown();
}

/* A snapshot's player part ends its game datagram. No host leaves it out; one without it was recorded with the length
 * the snapshot before had, bytes from behind the message among them. */
TEST(server_replay_guest, a_snapshot_without_its_player_is_not_recorded) {
    uint8_t data[64];
    sizeBuf_t msg;
    replay_t rp;
    uint32_t recorded = 0;
    srg_setup();
    remove(srg_last_replay());
    srg_signon();
    srg_play(30);
    uint32_t const time = (uint32_t)cl.frame.servertime + FRAMETIME;
    SZ_Init(&msg, data, sizeof(data));
    MSG_WriteByte(&msg, svc_frame);
    MSG_WriteLong(&msg, cl.frame.serverframe + 1);
    MSG_WriteLong(&msg, time);
    MSG_WriteLong(&msg, -1);
    MSG_WriteShort(&msg, 0); /* an empty game datagram */
    MSG_WriteByte(&msg, svc_packetentities);
    MSG_WriteEntityBits(&msg, 0, 0);
    CL_ParseServerMessage(&msg);
    T_EQ(cl.frame.servertime, time); /* the client takes it */
    CL_RecordStop();
    T_ASSERT(Replay_Load(&rp, srg_last_replay()));
    FOR_EACH_ARRAY(replayEntry_t, e, rp.entries)
        recorded += e->time == time && (e->type == REPLAY_REC_FRAME || e->type == REPLAY_REC_KEYFRAME);
    T_EQ(recorded, 0u);
    Replay_Free(&rp);
    srg_teardown();
}

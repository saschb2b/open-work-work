/* test_server_replay.c — the replay recorder and reader (docs/architecture/replays.md). A game runs through the real
 * server frame (SV_Frame) with one playing client while the recorder writes its replay; the client's own stream is
 * decoded alongside. The replay, loaded and seeked to a time, must decode to what the client held at that time, its
 * full view must hold what the player's fog hid, and a recording cut off by a crash must still load to its last
 * keyframe. */
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>

#include "test.h"
#include "common/shared.h"
#include "../../../common/net.h"
#include "server/server.h"

void test_client_stubs_clear_cvars(void);

#define SRP_EDICTS 8      // edicts of the test game: 0 world, 1 the player, 2 a walker, 3 a hidden one, 4 scenery
#define SRP_WALK 10.0f    // world units the walker moves per server frame
#define SRP_TICKS 260     // server frames run: keyframes at 0.3 s, 10.3 s and 20.3 s of game time
#define SRP_MARKS 4       // ticks at which the live client's world is kept for comparison
#define SRP_SOUND 25      // server frames between two sounds: some between any two marks

/* What a client holds after parsing a stream: entities, player state and the last console line. */
typedef struct {
    entityState_t ent[SRP_EDICTS], base[SRP_EDICTS];
    bool live[SRP_EDICTS];
    player_t ps;
    uint32_t time, frames, prints, sounds, bad, loading; /* loading: bytes of the loading screen received */
    char print[64];
} srpWorld_t;

static edict_t srp_edicts[SRP_EDICTS];
static gameClient_t srp_player;
static struct game_export srp_ge;
static srpWorld_t srp_live;
static uint32_t const srp_mark_ticks[SRP_MARKS] = { 60, 130, 205, 255 };
static uint8_t srp_loading[MAX_MSGLEN / 2 + 100]; /* a loading screen larger than one signon record */
static srpWorld_t srp_marks[SRP_MARKS];

/* The replay directory of these tests (FS_UserPath and FS_CreateDirectoryPath live in common.c, not linked here). */
void FS_UserPath(cstring_t rel, string_t out, uint32_t out_size) { snprintf(out, out_size, "%s/%s", Test_TempPath("replay-home"), rel); }
bool FS_CreateDirectoryPath(cstring_t dir) { /* every folder of the path, as common.c's (replays/Autosaved/Custom) */
    PATHSTR part;
    mkdir(Test_TempPath("replay-home"), 0755);
    for (cstring_t p = strchr(dir + 1, '/'); p; p = strchr(p + 1, '/'))
        snprintf(part, sizeof(part), "%.*s", (int)(p - dir), dir), mkdir(part, 0755);
    return !mkdir(dir, 0755) || errno == EEXIST;
}

/* The client's stream and the replay's payloads hold only these messages in this game. */
static void srp_parse(srpWorld_t *w, uint8_t const *data, uint32_t size) {
    sizeBuf_t msg = { .data = (uint8_t *)data, .maxsize = size, .cursize = size };
    uint32_t bits;
    int op, n;
    while (msg.readcount < msg.cursize && (op = MSG_ReadByte(&msg)) > 0) {
        switch (op) {
        case svc_nop: break;
        case svc_configstring: MSG_ReadShort(&msg); MSG_ReadString2(&msg); break;
        case svc_console_print: snprintf(w->print, sizeof(w->print), "%s", MSG_ReadString2(&msg)); w->prints++; break;
        case svc_sound:
            if (MSG_ReadByte(&msg)) { w->bad = 4000; return; } /* the test game's have no field but their index */
            MSG_ReadShort(&msg), w->sounds++;
            break;
        case svc_loading_screen:
            MSG_ReadLong(&msg), MSG_ReadLong(&msg), n = MSG_ReadLong(&msg);
            if (n < 0 || msg.readcount + (uint32_t)n > msg.cursize) { w->bad = 3000; return; }
            msg.readcount += (uint32_t)n, w->loading += (uint32_t)n;
            break;
        case svc_spawnbaseline:
            n = MSG_ReadEntityBits(&msg, &bits);
            MSG_ReadDeltaEntity(&msg, &w->base[n], n, bits);
            break;
        case svc_frame:
            MSG_ReadLong(&msg), w->time = (uint32_t)MSG_ReadLong(&msg);
            if (MSG_ReadLong(&msg) == -1) memset(w->live, 0, sizeof(w->live)); /* a full snapshot starts empty */
            MSG_ReadShort(&msg); /* the test game's datagram: an empty header */
            w->frames++;
            break;
        case svc_playerinfo:
            n = MSG_ReadPlayerBits(&msg, &bits);
            MSG_ReadDeltaPlayerState(&msg, &w->ps, n, bits);
            break;
        case svc_packetentities:
            while ((n = MSG_ReadEntityBits(&msg, &bits)) || bits) {
                if (n >= SRP_EDICTS) { w->bad = 1000 + n; return; }
                if (bits & (1u << U_REMOVE)) { w->live[n] = false; continue; }
                entityState_t s = w->live[n] ? w->ent[n] : w->base[n];
                MSG_ReadDeltaEntity(&msg, &s, n, bits);
                w->ent[n] = s, w->live[n] = true;
            }
            break;
        default: w->bad = (uint32_t)op; return;
        }
    }
}

static void srp_visit(replayEntry_t const *entry, uint8_t const *data, void *ctx) {
    srpWorld_t *w = ctx;
    uint32_t const frames = w->frames;
    srp_parse(w, data, entry->size);
    if (entry->type == REPLAY_REC_EVENTS && w->frames != frames) w->bad = 2000; /* snapshots are cut out of events */
}

/* The client end of the player's loopback netchan, which carries the stream without a header. */
static void srp_hook(NETSOURCE netsrc, int length, void const *data, netadr_t to) {
    if (netsrc == NS_SERVER && to.type == NA_LOOPBACK) srp_parse(&srp_live, data, (uint32_t)length);
}

/* Fog: the player never sees entity 3; the observer of the full view sees everything. */
static bool srp_can_see(uint32_t player, edict_t const *ent) { return ent->s.number != 3 || player >= MAX_PLAYERS; }
static void srp_customize(uint32_t player, edict_t const *ent, entityState_t *state) { (void)player; (void)ent; (void)state; }
static uint32_t srp_datagram(edict_t *ent, uint8_t *data, uint32_t size) { (void)ent; (void)size; data[0] = data[1] = 0; return 2; }
static cstring_t srp_theme(cstring_t s) { return s; }
static void srp_write_state(edict_t *ent) { (void)ent; } /* a STATE holds no state of the test game's own */
/* Every frame the walker walks, and the player's client is told which frame it is: an event of the replay. Every few
 * seconds it hears a line of a campaign, which is sent at once, ahead of the frame's snapshot (CHAN_RELIABLE). */
static void srp_run_frame(void) {
    char line[32];
    srp_edicts[2].s.origin.x += SRP_WALK;
    srp_player.ps.stats[0] = sv.framenum;
    snprintf(line, sizeof(line), "frame %u", sv.framenum);
    MSG_WriteByte(&sv.multicast, svc_console_print);
    MSG_WriteString(&sv.multicast, line);
    PF_Unicast(&srp_edicts[1]);
    if (sv.framenum % SRP_SOUND) return;
    SV_StartSound(NULL, &srp_edicts[1], CHAN_OWNER | CHAN_RELIABLE, 1, DEFAULT_SOUND_PACKET_VOLUME,
                  DEFAULT_SOUND_PACKET_ATTENUATION, 0.0f);
}

static void srp_setup(void) {
    test_client_stubs_clear_cvars();
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    memset(srp_edicts, 0, sizeof(srp_edicts)); memset(&srp_player, 0, sizeof(srp_player));
    memset(&srp_live, 0, sizeof(srp_live));
    SZ_Init(&sv.multicast, sv.multicast_buf, sizeof(sv.multicast_buf));
    srp_ge = (struct game_export){ .max_clients = 1, .max_edicts = SRP_EDICTS, .edict_size = sizeof(edict_t),
                                   .edicts = srp_edicts, .num_edicts = 5, .RunFrame = srp_run_frame,
                                   .CanSeeEntity = srp_can_see, .CustomizeEntity = srp_customize,
                                   .WriteClientDatagram = srp_datagram, .GetThemeValue = srp_theme,
                                   .WritePlayerState = srp_write_state };
    ge = &srp_ge;
    FOR_LOOP(i, 5) srp_edicts[i] = (edict_t){ .inuse = i > 0, .s = { .number = i, .model = i > 1 ? i : 0 } };
    srp_edicts[1].client = &srp_player;
    srp_edicts[3].s.origin = (vec3_t){ 500, 500, 0 };
    srp_edicts[4].s.origin = (vec3_t){ -300, 200, 0 };
    svs.initialized = true, svs.num_clients = 1;
    svs.num_client_entities = MAX_PACKET_ENTITIES * 4;
    svs.client_entities = MemAlloc(sizeof(entityState_t) * svs.num_client_entities);
    strlcpy(sv.configstrings[CS_WORLD], "Maps/Replay.w3m", sizeof(sv.configstrings[CS_WORLD]));
    sv.state = ss_game, sv.loading_released = true;
    SZ_Init(&sv.loading, srp_loading, sizeof(srp_loading)), sv.loading.cursize = sizeof(srp_loading);
    client_t *cl = &svs.clients[0];
    *cl = (client_t){ .state = cs_spawned, .lastframe = (uint32_t)-1, .edict = &srp_edicts[1], .name = "Tester" };
    cl->netchan.remote_address.type = NA_LOOPBACK;
    SZ_Init(&cl->netchan.message, cl->netchan.message_buf, MAX_MSGLEN);
    NET_SetPacketHook(srp_hook);
    SV_ReplayArm(); /* as SV_Map does at the start of every game */
}

static void srp_teardown(void) {
    SV_ReplayStop();
    NET_SetPacketHook(NULL);
    SAFE_DELETE(svs.client_entities, MemFree);
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
}

/* Run the game for `ticks` server frames, keeping the client's world at the marked ticks. */
static void srp_play(uint32_t ticks) {
    FOR_LOOP(t, ticks) {
        SV_Frame(FRAMETIME);
        FOR_LOOP(m, SRP_MARKS) if (sv.framenum == srp_mark_ticks[m]) srp_marks[m] = srp_live;
    }
}

static void srp_expect_same(srpWorld_t const *got, srpWorld_t const *want) {
    T_EQ(got->bad, 0u);
    T_EQ(got->time, want->time);
    T_STREQ(got->print, want->print);
    T_EQ(got->ps.stats[0], want->ps.stats[0]);
    FOR_LOOP(i, SRP_EDICTS) {
        T_EQ(got->live[i], want->live[i]);
        if (got->live[i] && want->live[i]) {
            T_FEQ(got->ent[i].origin.x, want->ent[i].origin.x, 0.001f);
            T_EQ(got->ent[i].model, want->ent[i].model);
        }
    }
}

/* A file in the tests' replay folder; the temporary folder's path is short, so it always fits. */
static cstring_t srp_replay_path(cstring_t name) {
    static PATHSTR path;
    PATHSTR dir;
    FS_UserPath(BZ_REPLAY_DIR, dir, sizeof(dir));
    T_ASSERT(snprintf(path, sizeof(path), "%s/%s", dir, name) < (int)sizeof(path));
    return path;
}

TEST(server_replay, recorded_game_seeks_to_what_the_client_held) {
    replay_t rp;
    srpWorld_t w;
    srp_setup();
    remove(srp_replay_path(BZ_REPLAY_LAST));
    srp_play(SRP_TICKS);
    T_ASSERT(SV_ReplayRecording());
    T_ASSERT(srp_live.frames > SRP_TICKS - 5);
    T_EQ(srp_live.bad, 0u);
    srp_teardown();

    T_ASSERT(Replay_Load(&rp, srp_replay_path(BZ_REPLAY_LAST)));
    T_EQ(rp.header.version, (uint32_t)BZ_REPLAY_VERSION);
    T_EQ(rp.header.protocol, (uint32_t)BZ_PROTOCOL_VERSION);
    T_ASSERT(rp.header.flags & REPLAY_FLAG_COMPLETE);
    T_STREQ(rp.header.map, "Maps/Replay.w3m");
    T_EQ(rp.header.num_players, 0u); /* a game started without a lobby lists no lobby rows */
    T_EQ(rp.header.num_perspectives, 1u);
    T_EQ(rp.header.perspectives[0].player, 0u);
    T_STREQ(rp.header.perspectives[0].name, "Tester");
    /* The tap goes on in the first frame's send, so the file starts at the second frame. */
    T_EQ(rp.header.ticks, SRP_TICKS - 1u);
    T_EQ(rp.header.start, 2u * FRAMETIME);
    T_EQ(rp.header.duration, (rp.header.ticks - 1) * FRAMETIME);

    /* Forward, back, then forward again: each seek decodes from a cleared client to the client's world then. */
    uint32_t const order[] = { 1, 0, 3, 2 };
    FOR_LOOP(k, 4) {
        srpWorld_t const *want = &srp_marks[order[k]];
        memset(&w, 0, sizeof(w));
        T_ASSERT(Replay_Seek(&rp, 0, REPLAY_VIEW_FOG, want->time, srp_visit, &w) > 0);
        srp_expect_same(&w, want);
        T_ASSERT(!w.live[3]); /* the player's fog */
        T_EQ(w.loading, (uint32_t)sizeof(srp_loading)); /* the signon carries the whole loading screen */
    }
    /* A seek decodes only from the latest keyframe: 25.5 s in, at most one keyframe interval of snapshots. */
    memset(&w, 0, sizeof(w));
    Replay_Seek(&rp, 0, REPLAY_VIEW_FOG, srp_marks[3].time, srp_visit, &w);
    T_ASSERT(w.frames > 0 && w.frames <= BZ_REPLAY_KEYFRAME_MSEC / FRAMETIME);
    /* Playing on from a seek reaches the same world as the client. */
    memset(&w, 0, sizeof(w));
    uint32_t cursor = Replay_Seek(&rp, 0, REPLAY_VIEW_FOG, srp_marks[0].time, srp_visit, &w), passed = w.sounds;
    Replay_Advance(&rp, cursor, 0, REPLAY_VIEW_FOG, srp_marks[2].time, srp_visit, &w);
    srp_expect_same(&w, &srp_marks[2]);
    /* Each sound starts as often as the client started it, once (#2926). */
    T_ASSERT(srp_marks[2].sounds > srp_marks[0].sounds);
    T_EQ(w.sounds - passed, srp_marks[2].sounds - srp_marks[0].sounds);
    /* The full view shows what the fog hid, with the same events and player state. */
    memset(&w, 0, sizeof(w));
    Replay_Seek(&rp, 0, REPLAY_VIEW_FULL, srp_marks[1].time, srp_visit, &w);
    T_EQ(w.bad, 0u);
    T_ASSERT(w.live[3]);
    T_FEQ(w.ent[2].origin.x, srp_marks[1].ent[2].origin.x, 0.001f);
    T_STREQ(w.print, srp_marks[1].print);
    /* No perspective 1, and nothing before the player began. */
    memset(&w, 0, sizeof(w));
    T_EQ(Replay_Seek(&rp, 1, REPLAY_VIEW_FOG, srp_marks[1].time, srp_visit, &w), 0u);
    Replay_Free(&rp);
}

/* In how many of a replay's records of one type a text stands. */
static uint32_t srp_records_with(replay_t const *rp, replayRecord_t type, cstring_t text) {
    uint32_t const size = (uint32_t)strlen(text) + 1;
    uint32_t found = 0;
    FOR_EACH_ARRAY(replayEntry_t, e, rp->entries) {
        bool here = false;
        for (uint32_t i = 0; e->type == type && i + size <= e->size; i++) here |= !memcmp(rp->data + e->offset + i, text, size);
        found += here;
    }
    return found;
}

/* A map's names stand in the signon alone. A begin and a state, which a reader applies after it, hold what was set
 * since: each player's begin repeated the whole table, and a game names all that its map can bring (#2207). */
TEST(server_replay, a_begin_and_a_state_hold_only_what_was_set_since_the_signon) {
    replay_t rp;
    srp_setup();
    strlcpy(sv.configstrings[CS_MODELS + 1], "Named.mdx", sizeof(sv.configstrings[0]));
    sv.syncstrings[CS_MODELS + 1] = sv.later[CS_MODELS + 1] = true;
    srp_play(50);
    SV_SetConfigString(CS_MODELS + 2, "Script.mdx", sizeof("Script.mdx"));
    srp_play(60); /* past the keyframe at 10.3 s */
    srp_teardown();

    T_ASSERT(Replay_Load(&rp, srp_replay_path(BZ_REPLAY_LAST)));
    T_EQ(srp_records_with(&rp, REPLAY_REC_SIGNON, "Named.mdx"), 1u);
    T_EQ(srp_records_with(&rp, REPLAY_REC_BEGIN, "Named.mdx"), 0u);
    T_EQ(srp_records_with(&rp, REPLAY_REC_BEGIN, "Maps/Replay.w3m"), 1u);
    T_EQ(srp_records_with(&rp, REPLAY_REC_STATE, "Named.mdx"), 0u);
    T_EQ(srp_records_with(&rp, REPLAY_REC_STATE, "Script.mdx"), 1u);
    Replay_Free(&rp);
}

/* The game crashed: the file was never closed. It loads to its last flush (each keyframe) and seeks there. */
TEST(server_replay, recording_cut_off_by_a_crash_loads_to_its_last_keyframe) {
    replay_t rp;
    srpWorld_t w;
    srp_setup();
    srp_play(150); /* keyframes at 0.3 s and 10.3 s, each followed by a flush */
    /* A completed disk write defines the crash point. Join without flushing, finishing or closing the stream. */
    replayWriter_t *writer = SV_ReplayRecording();
    T_NOT_NULL(writer);
    if (writer) Replay_DrainOutput(writer);
    FILE *in = fopen(srp_replay_path(BZ_REPLAY_LAST ".part"), "rb"), *out = fopen(srp_replay_path("Crashed.owr"), "wb");
    T_ASSERT(in && out);
    for (int c; in && out && (c = fgetc(in)) != EOF;) fputc(c, out);
    if (in) fclose(in);
    if (out) fclose(out);
    srp_teardown();

    T_ASSERT(Replay_Load(&rp, srp_replay_path("Crashed.owr")));
    T_ASSERT(!(rp.header.flags & REPLAY_FLAG_COMPLETE));
    T_ASSERT(rp.header.duration >= BZ_REPLAY_KEYFRAME_MSEC);
    uint32_t keys[REPLAY_NUM_VIEWS] = { 0 };
    FOR_EACH_ARRAY(replayEntry_t, e, rp.entries)
        if (e->type == REPLAY_REC_KEYFRAME && e->view < REPLAY_NUM_VIEWS) keys[e->view]++;
    T_EQ(keys[REPLAY_VIEW_FOG], 2u);
    T_EQ(keys[REPLAY_VIEW_FULL], 2u);
    memset(&w, 0, sizeof(w));
    T_ASSERT(Replay_Seek(&rp, 0, REPLAY_VIEW_FOG, srp_marks[0].time, srp_visit, &w) > 0);
    srp_expect_same(&w, &srp_marks[0]);
    Replay_Free(&rp);
}

/* Another format version is refused, not misread. */
TEST(server_replay, other_format_version_is_refused) {
    replayHeader_t hdr = { .version = BZ_REPLAY_VERSION + 1, .protocol = BZ_PROTOCOL_VERSION };
    replayWriter_t wr;
    replay_t rp;
    PATHSTR path, dir;
    FS_UserPath(BZ_REPLAY_DIR, dir, sizeof(dir));
    FS_CreateDirectoryPath(dir);
    snprintf(path, sizeof(path), "%s", srp_replay_path("Future.owr"));
    T_ASSERT(Replay_Create(&wr, path, &hdr));
    T_ASSERT(Replay_Close(&wr, &hdr));
    T_ASSERT(!Replay_ReadHeader(path, &hdr));
    T_ASSERT(!Replay_Load(&rp, path));
}

/* test_client_replay.c — replay playback in the client (client/cl_replay.c, docs/architecture/replays.md). A replay
 * of two watched players is written as the server's recorder writes one, played through the real parser, and checked
 * at each time against what its records say: the first player from the start, speed, the end, a seek back that
 * clears what came later, full vision, and a player who joined late. */
#include <math.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define tcr_mkdir(dir) _mkdir(dir)
#else
#define tcr_mkdir(dir) mkdir(dir, 0755)
#endif

#include "test.h"
#include "../../../client/client.h"
#include "../../../client/cl_replay.h"
#include "../../../client/cl_statistics.h"

#define TCR_TICKS 20      // server frames recorded, 100 ms apart from 100 ms on
#define TCR_LATE_TICK 5   // the frame the second player begins at
#define TCR_NAME_TICK 12  // the frame CS_NAME changes from "Begin" to "Late"
#define TCR_KEY_TICKS 10  // frames between keyframes after a perspective's first

extern uint32_t test_sound_packets; /* test_client_stubs.c */
extern char test_console_message[MAX_CONSOLE_MESSAGE_LEN];

static unsigned replay_starts;
void CL_StatisticsEvent(statsEvent_t event) {
    if (event == STATS_REPLAY) replay_starts++;
}
static uint32_t tcr_stops;

/* What client/cl_main.c and the sound and music modules do here; test-core links neither. */
void CL_ClearState(void) { memset(&cl, 0, sizeof(cl)); CL_ResetFrameHistory(); }
void CL_MusicReset(void) {}
void CL_ClearTEnts(void) {}
void S_StopAllSounds(void) { tcr_stops++; }
bool SV_IsActive(void) { return false; }
void Cmd_ExecuteString(cstring_t text) { (void)text; }
void FS_UserPath(cstring_t rel, string_t out, uint32_t out_size) {
    snprintf(out, out_size, "%s/%s", Test_TempPath("replay-home"), rel);
}
/* A guest's recorder makes its folder (common/replay_record.c); no game here records. */
bool FS_CreateDirectoryPath(cstring_t dir) { return !tcr_mkdir(dir); }
/* common.c's listing (tested in test_menu_view_replay.c): what the client asked for, and one name. */
char tcr_listed[64]; /* also test_client_replay_folders.c */
uint32_t FS_ListUserFiles(cstring_t rel, cstring_t ext, string_t out, uint32_t out_size) {
    snprintf(tcr_listed, sizeof(tcr_listed), "%s *%s", rel, ext);
    return snprintf(out, out_size, "Named Game%c", 0) > 0;
}

static void tcr_configstring(sizeBuf_t *msg, uint32_t index, cstring_t value) {
    MSG_WriteByte(msg, svc_configstring), MSG_WriteShort(msg, (int)index), MSG_WriteString(msg, value);
}

/* One view's snapshot at frame t: entity 5 walks (player 1's a thousand units away), entity 6 only in full vision. */
static void tcr_frame(replayWriter_t *w, uint32_t p, uint32_t v, uint32_t t, bool key) {
    uint8_t buf[512];
    sizeBuf_t msg;
    player_t const none = { 0 }, ps = { .number = p, .stats = { [0] = t } };
    player_t const old = { .number = p, .stats = { [0] = t - 1 } };
    entityState_t const empty = { 0 };
    SZ_Init(&msg, buf, sizeof(buf));
    MSG_WriteByte(&msg, svc_frame), MSG_WriteLong(&msg, (int)t), MSG_WriteLong(&msg, (int)(t * 100));
    MSG_WriteLong(&msg, key ? -1 : (int)t - 1), MSG_WriteShort(&msg, 0);
    MSG_WriteByte(&msg, svc_playerinfo), MSG_WriteDeltaPlayerState(&msg, key ? &none : &old, &ps);
    MSG_WriteByte(&msg, svc_packetentities);
    entityState_t const walker = { .number = 5, .model = 1, .origin = { t * 10.0f + p * 1000.0f, 0, 0 } };
    entityState_t const hidden = { .number = 6, .model = 1, .origin = { 50, 50, 0 } };
    MSG_WriteDeltaEntity(&msg, &empty, &walker, true);
    if (v == REPLAY_VIEW_FULL) MSG_WriteDeltaEntity(&msg, &empty, &hidden, true);
    MSG_WriteEntityBits(&msg, 0, 0);
    Replay_Write(w, key ? REPLAY_REC_KEYFRAME : REPLAY_REC_FRAME, p, v, msg.data, msg.cursize);
}

static void tcr_begin(replayWriter_t *w, uint32_t p) {
    uint8_t buf[256];
    sizeBuf_t msg;
    SZ_Init(&msg, buf, sizeof(buf));
    tcr_configstring(&msg, CS_WORLD, "Maps/Replay.w3m"), tcr_configstring(&msg, CS_SOUNDS + 1, "Step.wav");
    tcr_configstring(&msg, CS_NAME, "Begin");
    Replay_Write(w, REPLAY_REC_BEGIN, p, 0, msg.data, msg.cursize);
}

/* Each frame the player is told which it is, and hears a step. */
static void tcr_events(replayWriter_t *w, uint32_t p, uint32_t t) {
    uint8_t buf[256];
    char line[32];
    sizeBuf_t msg;
    SZ_Init(&msg, buf, sizeof(buf));
    snprintf(line, sizeof(line), "player %u frame %u", p + 1, t);
    MSG_WriteByte(&msg, svc_console_print), MSG_WriteString(&msg, line);
    MSG_WriteByte(&msg, svc_sound), MSG_WriteByte(&msg, 0), MSG_WriteShort(&msg, 1);
    if (t == TCR_NAME_TICK) tcr_configstring(&msg, CS_NAME, "Late");
    Replay_Write(w, REPLAY_REC_EVENTS, p, 0, msg.data, msg.cursize);
}

/* A replay of two players' TCR_TICKS frames; also test_client_replay_folders.c's. */
cstring_t tcr_write(void) {
    static PATHSTR path;
    replayHeader_t hdr = { .version = BZ_REPLAY_VERSION, .protocol = BZ_PROTOCOL_VERSION, .flags = REPLAY_FLAG_COMPLETE,
                           .start = 100, .duration = (TCR_TICKS - 1) * 100, .ticks = TCR_TICKS, .num_perspectives = 2,
                           .map = "Maps/Replay.w3m",
                           .perspectives = { { .player = 0, .name = "Alice" }, { .player = 1, .name = "Bob" } } };
    uint8_t buf[256];
    sizeBuf_t msg;
    replayWriter_t w;
    snprintf(path, sizeof(path), "%s", Test_TempPath("playback.owr"));
    T_ASSERT(Replay_Create(&w, path, &hdr));
    SZ_Init(&msg, buf, sizeof(buf));
    tcr_configstring(&msg, CS_WORLD, "Maps/Replay.w3m");
    Replay_Write(&w, REPLAY_REC_SIGNON, 0, 0, msg.data, msg.cursize);
    for (uint32_t t = 1; t <= TCR_TICKS; t++) {
        uint32_t const tick[2] = { t * 100, t };
        Replay_Write(&w, REPLAY_REC_TICK, 0, 0, tick, sizeof(tick));
        FOR_LOOP(p, 2) {
            uint32_t const first = p ? TCR_LATE_TICK : 1;
            if (t < first) continue;
            if (t == first) tcr_begin(&w, p);
            tcr_events(&w, p, t);
            FOR_LOOP(v, REPLAY_NUM_VIEWS) tcr_frame(&w, p, v, t, (t - first) % TCR_KEY_TICKS == 0);
        }
    }
    T_ASSERT(Replay_Close(&w, &hdr));
    return path;
}

/* Start a replay and let the map "load": the client registers it under the loading screen in the game. */
static void tcr_start(void) {
    CL_ReplayStop();
    T_ASSERT(CL_ReplayStart(tcr_write()));
    T_EQ(cls.state, ca_connected);
    T_STREQ(cl.configstrings[CS_WORLD], "Maps/Replay.w3m");
    T_ASSERT(cl.precache_ready);
    T_ASSERT(!cl.frame.valid); /* no snapshot before the map is in */
    cl.refresh_prepped = true;
    CL_ReplayFrame(16);
}

static bool tcr_walker_at(float x) {
    return cl.ents[5].current.model && fabsf(cl.ents[5].current.origin.x - x) < 0.01f;
}

TEST(replay_playback, plays_the_first_player_from_the_start_to_the_end) {
    replay_starts = 0;
    tcr_start();
    T_EQ(cls.state, ca_active);
    T_EQ(cl_replay.time, 100u);
    T_ASSERT(tcr_walker_at(10));
    T_ASSERT(!cl.ents[6].current.model); /* the player's fog */
    T_STREQ(test_console_message, "player 1 frame 1");
    FOR_LOOP(i, 5) CL_ReplayFrame(100);
    T_EQ(cl_replay.time, 600u);
    T_EQ(cl.time, 600u); /* the replay clock is the game clock */
    T_ASSERT(tcr_walker_at(60));
    T_EQ(cl.playerstate.stats[0], 6u);
    T_STREQ(test_console_message, "player 1 frame 6");
    cl_replay.speed = CL_REPLAY_NUM_SPEEDS - 1; /* 8x: 800 game ms per 100 ms */
    CL_ReplayFrame(100);
    T_EQ(cl_replay.time, 1400u);
    T_ASSERT(tcr_walker_at(140));
    cl_replay.speed = 0, cl_replay.paused = false; /* 0.5x: half a millisecond is carried */
    CL_ReplayFrame(3), CL_ReplayFrame(3);
    T_EQ(cl_replay.time, 1403u);
    cl_replay.speed = CL_REPLAY_NUM_SPEEDS - 1;
    FOR_LOOP(i, 10) CL_ReplayFrame(100);
    T_EQ(cl_replay.time, CL_ReplayEnd());
    T_ASSERT(cl_replay.paused); /* it stops, paused, at the last frame */
    T_ASSERT(tcr_walker_at(TCR_TICKS * 10.0f));
    T_STREQ(cl.configstrings[CS_NAME], "Late");
    T_EQ(replay_starts, 1u);
    CL_ReplayStop();
    T_ASSERT(!CL_ReplayActive());
}

TEST(replay_playback, seeking_back_shows_that_time_without_what_came_later_or_its_sounds) {
    tcr_start();
    FOR_LOOP(i, 14) CL_ReplayFrame(100);
    T_STREQ(cl.configstrings[CS_NAME], "Late");
    uint32_t const sounds = test_sound_packets, stops = tcr_stops;
    CL_ReplaySeek(800);
    T_EQ(test_sound_packets, sounds); /* the seek passed seven steps and played none */
    T_ASSERT(tcr_stops > stops);      /* and what played before it stopped */
    T_EQ(cl_replay.time, 800u);
    T_ASSERT(tcr_walker_at(80));
    T_EQ(cl.playerstate.stats[0], 8u);
    T_STREQ(cl.configstrings[CS_NAME], "Begin");
    T_STREQ(test_console_message, "player 1 frame 8");
    CL_ReplayFrame(100); /* and plays on from there, with sound */
    T_ASSERT(tcr_walker_at(90));
    T_EQ(test_sound_packets, sounds + 1);
    CL_ReplaySeek(1600); /* ahead, past the keyframe at 1.1 s */
    T_ASSERT(tcr_walker_at(160));
    T_EQ(cl.playerstate.stats[0], 16u);
    CL_ReplayStop();
}

TEST(replay_playback, full_vision_and_a_player_who_joined_late) {
    tcr_start();
    FOR_LOOP(i, 2) CL_ReplayFrame(100);
    T_EQ(CL_ReplayViewFlags(), 0u);
    T_ASSERT(CL_ReplaySetView(0, REPLAY_VIEW_FULL));
    T_EQ(cl_replay.time, 300u);
    T_ASSERT(cl.ents[6].current.model); /* what fog hid */
    T_ASSERT(tcr_walker_at(30));
    T_EQ(CL_ReplayViewFlags(), (uint32_t)(RDF_NOFOG | RDF_NOFOGMASK));
    T_ASSERT(CL_ReplaySetView(1, REPLAY_VIEW_FOG)); /* Bob begins at 0.5 s: shown from there */
    T_EQ(cl_replay.time, 500u);
    T_ASSERT(tcr_walker_at(1050));
    T_ASSERT(!cl.ents[6].current.model);
    T_STREQ(test_console_message, "player 2 frame 5");
    T_ASSERT(!CL_ReplaySetView(2, REPLAY_VIEW_FOG));
    CL_ReplayStop();
}

TEST(replay_playback, refused_during_a_game) {
    CL_ReplayStop();
    cls.state = ca_active;
    T_ASSERT(!CL_ReplayStart(tcr_write()));
    T_ASSERT(!CL_ReplayActive());
}

/* The View Replay screen's imports: the replays folder's names, and a header read by name only, never by a path. */
TEST(replay_playback, the_menu_lists_and_reads_replays_by_name) {
    PATHSTR dir;
    char list[64], path[MAX_PATHLEN + 32];
    replayHeader_t hdr;
    FILE *in, *out;
    T_EQ(CL_ReplayList("", list, sizeof(list)), 1u);
    T_STREQ(tcr_listed, BZ_REPLAY_DIR " *" BZ_REPLAY_EXTENSION);
    T_STREQ(list, "Named Game");
    FS_UserPath("", dir, sizeof(dir));
    tcr_mkdir(dir);
    FS_UserPath(BZ_REPLAY_DIR, dir, sizeof(dir));
    tcr_mkdir(dir);
    snprintf(path, sizeof(path), "%s/Named Game%s", dir, BZ_REPLAY_EXTENSION);
    in = fopen(tcr_write(), "rb"), out = fopen(path, "wb");
    T_ASSERT(in && out);
    for (int c; in && out && (c = fgetc(in)) != EOF;) fputc(c, out);
    if (in) fclose(in);
    if (out) fclose(out);
    T_ASSERT(CL_ReplayReadHeader("Named Game", &hdr));
    T_STREQ(hdr.map, "Maps/Replay.w3m");
    T_EQ(hdr.num_perspectives, 2u);
    T_ASSERT(!CL_ReplayReadHeader("../" BZ_REPLAY_DIR "/Named Game", &hdr));
    T_ASSERT(!CL_ReplayReadHeader(path, &hdr)); /* a whole path is the console's, not the menu's */
    T_ASSERT(!CL_ReplayReadHeader("", &hdr));
    /* The same replay from a release that spoke another protocol, whose number follows the magic and the format. */
    out = fopen(path, "r+b");
    T_ASSERT(out && !fseek(out, 2 * sizeof(uint32_t), SEEK_SET) && fputc(BZ_PROTOCOL_VERSION - 1, out) != EOF);
    if (out) fclose(out);
    T_ASSERT(!CL_ReplayStart("Named Game"));
    T_ASSERT(!CL_ReplayReadHeader("Named Game", &hdr)); /* the menu says so, and offers no button that does nothing */
    T_EQ(hdr.protocol, BZ_PROTOCOL_VERSION - 1u);
    remove(path);
}

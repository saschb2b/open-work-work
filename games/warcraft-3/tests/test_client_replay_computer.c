/* test_client_replay_computer.c — watching a computer player's perspective (#638, docs/architecture/replays.md): a
 * replay of a client and a computer, written as the server's recorder writes one, where the computer has its fog
 * view alone. The viewer shows it with its fog and refuses its full vision. Uses test_client_replay.c's FS and client
 * stubs. */
#include "test.h"
#include "../../../client/client.h"
#include "../../../client/cl_replay.h"

#define TRC_TICKS 12 // server frames recorded, 100 ms apart from 100 ms on; keyframes at the first

/* One view's snapshot: entity 5 where perspective p's camera is, entity 6 only in full vision. */
static void trc_frame(replayWriter_t *w, uint32_t p, uint32_t v, uint32_t t) {
    uint8_t buf[256];
    sizeBuf_t msg;
    player_t const none = { 0 }, ps = { .number = p };
    entityState_t const empty = { 0 }, unit = { .number = 5, .model = 1, .origin = { p * 1000.0f, 0, 0 } };
    entityState_t const hidden = { .number = 6, .model = 1 };
    SZ_Init(&msg, buf, sizeof(buf));
    MSG_WriteByte(&msg, svc_frame), MSG_WriteLong(&msg, (int)t), MSG_WriteLong(&msg, (int)(t * 100));
    MSG_WriteLong(&msg, -1), MSG_WriteShort(&msg, 0);
    MSG_WriteByte(&msg, svc_playerinfo), MSG_WriteDeltaPlayerState(&msg, &none, &ps);
    MSG_WriteByte(&msg, svc_packetentities);
    MSG_WriteDeltaEntity(&msg, &empty, &unit, true);
    if (v == REPLAY_VIEW_FULL) MSG_WriteDeltaEntity(&msg, &empty, &hidden, true);
    MSG_WriteEntityBits(&msg, 0, 0);
    Replay_Write(w, REPLAY_REC_KEYFRAME, p, v, msg.data, msg.cursize);
}

static cstring_t trc_write(void) {
    static PATHSTR path;
    replayHeader_t hdr = { .version = BZ_REPLAY_VERSION, .protocol = BZ_PROTOCOL_VERSION, .flags = REPLAY_FLAG_COMPLETE,
                           .start = 100, .duration = (TRC_TICKS - 1) * 100, .ticks = TRC_TICKS, .num_perspectives = 2,
                           .map = "Maps/Replay.w3m", .perspectives = { { .player = 0, .name = "Alice" },
                           { .player = 1, .flags = REPLAY_PERSPECTIVE_COMPUTER, .name = "Computer (Easy)" } } };
    uint8_t buf[64];
    sizeBuf_t msg;
    replayWriter_t w;
    snprintf(path, sizeof(path), "%s", Test_TempPath("computer.owr"));
    T_ASSERT(Replay_Create(&w, path, &hdr));
    SZ_Init(&msg, buf, sizeof(buf));
    MSG_WriteByte(&msg, svc_configstring), MSG_WriteShort(&msg, CS_WORLD), MSG_WriteString(&msg, "Maps/Replay.w3m");
    Replay_Write(&w, REPLAY_REC_SIGNON, 0, 0, msg.data, msg.cursize);
    for (uint32_t t = 1; t <= TRC_TICKS; t++) {
        uint32_t const tick[2] = { t * 100, t };
        Replay_Write(&w, REPLAY_REC_TICK, 0, 0, tick, sizeof(tick));
        FOR_LOOP(p, 2) {
            if (t == 1) Replay_Write(&w, REPLAY_REC_BEGIN, p, 0, msg.data, msg.cursize);
            FOR_LOOP(v, Replay_HasView(&hdr, p, REPLAY_VIEW_FULL) ? REPLAY_NUM_VIEWS : 1) trc_frame(&w, p, v, t);
        }
    }
    T_ASSERT(Replay_Close(&w, &hdr));
    return path;
}

TEST(replay_playback, a_computers_perspective_shows_its_fog_and_has_no_full_vision) {
    CL_ReplayStop();
    cls.state = ca_disconnected;
    T_ASSERT(CL_ReplayStart(trc_write()));
    T_ASSERT(cl_replay.rp.header.perspectives[1].flags & REPLAY_PERSPECTIVE_COMPUTER);
    cl.refresh_prepped = true;
    CL_ReplayFrame(16);
    CL_ReplayFrame(300);
    T_ASSERT(!CL_ReplaySetView(1, REPLAY_VIEW_FULL)); /* none recorded */
    T_ASSERT(CL_ReplaySetView(1, REPLAY_VIEW_FOG));
    T_EQ(cl.playerstate.number, 1u);
    T_FEQ(cl.ents[5].current.origin.x, 1000.0f, 0.01f);
    T_ASSERT(!cl.ents[6].current.model);
    T_ASSERT(CL_ReplaySetView(0, REPLAY_VIEW_FULL));
    T_ASSERT(cl.ents[6].current.model);
    T_ASSERT(!CL_ReplaySetView(1, REPLAY_VIEW_FULL)); /* nor from another player's full vision: it stays there */
    T_EQ(cl_replay.perspective, 0u);
    T_EQ(cl_replay.view, (uint32_t)REPLAY_VIEW_FULL);
    CL_ReplayStop();
    cls.state = ca_disconnected;
}

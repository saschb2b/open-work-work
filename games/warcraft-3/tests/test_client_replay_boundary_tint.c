#include "test.h"
#include "client/client.h"
#include "client/cl_replay.h"
#include "common/replay.h"

TEST(net, entity_delta_sets_and_clears_the_unsigned_boundary_flag) {
    uint8_t bytes[128];
    sizeBuf_t msg;
    entityState_t base = { .number = 7, .model = 1, .flags = EF_NOT_SELECTABLE | EF_FRAME_CLOCK };
    entityState_t out = base;
    uint32_t const values[] = { base.flags | EF_NO_BOUNDARY_TINT, base.flags };

    FOR_LOOP(i, 2) {
        entityState_t to = { .number = 7, .model = 1, .flags = values[i] };
        uint32_t bits;
        SZ_Init(&msg, bytes, sizeof(bytes));
        MSG_WriteDeltaEntity(&msg, &base, &to, false);
        int const number = MSG_ReadEntityBits(&msg, &bits);
        MSG_ReadDeltaEntity(&msg, &out, number, bits);
        T_EQ(number, 7);
        T_EQ(msg.readcount, msg.cursize);
        T_EQ(out.flags, values[i]);
        base = out;
    }
}

TEST(replay_playback, boundary_flag_survives_recorded_deltas_and_seek) {
    cstring_t const path = Test_TempPath("boundary-effect.owr");
    replayHeader_t hdr = {
        .version = BZ_REPLAY_VERSION, .protocol = BZ_PROTOCOL_VERSION, .flags = REPLAY_FLAG_COMPLETE,
        .start = 100, .duration = 200, .ticks = 3, .num_perspectives = 1,
        .map = "Maps/Boundary.w3m", .perspectives = { { .player = 0, .name = "Viewer" } },
    };
    replayWriter_t writer;
    bool const opened = Replay_Create(&writer, path, &hdr);
    T_ASSERT(opened);
    if (!opened) return;
    uint8_t bytes[256];
    sizeBuf_t msg;
    SZ_Init(&msg, bytes, sizeof(bytes));
    MSG_WriteByte(&msg, svc_configstring);
    MSG_WriteShort(&msg, CS_WORLD);
    MSG_WriteString(&msg, "Maps/Boundary.w3m");
    Replay_Write(&writer, REPLAY_REC_SIGNON, 0, 0, msg.data, msg.cursize);
    entityState_t previous = { 0 };
    player_t const player = { 0 };
    for (uint32_t frame = 1; frame <= 3; frame++) {
        uint32_t const tick[] = { frame * 100, frame };
        Replay_Write(&writer, REPLAY_REC_TICK, 0, 0, tick, sizeof(tick));
        if (frame == 1) Replay_Write(&writer, REPLAY_REC_BEGIN, 0, 0, bytes, msg.cursize);
        SZ_Init(&msg, bytes, sizeof(bytes));
        MSG_WriteByte(&msg, svc_frame);
        MSG_WriteLong(&msg, (int)frame);
        MSG_WriteLong(&msg, (int)tick[0]);
        MSG_WriteLong(&msg, frame == 1 ? -1 : (int)(frame - 1));
        MSG_WriteShort(&msg, 0);
        MSG_WriteByte(&msg, svc_playerinfo);
        MSG_WriteDeltaPlayerState(&msg, &player, &player);
        MSG_WriteByte(&msg, svc_packetentities);
        entityState_t const current = {
            .number = 7, .model = 1,
            .flags = EF_NOT_SELECTABLE | (frame == 2 ? EF_NO_BOUNDARY_TINT : 0u),
        };
        MSG_WriteDeltaEntity(&msg, &previous, &current, frame == 1);
        MSG_WriteEntityBits(&msg, 0, 0);
        Replay_Write(&writer, frame == 1 ? REPLAY_REC_KEYFRAME : REPLAY_REC_FRAME,
                     0, REPLAY_VIEW_FOG, msg.data, msg.cursize);
        previous = current;
    }
    T_ASSERT(Replay_Close(&writer, &hdr));
    CL_ReplayStop();
    T_ASSERT(CL_ReplayStart(path));
    cl.refresh_prepped = true;
    CL_ReplayFrame(16);
    T_EQ(cl.ents[7].current.flags, EF_NOT_SELECTABLE);
    CL_ReplayFrame(100);
    T_EQ(cl.ents[7].current.flags, EF_NOT_SELECTABLE | EF_NO_BOUNDARY_TINT);
    CL_ReplayFrame(100);
    T_EQ(cl.ents[7].current.flags, EF_NOT_SELECTABLE);
    CL_ReplaySeek(200);
    T_EQ(cl.ents[7].current.flags, EF_NOT_SELECTABLE | EF_NO_BOUNDARY_TINT);
    CL_ReplayStop();
    remove(path);
}

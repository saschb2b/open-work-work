/* test_net_frame_clock.c — entityState_t.flags EF_FRAME_CLOCK, a running animation the renderer advances between two
 * snapshots, crosses the wire and leaves it again (protocol 68, docs/games/warcraft-3/doodad-animation.md). */
#include "test.h"
#include "../common/common.h"

TEST(net, entity_delta_carries_the_frame_clock_flag_on_and_off) {
    uint8_t bytes[256];
    entityState_t from = { .number = 7, .model = 1, .frame = 333 }, to = from, out = from;
    sizeBuf_t msg;
    uint32_t bits;
    int number;

    to.flags = EF_FRAME_CLOCK, to.frame = 433;
    SZ_Init(&msg, bytes, sizeof(bytes));
    MSG_WriteDeltaEntity(&msg, &from, &to, false);
    number = MSG_ReadEntityBits(&msg, &bits);
    MSG_ReadDeltaEntity(&msg, &out, number, bits);
    T_EQ(msg.readcount, msg.cursize);
    T_EQ(out.flags, (uint32_t)EF_FRAME_CLOCK);
    T_EQ(out.frame, 433);

    /* A doodad held on its last frame leaves the clock. */
    to.flags = 0, to.frame = 632;
    SZ_Init(&msg, bytes, sizeof(bytes));
    MSG_WriteDeltaEntity(&msg, &out, &to, false);
    number = MSG_ReadEntityBits(&msg, &bits);
    MSG_ReadDeltaEntity(&msg, &out, number, bits);
    T_EQ(out.flags, 0);
    T_EQ(out.frame, 632);
}

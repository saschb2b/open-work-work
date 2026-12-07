/* test_net_loop_volume.c — entityState_t.sound_damp, a looping sound's volume, crosses the wire with its loop
 * (protocol 36, docs/gameplay-and-sound-options.md#ambient-and-movement-sounds). */
#include "test.h"
#include "../common/common.h"

TEST(net, entity_delta_carries_a_loops_volume) {
    uint8_t bytes[256];
    entityState_t from = { .number = 1, .model = 1 }, to = from, out = from;
    sizeBuf_t msg;
    uint32_t bits;
    int number;

    to.sound = 42, to.sound_damp = 245; /* AmbientMusic's Volume 5 of 127 */
    SZ_Init(&msg, bytes, sizeof(bytes));
    MSG_WriteDeltaEntity(&msg, &from, &to, false);
    number = MSG_ReadEntityBits(&msg, &bits);
    MSG_ReadDeltaEntity(&msg, &out, number, bits);
    T_EQ(msg.readcount, msg.cursize);
    T_EQ(out.sound, 42);
    T_EQ(out.sound_damp, 245);

    /* A volume change alone is a delta of its own. */
    to.sound_damp = 75;
    SZ_Init(&msg, bytes, sizeof(bytes));
    MSG_WriteDeltaEntity(&msg, &out, &to, false);
    T_ASSERT(msg.cursize > 0);
    number = MSG_ReadEntityBits(&msg, &bits);
    MSG_ReadDeltaEntity(&msg, &out, number, bits);
    T_EQ(out.sound_damp, 75);
}

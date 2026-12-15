#include "test.h"
#include "../../../client/client.h"
#include "../../../client/cl_replay.h"

int Test_ParseServerMessage(sizeBuf_t *msg);

/* A replay seek suppresses transient starts but must rebuild the listener's mix for subsequent starts. */
TEST(client_sound, replay_seek_rebuilds_policy_gain_without_changing_the_bus) {
    uint8_t bytes[32];
    sizeBuf_t msg;
    SZ_Init(&msg, bytes, sizeof(bytes));
    MSG_WriteByte(&msg, svc_sound_bus_gain);
    MSG_WriteByte(&msg, S_BUS_EFFECTS);
    MSG_WriteByte(&msg, 128);
    MSG_WriteByte(&msg, svc_sound_bus_gain);
    MSG_WriteByte(&msg, S_GAIN_COUNT - 1);
    MSG_WriteByte(&msg, 60);
    cl_replay.seeking = true;
    T_EQ(Test_ParseServerMessage(&msg), 0);
    T_EQ(msg.readcount, msg.cursize);
    T_EQ(cl.sound_bus_loss[S_BUS_EFFECTS], 127);
    T_EQ(cl.sound_bus_loss[S_GAIN_COUNT - 1], 195);
    cl_replay.seeking = false;
    SZ_Clear(&msg);
    msg.readcount = 0;
    MSG_WriteByte(&msg, svc_sound_bus_gain);
    MSG_WriteByte(&msg, S_GAIN_COUNT - 1);
    MSG_WriteByte(&msg, 255);
    T_EQ(Test_ParseServerMessage(&msg), 0);
    T_EQ(cl.sound_bus_loss[S_GAIN_COUNT - 1], 0);
    T_EQ(cl.sound_bus_loss[S_BUS_EFFECTS], 127);
    cl.sound_bus_loss[S_BUS_EFFECTS] = 0;
}

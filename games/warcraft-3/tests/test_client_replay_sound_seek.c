#include "test.h"
#include "../../../client/client.h"
#include "../../../client/cl_replay.h"

extern uint32_t test_sound_seek_group, test_sound_seek_sequence;
extern int32_t test_sound_seek_ms;
int Test_ParseServerMessage(sizeBuf_t *msg);

TEST(client_sound, decodes_source_position_and_skips_playback_while_seeking_a_replay) {
    uint8_t bytes[32];
    sizeBuf_t msg;
    SZ_Init(&msg, bytes, sizeof(bytes));
    MSG_WriteByte(&msg, svc_sound_control);
    MSG_WriteByte(&msg, SOUND_CONTROL_SEEK);
    MSG_WriteLong(&msg, (int32_t)0xf16203a2);
    MSG_WriteLong(&msg, 124);
    MSG_WriteLong(&msg, 2800);
    uint32_t const full_size = msg.cursize;

    cl_replay.seeking = false;
    T_EQ(Test_ParseServerMessage(&msg), 0);
    T_EQ(test_sound_seek_group, 0xf16203a2u);
    T_EQ(test_sound_seek_sequence, 124u);
    T_EQ(test_sound_seek_ms, 2800);

    test_sound_seek_group = 0;
    msg.readcount = 0;
    cl_replay.seeking = true;
    T_EQ(Test_ParseServerMessage(&msg), 0);
    T_EQ(msg.readcount, full_size);
    T_EQ(test_sound_seek_group, 0u);
    FOR_LOOP(i, 4) {
        msg.readcount = 0;
        msg.cursize = full_size - 1 - i;
        T_EQ(Test_ParseServerMessage(&msg), ERR_DROP + 1);
        T_STREQ(com_errormsg, "CL_ParseSoundControl: truncated seek");
    }
    T_EQ(test_sound_seek_group, 0u);
    cl_replay.seeking = false;
}

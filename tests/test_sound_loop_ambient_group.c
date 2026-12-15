#include "client/client.h"
#include "sound/s_local.h"
#include "shared/test.h"

extern float test_ambient_user_gain;

TEST(sound_ambient_group, gain_tracks_a_live_loop_without_touching_other_buses) {
    sfxcache_t sample = { .length = 1, .loopstart = 0, .data = { 4000 } };
    int16_t out[2];
    memset(&s, 0, sizeof(s));
    s.initialized = true;
    s.gain = 1;
    s.mix = S_MIX_DEFAULT;
    s.channels[0] = (typeof(s.channels[0])){
        .sc = &sample, .master_vol = 1, .bus = S_BUS_AMBIENT, .active = true, .looping = true,
    };
    s.channels[1] = (typeof(s.channels[1])){
        .sc = &sample, .master_vol = 0.5f, .bus = S_BUS_EFFECTS, .active = true, .looping = true,
    };
    s.channels[2] = (typeof(s.channels[2])){
        .sc = &sample, .master_vol = 0.25f, .bus = S_BUS_INTERFACE, .active = true, .looping = true,
    };

    CL_SetSoundBusGain(S_BUS_AMBIENT, 255);
    S_TestMix(out, 1);
    T_EQ(out[0], 7000);
    CL_SetSoundBusGain(S_BUS_AMBIENT, 64);
    S_TestMix(out, 1);
    T_EQ(out[0], 4004);
    CL_SetSoundBusGain(S_BUS_AMBIENT, 0);
    S_TestMix(out, 1);
    T_EQ(out[0], 3000);
    T_ASSERT(s.channels[0].active);
    s.channels[1].active = s.channels[2].active = false;
    S_TestMix(out, 1);
    T_EQ(out[0], 0);
    CL_SetSoundBusGain(S_BUS_AMBIENT, 255);
    S_TestMix(out, 1);
    T_EQ(out[0], 4000);
    test_ambient_user_gain = 0.5f;
    CL_SetSoundBusGain(S_BUS_AMBIENT, 64);
    S_TestMix(out, 1);
    T_EQ(out[0], 502);
    CL_SetSoundBusGain(S_BUS_AMBIENT, 255);
    S_TestMix(out, 1);
    T_EQ(out[0], 2000);
    test_ambient_user_gain = 1.0f;
    CL_SoundFrame();
    memset(&s, 0, sizeof(s));
}

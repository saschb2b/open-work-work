#include "client/client.h"
#include "sound/s_local.h"
#include "shared/test.h"

TEST(sound_policy_gain, live_gain_preserves_the_bus_and_unrelated_voices) {
    sfxcache_t sample = { .length = 1, .loopstart = 0, .data = { 5100 } };
    int16_t out[2];
    memset(&s, 0, sizeof(s));
    s.initialized = true;
    s.gain = 1;
    FOR_LOOP(i, 3) {
        s.channels[i] = (typeof(s.channels[i])){
            .sc = &sample, .master_vol = 1, .bus = S_BUS_EFFECTS, .active = true,
            .playback.flags = SOUND_PLAYBACK_LOOP,
        };
    }
    s.channels[0].policy = (soundPolicy_t){ .group = 5, .max_total = 24 };
    s.channels[1].policy = (soundPolicy_t){ .group = 4, .max_total = 24 };
    CL_SetSoundBusGain(S_BUS_COUNT + 5, 60);
    S_TestMix(out, 1);
    T_EQ(out[0], 11400);
    CL_SetSoundBusGain(S_BUS_COUNT + 5, 0);
    S_TestMix(out, 1);
    T_EQ(out[0], 10200);
    T_ASSERT(s.channels[0].active);
    CL_SetSoundBusGain(S_BUS_EFFECTS, 127);
    CL_SetSoundBusGain(S_BUS_COUNT + 5, 255);
    S_TestMix(out, 1);
    T_EQ(out[0], 7620);
    CL_SetSoundBusGain(S_BUS_EFFECTS, 255);
    memset(&s, 0, sizeof(s));
}

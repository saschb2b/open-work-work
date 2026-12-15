#include "sound/s_local.h"
#include "shared/test.h"

TEST(sound_playback, seek_uses_source_frames_and_only_the_named_start) {
    sfxcache_t *sample = calloc(1, sizeof(*sample) + 499 * sizeof(short));
    T_NOT_NULL(sample);
    if (!sample) return;
    sample->length = 500;
    sample->loopstart = -1;
    sample->data[441] = 1000;
    sample->data[443] = 3000;
    memset(&s, 0, sizeof(s));
    s.initialized = true;
    s.mix = S_MIX_DEFAULT;
    s.gain = 1;
    FOR_LOOP(i, 4) {
        s.channels[i] = (typeof(s.channels[i])){
            .sc = sample, .pos = 8, .bus = S_BUS_EFFECTS, .active = true,
            .playback = { 41, i + 1, 2, 0 },
        };
    }
    s.channels[1].master_vol = 1;
    s.channels[3].playback.group = 42;
    s.channels[3].playback.sequence = 2;
    S_SeekPlayback(41, 2, -1);
    S_SeekPlayback(41, 2, INT32_MAX);
    T_FEQ(s.channels[1].pos, 8, 0.0001);
    S_SeekPlayback(41, 2, 10);
    T_FEQ(s.channels[0].pos, 8, 0.0001);
    T_FEQ(s.channels[1].pos, 441, 0.0001);
    T_FEQ(s.channels[2].pos, 8, 0.0001);
    T_FEQ(s.channels[3].pos, 8, 0.0001);
    int16_t out[4];
    S_TestMix(out, 2);
    T_EQ(out[0], 1000);
    T_EQ(out[2], 3000);
    T_FEQ(s.channels[1].pos, 445, 0.0001);
    S_StopPlayback(41, 2, 0, 0, NULL);
    S_SeekPlayback(41, 2, 0);
    T_ASSERT(!s.channels[1].active);
    T_FEQ(s.channels[2].pos, 12, 0.0001);
    T_FEQ(s.channels[3].pos, 12, 0.0001);
    memset(&s, 0, sizeof(s));
    free(sample);
}

#include "sound/s_local.h"
#include "shared/test.h"

static void playback_reset(void) {
    memset(&s, 0, sizeof(s));
    s.initialized = true;
    s.mix = S_MIX_DEFAULT;
    s.gain = 1;
}

static void playback_voice(int ch, sfxcache_t *sample, uint32_t group, uint32_t sequence, bool loop) {
    s.channels[ch] = (typeof(s.channels[ch])){
        .sc = sample, .master_vol = 1, .bus = S_BUS_EFFECTS, .active = true,
        .playback = { group, sequence, 1, loop ? SOUND_PLAYBACK_LOOP : 0 },
    };
}

TEST(sound_playback, old_stop_cuts_both_starts_without_cutting_the_restart_or_another_handle) {
    sfxcache_t *sample = malloc(sizeof(*sample) + 7 * sizeof(short));
    int16_t out[2];
    sample->length = 8;
    sample->loopstart = -1;
    FOR_LOOP(i, sample->length) sample->data[i] = 4000;
    playback_reset();
    playback_voice(0, sample, 21, 1, false);
    S_TestMix(out, 1);
    T_EQ(out[0], 4000);
    playback_voice(1, sample, 21, 2, false);
    playback_voice(2, sample, 22, 1, true);
    s.channels[2].master_vol = 0.25f;
    S_TestMix(out, 1);
    T_EQ(out[0], 9000);
    /* Receive the restart before the stop. Two earlier voices are still audible here. */
    playback_voice(3, sample, 21, 3, false);
    S_TestMix(out, 1);
    T_EQ(out[0], 13000);
    S_StopPlayback(21, 2, 0, 0, NULL);
    S_TestMix(out, 1);
    T_EQ(out[0], 5000);
    T_ASSERT(!s.channels[0].active && !s.channels[1].active);
    T_ASSERT(s.channels[2].active && s.channels[3].active);
    S_SetPlaybackRate(21, 2, 2);
    T_FEQ(s.channels[3].playback.rate, 1, 0.0001f);
    S_StopPlayback(21, 3, 0, 0, NULL);
    S_TestMix(out, 1);
    T_EQ(out[0], 1000);
    /* Reload can reuse the cache and mixer slot. Its server group still differs. */
    playback_voice(0, sample, 23, 1, false);
    S_StopPlayback(21, 3, 0, 0, NULL);
    S_SetPlaybackRate(21, 3, 0.5f);
    S_TestMix(out, 1);
    T_EQ(out[0], 5000);
    T_FEQ(s.channels[0].playback.rate, 1, 0.0001f);
    playback_reset();
    free(sample);
}

TEST(sound_playback, authored_fade_steps_hold_for_the_sample_interval_then_end) {
    sfxcache_t sample = { .length = 1, .loopstart = -1, .data = { 8000 } };
    uint8_t const gain[] = { 128, 64 };
    int16_t out[90 * 2];
    playback_reset();
    playback_voice(0, &sample, 5, 1, true);
    S_StopPlayback(5, 1, 1, sizeof(gain), gain);
    S_TestMix(out, 90);
    T_EQ(out[0], 4016);
    T_EQ(out[43 * 2], 4016);
    T_EQ(out[44 * 2], 2008);
    T_EQ(out[87 * 2], 2008);
    T_EQ(out[88 * 2], 0);
    T_ASSERT(!s.channels[0].active);
    playback_reset();
}

TEST(sound_playback, fractional_rate_interpolates_and_rate_change_keeps_the_source_position) {
    sfxcache_t *sample = malloc(sizeof(*sample) + 2 * sizeof(short));
    int16_t out[8 * 2];
    *sample = (sfxcache_t){ .length = 3, .loopstart = -1, .data = { 1000 } };
    sample->data[1] = 3000;
    sample->data[2] = 5000;
    playback_reset();
    playback_voice(0, sample, 9, 1, false);
    S_SetPlaybackRate(9, 1, 0.5f);
    S_TestMix(out, 3);
    T_EQ(out[0], 1000);
    T_EQ(out[2], 2000);
    T_EQ(out[4], 3000);
    S_SetPlaybackRate(9, 1, 2);
    S_TestMix(out, 2);
    T_EQ(out[0], 4000);
    T_EQ(out[2], 0);
    T_ASSERT(!s.channels[0].active);
    playback_reset();
    free(sample);
}

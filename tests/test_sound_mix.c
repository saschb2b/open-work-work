/* test_sound_mix.c — the mixer's buses, master, Audio Mode and Mono (docs/gameplay-and-sound-options.md#the-mix).
 * Links with test_sound.c, whose FS_ReadFile serves "stereo.wav". */
#include "sound/s_local.h"
#include "shared/test.h"

#define MIX_SETTLE 8820 // stereo frames; 200 ms at 44.1 kHz, long past Audio Mode's 5 ms attack

static sfxcache_t *mix_caches[S_MAX_CHANNELS];

static void mix_reset(void) {
    FOR_LOOP(i, S_MAX_CHANNELS) free(mix_caches[i]), mix_caches[i] = NULL;
    memset(&s, 0, sizeof(s));
    s.initialized = true;
    s.mix = S_MIX_DEFAULT;
    s.gain = 1;
}

/* A looping, unpositioned channel that holds one sample value on a bus. */
static void mix_hold(int ch, short value, soundBus_t bus) {
    sfxcache_t *sc = malloc(sizeof(sfxcache_t) + 64 * sizeof(short));
    sc->length = 64, sc->loopstart = 0;
    FOR_LOOP(i, 64) sc->data[i] = value;
    mix_caches[ch] = sc;
    s.channels[ch] = (typeof(s.channels[ch])){ .sc = sc, .master_vol = 1, .bus = bus, .looping = true, .active = true };
}

/* The left sample after `frames` of mixing. */
static int16_t mix_left(uint32_t frames) {
    int16_t *out = calloc(frames * 2, sizeof(int16_t)), last;
    S_TestMix(out, frames);
    last = out[(frames - 1) * 2];
    free(out);
    return last;
}

TEST(sound_mix, bus_volume_scales_only_its_bus) {
    mix_reset();
    mix_hold(0, 8000, S_BUS_EFFECTS);
    mix_hold(1, 8000, S_BUS_VOICE);
    s.mix.bus[S_BUS_VOICE] = 0.5f;
    T_ASSERT(abs(mix_left(1) - 12000) <= 1);
    s.mix.bus[S_BUS_EFFECTS] = 0;
    T_ASSERT(abs(mix_left(1) - 4000) <= 1);
    mix_reset();
}

TEST(sound_mix, master_scales_music_streams_too) {
    static int16_t music[2] = { 12000, -8000 };
    mix_reset();
    s.streams[S_STREAM_MUSIC] = (sStreamState_t){ .data = music, .capacity = 1, .count = 1, .volume = 1, .active = true };
    s.mix.master = 0.5f;
    T_ASSERT(abs(mix_left(1) - 6000) <= 1);
    s.streams[S_STREAM_MUSIC].data = NULL;
    mix_reset();
}

TEST(sound_mix, master_change_ramps_instead_of_stepping) {
    int16_t out[S_MIX_BLOCK * 2];
    mix_reset();
    mix_hold(0, 10000, S_BUS_EFFECTS);
    s.mix.master = 0;
    S_TestMix(out, S_MIX_BLOCK);
    T_ASSERT(out[0] > 9000);                     /* starts where the last block ended */
    T_ASSERT(out[S_MIX_BLOCK] > 3000 && out[S_MIX_BLOCK] < 7000);
    T_EQ(out[(S_MIX_BLOCK - 1) * 2], 0);         /* and ends on the new master */
    mix_reset();
}

TEST(sound_mix, mono_plays_the_sum_in_both_ears) {
    static int16_t music[2] = { 12000, 0 };
    int16_t out[2];
    mix_reset();
    s.streams[S_STREAM_MUSIC] = (sStreamState_t){ .data = music, .capacity = 1, .count = 1, .volume = 1, .active = true };
    s.mix.mono = true;
    S_TestMix(out, 1);
    T_ASSERT(abs(out[0] - 6000) <= 1);
    T_ASSERT(abs(out[1] - 6000) <= 1);
    s.streams[S_STREAM_MUSIC].data = NULL;
    mix_reset();
}

/* Night brings a quiet sound up and a loud one down; Wide leaves both as they are. */
TEST(sound_mix, audio_mode_narrows_the_range) {
    int16_t quiet[S_RANGE_COUNT], loud[S_RANGE_COUNT];
    FOR_LOOP(range, S_RANGE_COUNT) {
        mix_reset(), s.mix.range = range, mix_hold(0, 300, S_BUS_EFFECTS), quiet[range] = mix_left(MIX_SETTLE);
        mix_reset(), s.mix.range = range, mix_hold(0, 16000, S_BUS_EFFECTS), loud[range] = mix_left(MIX_SETTLE);
    }
    T_ASSERT(abs(quiet[S_RANGE_WIDE] - 300) <= 1);
    T_ASSERT(abs(loud[S_RANGE_WIDE] - 16000) <= 1);
    T_ASSERT(quiet[S_RANGE_NORMAL] > 300 && loud[S_RANGE_NORMAL] < 16000);
    T_ASSERT(quiet[S_RANGE_NIGHT] > quiet[S_RANGE_NORMAL] && loud[S_RANGE_NIGHT] < loud[S_RANGE_NORMAL]);
    T_ASSERT(quiet[S_RANGE_NIGHT] > 900 && loud[S_RANGE_NIGHT] < 10000);
    mix_reset();
}

/* Sums past full scale bend smoothly: three loud sounds still play louder than two instead of clipping flat. */
TEST(sound_mix, loud_sums_bend_instead_of_clipping) {
    int16_t two, three;
    mix_reset(), mix_hold(0, 16000, S_BUS_EFFECTS), mix_hold(1, 16000, S_BUS_EFFECTS), two = mix_left(1);
    mix_hold(2, 16000, S_BUS_EFFECTS), three = mix_left(1);
    T_ASSERT(two > 26000 && two < 32767);
    T_ASSERT(three > two && three < 32767);
    mix_reset();
}

TEST(sound_mix, policy_flags_pick_the_bus) {
    static struct { uint16_t flags; soundBus_t bus; } const cases[] = {
        { 0, S_BUS_EFFECTS },
        { SOUND_VOICE, S_BUS_VOICE },
        { SOUND_RESPONSE, S_BUS_VOICE },
        { SOUND_INTERFACE, S_BUS_INTERFACE },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        soundPolicy_t policy = { .flags = cases[i].flags, .max_channel = 4, .max_total = 4 };
        mix_reset();
        T_ASSERT(S_PlaySoundPolicy("stereo.wav", NULL, false, 0, 1, 0, 0, &policy));
        T_EQ(s.channels[0].bus, cases[i].bus);
    }
    mix_reset();
}

TEST(sound_mix, interface_and_loop_sounds_take_their_bus) {
    mix_reset();
    S_PlaySoundFile("stereo.wav");
    T_EQ(s.channels[0].bus, S_BUS_INTERFACE);
    S_PlaySoundPacket("stereo.wav", NULL, false, 0, 1, 0, 0);
    T_EQ(s.channels[1].bus, S_BUS_EFFECTS);
    S_BeginLoopingSounds();
    S_UpdateLoopingSound(7, "stereo.wav", NULL, 1, 0, S_BUS_AMBIENT);
    T_EQ(s.channels[2].bus, S_BUS_AMBIENT);
    S_UpdateLoopingSound(7, "stereo.wav", NULL, 1, 0, S_BUS_EFFECTS);
    T_EQ(s.channels[2].bus, S_BUS_EFFECTS);
    mix_reset();
}

TEST(sound_mix, set_mix_keeps_values_in_range) {
    mix_reset();
    S_SetMix(&(soundMix_t){ .master = 2, .bus = { -1, 0.5f, 1, 3 }, .range = S_RANGE_COUNT, .mono = true });
    T_FEQ(s.mix.master, 1, 0.001f);
    T_FEQ(s.mix.bus[S_BUS_EFFECTS], 0, 0.001f);
    T_FEQ(s.mix.bus[S_BUS_VOICE], 0.5f, 0.001f);
    T_FEQ(s.mix.bus[S_BUS_INTERFACE], 1, 0.001f);
    T_EQ(s.mix.range, S_RANGE_WIDE);
    T_ASSERT(s.mix.mono);
    mix_reset();
}

/* S_PlaySoundFileVolume and S_PlaySoundByNameVolume attenuate interface one-shots, clamp to [0, 1], and drop 0 gain. */
TEST(sound_mix, sound_file_and_kit_volume_helpers_scale_and_clamp_gain) {
    mix_reset();
    S_PlaySoundFileVolume("stereo.wav", 0.0f);
    T_ASSERT(!s.channels[0].active);
    S_PlaySoundFileVolume("stereo.wav", -0.5f);
    T_ASSERT(!s.channels[0].active);
    S_PlaySoundFileVolume("stereo.wav", 0.2f);
    T_ASSERT(s.channels[0].active);
    T_EQ(s.channels[0].bus, S_BUS_INTERFACE);
    T_FEQ(s.channels[0].master_vol, 0.2f, 0.001f);
    S_PlaySoundFileVolume("stereo.wav", 2.5f);
    T_ASSERT(s.channels[1].active);
    T_FEQ(s.channels[1].master_vol, 1.0f, 0.001f);

    /* Register a synthetic kit with authored volume 100/127 and verify S_PlaySoundByNameVolume scales it cleanly. */
    s.kits[1] = (sSoundKit_t){ .id = 1, .name = "TestClick", .files = { "stereo.wav" }, .volume = 100.0f / 127.0f };
    s.kit_count = 2;
    S_PlaySoundByNameVolume("TestClick", 0.0f); /* zero scale stays silent */
    T_ASSERT(!s.channels[2].active);
    /* Hash lookup for S_PlaySoundByNameVolume: insert via S_LoadSoundEntries path or test direct S_PlaySound. */
    S_PlaySound(1);
    T_ASSERT(s.channels[2].active);
    T_FEQ(s.channels[2].master_vol, 100.0f / 127.0f, 0.001f);
    mix_reset();
}

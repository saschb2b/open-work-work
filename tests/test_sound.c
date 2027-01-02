#include "sound/s_local.h"
#include "shared/test.h"
#include "common/stb_slk.h"

#include <stdio.h>

/* Generated 0.5-s stereo sine fixture; no retail audio is used. */
/* S_EndRegistration's threads read side by side, so the read count is atomic and the last name is locked. */
static _Atomic uint32_t sound_test_reads;
static uint32_t sound_test_ticks;
static char sound_test_last_read[256];
static SDL_SpinLock sound_test_read_lock;
Uint32 SDL_GetTicks(void) { return sound_test_ticks; }

/* One generated file a test serves under any name, so a test can give content the "wrong" extension. */
static struct { cstring_t name; uint32_t size; uint8_t data[16384]; } sound_test_file;

static uint8_t *sound_test_copy(void const *src, uint32_t length, uint32_t *size) {
    uint8_t *data = length ? malloc(length) : NULL;
    if (data) memcpy(data, src, length), *size = length;
    return data;
}

/* tests/resources/sound-test.mp3: the generated MPEG-1 Layer III sine every MP3 test decodes. */
static uint8_t *sound_test_mp3(uint32_t *size) {
    FILE *file = fopen("tests/resources/sound-test.mp3", "rb");
    uint8_t *data = NULL;
    long length;

    if (!file) return NULL;
    fseek(file, 0, SEEK_END);
    length = ftell(file);
    fseek(file, 0, SEEK_SET);
    if (length > 0 && (data = malloc((size_t)length)) && fread(data, 1, (size_t)length, file) != (size_t)length)
        free(data), data = NULL;
    fclose(file);
    if (data) *size = (uint32_t)length;
    return data;
}

handle_t FS_ReadFile(cstring_t filename, uint32_t * size) {
    static uint8_t const wav[] = {
        'R','I','F','F',40,0,0,0,'W','A','V','E',
        'f','m','t',' ',16,0,0,0,1,0,2,0,0x44,0xac,0,0,0x10,0xb1,2,0,2,0,8,0,
        'd','a','t','a',4,0,0,0,255,128,0,128
    };
    static uint8_t const invalid[] = { 'n', 'o', 't', ' ', 'm', 'p', '3' };

    sound_test_reads++;
    SDL_AtomicLock(&sound_test_read_lock);
    snprintf(sound_test_last_read, sizeof(sound_test_last_read), "%s", filename);
    SDL_AtomicUnlock(&sound_test_read_lock);
    if (sound_test_file.name && !strcmp(filename, sound_test_file.name))
        return sound_test_copy(sound_test_file.data, sound_test_file.size, size);
    if (!strcmp(filename, "stereo.wav") || !strncmp(filename, "Sound\\Interface\\", 16))
        return sound_test_copy(wav, sizeof(wav), size);
    if (!strcmp(filename, "broken.mp3")) return sound_test_copy(invalid, sizeof(invalid), size);
    if (strcmp(filename, "dialogue.mp3") && strncmp(filename, "voice", 5)) return NULL;
    return sound_test_mp3(size);
}

void FS_FreeFile(void *data) { free(data); }

/* Warcraft III data has no SoundEntries.dbc; S_LoadSoundEntries falls back to these UISounds.slk rows. */
typedef struct { cstring_t name, FileNames, DirectoryBase; float Volume; } soundTestSlkRow_t;
static slkField_t const sound_test_slk_schema[] = {
    { "",              offsetof(soundTestSlkRow_t, name),          STB_SLK_STR   },
    { "FileNames",     offsetof(soundTestSlkRow_t, FileNames),     STB_SLK_STR   },
    { "DirectoryBase", offsetof(soundTestSlkRow_t, DirectoryBase), STB_SLK_STR   },
    { "Volume",        offsetof(soundTestSlkRow_t, Volume),        STB_SLK_FLOAT },
    { NULL },
};

uint32_t Stb_SlkLoad(cstring_t filename, slkField_t const *schema, void **dest, uint32_t row_stride) {
    soundTestSlkRow_t *rows;
    (void)schema;
    if (strcmp(filename, "UI\\SoundInfo\\UISounds.slk") || row_stride != sizeof(*rows)) return 0;
    rows = calloc(2, sizeof(*rows));
    if (!rows) return 0;
    rows[0] = (soundTestSlkRow_t){ strdup("GlueScreenClick"), strdup("BigButtonClick.wav,Alt.wav"),
                                   strdup("Sound\\Interface\\"), 100 };
    rows[1] = (soundTestSlkRow_t){ strdup("NoFiles"), strdup(""), strdup(""), 127 };
    *dest = rows;
    return 2;
}

#define SOUND_TEST_SFX_COUNT ARRAY_COUNT(s.known_sfx)

static bool sound_test_has_sfx(cstring_t path) {
    FOR_LOOP(i, SOUND_TEST_SFX_COUNT)
        if (!strcmp(s.known_sfx[i].path, path) && s.known_sfx[i].cache) return true;
    return false;
}

static void sound_test_reset(void) {
    S_ClearSoundEvents();
    FOR_LOOP(i, SOUND_TEST_SFX_COUNT) free(s.known_sfx[i].cache);
    free(s.known_sfx);
    memset(&s, 0, sizeof(s));
    sound_test_reads = 0;
    s.initialized = true;
    s.mix = S_MIX_DEFAULT, s.gain = 1;
}

TEST(sound, mp3_dialogue_loads_into_mono_cache) {
    sfxcache_t *cache;
    bool has_signal = false;

    sound_test_reset();
    S_RegisterSound("dialogue.mp3");
    T_EQ(sound_test_reads, 1);
    T_EQ(SOUND_TEST_SFX_COUNT, 1);
    cache = s.known_sfx[0].cache;
    T_NOT_NULL(cache);
    if (!cache) return;
    T_ASSERT(cache->length > 16000);
    T_EQ(cache->loopstart, -1);
    for (int i = 0; i < cache->length; i++)
        if (cache->data[i]) { has_signal = true; break; }
    T_ASSERT(has_signal);
    free(cache);
    s.known_sfx[0].cache = NULL;
}

TEST(sound, failed_load_is_cached_until_next_registration) {
    sound_test_reset();
    S_RegisterSound("broken.mp3");
    T_NULL(s.known_sfx[0].cache);
    T_EQ(sound_test_reads, 1);
    S_RegisterSound("broken.mp3");
    T_EQ(sound_test_reads, 1);
    S_BeginRegistration();
    S_RegisterSound("broken.mp3");
    S_EndRegistration();
    T_EQ(sound_test_reads, 2);
    sound_test_reset();
}

TEST(sound, stereo_wav_downmixes_to_mono_cache) {
    sfxcache_t *cache;

    sound_test_reset();
    S_RegisterSound("stereo.wav");
    cache = s.known_sfx[0].cache;
    T_NOT_NULL(cache);
    if (!cache) return;
    T_EQ(cache->length, 2);
    T_EQ(cache->data[0], 16256);
    T_EQ(cache->data[1], -16384);
    sound_test_reset();
}

/* A generated RIFF/WAVE file: the fmt fields a test varies and the data chunk it carries. */
typedef struct {
    uint16_t format, channels, bits, align;
    uint32_t rate;
    uint8_t const *extra;   /* fmt bytes after cbSize: WAVEFORMATEXTENSIBLE or MPEGLAYER3WAVEFORMAT */
    uint16_t extra_size;
    void const *data;
    uint32_t size;          /* data bytes present in the file */
    uint32_t declared;      /* the data chunk's size field; 0 means size */
} soundTestWav_t;

static void sound_test_put(uint8_t **p, uint32_t value, int bytes) { FOR_LOOP(i, bytes) *(*p)++ = value >> (8 * i); }

/* Serve w under name through the FS_ReadFile stub. */
static void sound_test_wav(cstring_t name, soundTestWav_t const *w) {
    uint8_t *p = sound_test_file.data;
    uint32_t fmt = w->extra_size ? 18u + w->extra_size : 16u;

    memcpy(p, "RIFF", 4), p += 4, sound_test_put(&p, 4 + 8 + fmt + 8 + w->size, 4);
    memcpy(p, "WAVEfmt ", 8), p += 8, sound_test_put(&p, fmt, 4);
    sound_test_put(&p, w->format, 2), sound_test_put(&p, w->channels, 2), sound_test_put(&p, w->rate, 4);
    sound_test_put(&p, w->rate * w->align, 4), sound_test_put(&p, w->align, 2), sound_test_put(&p, w->bits, 2);
    if (w->extra_size)
        sound_test_put(&p, w->extra_size, 2), memcpy(p, w->extra, w->extra_size), p += w->extra_size;
    memcpy(p, "data", 4), p += 4, sound_test_put(&p, w->declared ? w->declared : w->size, 4);
    memcpy(p, w->data, w->size), p += w->size;
    sound_test_file.name = name;
    sound_test_file.size = (uint32_t)(p - sound_test_file.data);
}

/* Register name in a fresh mixer and return its decoded cache, or NULL when the load failed. */
static sfxcache_t *sound_test_load(cstring_t name) {
    sound_test_reset();
    S_RegisterSound(name);
    return SOUND_TEST_SFX_COUNT ? s.known_sfx[0].cache : NULL;
}

/* Map importers keep whatever the encoder wrote: MP3 frames named .wav (Bleach vs One Piece's war3mapImported
 * files), and ACM's MPEG Layer-3 RIFF/WAVE files (format tag 0x55) named .wav (Castle Fight's alarm4.wav) or .mp3
 * (Run Kitty Run's intheend.mp3). The codec comes from the content, as retail's Miles backend reads it. */
TEST(sound, codec_follows_content_not_extension) {
    /* MPEGLAYER3WAVEFORMAT after cbSize: wID 1, fdwFlags 2, nBlockSize 417, nFramesPerBlock 1, nCodecDelay 1393. */
    static uint8_t const mpeg3[12] = { 1, 0, 2, 0, 0, 0, 0xa1, 1, 1, 0, 0x71, 5 };
    uint32_t size = 0;
    uint8_t *mp3 = sound_test_mp3(&size);
    sfxcache_t *cache = sound_test_load("dialogue.mp3");
    int length = cache ? cache->length : 0;

    T_NOT_NULL(mp3);
    T_ASSERT(length > 16000);
    if (!mp3 || size > sizeof(sound_test_file.data) - 128) { free(mp3); return; }
    memcpy(sound_test_file.data, mp3, size), sound_test_file.size = size;
    sound_test_file.name = "war3mapImported\\triple_kill.wav";
    cache = sound_test_load(sound_test_file.name);
    T_NOT_NULL(cache);
    T_EQ(cache ? cache->length : 0, length);
    FOR_LOOP(i, 2) {
        cstring_t name = i ? "war3mapImported\\intheend.mp3" : "war3mapImported\\alarm4.wav";
        sound_test_wav(name, &(soundTestWav_t){ .format = 0x55, .channels = 1, .rate = 44100, .align = 1,
                                                .extra = mpeg3, .extra_size = sizeof(mpeg3), .data = mp3, .size = size });
        cache = sound_test_load(name);
        T_NOT_NULL(cache);
        T_EQ(cache ? cache->length : 0, length);
        T_EQ(cache ? cache->loopstart : 0, -1);
    }
    free(mp3);
    sound_test_reset();
}

/* Any channel count downmixes to the mono cache by averaging each frame. */
TEST(sound, wav_downmixes_any_channel_count) {
    static int16_t const six[2][6] = { { 600, 1200, 0, -600, 3000, 2400 }, { -6, -6, -6, -6, -6, -6 } };
    static uint8_t const three[2][3] = { { 128 + 3, 128 + 3, 128 + 3 }, { 0, 128, 255 } };
    sfxcache_t *cache;

    sound_test_wav("six.wav", &(soundTestWav_t){ .format = 1, .channels = 6, .rate = 44100, .bits = 16,
                                                 .align = 12, .data = six, .size = sizeof(six) });
    cache = sound_test_load("six.wav");
    T_NOT_NULL(cache);
    T_EQ(cache ? cache->length : 0, 2);
    T_EQ(cache ? cache->data[0] : 0, 1100);
    T_EQ(cache ? cache->data[1] : 0, -6);
    sound_test_wav("three.wav", &(soundTestWav_t){ .format = 1, .channels = 3, .rate = 44100, .bits = 8,
                                                   .align = 3, .data = three, .size = sizeof(three) });
    cache = sound_test_load("three.wav");
    T_NOT_NULL(cache);
    T_EQ(cache ? cache->data[0] : 0, 3 << 8);
    T_EQ(cache ? cache->data[1] : 0, (-128 + 0 + 127) * 256 / 3);
    sound_test_reset();
}

/* 24- and 32-bit integer PCM keep their top 16 bits, float PCM scales [-1, 1], and WAVE_FORMAT_EXTENSIBLE
 * decodes as the format its SubFormat GUID names. */
TEST(sound, wav_reads_wide_float_and_extensible_pcm) {
    static uint8_t const pcm24[] = { 0x56, 0x34, 0x12, 0x00, 0x00, 0x80 };
    static uint8_t const pcm32[] = { 0x00, 0x00, 0xff, 0x7f };
    static float const ieee[] = { 0.5f, -1.0f, 2.0f };
    static int16_t const quad[] = { 400, 800, -400, 0 };
    /* cbSize payload: wValidBitsPerSample 16, dwChannelMask 0x33, KSDATAFORMAT_SUBTYPE_PCM. */
    static uint8_t const ext[22] = { 16, 0, 0x33, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0x10, 0, 0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71 };
    sfxcache_t *cache;

    sound_test_wav("24.wav", &(soundTestWav_t){ .format = 1, .channels = 1, .rate = 44100, .bits = 24, .align = 3,
                                                .data = pcm24, .size = sizeof(pcm24) });
    cache = sound_test_load("24.wav");
    T_EQ(cache ? cache->length : 0, 2);
    T_EQ(cache ? cache->data[0] : 0, 0x1234);
    T_EQ(cache ? cache->data[1] : 0, -32768);
    sound_test_wav("32.wav", &(soundTestWav_t){ .format = 1, .channels = 1, .rate = 44100, .bits = 32, .align = 4,
                                                .data = pcm32, .size = sizeof(pcm32) });
    cache = sound_test_load("32.wav");
    T_EQ(cache ? cache->data[0] : 0, 32767);
    sound_test_wav("float.wav", &(soundTestWav_t){ .format = 3, .channels = 1, .rate = 44100, .bits = 32,
                                                   .align = 4, .data = ieee, .size = sizeof(ieee) });
    cache = sound_test_load("float.wav");
    T_EQ(cache ? cache->length : 0, 3);
    T_EQ(cache ? cache->data[0] : 0, 16383);
    T_EQ(cache ? cache->data[1] : 0, -32767);
    T_EQ(cache ? cache->data[2] : 0, 32767);
    sound_test_wav("quad.wav", &(soundTestWav_t){ .format = 0xfffe, .channels = 4, .rate = 44100, .bits = 16,
                                                  .align = 8, .extra = ext, .extra_size = sizeof(ext),
                                                  .data = quad, .size = sizeof(quad) });
    cache = sound_test_load("quad.wav");
    T_EQ(cache ? cache->length : 0, 1);
    T_EQ(cache ? cache->data[0] : 0, 200);
    sound_test_reset();
}

/* IMA ADPCM: each block starts with a header per channel (first sample, step index), then 4-byte groups of
 * eight nibbles per channel, low nibble first. Expected values follow the IMA step and index tables. */
TEST(sound, ima_adpcm_wav_decodes_blocks) {
    static uint8_t const mono[] = { 0xe8, 0x03, 0, 0, 0x07, 0, 0, 0 };
    static uint8_t const stereo[] = { 0xe8, 0x03, 0, 0, 0, 0, 0, 0, 0x07, 0, 0, 0, 0, 0, 0, 0 };
    static int16_t const expected[] = { 1000, 1011, 1013, 1014, 1015, 1016, 1017, 1018, 1019 };
    sfxcache_t *cache;

    sound_test_wav("ima.wav", &(soundTestWav_t){ .format = 0x11, .channels = 1, .rate = 44100, .bits = 4,
                                                 .align = sizeof(mono), .extra = (uint8_t const[]){ 9, 0 },
                                                 .extra_size = 2, .data = mono, .size = sizeof(mono) });
    cache = sound_test_load("ima.wav");
    T_NOT_NULL(cache);
    T_EQ(cache ? cache->length : 0, 9);
    FOR_LOOP(i, 9) T_EQ(cache ? cache->data[i] : 0, expected[i]);
    sound_test_wav("ima2.wav", &(soundTestWav_t){ .format = 0x11, .channels = 2, .rate = 44100, .bits = 4,
                                                  .align = sizeof(stereo), .extra = (uint8_t const[]){ 9, 0 },
                                                  .extra_size = 2, .data = stereo, .size = sizeof(stereo) });
    cache = sound_test_load("ima2.wav");
    T_EQ(cache ? cache->length : 0, 9);
    FOR_LOOP(i, 9) T_EQ(cache ? cache->data[i] : 0, expected[i] / 2);
    sound_test_reset();
}

/* A data chunk that claims more bytes than the file holds plays the frames that are there, and a format no
 * decoder reads fails once per registration with the file named, not on every play. */
TEST(sound, truncated_and_unsupported_wavs_are_bounded) {
    static int16_t const two[] = { 100, -100 };
    sfxcache_t *cache;

    sound_test_wav("short.wav", &(soundTestWav_t){ .format = 1, .channels = 1, .rate = 44100, .bits = 16,
                                                   .align = 2, .data = two, .size = sizeof(two), .declared = 4000 });
    cache = sound_test_load("short.wav");
    T_EQ(cache ? cache->length : 0, 2);
    T_EQ(cache ? cache->data[1] : 0, -100);
    sound_test_wav("msadpcm.wav", &(soundTestWav_t){ .format = 2, .channels = 1, .rate = 44100, .bits = 4,
                                                     .align = 2, .data = two, .size = sizeof(two) });
    T_NULL(sound_test_load("msadpcm.wav"));
    T_EQ(sound_test_reads, 1);
    S_PlaySoundFile("msadpcm.wav");
    T_EQ(sound_test_reads, 1);
    sound_test_reset();
}

/* The sfx table follows the server's sound configstrings: Bleach vs One Piece registers more than Quake 2's
 * fixed 512 paths, and every one of them must still load. */
TEST(sound, sfx_table_grows_with_registered_paths) {
    char path[64];

    sound_test_reset();
    FOR_LOOP(i, 700) {
        snprintf(path, sizeof(path), "Sound\\Interface\\%u.wav", (unsigned)i);
        S_RegisterSound(path);
    }
    T_EQ(SOUND_TEST_SFX_COUNT, 700);
    T_EQ(sound_test_reads, 700);
    T_ASSERT(sound_test_has_sfx("Sound\\Interface\\699.wav"));
    S_BeginRegistration();
    S_RegisterSound("Sound\\Interface\\5.wav");
    S_EndRegistration();
    T_EQ(SOUND_TEST_SFX_COUNT, 1);
    T_ASSERT(sound_test_has_sfx("Sound\\Interface\\5.wav"));
    sound_test_reset();
}

/* A map's registration names every sound first and S_EndRegistration loads them together on several threads (a
 * campaign map decodes ~150 MP3 dialogue files); a sound named outside a registration still loads at once. */
TEST(sound, registration_loads_every_named_sound_at_its_end) {
    char path[64];

    sound_test_reset();
    S_BeginRegistration();
    FOR_LOOP(i, 24) {
        snprintf(path, sizeof(path), "voice%u.mp3", (unsigned)i);
        S_RegisterSound(path);
    }
    S_RegisterSound("broken.mp3");
    T_EQ(sound_test_reads, 0);
    T_ASSERT(!sound_test_has_sfx("voice0.mp3"));
    S_EndRegistration();
    T_EQ(sound_test_reads, 25);
    T_EQ(SOUND_TEST_SFX_COUNT, 25);
    FOR_LOOP(i, 24) {
        snprintf(path, sizeof(path), "voice%u.mp3", (unsigned)i);
        T_ASSERT(sound_test_has_sfx(path));
    }
    T_ASSERT(!sound_test_has_sfx("broken.mp3"));
    S_RegisterSound("dialogue.mp3");
    T_EQ(sound_test_reads, 26);
    T_ASSERT(sound_test_has_sfx("dialogue.mp3"));
    sound_test_reset();
}


static void sound_test_effects(float volume) { S_SetMix(&(soundMix_t){ .master = 1, .bus = { volume, 1, 1, 1 } }); }

TEST(sound, effects_volume_scales_effects_but_not_music_streams) {
    int16_t full[2] = {0}, half[2] = {0}, muted[2] = {0}, music[2] = {0};
    static int16_t music_samples[2] = { 12000, -8000 };

    sound_test_reset();
    sound_test_effects(1.0f);
    S_PlaySoundPacket("stereo.wav", NULL, false, 0, 1.0f, 0.0f, 0.0f);
    S_TestMix(full, 1);
    T_ASSERT(full[0] != 0 || full[1] != 0);

    sound_test_reset();
    sound_test_effects(0.5f);
    S_PlaySoundPacket("stereo.wav", NULL, false, 0, 1.0f, 0.0f, 0.0f);
    S_TestMix(half, 1);
    T_ASSERT(abs(full[0] - half[0] * 2) <= 1);
    T_ASSERT(abs(full[1] - half[1] * 2) <= 1);

    sound_test_reset();
    sound_test_effects(-1.0f);
    S_PlaySoundPacket("stereo.wav", NULL, false, 0, 1.0f, 0.0f, 0.0f);
    S_TestMix(muted, 1);
    T_EQ(muted[0], 0);
    T_EQ(muted[1], 0);
    T_FEQ(s.mix.bus[S_BUS_EFFECTS], 0.0f, 0.001f);
    sound_test_effects(2.0f);
    T_FEQ(s.mix.bus[S_BUS_EFFECTS], 1.0f, 0.001f);

    sound_test_reset();
    sound_test_effects(0.0f);
    s.streams[S_STREAM_MUSIC] = (sStreamState_t){
        .data = music_samples, .capacity = 1, .count = 1,
        .volume = 1.0f, .active = true,
    };
    S_TestMix(music, 1);
    T_EQ(music[0], music_samples[0]);
    T_EQ(music[1], music_samples[1]);
    s.streams[S_STREAM_MUSIC].data = NULL;
    sound_test_reset();
}

TEST(sound, important_sound_displaces_combat_when_channels_full) {
    sound_test_reset();
    for (int i = 0; i < S_MAX_CHANNELS; i++)
        S_PlaySoundPacket("dialogue.mp3", NULL, false, 0, 0.2f, 1, 0);
    S_PlaySoundPacket("dialogue.mp3", NULL, false, CHAN_PRIORITY(1000), 0.8f, 1, 0);
    T_FEQ(s.channels[0].master_vol, 0.8f, 0.001f);
    S_PlaySoundPacket("dialogue.mp3", NULL, false, 0, 0.1f, 1, 0);
    T_FEQ(s.channels[0].master_vol, 0.8f, 0.001f);
    sound_test_reset();
}

TEST(sound, equal_priority_finishes_and_free_channels_win_before_eviction) {
    sound_test_reset();
    for (int i = 0; i < S_MAX_CHANNELS; i++)
        S_PlaySoundPacket("dialogue.mp3", NULL, false, CHAN_PRIORITY(731), 0.3f, 1, 0);
    S_PlaySoundPacket("dialogue.mp3", NULL, false, CHAN_PRIORITY(731), 0.9f, 1, 0);
    for (int i = 0; i < S_MAX_CHANNELS; i++) T_FEQ(s.channels[i].master_vol, 0.3f, 0.001f);
    s.channels[3].active = false;
    S_PlaySoundPacket("dialogue.mp3", NULL, false, CHAN_PRIORITY(900), 0.9f, 1, 0);
    T_FEQ(s.channels[0].master_vol, 0.3f, 0.001f);
    T_FEQ(s.channels[3].master_vol, 0.9f, 0.001f);
    s.channels[5].priority = 5;
    s.channels[5].looping = true;
    S_PlaySoundPacket("dialogue.mp3", NULL, false, CHAN_PRIORITY(6), 0.6f, 1, 0);
    T_FEQ(s.channels[5].master_vol, 0.6f, 0.001f);
    T_ASSERT(!s.channels[5].looping);
    sound_test_reset();
}

static bool play_policy(soundPolicy_t policy, float volume) {
    return S_PlaySoundPolicy("dialogue.mp3", NULL, false, 0, volume, 1, 0, &policy);
}

TEST(sound, authored_channel_allows_three_units_and_rejects_fourth_equal_voice) {
    soundPolicy_t p = { .priority = 1000, .group = 1, .max_channel = 3, .max_total = 24,
        .max_duplicates = 4, .flags = SOUND_NO_DUPLICATE_USERS | SOUND_CHANNEL_PREEMPT };
    sound_test_reset();
    for (int i = 1; i <= 3; i++) { p.user = i; T_ASSERT(play_policy(p, .3f)); }
    p.user = 4; T_ASSERT(!play_policy(p, .9f));
    p.user = 1; p.priority = 2000; T_ASSERT(!play_policy(p, .9f));
    p.user = 4; T_ASSERT(play_policy(p, .8f));
    T_FEQ(s.channels[2].master_vol, .8f, .001f);
    sound_test_reset();
}

TEST(sound, priority_requires_permission_and_oldest_allows_equal) {
    soundPolicy_t p = { .priority = 100, .group = 7, .max_channel = 1, .max_total = 24, .max_duplicates = 4 };
    sound_test_reset();
    T_ASSERT(play_policy(p, .2f));
    p.priority = 200; T_ASSERT(!play_policy(p, .8f));
    p.priority = 100; p.flags = SOUND_CHANNEL_PREEMPT; T_ASSERT(!play_policy(p, .8f));
    p.flags = SOUND_CHANNEL_OLDEST; T_ASSERT(play_policy(p, .8f));
    T_FEQ(s.channels[0].master_vol, .8f, .001f);
    sound_test_reset();
}

TEST(sound, duplicate_file_preemption_is_strict_and_user_preemption_is_unconditional) {
    soundPolicy_t p = { .priority = 100, .user = 23, .group = 1, .max_channel = 3, .max_total = 24,
        .max_duplicates = 4, .flags = SOUND_NO_DUPLICATES | SOUND_DUPLICATE_PREEMPT };
    sound_test_reset();
    T_ASSERT(play_policy(p, .2f));
    T_ASSERT(!play_policy(p, .8f));
    p.priority++; T_ASSERT(play_policy(p, .8f));
    p.priority = 1; p.flags = SOUND_NO_DUPLICATE_USERS | SOUND_USER_PREEMPT;
    T_ASSERT(play_policy(p, .4f));
    T_FEQ(s.channels[0].master_vol, .4f, .001f);
    sound_test_reset();
}

TEST(sound, response_cooldown_starts_at_actual_completion_and_preemption) {
    soundPolicy_t p = { .priority = 1000, .user = 4, .group = 1, .max_channel = 3, .max_total = 24,
        .max_duplicates = 4, .cooldown_ms = 250, .flags = SOUND_NO_DUPLICATE_USERS };
    int16_t out[4];
    sound_test_reset();
    sound_test_ticks = 1000;
    T_ASSERT(play_policy(p, .2f));
    T_ASSERT(!play_policy(p, .2f));
    s.channels[0].pos = s.channels[0].sc->length;
    S_TestMix(out, 2); /* actual device completion, not a game-time deadline */
    sound_test_ticks = 1249; T_ASSERT(!play_policy(p, .2f));
    sound_test_ticks = 1250; T_ASSERT(play_policy(p, .2f));
    soundPolicy_t q = p; q.user = 5; q.max_channel = 1; q.flags = SOUND_CHANNEL_OLDEST;
    T_ASSERT(play_policy(q, .3f));
    sound_test_ticks = 1499; T_ASSERT(!play_policy(p, .2f));
    sound_test_ticks = 1500; T_ASSERT(play_policy(p, .2f));
    sound_test_reset();
}

TEST(sound, global_limit_requires_flags_and_accepts_equal_priority) {
    soundPolicy_t p = { .priority = 1000, .group = 1, .max_channel = 24, .max_total = 24, .max_duplicates = 4 };
    sound_test_reset();
    for (int i = 0; i < 24; i++) {
        char path[32]; snprintf(path, sizeof(path), "voice%d.mp3", i);
        T_ASSERT(S_PlaySoundPolicy(path, NULL, false, 0, .2f, 1, 0, &p));
    }
    p.priority = 2000; T_ASSERT(!play_policy(p, .8f));
    p.priority = 999; p.flags = SOUND_LIST_PREEMPT; T_ASSERT(!play_policy(p, .8f));
    p.priority = 1000; T_ASSERT(play_policy(p, .8f));
    T_FEQ(s.channels[23].master_vol, .8f, .001f); /* newest equal-priority channel head */
    p.priority = 1; p.flags = SOUND_LIST_OLDEST; T_ASSERT(play_policy(p, .4f));
    T_FEQ(s.channels[0].master_vol, .4f, .001f);
    sound_test_reset();
}

TEST(sound, filename_cap_is_separate_from_channel_cap) {
    soundPolicy_t p = { .priority = 100, .group = 0, .max_channel = 16, .max_total = 24, .max_duplicates = 4 };
    sound_test_reset();
    for (int i = 0; i < 4; i++) T_ASSERT(play_policy(p, .2f));
    T_ASSERT(!play_policy(p, .8f));
    p.flags = SOUND_CHANNEL_PREEMPT; p.priority = 200; T_ASSERT(!play_policy(p, .8f));
    p.flags = SOUND_CHANNEL_OLDEST; p.priority = 1; T_ASSERT(play_policy(p, .8f));
    T_FEQ(s.channels[0].master_vol, .8f, .001f);
    sound_test_reset();
}

TEST(sound, cooldown_wraps_and_map_stop_clears_identity) {
    soundPolicy_t p = { .priority = 1000, .user = 4, .group = 1, .max_channel = 3, .max_total = 24,
        .max_duplicates = 4, .cooldown_ms = 250, .flags = SOUND_NO_DUPLICATE_USERS };
    int16_t out[4];
    sound_test_reset();
    sound_test_ticks = 0xffffff80u;
    T_ASSERT(play_policy(p, .2f));
    s.channels[0].pos = s.channels[0].sc->length;
    S_TestMix(out, 2);
    sound_test_ticks = 121; T_ASSERT(!play_policy(p, .2f));
    sound_test_ticks = 122; T_ASSERT(play_policy(p, .2f));
    S_StopAllSounds(); T_ASSERT(play_policy(p, .2f));
    sound_test_reset();
}

TEST(sound, oldest_channel_ties_follow_retail_priority_list_order) {
    soundPolicy_t p = { .priority = 100, .group = 1, .max_channel = 2, .max_total = 24, .max_duplicates = 4 };
    sound_test_reset(); sound_test_ticks = 100;
    T_ASSERT(play_policy(p, .2f)); T_ASSERT(play_policy(p, .3f));
    p.flags = SOUND_CHANNEL_OLDEST;
    T_ASSERT(play_policy(p, .8f));
    T_FEQ(s.channels[1].master_vol, .8f, .001f); /* same timestamp: first in priority list */
    sound_test_reset();
}

/* 6f0b0c50 excludes IGNOREUSERNAME instances from the user hash. The flag
 * excludes existing sounds; it does not bypass an incoming NODUPEUSERNAMES check. */
TEST(sound, ignored_user_is_neither_duplicate_nor_user_preemption_victim) {
    soundPolicy_t p = { .priority = 100, .user = 12, .group = 1, .max_channel = 3, .max_total = 24,
        .max_duplicates = 4, .flags = SOUND_IGNORE_USER };
    sound_test_reset();
    T_ASSERT(play_policy(p, .2f));
    p.flags = SOUND_NO_DUPLICATE_USERS;
    T_ASSERT(play_policy(p, .3f));
    p.flags |= SOUND_IGNORE_USER;
    T_ASSERT(!play_policy(p, .4f));
    p.flags = SOUND_NO_DUPLICATE_USERS | SOUND_USER_PREEMPT;
    T_ASSERT(play_policy(p, .8f));
    T_FEQ(s.channels[0].master_vol, .2f, .001f);
    T_FEQ(s.channels[1].master_vol, .8f, .001f);
    sound_test_reset();
}

TEST(sound, final_sample_releases_channel_without_an_extra_device_callback) {
    soundPolicy_t p = { .priority = 1000, .user = 4, .group = 1, .max_channel = 1, .max_total = 24,
        .max_duplicates = 4, .cooldown_ms = 250, .flags = SOUND_NO_DUPLICATE_USERS };
    int16_t out[4];
    sound_test_reset(); sound_test_ticks = 1000;
    T_ASSERT(play_policy(p, .2f));
    s.channels[0].pos = s.channels[0].sc->length - 2;
    S_TestMix(out, 2);
    T_ASSERT(!s.channels[0].active);
    sound_test_ticks = 1249; T_ASSERT(!play_policy(p, .2f));
    sound_test_ticks = 1250; T_ASSERT(play_policy(p, .2f));
    sound_test_reset();
}

static void sound_expect_event(uint32_t request, uint32_t kind) {
    soundEvent_t event;
    T_ASSERT(S_PollSoundEvent(&event));
    T_EQ(event.request, request); T_EQ(event.event, kind); T_EQ(event.user, 4);
}

TEST(sound, feedback_follows_admission_delay_rejection_and_preemption) {
    soundPolicy_t p = { .priority = 1000, .user = 4, .request = 1, .group = 1, .max_channel = 3,
        .max_total = 24, .max_duplicates = 4, .flags = SOUND_NO_DUPLICATE_USERS };
    int16_t out[882]; soundEvent_t event;
    sound_test_reset();
    T_ASSERT(S_PlaySoundPolicy("dialogue.mp3", NULL, false, 0, 1, 0, .01f, &p));
    sound_expect_event(1, SOUND_ACCEPTED);
    T_ASSERT(!S_PollSoundEvent(&event));
    S_TestMix(out, 441); /* delay only: no sample and no portrait start */
    T_ASSERT(!S_PollSoundEvent(&event));
    S_TestMix(out, 1); sound_expect_event(1, SOUND_STARTED);
    p.request = 2; T_ASSERT(!play_policy(p, 1)); sound_expect_event(2, SOUND_REJECTED);
    p.request = 3; p.flags |= SOUND_USER_PREEMPT;
    T_ASSERT(play_policy(p, 1));
    sound_expect_event(1, SOUND_ENDED); sound_expect_event(3, SOUND_ACCEPTED);
    S_TestMix(out, 1); sound_expect_event(3, SOUND_STARTED);
    s.channels[0].pos = s.channels[0].sc->length - 1;
    S_TestMix(out, 1); sound_expect_event(3, SOUND_ENDED);
    S_TestMix(out, 1); T_ASSERT(!S_PollSoundEvent(&event));
    sound_test_reset();
}

/* Options, Sound, Unit Responses off: a sound marked SOUND_RESPONSE is refused and its sender told so, other policy
 * sounds still play, and turning responses back on admits them again. */
TEST(sound, muted_responses_are_rejected_and_other_sounds_play) {
    soundPolicy_t p = { .user = 4, .request = 1, .max_channel = 3, .max_total = 24, .max_duplicates = 4,
        .flags = SOUND_RESPONSE };
    soundEvent_t event;
    sound_test_reset();
    S_MuteSounds(SOUND_RESPONSE);
    T_ASSERT(!play_policy(p, 1)); sound_expect_event(1, SOUND_REJECTED);
    T_ASSERT(!s.channels[0].active);
    p.flags = 0; p.request = 2; T_ASSERT(play_policy(p, 1)); sound_expect_event(2, SOUND_ACCEPTED);
    S_MuteSounds(0);
    p.flags = SOUND_RESPONSE; p.request = 3;
    T_ASSERT(play_policy(p, 1)); sound_expect_event(3, SOUND_ACCEPTED);
    T_ASSERT(!S_PollSoundEvent(&event));
    sound_test_reset();
}

TEST(sound, feedback_rejects_missing_audio_and_survives_backpressure_and_stop) {
    soundPolicy_t p = { .user = 4, .request = 1, .max_channel = 3, .max_total = 24,
        .max_duplicates = 4, .flags = SOUND_NO_DUPLICATE_USERS };
    soundEvent_t event;
    sound_test_reset();
    T_ASSERT(!S_PlaySoundPolicy("missing.wav", NULL, false, 0, 1, 0, 0, &p));
    sound_expect_event(1, SOUND_REJECTED);
    p.request = 2; s.initialized = false;
    T_ASSERT(!play_policy(p, 1)); sound_expect_event(2, SOUND_REJECTED);
    s.initialized = true; p.request = 3; T_ASSERT(play_policy(p, 1));
    for (int i = 4; i < 304; i++) { p.request = i; T_ASSERT(!play_policy(p, 1)); }
    S_StopAllSounds();
    sound_expect_event(3, SOUND_ACCEPTED);
    for (int i = 4; i < 304; i++) sound_expect_event(i, SOUND_REJECTED);
    sound_expect_event(3, SOUND_ENDED); /* stopped before its first sample */
    T_ASSERT(!S_PollSoundEvent(&event));
    sound_test_reset();
}


TEST(sound, uisounds_slk_rows_become_named_kits_without_soundentries_dbc) {
    sSoundKit_t const *kit;

    sound_test_reset();
    S_LoadSoundEntries();
    T_EQ(s.slk_row_count, 2);
    T_EQ(s.kit_count, 2); /* NoFiles has nothing to play and is not registered */
    kit = &s.kits[1];
    T_STREQ(kit->name, "GlueScreenClick");
    T_STREQ(kit->directoryBase, "Sound\\Interface");
    T_STREQ(kit->files[0], "BigButtonClick.wav");
    T_STREQ(kit->files[1], "Alt.wav");
    T_FEQ(kit->volume, 100.0f / 127.0f, 0.0001f);

    /* FileNames variants are picked per play; each variant loads once through its own path-keyed sfx. */
    srand(1);
    sound_test_reads = 0;
    bool saw_first = false, saw_second = false;
    FOR_LOOP(i, 32) {
        S_PlaySoundByName(i ? "GlueScreenClick" : "glueScreenClick");
        saw_first |= sound_test_has_sfx("Sound\\Interface\\BigButtonClick.wav");
        saw_second |= sound_test_has_sfx("Sound\\Interface\\Alt.wav");
    }
    T_ASSERT(saw_first);
    T_ASSERT(saw_second);
    T_EQ(sound_test_reads, 2);
    S_PlaySoundByName("NoFiles");
    T_EQ(sound_test_reads, 2);
    S_StopAllSounds();
    S_PlaySoundByNameVolume("GlueScreenClick", 0.35f);
    T_ASSERT(s.channels[0].active);
    T_EQ(s.channels[0].bus, S_BUS_INTERFACE);
    T_FEQ(s.channels[0].master_vol, (100.0f / 127.0f) * 0.35f, 0.001f);
    S_StopAllSounds();
    S_PlaySoundByNameVolume("GlueScreenClick", 0.0f);
    T_ASSERT(!s.channels[0].active);

    S_StopAllSounds();
    FS_SLKFreeRows(sound_test_slk_schema, s.slk_rows, s.slk_row_count, sizeof(soundTestSlkRow_t));
    sound_test_reset();
}

/* Reforged maps save stock audio paths with .flac while 1.29.2 archives hold .wav or .mp3. */
/* A Reforged file is Ogg or FLAC under its .flac name: the system's decoder reads it, and what it cannot read plays the
 * classic recording of the same name instead of nothing. */
TEST(sound, reforged_file_decodes_or_plays_the_classic_one) {
    static uint8_t const torn[] = "OggS, and no more of it";
    sfxcache_t *cache;
#ifdef __APPLE__
    FILE *file = fopen("tests/resources/sound-test.flac", "rb");
    T_ASSERT(file);
    sound_test_reset();
    sound_test_file.name = "tone.flac";
    sound_test_file.size = file ? (uint32_t)fread(sound_test_file.data, 1, sizeof(sound_test_file.data), file) : 0;
    if (file) fclose(file);
    S_RegisterSound("tone.flac");
    cache = s.known_sfx[0].cache;
    T_NOT_NULL(cache);
    if (cache) {
        int peak = 0;
        FOR_LOOP(i, cache->length) peak = MAX(peak, abs(cache->data[i]));
        T_ASSERT(cache->length > 16000 && peak > 1000);
    }
#endif
    sound_test_reset();
    sound_test_file.name = "stereo.flac", sound_test_file.size = sizeof(torn);
    memcpy(sound_test_file.data, torn, sizeof(torn));
    S_RegisterSound("stereo.flac");
    cache = s.known_sfx[0].cache;
    T_NOT_NULL(cache);
    if (cache) T_EQ(cache->data[0], 16256);
    sound_test_file.name = "gone.flac";
    S_RegisterSound("gone.flac");
    T_NULL(s.known_sfx[1].cache);
    sound_test_reset();
}

TEST(sound, flac_path_falls_back_to_wav_or_mp3) {
    sfxcache_t *cache;
    uint32_t before;

    sound_test_reset();
    S_RegisterSound("stereo.flac");
    T_EQ(SOUND_TEST_SFX_COUNT, 1);
    cache = s.known_sfx[0].cache;
    T_NOT_NULL(cache);
    if (cache) {
        T_EQ(cache->length, 2);
        T_EQ(cache->data[0], 16256);
    }

    S_RegisterSound("dialogue.FLAC");
    T_EQ(SOUND_TEST_SFX_COUNT, 2);
    cache = s.known_sfx[1].cache;
    T_NOT_NULL(cache);
    if (cache) T_ASSERT(cache->length > 16000);

    S_RegisterSound("missing.flac");
    T_NULL(s.known_sfx[2].cache);
    before = sound_test_reads;
    S_RegisterSound("missing.flac");
    T_EQ(sound_test_reads, before);

    before = sound_test_reads;
    S_RegisterSound("missing.wav");
    T_EQ(sound_test_reads, before + 1);
    sound_test_reset();
}

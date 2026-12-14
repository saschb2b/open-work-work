/*
 * t_sound_file_duration_round.c -- GetSoundFileDuration rounds to the nearest ms (#1839). 1.29.2 measured with the
 * discovery session's sound-natives probe: Sound\Interface\Warning.wav (41983 frames at 22050 Hz, 1903.99 ms) reads
 * 1904 and FootmanWhat1.wav (599.86 ms) 600, where ours truncated to 1903 and 599; Human1.mp3 reads 273032 where
 * ours summed each frame's microseconds truncated and lost 5 ms. GoodJob.wav (2548.39 ms) is 2548 on both.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

#define SFR_WARNING_FRAMES 41983 // Warning.wav's frames: 16-bit mono at 22050 Hz, 1903.99 ms
#define SFR_MP3_FRAMES 2000 // MPEG-1 Layer III frames of 1152 samples at 44.1 kHz: 52244.898 ms in all
#define SFR_MP3_FRAME_BYTES 208 // a 64 kbps 44.1 kHz frame without padding

/* A PCM WAV header for `bytes` of data at `rate` Hz, 16-bit mono, followed by silence. */
static uint8_t *sfr_wav(uint32_t rate, uint32_t bytes, uint32_t *size) {
    uint8_t *wav = calloc(1, 44 + bytes);
    uint32_t const riff = 36 + bytes, fmt = 16, byte_rate = rate * 2;
    uint16_t const pcm = 1, mono = 1, align = 2, bits = 16;
    memcpy(wav, "RIFF", 4), memcpy(wav + 4, &riff, 4), memcpy(wav + 8, "WAVEfmt ", 8), memcpy(wav + 16, &fmt, 4);
    memcpy(wav + 20, &pcm, 2), memcpy(wav + 22, &mono, 2), memcpy(wav + 24, &rate, 4);
    memcpy(wav + 28, &byte_rate, 4), memcpy(wav + 32, &align, 2), memcpy(wav + 34, &bits, 2);
    memcpy(wav + 36, "data", 4), memcpy(wav + 40, &bytes, 4);
    *size = 44 + bytes;
    return wav;
}

TEST(wc3_sound_file_duration_round, wav_and_mp3_lengths_round_to_the_nearest_ms) {
    uint32_t size;
    uint8_t *wav = sfr_wav(22050, SFR_WARNING_FRAMES * 2, &size);
    uint8_t *mp3 = calloc(SFR_MP3_FRAMES, SFR_MP3_FRAME_BYTES);

    T_EQ(G_AudioDurationFromMemory("Warning.wav", wav, size), 1904);
    free(wav);
    wav = sfr_wav(22050, 56194 * 2, &size); /* GoodJob.wav's 2548.39 ms still reads 2548 */
    T_EQ(G_AudioDurationFromMemory("GoodJob.wav", wav, size), 2548);
    free(wav);
    FOR_LOOP(i, SFR_MP3_FRAMES) memcpy(mp3 + i * SFR_MP3_FRAME_BYTES, (uint8_t[]){ 0xff, 0xfb, 0x50, 0x00 }, 4);
    T_EQ(G_AudioDurationFromMemory("Human1.mp3", mp3, SFR_MP3_FRAMES * SFR_MP3_FRAME_BYTES), 52245);
    free(mp3);
}

#endif

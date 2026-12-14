/*
 * t_sound_duration_file.c -- GetSoundDuration answers the sound file's length (#1838). 1.29.2 measured with
 * tools/parity/probes/sound-natives.j: a new, never started GoodJob.wav reads 2548, the same after StartSound, a
 * label sound its file's length (QuestNew 3750), and Warning.wav after SetSoundDuration(s, 1234) still 1904: the
 * set value is never read back. Ours read only what SetSoundDuration wrote, 0 for a sound that never called it, so
 * TriggerSleepAction(GetSoundDurationBJ(s)) waited 0 s.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

#define SDF_PATH "Sound\\Test\\Voice.wav"
#define SDF_SAMPLES 12000 // frames; 1.5 s at the WAV's 8000 Hz, a whole number of ms so rounding does not matter

static __typeof__(gi.AccessAsset) sdf_old_access;
static uint32_t sdf_reads; /* reads of the test WAV: the length is read once per sound index and map */

/* An 8-bit mono 8000 Hz WAV of SDF_SAMPLES frames, as tools/wc3fixturegen.py writes its fixture sounds. */
static gameAssetIO_t sdf_wav(void) {
    uint32_t const size = 44 + SDF_SAMPLES;
    uint8_t *wav = calloc(1, size);
    uint32_t const riff = size - 8, fmt = 16, rate = 8000, data = SDF_SAMPLES;
    uint16_t const pcm = 1, mono = 1, align = 1, bits = 8;
    memcpy(wav, "RIFF", 4), memcpy(wav + 4, &riff, 4), memcpy(wav + 8, "WAVEfmt ", 8), memcpy(wav + 16, &fmt, 4);
    memcpy(wav + 20, &pcm, 2), memcpy(wav + 22, &mono, 2), memcpy(wav + 24, &rate, 4), memcpy(wav + 28, &rate, 4);
    memcpy(wav + 32, &align, 2), memcpy(wav + 34, &bits, 2), memcpy(wav + 36, "data", 4), memcpy(wav + 40, &data, 4);
    return (gameAssetIO_t){ .bytes = wav, .size = size };
}

/* Serves the test WAV; every other file comes from the fixture archive. */
static bool sdf_access_asset(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    if (mode == GAME_ASSET_READ && io && path && !strcasecmp(path, SDF_PATH)) return sdf_reads++, *io = sdf_wav(), true;
    return sdf_old_access(path, mode, io);
}

TEST(wc3_sound_duration_file, get_sound_duration_reads_the_file) {
    setup_test_world();
    sdf_old_access = gi.AccessAsset;
    gi.AccessAsset = sdf_access_asset;
    T_EQ(G_SoundFileDuration(SDF_PATH), 1500);
    sdf_reads = 0;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local sound s = CreateSound(\"Sound\\\\Test\\\\Voice.wav\", false, false, false, 10, 10, \"\")\n"
        "  local sound missing = CreateSound(\"Sound\\\\NoSuchFile.wav\", false, false, false, 10, 10, \"\")\n"
        "  call BJassAssert(GetSoundDuration(s) == 1500, \"a new sound lasts its file\")\n"
        "  call StartSound(s)\n"
        "  call BJassAssert(GetSoundDuration(s) == 1500, \"and still after StartSound\")\n"
        "  call SetSoundDuration(s, 1234)\n"
        "  call BJassAssert(GetSoundDuration(s) == 1500, \"SetSoundDuration changes nothing readable\")\n"
        "  call BJassAssert(GetSoundDuration(missing) == 0, \"a missing file lasts 0\")\n"
        "endfunction\n"
        "function SDF_Again takes nothing returns nothing\n"
        "  local sound s = CreateSound(\"Sound\\\\Test\\\\Voice.wav\", false, false, false, 10, 10, \"\")\n"
        "  call BJassAssert(GetSoundDuration(s) == 1500, \"the next map reads the file again\")\n"
        "endfunction\n"));
    T_EQ(sdf_reads, 1); /* three reads of one sound index, one file read */
    G_ResetSoundPresentationState(); /* a new map */
    jass_callbyname(level.vm, "SDF_Again", false);
    T_EQ(sdf_reads, 2);
    gi.AccessAsset = sdf_old_access;
    T_ASSERT(!jass_rterror_pending(level.vm));
}

#endif

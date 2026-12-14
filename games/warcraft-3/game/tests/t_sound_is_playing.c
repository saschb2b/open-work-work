/*
 * t_sound_is_playing.c -- GetSoundIsPlaying answers from the sound's life (#1836). 1.29.2 measured with the
 * discovery session's sound-natives probe: a started sound reads playing=1 until its file's length has passed
 * (GoodJob.wav, 2548 ms: 0 at +2.85 s), StopSound ends it at once, a looping sound plays until StopSound, and a
 * missing file never plays. Ours answered false for every sound, so "loop exitwhen not GetSoundIsPlaying(s)" fell
 * through at once.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

#define SIP_PATH "Sound\\Test\\Beep.wav"
#define SIP_SAMPLES 12000 // frames; 1.5 s at the WAV's 8000 Hz

static __typeof__(gi.AccessAsset) sip_old_access;

/* An 8-bit mono 8000 Hz WAV of SIP_SAMPLES frames, as tools/wc3fixturegen.py writes its fixture sounds. */
static gameAssetIO_t sip_wav(void) {
    uint32_t const size = 44 + SIP_SAMPLES;
    uint8_t *wav = calloc(1, size);
    uint32_t const riff = size - 8, fmt = 16, rate = 8000, data = SIP_SAMPLES;
    uint16_t const pcm = 1, mono = 1, align = 1, bits = 8;
    memcpy(wav, "RIFF", 4), memcpy(wav + 4, &riff, 4), memcpy(wav + 8, "WAVEfmt ", 8), memcpy(wav + 16, &fmt, 4);
    memcpy(wav + 20, &pcm, 2), memcpy(wav + 22, &mono, 2), memcpy(wav + 24, &rate, 4), memcpy(wav + 28, &rate, 4);
    memcpy(wav + 32, &align, 2), memcpy(wav + 34, &bits, 2), memcpy(wav + 36, "data", 4), memcpy(wav + 40, &data, 4);
    return (gameAssetIO_t){ .bytes = wav, .size = size };
}

static bool sip_access_asset(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    if (mode == GAME_ASSET_READ && io && path && !strcasecmp(path, SIP_PATH)) return *io = sip_wav(), true;
    return sip_old_access(path, mode, io);
}

/* Runs `fn` at `ms` on the game clock. */
static void sip_at(uint32_t ms, cstring_t fn) {
    level.time = ms;
    jass_callbyname(level.vm, fn, false);
}

TEST(wc3_sound_is_playing, a_started_sound_plays_for_its_files_length) {
    setup_test_world();
    sip_old_access = gi.AccessAsset;
    gi.AccessAsset = sip_access_asset;
    level.time = 1000;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  sound sip_once = null\n"
        "  sound sip_loop = null\n"
        "  sound sip_missing = null\n"
        "endglobals\n"
        "function SIP_Early takes nothing returns nothing\n"
        "  call BJassAssert(GetSoundIsPlaying(sip_once), \"1 s in, the 1.5 s sound plays\")\n"
        "  call BJassAssert(GetSoundIsPlaying(sip_loop), \"the loop plays\")\n"
        "endfunction\n"
        "function SIP_Late takes nothing returns nothing\n"
        "  call BJassAssert(not GetSoundIsPlaying(sip_once), \"1.6 s in, it has ended\")\n"
        "  call BJassAssert(GetSoundIsPlaying(sip_loop), \"the loop plays on\")\n"
        "  call StopSound(sip_loop, false, false)\n"
        "  call BJassAssert(not GetSoundIsPlaying(sip_loop), \"StopSound ends it at once\")\n"
        "  call StartSound(sip_once)\n"
        "  call BJassAssert(GetSoundIsPlaying(sip_once), \"a sound started again plays again\")\n"
        "  call StopSound(sip_once, false, false)\n"
        "  call BJassAssert(not GetSoundIsPlaying(sip_once), \"StopSound ends a one-shot too\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set sip_once = CreateSound(\"Sound\\\\Test\\\\Beep.wav\", false, false, false, 10, 10, \"\")\n"
        "  set sip_loop = CreateSound(\"Sound\\\\Test\\\\Beep.wav\", true, false, false, 10, 10, \"\")\n"
        "  set sip_missing = CreateSound(\"Sound\\\\NoSuchFile.wav\", false, false, false, 10, 10, \"\")\n"
        "  call BJassAssert(not GetSoundIsPlaying(sip_once), \"a sound not started does not play\")\n"
        "  call StartSound(sip_once)\n"
        "  call StartSound(sip_loop)\n"
        "  call StartSound(sip_missing)\n"
        "  call BJassAssert(GetSoundIsPlaying(sip_once), \"StartSound starts it\")\n"
        "  call BJassAssert(not GetSoundIsPlaying(sip_missing), \"a missing file never plays\")\n"
        "  call BJassAssert(not GetSoundIsLoading(sip_once), \"the game loads no sound\")\n"
        "endfunction\n"));
    sip_at(2000, "SIP_Early");
    sip_at(2600, "SIP_Late");
    gi.AccessAsset = sip_old_access;
    level.time = 0;
    T_ASSERT(!jass_rterror_pending(level.vm));
}

#endif

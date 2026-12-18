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
#include "../audio/script_playback.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

#define SIP_PATH "Sound\\Test\\Beep.wav"
#define SIP_PATH2 "Sound\\Test\\Beep2.wav"
#define SIP_LOOP_PATH "Sound\\Test\\Loop.wav"
#define SIP_CASE_PATH "Sound\\Test\\Case.wav"
#define SIP_SAMPLES 12000 // frames; 1.5 s at the WAV's 8000 Hz

static __typeof__(gi.AccessAsset) sip_old_access;
static unsigned sip_starts;
static unsigned sip_controls;
static int sip_next_index;
static char sip_index_keys[32][128];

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

static bool sip_is_fixture_wav(cstring_t path) {
    return path && (!strcasecmp(path, SIP_PATH) || !strcasecmp(path, SIP_PATH2) ||
                    !strcasecmp(path, SIP_LOOP_PATH) || !strcasecmp(path, SIP_CASE_PATH));
}

static bool sip_access_asset(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    if (mode == GAME_ASSET_READ && io && sip_is_fixture_wav(path)) return *io = sip_wav(), true;
    return sip_old_access(path, mode, io);
}

static int sip_lookup_index(cstring_t key) {
    for (int i = 0; i < sip_next_index; i++)
        if (!strcasecmp(sip_index_keys[i], key)) return 100 + i;
    if (sip_next_index >= (int)(sizeof(sip_index_keys) / sizeof(sip_index_keys[0]))) return 0;
    strlcpy(sip_index_keys[sip_next_index], key, sizeof(sip_index_keys[0]));
    return 100 + sip_next_index++;
}

static int sip_sound_index(cstring_t path) { return path && path[0] ? sip_lookup_index(path) : 0; }

static int sip_sound_index_alias(cstring_t path, cstring_t alias) {
    return alias && alias[0] ? sip_lookup_index(alias) : sip_sound_index(path);
}

static void sip_sound_playback(vec3_t const *origin, edict_t *ent, int channel, int index, float gain,
                               float attenuation, float offset, soundPolicy_t const *policy,
                               soundPlayback_t *playback) {
    (void)origin; (void)ent; (void)channel; (void)index; (void)gain; (void)attenuation; (void)offset; (void)policy;
    sip_starts++;
    if (playback && !playback->group) playback->group = sip_starts;
}

static void sip_write_control(pfWriteType_t type, void const *value) {
    (void)type;
    if (*(int32_t const *)value == svc_sound_control) sip_controls++;
}

static void sip_multicast(vec3_t const *origin, multicast_t delivery) { (void)origin; (void)delivery; }

static cstring_t const sip_ui_slk =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"SoundLabel\"\n"
    "C;X2;K\"FileNames\"\n"
    "C;X3;K\"DirectoryBase\"\n"
    "C;X4;K\"Volume\"\n"
    "C;X5;K\"Pitch\"\n"
    "C;X6;K\"PitchVariance\"\n"
    "C;X7;K\"Priority\"\n"
    "C;X8;K\"Channel\"\n"
    "C;X9;K\"Flags\"\n"
    "C;Y2;X1;K\"TestQuestNew\"\n"
    "C;X2;K\"Beep.wav\"\n"
    "C;X3;K\"Sound\\Test\\\"\n"
    "C;X4;K127\n"
    "C;X5;K1\n"
    "C;X6;K0\n"
    "C;X7;K100\n"
    "C;X8;K8\n"
    "C;X9;K\"\"\n"
    "C;Y3;X1;K\"TestBeep2\"\n"
    "C;X2;K\"Beep2.wav\"\n"
    "C;X3;K\"Sound\\Test\\\"\n"
    "C;X4;K127\n"
    "C;X5;K1\n"
    "C;X6;K0\n"
    "C;X7;K100\n"
    "C;X8;K8\n"
    "C;X9;K\"\"\n"
    "E\n";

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
        "  set sip_loop = CreateSound(\"Sound\\\\Test\\\\Loop.wav\", true, false, false, 10, 10, \"\")\n"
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

TEST(wc3_sound_is_playing, kill_sound_when_done_ends_readback_without_stopping_audio_and_blocks_restart) {
    gameTestMedia_t const media = game_test_media;
    __typeof__(gi.Write) const write = gi.Write;
    __typeof__(gi.multicast) const multicast = gi.multicast;
    setup_test_world();
    G_ResetSoundPresentationState();
    sip_old_access = gi.AccessAsset;
    gi.AccessAsset = sip_access_asset;
    game_test_media.SoundIndex = sip_sound_index;
    game_test_media.SoundIndexAlias = sip_sound_index_alias;
    game_test_media.SoundPlayback = sip_sound_playback;
    gi.Write = sip_write_control;
    gi.multicast = sip_multicast;
    sip_starts = sip_controls = 0;
    sip_next_index = 0;
    level.time = 1000;

    T_ASSERT(run_test_jass(
        "globals\n"
        "  sound kwd_active = null\n"
        "  sound kwd_before = null\n"
        "  sound kwd_done = null\n"
        "  sound kwd_loop = null\n"
        "  sound kwd_loop_fade = null\n"
        "endglobals\n"
        "function KWD_AfterDone takes nothing returns nothing\n"
        "  call BJassAssert(not GetSoundIsPlaying(kwd_active), \"killed active stays false\")\n"
        "  call StartSound(kwd_active)\n"
        "  call BJassAssert(not GetSoundIsPlaying(kwd_active), \"killed active cannot restart after finish\")\n"
        "  call BJassAssert(not GetSoundIsPlaying(kwd_done), \"finished one-shot ended\")\n"
        "  call KillSoundWhenDone(kwd_done)\n"
        "  call BJassAssert(GetSoundDuration(kwd_done) == 1500, \"duration stays readable after done kill\")\n"
        "  call StartSound(kwd_done)\n"
        "  call BJassAssert(not GetSoundIsPlaying(kwd_done), \"killed finished handle cannot restart\")\n"
        "  call StopSound(kwd_loop, false, false)\n"
        "  call StartSound(kwd_loop)\n"
        "  call BJassAssert(not GetSoundIsPlaying(kwd_loop), \"killed loop cannot restart after stop\")\n"
        "  call StopSound(kwd_loop_fade, false, true)\n"
        "  call BJassAssert(not GetSoundIsPlaying(kwd_loop_fade), \"fade stop on killed loop stays false\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local sound same_file = CreateSound(\"Sound\\\\Test\\\\Beep.wav\", false, false, false, 10, 10, \"\")\n"
        "  call KillSoundWhenDone(null)\n"
        "  call BJassAssert(not GetSoundIsPlaying(null), \"null does not play\")\n"
        "  call BJassAssert(not GetSoundIsLoading(null), \"null is not loading\")\n"
        "  set kwd_active = CreateSound(\"Sound\\\\Test\\\\Beep.wav\", false, false, false, 10, 10, \"\")\n"
        "  call StartSound(kwd_active)\n"
        "  call BJassAssert(GetSoundIsPlaying(kwd_active), \"started before KillSoundWhenDone\")\n"
        "  call KillSoundWhenDone(kwd_active)\n"
        "  call BJassAssert(not GetSoundIsPlaying(kwd_active), \"KillSoundWhenDone clears playing immediately\")\n"
        "  call BJassAssert(not GetSoundIsLoading(kwd_active), \"KillSoundWhenDone clears loading\")\n"
        "  call BJassAssert(GetSoundDuration(kwd_active) == 1500, \"started handle keeps duration after kill\")\n"
        "  call StartSound(same_file)\n"
        "  call BJassAssert(not GetSoundIsPlaying(same_file), \"same-frame start after KillSoundWhenDone refused\")\n"
        "  set kwd_before = CreateSound(\"Sound\\\\Test\\\\Beep2.wav\", false, false, false, 10, 10, \"\")\n"
        "  call KillSoundWhenDone(kwd_before)\n"
        "  call BJassAssert(GetSoundDuration(kwd_before) == 0, \"unstarted kill invalidates handle at once\")\n"
        "  call StartSound(kwd_before)\n"
        "  call BJassAssert(not GetSoundIsPlaying(kwd_before), \"unstarted kill cannot start\")\n"
        "  set kwd_done = CreateSound(\"Sound\\\\Test\\\\Beep2.wav\", false, false, false, 10, 10, \"\")\n"
        "  call StartSound(kwd_done)\n"
        "  set kwd_loop = CreateSound(\"Sound\\\\Test\\\\Loop.wav\", true, false, false, 10, 10, \"\")\n"
        "  call StartSound(kwd_loop)\n"
        "  call KillSoundWhenDone(kwd_loop)\n"
        "  call BJassAssert(not GetSoundIsPlaying(kwd_loop), \"loop KillSoundWhenDone clears playing at once\")\n"
        "  call BJassAssert(GetSoundDuration(kwd_loop) == 1500, \"loop keeps duration after kill\")\n"
        "  set kwd_loop_fade = CreateSound(\"Sound\\\\Test\\\\Case.wav\", true, false, false, 10, 100, \"\")\n"
        "  call StartSound(kwd_loop_fade)\n"
        "  call KillSoundWhenDone(kwd_loop_fade)\n"
        "endfunction\n"));
    T_EQ(sip_starts, 4u);
    T_EQ(sip_controls, 0u);
    sip_at(3000, "KWD_AfterDone");
    T_EQ(sip_starts, 4u);
    T_EQ(sip_controls, 2u);
    T_ASSERT(!jass_rterror_pending(level.vm));

    gi.Write = write;
    gi.multicast = multicast;
    gi.AccessAsset = sip_old_access;
    game_test_media = media;
    level.time = 0;
    G_ResetSoundPresentationState();
}

TEST(wc3_sound_is_playing, same_frame_dedup_and_active_repeat_cover_labels_loops_and_case) {
    gameTestMedia_t const media = game_test_media;
    setup_test_world();
    G_ResetSoundPresentationState();
    slkTestData_t *rows = parse_slk_string(sip_ui_slk);
    slkTestData_t *old_ui = G_SetSLKRows("UISounds", rows);
    sip_old_access = gi.AccessAsset;
    gi.AccessAsset = sip_access_asset;
    game_test_media.SoundIndex = sip_sound_index;
    game_test_media.SoundIndexAlias = sip_sound_index_alias;
    game_test_media.SoundPlayback = sip_sound_playback;
    sip_starts = 0;
    sip_next_index = 0;
    level.time = 1000;

    T_ASSERT(run_test_jass(
        "globals\n"
        "  sound lbl_first = null\n"
        "  sound loop_first = null\n"
        "endglobals\n"
        "function DD_Mid takes nothing returns nothing\n"
        "  local sound later = CreateSound(\"Sound\\\\Test\\\\Beep.wav\", false, false, false, 10, 10, \"\")\n"
        "  call StartSound(lbl_first)\n"
        "  call StartSound(loop_first)\n"
        "  call StartSound(later)\n"
        "  call BJassAssert(GetSoundIsPlaying(later), \"later frame admits a second handle of the same file\")\n"
        "endfunction\n"
        "function DD_End takes nothing returns nothing\n"
        "  call BJassAssert(not GetSoundIsPlaying(lbl_first), \"repeated label start kept original end time\")\n"
        "  call BJassAssert(GetSoundIsPlaying(loop_first), \"loop remains playing\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local sound raw_same = CreateSound(\"Sound\\\\Test\\\\Beep.wav\", false, false, false, 10, 10, \"\")\n"
        "  local sound lbl_a = CreateSoundFromLabel(\"TestBeep2\", false, false, false, 10, 10)\n"
        "  local sound lbl_b = CreateSoundFromLabel(\"TestBeep2\", false, false, false, 10, 10)\n"
        "  local sound loop_b = CreateSound(\"Sound\\\\Test\\\\Loop.wav\", true, false, false, 10, 10, \"\")\n"
        "  local sound case_a = CreateSound(\"Sound\\\\Test\\\\Case.wav\", false, false, false, 10, 10, \"\")\n"
        "  local sound case_b = CreateSound(\"sound\\\\test\\\\case.wav\", false, false, false, 10, 10, \"\")\n"
        "  local sound missing_lbl = CreateSoundFromLabel(\"NoSuchLabel\", false, false, false, 10, 10)\n"
        "  set lbl_first = CreateSoundFromLabel(\"TestQuestNew\", false, false, false, 10, 10)\n"
        "  set loop_first = CreateSound(\"Sound\\\\Test\\\\Loop.wav\", true, false, false, 10, 10, \"\")\n"
        "  call StartSound(lbl_first)\n"
        "  call StartSound(raw_same)\n"
        "  call BJassAssert(GetSoundIsPlaying(lbl_first), \"label start plays\")\n"
        "  call BJassAssert(not GetSoundIsPlaying(raw_same), \"same-frame raw copy of label file refused\")\n"
        "  call StartSound(lbl_a)\n"
        "  call StartSound(lbl_b)\n"
        "  call BJassAssert(GetSoundIsPlaying(lbl_a), \"first label plays\")\n"
        "  call BJassAssert(not GetSoundIsPlaying(lbl_b), \"same-frame duplicate label refused\")\n"
        "  call StartSound(loop_first)\n"
        "  call StartSound(loop_b)\n"
        "  call BJassAssert(GetSoundIsPlaying(loop_first), \"first loop plays\")\n"
        "  call BJassAssert(not GetSoundIsPlaying(loop_b), \"same-frame duplicate loop refused\")\n"
        "  call StartSound(case_a)\n"
        "  call StartSound(case_b)\n"
        "  call BJassAssert(GetSoundIsPlaying(case_a), \"mixed-case first plays\")\n"
        "  call BJassAssert(not GetSoundIsPlaying(case_b), \"same-frame case-insensitive duplicate refused\")\n"
        "  call StartSound(missing_lbl)\n"
        "  call BJassAssert(not GetSoundIsPlaying(missing_lbl), \"missing label never plays\")\n"
        "  call BJassAssert(not GetSoundIsLoading(missing_lbl), \"missing label is not loading\")\n"
        "endfunction\n"));
    T_EQ(sip_starts, 4u);
    sip_at(1500, "DD_Mid");
    T_EQ(sip_starts, 5u);
    sip_at(2600, "DD_End");
    T_ASSERT(!jass_rterror_pending(level.vm));

    gi.AccessAsset = sip_old_access;
    G_SetSLKRows("UISounds", old_ui);
    free_slk_rows(rows);
    game_test_media = media;
    level.time = 0;
    G_ResetSoundPresentationState();
}

#endif

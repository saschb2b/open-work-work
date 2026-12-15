#ifdef BZ_TESTS
#include "t_utils.h"

static unsigned asr_starts;

static int asr_index(cstring_t path) { return 412; }

/* Give independent handles distinct groups just as the server does. */
static void asr_start(vec3_t const *origin, edict_t *ent, int channel, int index, float gain, float attenuation,
                      float offset, soundPolicy_t const *policy, soundPlayback_t *playback) {
    asr_starts++;
    if (!playback->group) playback->group = asr_starts;
}

TEST(wc3_active_sound, repeated_start_preserves_the_original_end_and_another_handle_can_play) {
    gameTestMedia_t const media = game_test_media;
    reset_entities();
    setup_test_world();
    G_ResetSoundPresentationState();
    game_test_media.SoundIndex = asr_index;
    game_test_media.SoundPlayback = asr_start;
    asr_starts = 0;
    level.time = 1000;
    T_ASSERT(run_test_jass(
        "globals\n"
        "    sound first = null\n"
        "    sound second = null\n"
        "endglobals\n"
        "function RepeatFirst takes nothing returns nothing\n"
        "    call StartSound(first)\n"
        "endfunction\n"
        "function StartSecond takes nothing returns nothing\n"
        "    call StartSound(second)\n"
        "endfunction\n"
        "function CheckEnd takes nothing returns nothing\n"
        "    call BJassAssert(not GetSoundIsPlaying(first), \"first ended on its original clock\")\n"
        "    call BJassAssert(GetSoundIsPlaying(second), \"second started later\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    set first = CreateSound(\"TestUI\\\\Sounds\\\\repeat.wav\", false, false, false, 10, 10, \"\")\n"
        "    set second = CreateSound(\"TestUI\\\\Sounds\\\\repeat.wav\", false, false, false, 10, 10, \"\")\n"
        "    call SetSoundDuration(first, 614)\n"
        "    call SetSoundDuration(second, 614)\n"
        "    call StartSound(first)\n"
        "endfunction\n"));
    T_EQ(asr_starts, 1u);
    level.time += 150;
    jass_callbyname(level.vm, "RepeatFirst", false);
    T_EQ(asr_starts, 1u);
    jass_callbyname(level.vm, "StartSecond", false);
    T_EQ(asr_starts, 2u);
    level.time += 350;
    jass_callbyname(level.vm, "RepeatFirst", false);
    T_EQ(asr_starts, 2u);
    level.time += 200;
    jass_callbyname(level.vm, "CheckEnd", false);
    jass_callbyname(level.vm, "RepeatFirst", false);
    T_EQ(asr_starts, 3u);
    T_ASSERT(!jass_rterror_pending(level.vm));
    game_test_media = media;
    G_ResetSoundPresentationState();
}
#endif

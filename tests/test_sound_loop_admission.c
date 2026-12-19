#include "sound/s_local.h"
#include "shared/test.h"

static void loop_admission_init(void) {
    S_Shutdown();
    s.initialized = true;
    s.mix = S_MIX_DEFAULT;
    s.gain = 1;
    S_SetListener(&(vec2_t){0}, &(vec2_t){1, 0});
    S_RegisterSound("stereo.wav");
    S_RegisterSound("Sound\\Interface\\one-shot.wav");
}

/* A snapshot's sleeping sources can fill every mixer slot. The script's one-shot path is already registered. */
static void loop_admission_snapshot(float distance, float volume) {
    S_BeginLoopingSounds();
    for (uint32_t entity = 1; entity <= S_MAX_CHANNELS; entity++)
        S_UpdateLoopingSound(entity, "stereo.wav", &(vec2_t){0, distance}, volume,
                             DEFAULT_SOUND_PACKET_ATTENUATION, S_BUS_AMBIENT);
    S_EndLoopingSounds();
}

static void loop_admission_start_one_shot(void) {
    S_PlaySoundPacket("Sound\\Interface\\one-shot.wav", NULL, false, 0, DEFAULT_SOUND_PACKET_VOLUME,
                      DEFAULT_SOUND_PACKET_ATTENUATION, 0);
}

static uint32_t loop_admission_count(void) {
    uint32_t count = 0;
    FOR_LOOP(ch, S_MAX_CHANNELS)
        if (s.channels[ch].active && s.channels[ch].looping) count++;
    return count;
}

TEST(sound_loop_admission, distant_loops_leave_room_for_script_sound) {
    int16_t out[2];
    loop_admission_init();
    loop_admission_snapshot(6000, 1);
    T_EQ(loop_admission_count(), 0);
    loop_admission_start_one_shot();
    S_TestMix(out, 1);
    T_EQ(out[0], 16256);
    T_EQ(out[1], 16256);
    S_Shutdown();
}

TEST(sound_loop_admission, nearby_loops_play_and_follow_listener_in_and_out_of_range) {
    int16_t out[2];
    loop_admission_init();
    loop_admission_snapshot(6000, 0.02f);
    S_SetListener(&(vec2_t){0, 6000}, &(vec2_t){1, 0});
    loop_admission_snapshot(6000, 0.02f);
    T_EQ(loop_admission_count(), S_MAX_CHANNELS);
    S_TestMix(out, 1);
    T_ASSERT(out[0] > 0);
    T_EQ(out[0], out[1]);

    S_SetListener(&(vec2_t){0}, &(vec2_t){1, 0});
    T_EQ(loop_admission_count(), 0);
    S_TestMix(out, 1);
    T_EQ(out[0], 0);
    S_Shutdown();
}

TEST(sound_loop_admission, one_shot_can_preempt_one_of_many_audible_loops) {
    int16_t out[2];
    loop_admission_init();
    loop_admission_snapshot(0, 0.02f);
    T_EQ(loop_admission_count(), S_MAX_CHANNELS);
    loop_admission_start_one_shot();
    T_EQ(loop_admission_count(), S_MAX_CHANNELS - 1);
    S_TestMix(out, 1);
    T_ASSERT(out[0] > 16256);
    S_TestMix(out, 1);
    loop_admission_snapshot(0, 0.02f);
    T_EQ(loop_admission_count(), S_MAX_CHANNELS);
    S_Shutdown();
}

TEST(sound_loop_admission, source_leaving_range_releases_its_channel) {
    int16_t out[2];
    loop_admission_init();
    loop_admission_snapshot(0, 1);
    S_BeginLoopingSounds();
    S_UpdateLoopingSound(1, "stereo.wav", &(vec2_t){0, 6000}, 1,
                         DEFAULT_SOUND_PACKET_ATTENUATION, S_BUS_AMBIENT);
    S_UpdateLoopingSound(S_MAX_CHANNELS + 1, "stereo.wav", &(vec2_t){0}, 1,
                         DEFAULT_SOUND_PACKET_ATTENUATION, S_BUS_AMBIENT);
    S_EndLoopingSounds();
    T_EQ(loop_admission_count(), 1);
    S_TestMix(out, 1);
    T_ASSERT(out[0] > 0);
    S_Shutdown();
}

/* A campaign line's policy, as the game sends a DialogSounds.slk row: the lowest priority and no pre-emption. */
static soundPolicy_t const loop_admission_speech = { .max_channel = 16, .max_total = 24, .max_duplicates = 4,
                                                     .flags = SOUND_VOICE };

static bool loop_admission_speak(cstring_t path) {
    return S_PlaySoundPolicy(path, NULL, false, 0, 1, 0, 0, &loop_admission_speech);
}

/* NightElfX01's cutscenes were silent under 24 ambient loops: a policy sound counted them as busy voices (#2913). */
TEST(sound_loop_admission, speech_is_heard_while_loops_hold_every_channel) {
    int16_t out[2];
    loop_admission_init();
    loop_admission_snapshot(0, 0);
    T_EQ(loop_admission_count(), S_MAX_CHANNELS);
    T_ASSERT(loop_admission_speak("Sound\\Interface\\one-shot.wav"));
    T_EQ(loop_admission_count(), S_MAX_CHANNELS - 1);
    S_TestMix(out, 1);
    T_EQ(out[0], 16256);
    S_Shutdown();
}

/* The slot comes from a loop and never from another line, which a loop's stale serial number could lose to. */
TEST(sound_loop_admission, a_second_line_takes_another_loop_and_leaves_the_first_playing) {
    loop_admission_init();
    S_RegisterSound("voice1.mp3"), S_RegisterSound("voice2.mp3");
    loop_admission_snapshot(0, 0);
    T_ASSERT(loop_admission_speak("voice1.mp3"));
    T_ASSERT(loop_admission_speak("voice2.mp3"));
    T_EQ(loop_admission_count(), S_MAX_CHANNELS - 2);
    uint32_t voices = 0;
    FOR_LOOP(ch, S_MAX_CHANNELS) voices += s.channels[ch].active && s.channels[ch].bus == S_BUS_VOICE;
    T_EQ(voices, 2);
    S_Shutdown();
}

/* Loops of one file are not copies of a one-shot of that file: four of them used up its filename cap. */
TEST(sound_loop_admission, loops_of_the_same_file_do_not_use_up_its_copies) {
    loop_admission_init();
    S_BeginLoopingSounds();
    for (uint32_t entity = 1; entity <= 4; entity++)
        S_UpdateLoopingSound(entity, "stereo.wav", NULL, 0, 0, S_BUS_AMBIENT);
    S_EndLoopingSounds();
    T_EQ(loop_admission_count(), 4);
    T_ASSERT(loop_admission_speak("stereo.wav"));
    T_EQ(loop_admission_count(), 4);
    S_Shutdown();
}

/* With every channel holding a one-shot the policy still decides: nothing is free and no loop can give way. */
TEST(sound_loop_admission, one_shots_in_every_channel_still_refuse_a_line_without_preemption) {
    loop_admission_init();
    S_RegisterSound("voice1.mp3");
    FOR_LOOP(i, S_MAX_CHANNELS) loop_admission_start_one_shot();
    T_ASSERT(!loop_admission_speak("voice1.mp3"));
    S_Shutdown();
}

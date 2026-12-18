/* Exercise the client's public music controls with the generated MP3 and a deterministic SDL clock. */
#include "client/client.h"
#include "shared/test.h"

extern cvar_t test_music_user_cvar;
extern uint32_t test_music_clock;
extern float test_music_stream_volume;
extern bool test_music_stream_paused;

static void music_playback_start(uint32_t fade_ms) {
    test_music_clock = 100;
    CL_MusicInit();
    CL_MusicPlay("tests/resources/sound-test.mp3", false, 0, 0, fade_ms, 0, 0);
}

static void music_playback_cleanup(void) {
    CL_MusicReset();
    test_music_user_cvar = (cvar_t){0};
    test_music_clock = 0;
}

TEST(music_playback, factory_music_gain_is_15_db_below_full_scale) {
    test_music_user_cvar = (cvar_t){0};
    music_playback_start(0);
    T_FEQ(test_music_stream_volume, 0.18f, 0.005f);
    T_ASSERT(test_music_user_cvar.flags & CVAR_ARCHIVE);
    T_ASSERT(!test_music_stream_paused);
    music_playback_cleanup();
}

TEST(music_playback, saved_preference_scales_the_explicit_music_volume) {
    test_music_user_cvar = (cvar_t){ .name = "s_musicvolume", .value = 0.65f };
    music_playback_start(0);
    T_FEQ(test_music_stream_volume, 0.65f, 0.001f);
    CL_MusicSetVolume(64);
    T_FEQ(test_music_stream_volume, 0.65f * 64.0f / 127.0f, 0.001f);
    CL_MusicSetVolume(127);
    T_FEQ(test_music_stream_volume, 0.65f, 0.001f);
    music_playback_cleanup();
}

TEST(music_playback, stop_fades_over_one_second_then_pauses_the_same_track) {
    test_music_user_cvar = (cvar_t){ .name = "s_musicvolume", .value = 1.0f };
    music_playback_start(0);
    CL_MusicStop(true);
    test_music_clock += 500;
    CL_MusicUpdate();
    T_FEQ(test_music_stream_volume, 0.5f, 0.001f);
    T_ASSERT(!test_music_stream_paused);
    test_music_clock += 500;
    CL_MusicUpdate();
    T_FEQ(test_music_stream_volume, 0.0f, 0.001f);
    T_ASSERT(test_music_stream_paused);
    CL_MusicResume();
    T_FEQ(test_music_stream_volume, 1.0f, 0.001f);
    T_ASSERT(!test_music_stream_paused);
    music_playback_cleanup();
}

TEST(music_playback, requested_fade_in_and_abrupt_stop_keep_their_timing) {
    test_music_user_cvar = (cvar_t){ .name = "s_musicvolume", .value = 1.0f };
    music_playback_start(4000);
    T_FEQ(test_music_stream_volume, 0.0f, 0.001f);
    test_music_clock += 2000;
    CL_MusicUpdate();
    T_FEQ(test_music_stream_volume, 0.5f, 0.001f);
    test_music_clock += 2000;
    CL_MusicUpdate();
    T_FEQ(test_music_stream_volume, 1.0f, 0.001f);
    CL_MusicStop(false);
    T_ASSERT(test_music_stream_paused);
    CL_MusicResume();
    T_FEQ(test_music_stream_volume, 1.0f, 0.001f);
    T_ASSERT(!test_music_stream_paused);
    music_playback_cleanup();
}

TEST(music_playback, stopping_during_fade_in_starts_at_the_current_gain) {
    test_music_user_cvar = (cvar_t){ .name = "s_musicvolume", .value = 1.0f };
    music_playback_start(4000);
    test_music_clock += 1000;
    CL_MusicUpdate();
    CL_MusicStop(true);
    T_FEQ(test_music_stream_volume, 0.25f, 0.001f);
    test_music_clock += 500;
    CL_MusicUpdate();
    T_FEQ(test_music_stream_volume, 0.125f, 0.001f);
    T_ASSERT(!test_music_stream_paused);
    music_playback_cleanup();
}

/* Launcher menu music fades in smoothly from zero to its quiet ambient target on start and resume. */
TEST(music_playback, menu_music_fade_in_ramps_smoothly_to_ambient_target) {
    test_music_user_cvar = (cvar_t){ .name = "s_musicvolume", .value = 1.0f };
    test_music_clock = 200;
    CL_MusicInit();
    CL_MusicSetVolume(17); /* ~0.14 of 127 */
    CL_MusicPlayMenuFade("tests/resources/sound-test.mp3", 1200);
    float const target = 17.0f / 127.0f;
    T_FEQ(test_music_stream_volume, 0.0f, 0.001f);
    test_music_clock += 600;
    CL_MusicUpdate();
    T_FEQ(test_music_stream_volume, target * 0.5f, 0.001f);
    test_music_clock += 600;
    CL_MusicUpdate();
    T_FEQ(test_music_stream_volume, target, 0.001f);
    /* Stopping and resuming restarts the fade-in ramp from zero instead of jumping abruptly. */
    CL_MusicStopMenu();
    test_music_clock += 100;
    CL_MusicPlayMenuFade("tests/resources/sound-test.mp3", 1200);
    T_FEQ(test_music_stream_volume, 0.0f, 0.001f);
    test_music_clock += 600;
    CL_MusicUpdate();
    T_FEQ(test_music_stream_volume, target * 0.5f, 0.001f);
    /* Plain CL_MusicPlayMenu starts at full target immediately (no fade). */
    CL_MusicStopMenu();
    CL_MusicPlayMenu("tests/resources/sound-test.mp3");
    T_FEQ(test_music_stream_volume, target, 0.001f);
    music_playback_cleanup();
}

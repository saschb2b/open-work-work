#include "sound/s_local.h"
#include "shared/test.h"

/* Measure the two output samples, including the listener rotation and the loop's updated origin. */
static void ambient_pan_check(vec2_t offset, float expected_db) {
    int16_t out[4];
    S_BeginLoopingSounds();
    S_UpdateLoopingSound(1, "stereo.wav", &offset, 1, DEFAULT_SOUND_PACKET_ATTENUATION, S_BUS_AMBIENT);
    S_EndLoopingSounds();
    S_TestMix(out, 2);
    T_ASSERT(out[0] > 0 && out[1] > 0);
    if (out[0] > 0 && out[1] > 0)
        T_FEQ(20.0f * log10f((float)out[1] / out[0]), expected_db, 0.15f);
}

TEST(sound_ambient_pan, nearby_sources_reach_both_ears_and_mirror_across_the_listener) {
    S_Shutdown();
    s.initialized = true;
    s.mix = S_MIX_DEFAULT;
    s.gain = 1;
    S_RegisterSound("stereo.wav");
    S_SetListener(&(vec2_t){0}, &(vec2_t){1, 0});
    ambient_pan_check((vec2_t){0}, 0);
    ambient_pan_check((vec2_t){84, 0}, 0.28f);
    ambient_pan_check((vec2_t){-84, 0}, -0.43f);
    ambient_pan_check((vec2_t){336, 0}, 1.16f);
    ambient_pan_check((vec2_t){-336, 0}, -1.31f);
    ambient_pan_check((vec2_t){672, 0}, 2.37f);
    ambient_pan_check((vec2_t){-672, 0}, -2.49f);
    S_SetListener(&(vec2_t){0}, &(vec2_t){0, 1});
    ambient_pan_check((vec2_t){84, 0}, 0);
    ambient_pan_check((vec2_t){0, 84}, 0.28f);
    S_Shutdown();
}

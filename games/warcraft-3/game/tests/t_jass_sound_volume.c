#ifdef BZ_TESTS
#include "t_utils.h"

#define JSV_INDEX 220 // test sound registration index intercepted at the game import boundary

static float jsv_gains[10];
static uint32_t jsv_count;

static int jsv_index(cstring_t path) {
    return !strcmp(path, "TestUI\\Sounds\\JobDone.wav") ? JSV_INDEX : 0;
}

static void jsv_capture(edict_t *ent, int channel, int index, float volume, float attenuation, float offset) {
    (void)ent; (void)channel; (void)attenuation; (void)offset;
    if (index != JSV_INDEX) return;
    if (jsv_count < sizeof(jsv_gains) / sizeof(*jsv_gains)) jsv_gains[jsv_count] = volume;
    jsv_count++;
}

TEST(wc3_jass_sound_volume, ordinary_sound_gains_match_the_measured_ladder) {
    gameTestMedia_t const saved = game_test_media;
    game_test_media.SoundIndex = jsv_index;
    game_test_media.Sound = jsv_capture;
    jsv_count = 0;
    bool const ran = run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local sound s = CreateSound(\"TestUI\\\\Sounds\\\\JobDone.wav\", false, false, false, 10, 10, \"\")\n"
        "  call StartSound(s)\n"
        "  call SetSoundVolume(s, 99)\n"
        "  call StartSound(s)\n"
        "  call SetSoundVolume(s, 100)\n"
        "  call StartSound(s)\n"
        "  call SetSoundVolume(s, 101)\n"
        "  call StartSound(s)\n"
        "  call SetSoundVolume(s, 64)\n"
        "  call StartSound(s)\n"
        "  call SetSoundVolume(s, 16)\n"
        "  call StartSound(s)\n"
        "  call SetSoundVolume(s, 8)\n"
        "  call StartSound(s)\n"
        "  call SetSoundVolume(s, 1)\n"
        "  call StartSound(s)\n"
        "  call SetSoundVolume(s, 0)\n"
        "  call StartSound(s)\n"
        "  call SetSoundVolume(s, 127)\n"
        "  call StartSound(s)\n"
        "endfunction\n");
    game_test_media = saved;

    T_ASSERT(ran);
    T_EQ(jsv_count, 10);
    T_FEQ(jsv_gains[0], 1.0f, 0.001f);
    T_FEQ(jsv_gains[1], 0.484f, 0.003f);
    T_FEQ(jsv_gains[2], 0.490f, 0.003f);
    T_FEQ(jsv_gains[3], 0.499f, 0.003f);
    T_FEQ(jsv_gains[4], 0.234f, 0.003f);
    T_FEQ(jsv_gains[5], 0.047f, 0.003f);
    T_FEQ(jsv_gains[6], 0.016f, 0.003f);
    T_FEQ(jsv_gains[7], 0.0f, 0.001f);
    T_FEQ(jsv_gains[8], 0.0f, 0.001f);
    T_FEQ(jsv_gains[9], 1.0f, 0.001f);
}
#endif

#ifdef BZ_TESTS
#include "t_utils.h"
#include "core/g_state_hash.h"
#include "audio/script_playback.h"

static char const lv_rows[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"SoundName\"\nC;Y1;X2;K\"FileNames\"\nC;Y1;X3;K\"DirectoryBase\"\n"
    "C;Y1;X4;K\"Pitch\"\nC;Y1;X5;K\"PitchVariance\"\nC;Y1;X6;K\"Flags\"\n"
    "C;Y2;X1;K\"Varied\"\nC;Y2;X2;K\"one.wav\"\nC;Y2;X3;K\"Test\\\"\n"
    "C;Y2;X4;K0.8\nC;Y2;X5;K0.2\nC;Y2;X6;K\"WANT3D,RANDOMPITCH,NODUPEUSERNAMES\"\n"
    "C;Y3;X1;K\"Fixed\"\nC;Y3;X2;K\"one.wav\"\nC;Y3;X3;K\"Test\\\"\n"
    "C;Y3;X4;K0.8\nC;Y3;X5;K0.2\nC;Y3;X6;K\"NORANDOMPITCH\"\n"
    "C;Y4;X1;K\"Zero\"\nC;Y4;X2;K\"one.wav\"\nC;Y4;X3;K\"Test\\\"\n"
    "C;Y4;X4;K0.8\nC;Y4;X5;K0\nC;Y4;X6;K\"RANDOMPITCH\"\nE\n";

static float lv_rates[13];
static unsigned lv_count;

static int lv_index(cstring_t path) { return !strcmp(path, "Test\\one.wav") ? 31 : 0; }

static int lv_alias(cstring_t path, cstring_t alias) { return lv_index(path) + 1; }

static void lv_start(vec3_t const *origin, edict_t *ent, int channel, int index, float gain, float attenuation,
                     float offset, soundPolicy_t const *policy, soundPlayback_t *playback) {
    if (lv_count < sizeof(lv_rates) / sizeof(*lv_rates)) lv_rates[lv_count++] = playback->rate;
}

TEST(wc3_jass_label_pitch, random_pitch_belongs_to_one_handle_until_reload) {
    gameTestMedia_t const media = game_test_media;
    PATHSTR save;
    strlcpy(save, Test_TempPath("label-variance.bin"), sizeof(save));
    reset_entities();
    setup_test_world();
    G_ResetSoundPresentationState();
    slkTestData_t *rows = parse_slk_string(lv_rows);
    slkTestData_t *old = G_SetSLKRows("UnitAckSounds", rows);
    lv_count = 0;
    game_test_media.SoundIndex = lv_index;
    game_test_media.SoundIndexAlias = lv_alias;
    game_test_media.SoundPlayback = lv_start;
    T_ASSERT(run_test_jass(
        "globals\n"
        "    sound a = null\n"
        "    sound b = null\n"
        "    sound alias = null\n"
        "    sound raw = null\n"
        "endglobals\n"
        "function Play takes nothing returns nothing\n"
        "    call StartSound(a)\n"
        "    call StartSound(b)\n"
        "    call StartSound(alias)\n"
        "    call StartSound(raw)\n"
        "endfunction\n"
        "function Pair takes nothing returns nothing\n"
        "    set a = CreateSoundFromLabel(\"Varied\", false, true, false, 10, 10)\n"
        "    set b = CreateSoundFromLabel(\"Varied\", false, true, false, 10, 10)\n"
        "endfunction\n"
        "function Reverse takes nothing returns nothing\n"
        "    call Pair()\n"
        "    call StartSound(b)\n"
        "    call StartSound(a)\n"
        "endfunction\n"
        "function Make takes nothing returns nothing\n"
        "    call Pair()\n"
        "    set alias = a\n"
        "    set raw = CreateSound(\"Test\\\\one.wav\", false, true, false, 10, 10, \"\")\n"
        "    call SetSoundParamsFromLabel(raw, \"Varied\")\n"
        "    call Play()\n"
        "    call StartSound(CreateSoundFromLabel(\"Fixed\", false, true, false, 10, 10))\n"
        "    call StartSound(CreateSoundFromLabel(\"Zero\", false, true, false, 10, 10))\n"
        "    call SetSoundPitch(alias, 1.4)\n"
        "    call StartSound(a)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "endfunction\n"));
    uint64_t const before = G_RandomState();
    uint32_t const direct = level.setup.random_value;
    G_SeedScriptPitch(42);
    jass_callbyname(level.vm, "Make", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(G_RandomState(), before);
    T_EQ(level.setup.random_value, direct);
    T_EQ(lv_count, 7u);
    T_FEQ(lv_rates[4], 0.8f, 0.0001f);
    T_FEQ(lv_rates[5], 0.8f, 0.0001f);
    T_FEQ(lv_rates[6], lv_rates[0], 0.0001f);
    T_ASSERT(WriteGame(save));
    G_ResetSoundPresentationState();
    T_ASSERT(ReadGame(save));
    jass_callbyname(level.vm, "Play", false);
    T_EQ(lv_count, 11u);
    for (unsigned i = 0; i <= 7; i += 7) {
        T_ASSERT(lv_rates[i] >= 0.6f && lv_rates[i] <= 1.0f);
        T_ASSERT(lv_rates[i + 1] >= 0.6f && lv_rates[i + 1] <= 1.0f);
        T_FEQ(lv_rates[i], lv_rates[i + 2], 0.0001f);
        T_FEQ(lv_rates[i + 3], 1.0f, 0.0001f);
        T_NE(lv_rates[i], lv_rates[i + 1]);
    }
    T_NE(lv_rates[0], lv_rates[7]);
    /* Replay the same creation sequence in reverse start order. */
    G_SeedScriptPitch(42);
    jass_callbyname(level.vm, "Reverse", false);
    T_EQ(lv_count, 13u);
    T_FEQ(lv_rates[11], lv_rates[1], 0.0001f);
    T_FEQ(lv_rates[12], lv_rates[0], 0.0001f);
    remove(save);
    G_ResetSoundPresentationState();
    G_SetSLKRows("UnitAckSounds", old);
    free_slk_rows(rows);
    game_test_media = media;
}
#endif

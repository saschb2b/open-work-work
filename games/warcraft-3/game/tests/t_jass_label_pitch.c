#ifdef BZ_TESTS
#include "t_utils.h"

static char const lp_table[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"SoundName\"\nC;Y1;X2;K\"FileNames\"\nC;Y1;X3;K\"DirectoryBase\"\nC;Y1;X4;K\"Volume\"\n"
    "C;Y1;X5;K\"Pitch\"\nC;Y1;X6;K\"PitchVariance\"\n"
    "C;Y2;X1;K\"NormalVoice\"\nC;Y2;X2;K\"shared.wav\"\nC;Y2;X3;K\"TestUI\\Sounds\\\"\nC;Y2;X4;K127\n"
    "C;Y2;X5;K1\nC;Y2;X6;K0.01\n"
    "C;Y3;X1;K\"SlowerVoice\"\nC;Y3;X2;K\"shared.wav\"\nC;Y3;X3;K\"TestUI\\Sounds\\\"\nC;Y3;X4;K127\n"
    "C;Y3;X5;K0.9\nC;Y3;X6;K0.01\nE\n";

/* The old indexes are occupied after rebooting the registry. The same file also has two separate catalog indexes. */
static struct {
    bool reloaded;
    unsigned count;
    uint32_t next_group;
    struct {
        int index;
        soundPlayback_t playback;
    } starts[12];
} lp_capture;

static int lp_raw_index(cstring_t path) {
    if (!strcmp(path, "TestUI\\Sounds\\shared.wav")) return lp_capture.reloaded ? 55 : 31;
    if (lp_capture.reloaded && !strcmp(path, "TestUI\\Sounds\\unrelated.wav")) return 31;
    return 0;
}

static int lp_alias_index(cstring_t path, cstring_t alias) {
    if (strcmp(path, "TestUI\\Sounds\\shared.wav")) return 0;
    if (!strcmp(alias, "NormalVoice#0")) return lp_capture.reloaded ? 53 : 32;
    if (!strcmp(alias, "SlowerVoice#0")) return lp_capture.reloaded ? 54 : 33;
    return 0;
}

static void lp_play(vec3_t const *origin, edict_t *ent, int channel, int index, float gain, float attenuation,
                    float offset, soundPolicy_t const *policy, soundPlayback_t *playback) {
    if (!playback->group) playback->group = ++lp_capture.next_group;
    if (lp_capture.count >= sizeof(lp_capture.starts) / sizeof(lp_capture.starts[0])) return;
    lp_capture.starts[lp_capture.count].index = index;
    lp_capture.starts[lp_capture.count++].playback = *playback;
}

TEST(wc3_jass_label_pitch, labels_and_raw_playback_keep_their_own_rates_after_a_reordered_restore) {
    gameTestMedia_t const media = game_test_media;
    PATHSTR save;
    strlcpy(save, Test_TempPath("jass-label-pitch.bin"), sizeof(save));
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(lp_table);
    slkTestData_t *old = G_SetSLKRows("UnitAckSounds", rows);
    memset(&lp_capture, 0, sizeof(lp_capture));
    game_test_media.SoundIndex = lp_raw_index;
    game_test_media.SoundIndexAlias = lp_alias_index;
    game_test_media.SoundPlayback = lp_play;

    T_ASSERT(run_test_jass(
        "globals\n"
        "    sound normal = null\n"
        "    sound slow = null\n"
        "    sound alias = null\n"
        "    sound raw = null\n"
        "endglobals\n"
        "function ApplyParams takes nothing returns nothing\n"
        "    call SetSoundParamsFromLabel(raw, \"SlowerVoice\")\n"
        "endfunction\n"
        "function StartVoices takes nothing returns nothing\n"
        "    call StartSound(normal)\n"
        "    call StartSound(slow)\n"
        "    call StartSound(raw)\n"
        "endfunction\n"
        "function StartAlias takes nothing returns nothing\n"
        "    call StartSound(alias)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    set normal = CreateSoundFromLabel(\"NormalVoice\", false, true, false, 10, 10)\n"
        "    set slow = CreateSoundFromLabel(\"SlowerVoice\", false, true, false, 10, 10)\n"
        "    set alias = slow\n"
        "    set raw = CreateSound(\"TestUI\\\\Sounds\\\\shared.wav\", false, false, false, 10, 10, \"\")\n"
        "    call SetSoundParamsFromLabel(raw, \"SlowerVoice\")\n"
        "    call StartVoices()\n"
        "    call StartAlias()\n"
        "    call SetSoundPitch(alias, 1.25)\n"
        "    call SetSoundPitch(slow, 1.0)\n"
        "    call StartSound(slow)\n"
        "endfunction\n"));

    T_EQ(lp_capture.count, 5u);
    T_EQ(lp_capture.starts[0].index, 32);
    T_EQ(lp_capture.starts[1].index, 33);
    T_EQ(lp_capture.starts[2].index, 31);
    T_FEQ(lp_capture.starts[0].playback.rate, 1.0f, 0.0001f);
    T_FEQ(lp_capture.starts[1].playback.rate, 0.9f, 0.0001f);
    T_FEQ(lp_capture.starts[2].playback.rate, 1.0f, 0.0001f);
    T_EQ(lp_capture.starts[1].playback.group, lp_capture.starts[3].playback.group);
    T_EQ(lp_capture.starts[3].playback.sequence, 2u);
    T_FEQ(lp_capture.starts[3].playback.rate, 0.9f, 0.0001f);
    T_FEQ(lp_capture.starts[4].playback.rate, 1.25f, 0.0001f);
    T_ASSERT(WriteGame(save));

    G_ResetSoundPresentationState();
    lp_capture.reloaded = true;
    T_EQ(lp_raw_index("TestUI\\Sounds\\unrelated.wav"), 31);
    T_ASSERT(ReadGame(save));
    T_NULL(G_SoundIndexPolicy(31));
    T_NULL(G_SoundIndexPolicy(55));
    jass_callbyname(level.vm, "ApplyParams", false);
    T_NULL(G_SoundIndexPolicy(31));
    T_NOT_NULL(G_SoundIndexPolicy(55));
    jass_callbyname(level.vm, "StartVoices", false);
    jass_callbyname(level.vm, "StartAlias", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(lp_capture.count, 9u);
    T_EQ(lp_capture.starts[5].index, 53);
    T_EQ(lp_capture.starts[6].index, 54);
    T_EQ(lp_capture.starts[7].index, 55);
    T_EQ(lp_capture.starts[8].index, 54);
    T_FEQ(lp_capture.starts[5].playback.rate, 1.0f, 0.0001f);
    T_FEQ(lp_capture.starts[6].playback.rate, 0.9f, 0.0001f);
    T_FEQ(lp_capture.starts[7].playback.rate, 1.0f, 0.0001f);
    T_FEQ(lp_capture.starts[8].playback.rate, 0.9f, 0.0001f);
    T_NE(lp_capture.starts[1].playback.group, lp_capture.starts[6].playback.group);
    T_EQ(lp_capture.starts[6].playback.group, lp_capture.starts[8].playback.group);
    T_EQ(lp_capture.starts[6].playback.sequence, 1u);
    T_EQ(lp_capture.starts[8].playback.sequence, 2u);

    remove(save);
    G_ResetSoundPresentationState();
    G_SetSLKRows("UnitAckSounds", old);
    free_slk_rows(rows);
    game_test_media = media;
}
#endif

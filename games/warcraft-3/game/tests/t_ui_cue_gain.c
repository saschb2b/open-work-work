#ifdef BZ_TESTS
#include "t_utils.h"

static float ucg_gain;

static int ucg_index(cstring_t path, cstring_t alias) {
    if (!strcmp(alias, "UpkeepLevel#0")) return 41;
    if (!strcmp(alias, "ResearchComplete#0")) return 42;
    return !strcmp(alias, "UpgradeComplete#0") ? 43 : 0;
}

static void ucg_emit(vec3_t const *origin, edict_t *ent, int channel, int index, float gain, float attenuation,
                     float offset, soundPolicy_t const *policy) {
    ucg_gain = gain;
}

/* The retail recordings give a different correction at each level, even on the same interface channel. */
TEST(wc3_ui_cue_gain, upkeep_and_completion_follow_retail_levels) {
    gameTestMedia_t const media = game_test_media;
    slkTestData_t *rows = parse_slk_string(
        "C;Y1;X1;K\"SoundLabel\"\nC;X2;K\"FileNames\"\nC;X3;K\"DirectoryBase\"\nC;X4;K\"Volume\"\nC;X5;K\"Channel\"\n"
        "C;Y2;X1;K\"UpkeepLevel\"\nC;X2;K\"ring.wav\"\nC;X3;K\"TestUI\\\"\nC;X4;K80\nC;X5;K\"8\"\n"
        "C;Y3;X1;K\"ResearchComplete\"\nC;X2;K\"done.wav\"\nC;X3;K\"TestUI\\\"\nC;X4;K105\nC;X5;K\"8\"\n"
        "C;Y4;X1;K\"UpgradeComplete\"\nC;X2;K\"keep.wav\"\nC;X3;K\"TestUI\\\"\nC;X4;K105\nC;X5;K\"8\"\nE\n");
    slkTestData_t *prev = G_SetSLKRows("UISounds", rows);
    reset_entities();
    setup_test_world();
    game.clients[0].connected = true;
    game_test_media.SoundIndexAlias = ucg_index;
    game_test_media.SoundPolicy = ucg_emit;
    ucg_gain = 0;
    G_PlayUISoundForPlayer(g_edicts, "UpkeepLevel");
    T_FEQ(20 * log10f(ucg_gain * 127 / 80), -5.6f, 0.2f);
    ucg_gain = 0;
    G_PlayUISoundForPlayer(g_edicts, "ResearchComplete");
    T_FEQ(20 * log10f(ucg_gain * 127 / 105), -3.61f, 0.2f);
    edict_t *hall = alloc_test_unit(MAKEFOURCC('h','t','o','w'), 0, 0);
    G_QueueOwnerSoundAlias(hall, "UpgradeComplete");
    int const index = hall->sound ? hall->sound->owner_pending : 0;
    T_EQ(index, 43);
    T_FEQ(20 * log10f(G_SoundIndexVolume(index) * 127 / 105), -3.62f, 0.2f);
    game_test_media = media;
    G_ResetSoundPresentationState();
    G_SetSLKRows("UISounds", prev);
    free_slk_rows(rows);
}
#endif

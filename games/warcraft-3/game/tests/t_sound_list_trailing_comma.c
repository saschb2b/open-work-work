#ifdef BZ_TESTS
/* A sound row's FileNames list may end in a comma or hold an empty entry: 1.29.2's UnitCombatSounds.slk writes every
 * MetalHeavy* row as "MetalHeavyBashFlesh1.wav,MetalHeavyBashFlesh2.wav,MetalHeavyBashFlesh3.wav,". The empty entry
 * counted as a fourth variant, so about one heavy hit in four registered the bare directory ("Sound\Units\Combat\")
 * and played nothing, where retail plays one of the three files. */
#include "test.h"
#include "../g_local.h"

slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

static char sound_list_path[4][MAX_PATHLEN];
static uint32_t sound_list_calls;

static int sound_list_index(cstring_t path) {
    if (sound_list_calls < 4) snprintf(sound_list_path[sound_list_calls], MAX_PATHLEN, "%s", path ? path : "");
    return (int)++sound_list_calls;
}
static int sound_list_alias(cstring_t path, cstring_t alias) { (void)alias; return sound_list_index(path); }

TEST(wc3_sound_list, empty_file_entries_are_not_variants) {
    static char const slk[] =
        "ID;PWXL;N;E\n"
        "B;X3;Y3;D0\n"
        "C;Y1;X1;K\"SoundName\"\nC;Y1;X2;K\"FileNames\"\nC;Y1;X3;K\"DirectoryBase\"\n"
        "C;Y2;X1;K\"TestHeavyBashFlesh\"\nC;Y2;X2;K\"Bash1.wav,Bash2.wav,Bash3.wav,\"\n"
        "C;Y2;X3;K\"Sound\\Units\\Combat\\\"\n"
        "C;Y3;X1;K\"TestGapBashFlesh\"\nC;Y3;X2;K\"Gap1.wav,,Gap2.wav\"\nC;Y3;X3;K\"Sound\\Units\\Combat\\\"\n";
    slkTestData_t *rows = parse_slk_string(slk), *old = G_SetSLKRows("UnitCombatSounds", rows);
    __typeof__(game_test_media.SoundIndex) old_index = game_test_media.SoundIndex;
    __typeof__(game_test_media.SoundIndexAlias) old_alias = game_test_media.SoundIndexAlias;

    T_EQ(G_UnitCombatSoundVariantCount("TestHeavyBashFlesh"), 3);
    T_EQ(G_UnitCombatSoundVariantCount("TestGapBashFlesh"), 2);
    sound_list_calls = 0;
    game_test_media.SoundIndex = sound_list_index; game_test_media.SoundIndexAlias = sound_list_alias;
    T_ASSERT(G_UnitCombatSoundVariantIndex("TestGapBashFlesh", 1) > 0);
    game_test_media.SoundIndex = old_index; game_test_media.SoundIndexAlias = old_alias;
    T_EQ(sound_list_calls, 1);
    T_STREQ(sound_list_path[0], "Sound\\Units\\Combat\\Gap2.wav");

    G_SetSLKRows("UnitCombatSounds", old); free_slk_rows(rows);
}
#endif

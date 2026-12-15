#ifdef BZ_TESTS
#include "t_utils.h"

static char const asn_profiles[] =
    "[ANst]\nEffectsound=FixtureCast\nEffectsoundlooped=FixtureLoop\n"
    "[BHbn]\nEffectsoundlooped=FixtureBuffLoop\n";

static char const asn_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\n"
    "C;Y2;X1;K\"ANst\"\nC;Y2;X2;K\"ANst\"\n"
    "C;Y3;X1;K\"AHwe\"\nC;Y3;X2;K\"AHwe\"\nE\n";

TEST(wc3_ability_sound_native, returns_the_authored_labels_without_loading_sound_data) {
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(asn_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig(asn_profiles));

    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(GetAbilitySoundById('ANst', SOUND_TYPE_EFFECT) == \"FixtureCast\", \"effect label\")\n"
        "  call BJassAssert(GetAbilitySoundById('ANst', SOUND_TYPE_EFFECT_LOOPED) == \"FixtureLoop\", \"loop label\")\n"
        "  call BJassAssert(GetAbilitySoundById('BHbn', SOUND_TYPE_EFFECT_LOOPED) == \"FixtureBuffLoop\", \"buff label\")\n"
        "  call BJassAssert(GetAbilitySoundById('AHwe', SOUND_TYPE_EFFECT) == null, \"ability with no sound\")\n"
        "  call BJassAssert(GetAbilitySoundById('ZqXz', SOUND_TYPE_EFFECT_LOOPED) == null, \"unknown rawcode\")\n"
        "endfunction\n"));

    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_ability_sound_native, map_labels_inherit_per_field_and_keep_an_explicit_empty_string) {
    uint32_t const base = MAKEFOURCC('A', 'N', 's', 't');
    uint32_t const effect = MAKEFOURCC('a', 'e', 'f', 's');
    unitModification_t authored = { effect, mod_string, 0, 0, "MapSoundWithoutASoundTableRow" };
    unitModification_t cleared = { effect, mod_string, 0, 0, "" };
    unitData_t abilities[] = {
        { .originalUnitID = base, .newUnitID = MAKEFOURCC('A', '0', 'S', '1'),
          .numbeOfModifications = 1, .modifications = &authored },
        { .originalUnitID = base, .newUnitID = MAKEFOURCC('A', '0', 'S', '2'),
          .numbeOfModifications = 1, .modifications = &cleared },
    };
    mapInfo_t info = { .num_userCreatedAbilities = 2, .userCreatedAbilities = abilities };

    setup_test_world();
    slkTestData_t *rows = parse_slk_string(asn_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig(asn_profiles));
    G_SetMapAbilityOverrides(&info);
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local string cleared = GetAbilitySoundById('A0S2', SOUND_TYPE_EFFECT)\n"
        "  call BJassAssert(cleared != null and cleared == \"\", \"explicit empty override\")\n"
        "  call BJassAssert(GetAbilitySoundById('A0S1', SOUND_TYPE_EFFECT) == \"MapSoundWithoutASoundTableRow\", \"map label\")\n"
        "  call BJassAssert(GetAbilitySoundById('A0S1', SOUND_TYPE_EFFECT_LOOPED) == \"FixtureLoop\", \"inherited loop\")\n"
        "endfunction\n"));

    G_SetMapAbilityOverrides(NULL);
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif

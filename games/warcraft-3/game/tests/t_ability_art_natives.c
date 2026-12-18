/* t_ability_art_natives.c -- the ability getters and effect constructors that take a string find nothing, and an index
 * outside an art list reads its last entry, as 1.29.2 does (#2017, tools/parity/probes/ability-art-natives.j).
 * GetAbilitySound ended the calling thread, the others read the string as a rawcode, and an absent art was "". */
#ifdef BZ_TESTS
#include "t_utils.h"

static char const aan_profiles[] =
    "[A0ef]\nEffectsound=FixtureCast\nEffectsoundlooped=FixtureLoop\n"
    "Targetart=One.mdl,Two.mdl,Three.mdl\nLightningEffect=CLPB,DRAM\n";

TEST(wc3_ability_art_natives, a_string_names_no_ability) {
    static cstring_t const strings[] = { "\"A0ef\"", "\"holybolt\"", "\"x\"", "\"\"", "null" };

    reset_entities();
    setup_test_world();
    T_ASSERT(G_TestPushAbilityConfig(aan_profiles));
    FOR_LOOP(i, sizeof(strings) / sizeof(strings[0])) {
        char script[2048];
        snprintf(script, sizeof(script),
                 "function main takes nothing returns nothing\n"
                 "  local string s = %s\n"
                 "  local unit u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
                 "  call BJassAssert(GetAbilitySound(s, SOUND_TYPE_EFFECT) == null, \"sound\")\n"
                 "  call BJassAssert(GetAbilitySound(s, SOUND_TYPE_EFFECT_LOOPED) == null, \"looped sound\")\n"
                 "  call BJassAssert(GetAbilityEffect(s, EFFECT_TYPE_TARGET, 0) == null, \"art\")\n"
                 "  call BJassAssert(AbilityId(s) == 0, \"id\")\n"
                 "  call BJassAssert(AddSpellEffect(s, EFFECT_TYPE_TARGET, 0.0, 0.0) == null, \"point effect\")\n"
                 "  call BJassAssert(AddSpellEffectLoc(s, EFFECT_TYPE_TARGET, Location(0.0, 0.0)) == null, \"location effect\")\n"
                 "  call BJassAssert(AddSpellEffectTarget(s, EFFECT_TYPE_TARGET, u, \"origin\") == null, \"unit effect\")\n"
                 "endfunction\n", strings[i]);
        T_ASSERT(run_test_jass_reforged(script));
    }
    G_TestPopAbilityConfig();
}

/* A negative index is as large as one past the end: both read the last entry. */
TEST(wc3_ability_art_natives, an_index_outside_the_list_reads_the_last_entry_and_absent_art_is_null) {
    reset_entities();
    setup_test_world();
    T_ASSERT(G_TestPushAbilityConfig(aan_profiles));
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(GetAbilityEffectById('A0ef', EFFECT_TYPE_TARGET, 0) == \"One.mdl\", \"0\")\n"
        "  call BJassAssert(GetAbilityEffectById('A0ef', EFFECT_TYPE_TARGET, 1) == \"Two.mdl\", \"1\")\n"
        "  call BJassAssert(GetAbilityEffectById('A0ef', EFFECT_TYPE_TARGET, 2) == \"Three.mdl\", \"2\")\n"
        "  call BJassAssert(GetAbilityEffectById('A0ef', EFFECT_TYPE_TARGET, 3) == \"Three.mdl\", \"3\")\n"
        "  call BJassAssert(GetAbilityEffectById('A0ef', EFFECT_TYPE_TARGET, 999) == \"Three.mdl\", \"999\")\n"
        "  call BJassAssert(GetAbilityEffectById('A0ef', EFFECT_TYPE_TARGET, -1) == \"Three.mdl\", \"-1\")\n"
        "  call BJassAssert(GetAbilityEffectById('A0ef', EFFECT_TYPE_LIGHTNING, 0) == \"CLPB\", \"lightning 0\")\n"
        "  call BJassAssert(GetAbilityEffectById('A0ef', EFFECT_TYPE_LIGHTNING, 7) == \"DRAM\", \"lightning 7\")\n"
        "  call BJassAssert(GetAbilityEffectById('A0ef', EFFECT_TYPE_MISSILE, 0) == null, \"no missile\")\n"
        "  call BJassAssert(GetAbilityEffectById('ZqXz', EFFECT_TYPE_TARGET, 0) == null, \"unknown rawcode\")\n"
        "  call BJassAssert(GetAbilityEffectById('A0ef', EFFECT_TYPE_LIGHTNING, 1) != null, \"control\")\n"
        "endfunction\n"));
    G_TestPopAbilityConfig();
}
#endif

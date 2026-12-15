#ifdef BZ_TESTS

#include "t_ai_cast_forms.h"
#include "t_utils.h"

/* #1786. No Haze on the wave victim. Life Drain has separate caster and target tokens. */
static char const nsm_data[] =
    "ID;PWXL;N;E\nB;X11;Y3;D0\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Rng1\"\nC;X5;K\"Dur1\"\n"
    "C;X6;K\"BuffID1\"\nC;X7;K\"Area1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataC1\"\nC;X10;K\"DataD1\"\nC;X11;K\"DataB1\"\n"
    "C;Y2;X1;K\"ANdr\"\nC;X2;K\"AHdr\"\nC;X3;K\"ground,enemy\"\nC;X4;K500\nC;X5;K8\n"
    "C;X6;K\"Bdcb,Bdcl,Bdcm,Bdtb,Bdtl,Bdtm\"\nC;X7;K800\nC;X8;K30\nC;X9;K1\n"
    "C;Y3;X1;K\"ANbf\"\nC;X2;K\"ANbf\"\nC;X3;K\"ground,enemy\"\nC;X4;K500\nC;X5;K5\n"
    "C;X6;K\"BNbf\"\nC;X7;K125\nC;X8;K40\nC;X9;K500\nC;X10;K200\nC;X11;K500\nE\n";

static void nsm_check(int active, int fire) {
    char script[768];
    snprintf(script, sizeof(script),
        "function main takes nothing returns nothing\n"
        " local group g = CreateGroup()\n"
        " local unit c\n"
        " local unit t\n"
        " call GroupEnumUnitsOfPlayer(g, Player(0), null)\n"
        " set c = FirstOfGroup(g)\n"
        " call GroupClear(g)\n"
        " call GroupEnumUnitsOfPlayer(g, Player(1), null)\n"
        " set t = FirstOfGroup(g)\n"
        " call BJassAssert(GetUnitAbilityLevel(c,'Bdcl') == %d and GetUnitAbilityLevel(c,'Bdtl') == 0, \"caster\")\n"
        " call BJassAssert(GetUnitAbilityLevel(t,'Bdtl') == %d and GetUnitAbilityLevel(t,'Bdcl') == 0, \"target\")\n"
        " call BJassAssert(GetUnitAbilityLevel(t,'BNbf') == %d and GetUnitAbilityLevel(c,'BNbf') == 0, \"wave\")\n"
        "endfunction\n", active, active, fire);
    T_ASSERT(run_test_jass(script));
}

static void nsm_scene(bool drain) {
    static UnitAbilities_t const skills = { .abilList = "ANdr,ANbf" };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    slkTestData_t *rows = parse_slk_string(nsm_data), *old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig("[ANbf]\nMissilespeed=1050\n"));
    edict_t *caster = acf_actor("hfoo", NULL, 0), *foe = acf_actor("hfoo", NULL, 180);
    caster->s.player = 0;
    caster->data.UnitAbilities = &skills;
    if (drain) {
        T_ASSERT(S_CastUnitTargetSpell(caster, FS_SLKKey("ANdr"), foe));
        nsm_check(1, 0);
        T_ASSERT(unit_issueimmediateorder(caster, "stop"));
        nsm_check(0, 0);
    } else {
        vec2_t const aim = { 500, 0 };
        S_BrewmasterBreathOfFire(caster, &aim, FS_SLKKey("ANbf"));
        nsm_check(0, 1);
        T_NULL(unit_findstatus(foe, FS_SLKKey("BNbf")));
        acf_run(15);
        nsm_check(0, 0);
        T_FEQ(foe->health.value, 960, 1);
    }
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_neutral_spell_markers, life_drain_tracks_both_ends_until_stop) { nsm_scene(true); }
TEST(wc3_neutral_spell_markers, breath_marks_without_igniting) { nsm_scene(false); }

#endif

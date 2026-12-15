#ifdef BZ_TESTS
#include "t_utils.h"
#include "../g_save.h"

static char const jdha_abilities[] =
    "ID;PWXL;N;E\nB;X3;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\n"
    "C;X1;Y2;K\"AHbz\"\nC;X2;K\"AHbz\"\nC;X3;K3\n"
    "C;X1;Y3;K\"AHwe\"\nC;X2;K\"AHwe\"\nC;X3;K3\nE\n";

static char const jdha_units[] =
    "ID;PWXL;N;E\nB;X3;Y3;D0\n"
    "C;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\nC;X3;K\"heroAbilList\"\n"
    "C;X1;Y2;K\"Hpal\"\nC;X2;K\"\"\nC;X3;K\"AHbz,AHwe\"\n"
    "C;X1;Y3;K\"hfoo\"\nC;X2;K\"\"\nC;X3;K\"\"\nE\n";

TEST(wc3_jass_hero_delete, deletion_preserves_points_and_learnability_across_reload) {
    setup_test_world();
    slkTestData_t *abilities = parse_slk_string(jdha_abilities);
    slkTestData_t *units = parse_slk_string(jdha_units);
    slkTestData_t *old_abilities = G_SetSLKRows("AbilityData", abilities);
    slkTestData_t *old_units = G_SetSLKRows("UnitAbilities", units);
    bool const ready = run_test_jass_reforged(
        "globals\n"
        "  unit learned = null\n"
        "  unit unlearned = null\n"
        "  unit peer = null\n"
        "  unit ordinaryUnit = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  set learned = CreateUnit(Player(0), 'Hpal', 32.0, 0.0, 0.0)\n"
        "  set unlearned = CreateUnit(Player(0), 'Hpal', 128.0, 0.0, 0.0)\n"
        "  set peer = CreateUnit(Player(0), 'Hpal', 224.0, 0.0, 0.0)\n"
        "  set ordinaryUnit = CreateUnit(Player(0), 'hfoo', 320.0, 0.0, 0.0)\n"
        "  call SetHeroLevel(learned, 5, false)\n"
        "  call SetHeroLevel(unlearned, 5, false)\n"
        "  call SetHeroLevel(peer, 5, false)\n"
        "  call SelectHeroSkill(learned, 'AHbz')\n"
        "  call SelectHeroSkill(learned, 'AHbz')\n"
        "  call SelectHeroSkill(learned, 'AHwe')\n"
        "  call BJassAssert(GetUnitAbilityLevel(learned, 'AHbz') == 2, \"learned rank 2\")\n"
        "  call BJassAssert(GetUnitAbilityLevel(learned, 'AHwe') == 1, \"other learned rank 1\")\n"
        "  call BJassAssert(GetHeroSkillPoints(learned) == 2, \"two points left\")\n"
        "  call BJassAssert(UnitAddAbility(ordinaryUnit, 'AHbz'), \"script-added skill\")\n"
        "  call BlzDeleteHeroAbility(learned, 'AHbz')\n"
        "  call BJassAssert(GetUnitAbilityLevel(learned, 'AHbz') == 0, \"deleted learned Blizzard\")\n"
        "  call BlzDeleteHeroAbility(learned, 'AHbz')\n"
        "  call BlzDeleteHeroAbility(unlearned, 'AHbz')\n"
        "  call BlzDeleteHeroAbility(peer, 'AEim')\n"
        "  call BlzDeleteHeroAbility(ordinaryUnit, 'AHbz')\n"
        "  call BJassAssert(GetUnitAbilityLevel(ordinaryUnit, 'AHbz') == 0, \"deleted script-added ability\")\n"
        "  call BJassAssert(GetUnitAbilityLevel(learned, 'AHwe') == 1, \"other ability retained\")\n"
        "  call BJassAssert(GetHeroSkillPoints(learned) == 2, \"delete does not refund points\")\n"
        "  call BJassAssert(GetHeroSkillPoints(unlearned) == 5 and GetHeroSkillPoints(peer) == 5, \"unlearned and absent\")\n"
        "endfunction\n"
        "function verify takes nothing returns nothing\n"
        "  call BJassAssert(GetUnitAbilityLevel(learned, 'AHbz') == 0, \"deleted rank stays gone\")\n"
        "  call BJassAssert(GetUnitAbilityLevel(ordinaryUnit, 'AHbz') == 0, \"script-added deletion persists\")\n"
        "  call BJassAssert(GetUnitAbilityLevel(learned, 'AHwe') == 1, \"other ability survives\")\n"
        "  call BJassAssert(GetHeroSkillPoints(learned) == 2, \"two points persist\")\n"
        "  call SelectHeroSkill(learned, 'AHbz')\n"
        "  call SelectHeroSkill(unlearned, 'AHbz')\n"
        "  call SelectHeroSkill(peer, 'AHbz')\n"
        "  call BJassAssert(GetUnitAbilityLevel(learned, 'AHbz') == 1 and GetHeroSkillPoints(learned) == 1, \"relearn for one point\")\n"
        "  call BJassAssert(GetUnitAbilityLevel(unlearned, 'AHbz') == 1 and GetHeroSkillPoints(unlearned) == 4, \"untouched candidate\")\n"
        "  call BJassAssert(GetUnitAbilityLevel(peer, 'AHbz') == 1 and GetHeroSkillPoints(peer) == 4, \"control can learn\")\n"
        "endfunction\n");
    T_ASSERT(ready);
    if (ready) {
        cstring_t const path = Test_TempPath("wc3-hero-delete.sav");
        T_ASSERT(WriteGame(path));
        jass_callbyname(level.vm, "verify", false);
        T_ASSERT(!jass_rterror_pending(level.vm));
        T_ASSERT(ReadGame(path));
        jass_callbyname(level.vm, "verify", false);
        T_ASSERT(!jass_rterror_pending(level.vm));
    }
    G_SetSLKRows("UnitAbilities", old_units);
    G_SetSLKRows("AbilityData", old_abilities);
    free_slk_rows(units);
    free_slk_rows(abilities);
}
#endif

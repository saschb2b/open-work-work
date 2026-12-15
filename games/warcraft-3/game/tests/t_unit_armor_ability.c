#ifdef BZ_TESTS
#include "t_utils.h"

/* Element TD gives each creep a passive based on Item Armor Bonus, then sets its rank to the difficulty.
 * The creature has no item. A second alias can be added independently. */
TEST(wc3_unit_armor_ability, authored_and_scripted_bonuses_follow_their_own_ranks) {
    static char const abilities[] =
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
        "C;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataA2\"\nC;Y1;X6;K\"DataA3\"\n"
        "C;Y2;X1;K\"A0DF\"\nC;Y2;X2;K\"AIde\"\nC;Y2;X3;K3\nC;Y2;X4;K3\nC;Y2;X5;K7\nC;Y2;X6;K9\n"
        "C;Y3;X1;K\"A0DG\"\nC;Y3;X2;K\"AIde\"\nC;Y3;X3;K1\nC;Y3;X4;K4\nE\n";
    unitModification_t mod = { MAKEFOURCC('u','a','b','i'), mod_string, 0, 0, "A0DF" };
    unitData_t row = { MAKEFOURCC('h','f','o','o'), 0, 1, &mod };
    mapInfo_t info = { .num_originalUnits = 1, .originalUnits = &row };
    reset_entities(); setup_test_world();
    slkTestData_t *rows = parse_slk_string(abilities), *old = G_SetSLKRows("AbilityData", rows);
    G_SetMapUnitOverrides(&info);
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(1), 'hfoo', 0., 0., 0.)\n"
        "  local unit a = CreateUnit(Player(0), 'hpea', 128., 0., 0.)\n"
        "  local real base = BlzGetUnitArmor(a)\n"
        "  local real before = GetWidgetLife(u)\n"
        "  call BJassAssert(GetUnitAbilityLevel(u, 'A0DF') == 1, \"spawned with defense\")\n"
        "  call BJassAssert(BlzGetUnitArmor(u) == 3., \"spawn armor\")\n"
        "  call SetUnitAbilityLevel(u, 'A0DF', 3)\n"
        "  call BJassAssert(BlzGetUnitArmor(u) == 9., \"rank replaces the old bonus\")\n"
        "  call UnitDamageTarget(a, u, 18., true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, null)\n"
        "  call BJassAssert(GetWidgetLife(u) > before - 18., \"armor reduces the hit\")\n"
        "  call UnitAddAbility(u, 'A0DG')\n"
        "  call BJassAssert(BlzGetUnitArmor(u) == 13., \"separate aliases stack\")\n"
        "  call UnitRemoveAbility(u, 'A0DF')\n"
        "  call BJassAssert(BlzGetUnitArmor(u) == 4., \"keep the other alias\")\n"
        "  call UnitRemoveAbility(u, 'A0DG')\n"
        "  call BJassAssert(BlzGetUnitArmor(u) == 0., \"remove the last bonus\")\n"
        "  call UnitAddAbility(a, 'A0DF')\n"
        "  call SetUnitAbilityLevel(a, 'A0DF', 2)\n"
        "  call BJassAssert(BlzGetUnitArmor(a) == base + 7., \"scripted armor follows rank\")\n"
        "  call UnitRemoveAbility(a, 'A0DF')\n"
        "  call BJassAssert(BlzGetUnitArmor(a) == base, \"no residual armor\")\n"
        "endfunction\n"));
    G_SetMapUnitOverrides(NULL);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
    reset_entities(); setup_test_world();
}
#endif

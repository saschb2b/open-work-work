#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_jass_decrement_ability, lowers_an_owned_ability_to_one_without_removing_it) {
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "function CheckDecrease takes unit u, integer abilityId, integer expected returns nothing\n"
        "    call BJassAssert(DecUnitAbilityLevel(u, abilityId) == expected, \"decrement returns the resulting rank\")\n"
        "    call BJassAssert(GetUnitAbilityLevel(u, abilityId) == expected, \"decrement updates the stored rank\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local unit hero = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
        "    local unit footman = CreateUnit(Player(0), 'hfoo', 256.0, 0.0, 0.0)\n"
        "    call SelectHeroSkill(hero, 'AHhb')\n"
        "    call BJassAssert(SetUnitAbilityLevel(hero, 'AHhb', 3) == 3, \"learned ability starts at rank three\")\n"
        "    call CheckDecrease(hero, 'AHhb', 2)\n"
        "    call CheckDecrease(hero, 'AHhb', 1)\n"
        "    call CheckDecrease(hero, 'AHhb', 1)\n"
        "    call CheckDecrease(hero, 'AHhb', 1)\n"
        "    call CheckDecrease(hero, 'AHds', 0)\n"
        "    call CheckDecrease(hero, 'XXXX', 0)\n"
        "    call BJassAssert(UnitAddAbility(footman, 'AHhb'), \"the script adds an ability to a normal unit\")\n"
        "    call BJassAssert(SetUnitAbilityLevel(footman, 'AHhb', 3) == 3, \"added ability starts at rank three\")\n"
        "    call CheckDecrease(footman, 'AHhb', 2)\n"
        "    call CheckDecrease(footman, 'AHhb', 1)\n"
        "    call CheckDecrease(footman, 'AHhb', 1)\n"
        "    call BJassAssert(IncUnitAbilityLevel(footman, 'AHhb') == 2, \"the existing increment can raise it again\")\n"
        "endfunction\n"));
}
#endif

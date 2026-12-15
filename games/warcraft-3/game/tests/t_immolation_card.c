#ifdef BZ_TESTS
#include "t_utils.h"

/* 1.29.2 keeps the Footman art under the Activate Immolation tooltip after switch-off (#1997). */
TEST(wc3_immolation_card, switch_off_restores_the_normal_override) {
    static UnitAbilities_t const skills = { .abilList = "AEim" };
    static char const profile[] =
        "[AEim]\nArt=Start.blp\nUnart=End.blp\nButtonpos=1,2\nUnbuttonpos=1,2\n"
        "Tip=Start\nUntip=End\nOrder=immolation\nUnorder=unimmolation\n";
    setup_test_world();
    bool const pushed = G_TestPushAbilityConfig(profile);
    T_ASSERT(pushed);
    if (!pushed) return;
    edict_t *hero = alloc_test_unit(FS_SLKKey("Edem"), 0, 0);
    hero->data.UnitAbilities = &skills;
    hero->health.value = hero->health.max_value = 500;
    hero->mana.value = hero->mana.max_value = 300;
    hero->svflags |= SVF_MONSTER;
    hero->stand = unit_stand;
    unit_stand(hero);
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  call BlzSetAbilityIcon('AEim', \"Footman.blp\")\n"
        "  call BlzSetAbilityPosX('AEim', 2)\n"
        "  call BlzSetAbilityPosY('AEim', 1)\n"
        "  call BlzSetAbilityActivatedIcon('AEim', \"Rifleman.blp\")\n"
        "  call BlzSetAbilityActivatedPosX('AEim', 1)\n"
        "  call BlzSetAbilityActivatedPosY('AEim', 1)\n"
        "endfunction\n"));
    gameCommandButton_t button;
    T_ASSERT(G_BuildCommandButton(hero, "AEim", false, 1, &button));
    T_STREQ(button.art, "Footman.blp");
    T_EQ(button.x, 2);
    T_EQ(button.y, 1);
    T_ASSERT(G_IssueImmediateOrderById(hero, G_OrderId("immolation")));
    T_ASSERT(G_BuildCommandButton(hero, "AEim", false, 1, &button));
    T_STREQ(button.art, "Rifleman.blp");
    T_EQ(button.x, 1);
    T_EQ(button.y, 1);
    T_ASSERT(G_IssueImmediateOrderById(hero, G_OrderId("unimmolation")));
    T_ASSERT(G_BuildCommandButton(hero, "AEim", false, 1, &button));
    T_STREQ(button.art, "Footman.blp");
    T_STREQ(button.tooltip, "Start");
    T_EQ(button.x, 2);
    T_EQ(button.y, 1);
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(BlzGetAbilityIcon('AEim') == \"Footman.blp\", \"normal art after switch-off\")\n"
        "  call BJassAssert(BlzGetAbilityPosX('AEim') == 2 and BlzGetAbilityPosY('AEim') == 1, \"normal position\")\n"
        "endfunction\n"));
    G_TestPopAbilityConfig();
}
#endif

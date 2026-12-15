#ifdef BZ_TESTS
#include "t_utils.h"
#include "../g_save.h"

static char const jap_slk[] =
    "ID;PWXL;N;EBB;Y3;X7\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
    "C;Y1;X4;K\"Cost1\"\nC;Y1;X5;K\"Area1\"\nC;Y1;X6;K\"DataA1\"\nC;Y1;X7;K\"DataB1\"\n"
    "C;Y2;X1;K\"AEim\"\nC;Y2;X2;K\"AEim\"\nC;Y2;X3;K3\nC;Y2;X4;K25\nC;Y2;X5;K160\nC;Y2;X6;K10\nC;Y2;X7;K7\n"
    "C;Y3;X1;K\"AHbz\"\nC;Y3;X2;K\"AHbz\"\nC;Y3;X3;K3\nE\n";

static char const jap_profiles[] =
    "[AEim]\nResearchart=Learn.blp\n"
    "Buttonpos=1,2\nUnbuttonpos=1,2\nResearchbuttonpos=1,0\n"
    "Tip=Start I,Start II,Start III\nUbertip=Normal\nUntip=End stock\nUnubertip=End stock extended\n"
    "Researchtip=Learn stock %d\nResearchubertip=Learn stock extended\nOrder=immolation\nUnorder=unimmolation\n"
    "[AHbz]\nArt=Blizzard.blp\nButtonpos=0,2\nTip=Blizzard\nResearchtip=Stock separate\n";

static char const jap_setters[] =
    "function main takes nothing returns nothing\n"
    "  call BlzSetAbilityActivatedTooltip('AEim', \"Quench the flames\", 1)\n"
    "  call BlzSetAbilityActivatedExtendedTooltip('AEim', \"Active, extended\", 1)\n"
    "  call BlzSetAbilityResearchTooltip('AEim', \"Study the flames\", 1)\n"
    "  call BlzSetAbilityResearchExtendedTooltip('AEim', \"Research extended\", 1)\n"
    "  call BlzSetAbilityIcon('AEim', \"Fire.blp\")\n"
    "  call BlzSetAbilityActivatedIcon('AEim', \"Water.blp\")\n"
    "  call BlzSetAbilityPosX('AEim', 2)\n"
    "  call BlzSetAbilityPosY('AEim', 1)\n"
    "  call BlzSetAbilityActivatedPosX('AEim', 3)\n"
    "  call BlzSetAbilityActivatedPosY('AEim', 1)\n"
    "endfunction\n";

TEST(wc3_jass_ability_presentation, retail_reads_back_activated_and_research_overrides) {
    slkTestData_t *rows = parse_slk_string(jap_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    bool const profile = G_TestPushAbilityConfig(jap_profiles);
    T_ASSERT(profile);
    if (profile) {
        T_ASSERT(run_test_jass_reforged(jap_setters));
        T_ASSERT(run_test_jass_reforged(
            "function main takes nothing returns nothing\n"
            "  call BJassAssert(BlzGetAbilityActivatedTooltip('AEim', 3) == \"Quench the flames\", \"activated uses last authored rank\")\n"
            "  call BJassAssert(BlzGetAbilityActivatedExtendedTooltip('AEim', 1) == \"Active, extended\", \"activated extended\")\n"
            "  call BlzSetAbilityResearchTooltip('AEim', \"Ignore\", 3)\n"
            "  call BlzSetAbilityResearchExtendedTooltip('AEim', \"Ignore\", 0)\n"
            "  call BlzSetAbilityActivatedTooltip('AEim', \"\", 1)\n"
            "  call BlzSetAbilityActivatedExtendedTooltip('AEim', null, 1)\n"
            "  call BJassAssert(BlzGetAbilityActivatedTooltip('AEim', 0) == \"Quench the flames\", \"ignore empty\")\n"
            "  call BJassAssert(BlzGetAbilityActivatedExtendedTooltip('AEim', 1) == \"Active, extended\", \"ignore null\")\n"
            "  call BJassAssert(BlzGetAbilityResearchTooltip('AEim', 2) == \"Study the flames\", \"ignore missing rank\")\n"
            "  call BJassAssert(BlzGetAbilityResearchExtendedTooltip('AEim', 9) == \"Research extended\", \"ignore rank zero\")\n"
            "  call BJassAssert(BlzGetAbilityTooltip('AEim', 2) == \"Start II\", \"ordinary tip unchanged\")\n"
            "  call BlzSetAbilityActivatedTooltip('AHbz', \"Ignore\", 1)\n"
            "  call BlzSetAbilityActivatedExtendedTooltip('AHbz', \"Ignore\", 1)\n"
            "  call BJassAssert(BlzGetAbilityActivatedTooltip('AHbz', 1) == \"Tool tip missing!\", \"missing activated field\")\n"
            "  call BJassAssert(BlzGetAbilityActivatedExtendedTooltip('AHbz', 1) == null, \"missing activated extended\")\n"
            "  call BJassAssert(BlzGetAbilityResearchTooltip('AHbz', 1) == \"Stock separate\", \"separate ability id\")\n"
            "  call BJassAssert(BlzGetAbilityResearchTooltip('XXXX', 1) == \"Tool tip missing!\", \"missing research\")\n"
            "  call BJassAssert(BlzGetAbilityResearchExtendedTooltip('XXXX', 1) == null, \"missing research extended\")\n"
            "endfunction\n"));
        G_TestPopAbilityConfig();
    }
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_jass_ability_presentation, validates_axes_and_preserves_icon_and_position_fallbacks) {
    bool const profile = G_TestPushAbilityConfig(jap_profiles);
    T_ASSERT(profile);
    if (!profile) return;
    T_ASSERT(run_test_jass_reforged(jap_setters));
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local string placeholder = \"ReplaceableTextures\\\\CommandButtons\\\\BTNTemp.blp\"\n"
        "  call BJassAssert(BlzGetAbilityIcon('AEim') == \"Fire.blp\", \"ordinary icon\")\n"
        "  call BJassAssert(BlzGetAbilityActivatedIcon('AEim') == \"Water.blp\", \"activated icon\")\n"
        "  call BlzSetAbilityIcon('AEim', \"\")\n"
        "  call BlzSetAbilityActivatedIcon('AEim', null)\n"
        "  call BJassAssert(BlzGetAbilityIcon('AEim') == \"Fire.blp\", \"empty icon ignored\")\n"
        "  call BJassAssert(BlzGetAbilityActivatedIcon('AEim') == \"Water.blp\", \"null icon ignored\")\n"
        "  call BlzSetAbilityPosX('AEim', -1)\n"
        "  call BlzSetAbilityPosY('AEim', 3)\n"
        "  call BlzSetAbilityActivatedPosX('AEim', 4)\n"
        "  call BlzSetAbilityActivatedPosY('AEim', -1)\n"
        "  call BJassAssert(BlzGetAbilityPosX('AEim') == 2 and BlzGetAbilityPosY('AEim') == 1, \"invalid normal axes ignored\")\n"
        "  call BJassAssert(BlzGetAbilityActivatedPosX('AEim') == 3 and BlzGetAbilityActivatedPosY('AEim') == 1, \"invalid active axes ignored\")\n"
        "  call BJassAssert(BlzGetAbilityIcon('AHbz') == \"Blizzard.blp\", \"another ability keeps its art\")\n"
        "  call BJassAssert(BlzGetAbilityActivatedIcon('AHbz') == placeholder, \"absent active icon\")\n"
        "  call BJassAssert(BlzGetAbilityActivatedPosX('AHbz') == 0 and BlzGetAbilityActivatedPosY('AHbz') == 0, \"absent active position\")\n"
        "  call BlzSetAbilityIcon('XXXX', \"Unknown.blp\")\n"
        "  call BlzSetAbilityActivatedIcon('XXXX', \"UnknownActive.blp\")\n"
        "  call BlzSetAbilityPosY('XXXX', 2)\n"
        "  call BJassAssert(BlzGetAbilityIcon('XXXX') == placeholder, \"unknown normal icon\")\n"
        "  call BJassAssert(BlzGetAbilityActivatedIcon('XXXX') == \"UnknownActive.blp\", \"active icon accepts unknown key\")\n"
        "  call BJassAssert(BlzGetAbilityPosX('XXXX') == 0 and BlzGetAbilityPosY('XXXX') == 2, \"axes are independent\")\n"
        "endfunction\n"));
    G_TestPopAbilityConfig();
}

TEST(wc3_jass_ability_presentation, command_buttons_select_the_state_and_reload_authored_values) {
    static UnitAbilities_t const skills = { .abilList = "AEim" };
    slkTestData_t *rows = parse_slk_string(jap_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    bool const profile = G_TestPushAbilityConfig(jap_profiles);
    T_ASSERT(profile);
    if (profile) {
        gameCommandButton_t button;
        setup_test_world();
        edict_t *hero = alloc_test_unit(FS_SLKKey("Edem"), 0, 0);
        hero->data.UnitAbilities = &skills;
        hero->health.value = hero->health.max_value = 500;
        hero->mana.value = hero->mana.max_value = 300;
        hero->svflags |= SVF_MONSTER;
        hero->stand = unit_stand;
        unit_stand(hero);
        game.clients[0].commands_dirty = false;
        T_ASSERT(run_test_jass_reforged(jap_setters));
        /* Retail keeps the selected normal button until the next card rebuild. */
        T_ASSERT(!game.clients[0].commands_dirty);
        T_ASSERT(G_BuildCommandButton(hero, "AEim", false, 1, &button));
        T_STREQ(button.art, "Fire.blp");
        T_STREQ(button.tooltip, "Start I");
        T_EQ(button.x, 2);
        T_EQ(button.y, 1);
        T_ASSERT(G_IssueImmediateOrderById(hero, G_OrderId("immolation")));
        T_ASSERT(G_BuildCommandButton(hero, "AEim", false, 1, &button));
        T_STREQ(button.art, "Water.blp");
        T_STREQ(button.tooltip, "Quench the flames");
        T_STREQ(button.ubertip, "Active, extended");
        T_EQ(button.x, 3);
        T_EQ(button.y, 1);
        T_ASSERT(G_BuildCommandButton(hero, "AEim", true, 2, &button));
        T_STREQ(button.art, "Learn.blp");
        T_STREQ(button.tooltip, "Study the flames");
        T_STREQ(button.ubertip, "Research extended");
        T_EQ(button.x, 1);
        T_EQ(button.y, 0);
        cstring_t const path = Test_TempPath("wc3-ability-presentation.sav");
        T_ASSERT(WriteGame(path));
        T_ASSERT(ReadGame(path));
        T_ASSERT(run_test_jass_reforged(
            "function main takes nothing returns nothing\n"
            "  call BJassAssert(BlzGetAbilityIcon('AEim') == \"ReplaceableTextures\\\\CommandButtons\\\\BTNImmolationOn.blp\", \"reload restores icon\")\n"
            "  call BJassAssert(BlzGetAbilityActivatedIcon('AEim') == \"ReplaceableTextures\\\\CommandButtons\\\\BTNImmolationOff.blp\", \"reload restores off icon\")\n"
            "  call BJassAssert(BlzGetAbilityPosX('AEim') == 1 and BlzGetAbilityActivatedPosY('AEim') == 2, \"reload restores positions\")\n"
            "  call BJassAssert(BlzGetAbilityResearchTooltip('AEim', 1) == \"Learn stock %d\", \"reload restores research\")\n"
            "  call BJassAssert(BlzGetAbilityActivatedTooltip('AEim', 1) == \"End stock\", \"reload restores active tip\")\n"
            "endfunction\n"));
        G_TestPopAbilityConfig();
    }
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif

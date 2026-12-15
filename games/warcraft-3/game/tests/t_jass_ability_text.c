#ifdef BZ_TESTS
#include "t_utils.h"
#include "../g_save.h"

static char const ability_text_test_slk[] =
    "ID;PWXL;N;E\nB;X3;Y4;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\n"
    "C;X1;Y2;K\"AHbz\"\nC;X2;K\"AHbz\"\nC;X3;K3\n"
    "C;X1;Y3;K\"AHtb\"\nC;X2;K\"AHtb\"\nC;X3;K1\n"
    "C;X1;Y4;K\"A001\"\nC;X2;K\"AHbz\"\nC;X3;K3\nE\n";

static char const ability_text_test_profiles[] =
    "[AHbz]\nArt=Blizzard.blp\nButtonpos=0,2\nTip=\"Stock I\",\"Stock II\",\"Stock III\"\n"
    "Ubertip=\"Storm I\",\"Storm II\",\"Storm III\"\nResearchart=Blizzard.blp\nResearchtip=\"Learn Blizzard %d\"\n"
    "Researchubertip=\"Learn the storm\"\nUntip=\"Stop the storm\"\n"
    "[AHtb]\nTip=\"Storm Bolt\"\n"
    "[A001]\nArt=Blizzard.blp\nButtonpos=0,2\nTip=\"Custom I\",\"Custom II\",\"Custom III\"\n"
    "Ubertip=\"Custom storm I\",\"Custom storm II\",\"Custom storm III\"\n";

TEST(wc3_jass_ability_text, level_overrides_leave_other_ranks_and_research_alone) {
    slkTestData_t *rows = parse_slk_string(ability_text_test_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    bool const profile = G_TestPushAbilityConfig(ability_text_test_profiles);
    T_ASSERT(profile);
    if (profile) {
        T_ASSERT(run_test_jass_reforged(
            "function main takes nothing returns nothing\n"
            "  call BJassAssert(BlzGetAbilityTooltip('AHbz', 1) == \"Stock I\", \"stock starting value\")\n"
            "  call BlzSetAbilityTooltip('AHbz', \"Tip1\", 1)\n"
            "  call BlzSetAbilityExtendedTooltip('AHbz', \"First extended\", 1)\n"
            "  call BlzSetAbilityExtendedTooltip('AHbz', \"Ext1\", 1)\n"
            "  call BlzSetAbilityTooltip('AHbz', \"\", 1)\n"
            "  call BlzSetAbilityExtendedTooltip('AHbz', \"\", 1)\n"
            "  call BlzSetAbilityTooltip('AHbz', \"Ignore 0\", 0)\n"
            "  call BlzSetAbilityTooltip('AHbz', \"Ignore 4\", 4)\n"
            "  call BJassAssert(BlzGetAbilityTooltip('AHbz', 1) == \"Tip1\", \"short override survives empty\")\n"
            "  call BJassAssert(BlzGetAbilityExtendedTooltip('AHbz', 1) == \"Ext1\", \"extended survives empty\")\n"
            "  call BJassAssert(BlzGetAbilityTooltip('AHbz', 2) == \"Stock II\", \"other level stays stock\")\n"
            "  call BJassAssert(BlzGetAbilityTooltip('AHbz', 3) == \"Stock III\", \"invalid sets do not affect rank 3\")\n"
            "  call BlzSetAbilityTooltip('AHbz', \"Lvl3\", 3)\n"
            "  call BlzSetAbilityExtendedTooltip('AHbz', \"Ext3\", 3)\n"
            "  call BJassAssert(BlzGetAbilityTooltip('AHbz', 0) == \"Lvl3\", \"zero reads last rank\")\n"
            "  call BJassAssert(BlzGetAbilityTooltip('AHbz', 9) == \"Lvl3\", \"high rank reads last rank\")\n"
            "  call BJassAssert(BlzGetAbilityExtendedTooltip('AHbz', 9) == \"Ext3\", \"extended rank fallback\")\n"
            "  call BJassAssert(BlzGetAbilityTooltip('AHbz', 1) == \"Tip1\", \"rank 1 survives rank 3 change\")\n"
            "  call BJassAssert(BlzGetAbilityTooltip('AHtb', 1) == \"Storm Bolt\", \"another ability keeps its text\")\n"
            "  call BJassAssert(BlzGetAbilityActivatedTooltip('AHbz', 1) == \"Stop the storm\", \"alternate tip\")\n"
            "  call BJassAssert(BlzGetAbilityResearchTooltip('AHbz', 1) == \"Learn Blizzard %d\", \"research tip\")\n"
            "endfunction\n"));
        G_TestPopAbilityConfig();
    }
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_jass_ability_text, command_button_reads_current_rank_and_preserves_research) {
    slkTestData_t *rows = parse_slk_string(ability_text_test_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    bool const profile = G_TestPushAbilityConfig(ability_text_test_profiles);
    T_ASSERT(profile);
    if (profile) {
        game.clients[0].commands_dirty = false;
        T_ASSERT(run_test_jass_reforged(
            "function main takes nothing returns nothing\n"
            "  call BlzSetAbilityTooltip('A001', \"Live short, with comma\", 1)\n"
            "  call BlzSetAbilityExtendedTooltip('A001', \"Live extended\", 1)\n"
            "endfunction\n"));
        T_ASSERT(game.clients[0].commands_dirty);
        edict_t *hero = alloc_test_unit(FS_SLKKey("Hamg"), 0, 0);
        gameCommandButton_t button;
        T_ASSERT(G_BuildCommandButton(hero, "A001", false, 1, &button));
        T_STREQ(button.tooltip, "Live short, with comma");
        T_STREQ(button.ubertip, "Live extended");
        T_ASSERT(G_BuildCommandButton(hero, "A001", false, 2, &button));
        T_STREQ(button.tooltip, "Custom II");
        T_STREQ(button.ubertip, "Custom storm II");
        T_ASSERT(G_BuildCommandButton(hero, "AHbz", false, 1, &button));
        T_STREQ(button.tooltip, "Stock I");
        T_STREQ(button.ubertip, "Storm I");
        T_ASSERT(G_BuildCommandButton(hero, "AHbz", true, 1, &button));
        T_STREQ(button.tooltip, "Learn Blizzard 1");
        T_STREQ(button.ubertip, "Learn the storm");
        G_TestPopAbilityConfig();
    }
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_jass_ability_text, reload_restores_authored_tooltips_before_the_load_handler) {
    slkTestData_t *rows = parse_slk_string(ability_text_test_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    bool const profile = G_TestPushAbilityConfig(ability_text_test_profiles);
    T_ASSERT(profile);
    if (profile) {
        bool const ready = run_test_jass_reforged(
            "function onLoad takes nothing returns nothing\n"
            "  call BJassAssert(BlzGetAbilityTooltip('AHbz', 1) == \"Stock I\", \"reload recovers authored tip\")\n"
            "  call BJassAssert(BlzGetAbilityExtendedTooltip('AHbz', 1) == \"Storm I\", \"reload recovers authored ext\")\n"
            "  call BlzSetAbilityTooltip('AHbz', \"Loaded tip\", 1)\n"
            "endfunction\n"
            "function main takes nothing returns nothing\n"
            "  local trigger loadTrigger = CreateTrigger()\n"
            "  call BJassAssert(BlzGetAbilityTooltip('AHbz', 1) == \"Stock I\", \"a new game starts with stock\")\n"
            "  call BlzSetAbilityTooltip('AHbz', \"Saved tip\", 1)\n"
            "  call BlzSetAbilityExtendedTooltip('AHbz', \"Saved ext\", 1)\n"
            "  call TriggerRegisterGameEvent(loadTrigger, EVENT_GAME_LOADED)\n"
            "  call TriggerAddAction(loadTrigger, function onLoad)\n"
            "endfunction\n"
            "function verify takes nothing returns nothing\n"
            "  call BJassAssert(BlzGetAbilityTooltip('AHbz', 1) == \"Loaded tip\", \"load handler set fresh text\")\n"
            "endfunction\n");
        T_ASSERT(ready);
        if (ready) {
            cstring_t const path = Test_TempPath("wc3-jass-ability-text.sav");
            T_ASSERT(WriteGame(path));
            T_ASSERT(ReadGame(path));
            T_ASSERT(G_Checkpoint(GAME_CHECKPOINT_USER_RESTORED, path));
            jass_callbyname(level.vm, "verify", false);
            T_ASSERT(!jass_rterror_pending(level.vm));
        }
        G_TestPopAbilityConfig();
    }
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif

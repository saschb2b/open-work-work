#ifdef BZ_TESTS
/* Reforged 1.31+ natives exercised by Direct Strike 6.5.13f: BlzConvertColor,
 * BlzBitAnd/Or/Xor, BlzGetAbilityManaCost, BlzGetAbilityResearch[Extended]Tooltip,
 * BlzGetAbilityInteger/BooleanField, BlzGroupAdd/RemoveGroupFast,
 * BlzQueue*OrderById, BlzSetItemName, and BlzSetUnitSkin. */
#include "test.h"
#include "../skills/s_skills.h"

bool run_test_jass_reforged(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

TEST(wc3_direct_strike_natives, bit_color_group_ability_and_queue_natives) {
    static cstring_t const cfg =
        "[AHhb]\n"
        "Buttonpos=2,1\n"
        "Researchtip=Learn Holy Light\n"
        "Researchubertip=Heals a friendly unit.\n";
    reset_entities();
    setup_test_world();
    T_ASSERT(G_TestPushAbilityConfig(cfg));
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local unit u1 = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  local unit u2 = CreateUnit(Player(0), 'hfoo', 128.0, 0.0, 0.0)\n"
        "  local unit target = CreateUnit(Player(1), 'hfoo', 256.0, 0.0, 0.0)\n"
        "  local group g1 = CreateGroup()\n"
        "  local group g2 = CreateGroup()\n"
        "  local ability ab\n"
        "  local item it = CreateItem('ratf', 0.0, 0.0)\n"
        "  call BJassAssert(BlzConvertColor(255, 16, 32, 48) == -15720400, \"BlzConvertColor ARGB\")\n"
        "  call BJassAssert(BlzBitAnd(3855, 255) == 15, \"BlzBitAnd\")\n"
        "  call BJassAssert(BlzBitOr(240, 15) == 255, \"BlzBitOr\")\n"
        "  call BJassAssert(BlzBitXor(255, 15) == 240, \"BlzBitXor\")\n"
        "  call UnitAddAbility(u1, 'AHhb')\n"
        "  set ab = BlzGetUnitAbility(u1, 'AHhb')\n"
        "  call BJassAssert(ab != null, \"BlzGetUnitAbility\")\n"
        "  call BJassAssert(BlzGetAbilityManaCost('AHhb', 0) >= 0, \"BlzGetAbilityManaCost\")\n"
        "  call BJassAssert(BlzGetAbilityResearchTooltip('AHhb', 0) == \"Learn Holy Light\", \"research tip\")\n"
        "  call BJassAssert(BlzGetAbilityResearchExtendedTooltip('AHhb', 0) == \"Heals a friendly unit.\", \"research ubertip\")\n"
        "  call BJassAssert(BlzGetAbilityIntegerField(ab, ABILITY_IF_BUTTON_POSITION_NORMAL_X) == 2, \"pos x\")\n"
        "  call BJassAssert(BlzGetAbilityIntegerField(ab, ABILITY_IF_BUTTON_POSITION_NORMAL_Y) == 1, \"pos y\")\n"
        "  call BJassAssert(not BlzGetAbilityBooleanField(ab, ABILITY_BF_ITEM_ABILITY), \"not item ability\")\n"
        "  call GroupAddUnit(g1, u1)\n"
        "  call GroupAddUnit(g2, u1)\n"
        "  call GroupAddUnit(g2, u2)\n"
        "  call BJassAssert(BlzGroupAddGroupFast(g1, g2) == 1, \"BlzGroupAddGroupFast added 1 new\")\n"
        "  call BJassAssert(BlzGroupGetSize(g1) == 2, \"g1 size after add\")\n"
        "  call BJassAssert(BlzGroupRemoveGroupFast(g1, g2) == 2, \"BlzGroupRemoveGroupFast removed 2\")\n"
        "  call BJassAssert(BlzGroupGetSize(g1) == 0, \"g1 empty after remove\")\n"
        "  call IssuePointOrder(u1, \"move\", 300.0, 0.0)\n"
        "  call BJassAssert(BlzQueuePointOrderById(u1, OrderId(\"move\"), 400.0, 0.0), \"queue point order\")\n"
        "  call BJassAssert(BlzQueueTargetOrderById(u1, OrderId(\"attack\"), target), \"queue target order\")\n"
        "  call BJassAssert(BlzQueueImmediateOrderById(u1, OrderId(\"holdposition\")), \"queue immediate order\")\n"
        "  call BlzSetItemName(it, \"Custom Item\")\n"
        "  call BlzSetUnitSkin(u1, 'hfoo')\n"
        "endfunction\n"));
    G_TestPopAbilityConfig();
}
#endif

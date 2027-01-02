#ifdef BZ_TESTS
/* The natives Reforged's own campaign calls (api/api_reforged_campaign.inc, docs/games/warcraft-3/reforged-art.md). */
#include "t_utils.h"
#include "../core/dialogue_tags.h"
#include "../core/reforged_strings.h"

/* A native the engine lacks ends the thread, so a line after each kind shows that the script went on. */
TEST(wc3_reforged_campaign, cutscene_natives_let_the_script_go_on) {
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local sound s = CreateSound(\"Sound\\\\a.wav\", false, false, false, 10, 10, \"\")\n"
        "  call BJassAssert(MathRound(2.5) == 3 and MathRound(-1.2) == -1, \"MathRound\")\n"
        "  call BJassAssert(SetDialogueSpeakerNameKey(s, \"TRIGSTR_0012\"), \"speaker set\")\n"
        "  call BJassAssert(SetDialogueTextKey(s, \"TRIGSTR_0013\"), \"text set\")\n"
        "  call BJassAssert(GetDialogueSpeakerNameKey(s) == \"TRIGSTR_0012\", \"speaker\")\n"
        "  call BJassAssert(GetDialogueTextKey(s) == \"TRIGSTR_0013\", \"text\")\n"
        "  call BJassAssert(not SetDialogueTextKey(s, \"0123456789012345678901234567890123456789\"), \"too long\")\n"
        "  call BJassAssert(GetDialogueTextKey(s) == \"TRIGSTR_0013\", \"text kept\")\n"
        "  call CameraSetFocalDistance(100.0)\n"
        "  call BJassAssert(CreateMinimapIcon(0.0, 0.0, 255, 0, 0, \"x\", FOG_OF_WAR_MASKED) == null, \"no icon\")\n"
        "  call BJassAssert(GetPlayerHandicapDamage(Player(0)) == 1.0, \"damage as authored\")\n"
        "endfunction\n"));
}

/* The cues for a speaker's face stood in the subtitles of 30 lines. */
TEST(wc3_reforged_campaign, face_cues_are_not_shown) {
    char out[64];
    G_StripFaceCues("[Angry type=tt v1=1.0]Ah, [/Angry]lad.", out, sizeof(out));
    T_STREQ(out, "Ah, lad.");
    G_StripFaceCues("\"Sit\" [\"Sad\" type=lt v1=0]down[/\"Sad\"] [PH]", out, sizeof(out));
    T_STREQ(out, "\"Sit\" down [PH]");
    G_StripFaceCues("[Level 2] a [/b] c", out, sizeof(out));
    T_STREQ(out, "[Level 2] a [/b] c");
    G_StripFaceCues("abcdef", out, 4);
    T_STREQ(out, "abc");
}

/* Human 2's goals read LEADERBOARD_HU02_FARMS. A longer key must not answer for a shorter one. */
TEST(wc3_reforged_campaign, a_key_is_found_in_the_list) {
    static char const list[] = "StringList {\r\n\tA_FARMS_TIP\t\"no\",\r\n\tA_FARMS\t\t\"Farms Built: \",\r\n}";
    char out[32];
    T_ASSERT(G_FindListedString(list, "A_FARMS", out, sizeof(out)));
    T_STREQ(out, "Farms Built: ");
    T_ASSERT(!G_FindListedString(list, "FARMS", out, sizeof(out)));
    T_ASSERT(!G_ReforgedString("Farms built", out, sizeof(out)));
}

/* SetPlayerHandicapDamage scales what the player's units deal, and nobody else's. */
TEST(wc3_reforged_campaign, damage_handicap_scales_the_owners_damage) {
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local unit a = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  local unit b = CreateUnit(Player(1), 'hfoo', 100.0, 0.0, 0.0)\n"
        "  local real full = 0.0\n"
        "  local real life = GetUnitState(b, UNIT_STATE_LIFE)\n"
        "  call UnitDamageTarget(a, b, 20.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, null)\n"
        "  set full = life - GetUnitState(b, UNIT_STATE_LIFE)\n"
        "  call BJassAssert(full > 0.0, \"it hurts\")\n"
        "  call SetPlayerHandicapDamage(Player(0), 0.5)\n"
        "  call BJassAssert(GetPlayerHandicapDamage(Player(0)) == 0.5, \"read back\")\n"
        "  set life = GetUnitState(b, UNIT_STATE_LIFE)\n"
        "  call UnitDamageTarget(a, b, 20.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, null)\n"
        "  call BJassAssert(RAbsBJ(life - GetUnitState(b, UNIT_STATE_LIFE) - full * 0.5) < 0.1, \"half\")\n"
        "  set life = GetUnitState(a, UNIT_STATE_LIFE)\n"
        "  call UnitDamageTarget(b, a, 20.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, null)\n"
        "  call BJassAssert(RAbsBJ(life - GetUnitState(a, UNIT_STATE_LIFE) - full) < 0.1, \"the other in full\")\n"
        "  call SetPlayerHandicapDamage(Player(0), 1.0)\n"
        "endfunction\n"));
}

/* An item type without a record crashed the game here, in G_RemoveItem after the item found no slot. */
TEST(wc3_reforged_campaign, an_unknown_item_finds_no_slot_and_does_no_harm) {
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
        "  call BJassAssert(not UnitAddItemToSlotById(u, 'I0zz', 0), \"no such item\")\n"
        "  call BJassAssert(UnitAddItemById(u, 'I0zz') == null, \"nor here\")\n"
        "endfunction\n"));
}
#endif

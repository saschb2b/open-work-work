#ifdef BZ_TESTS
/*
 * t_group_enum.c — the GroupEnumUnits* natives as Warcraft III 1.29.2 runs them.
 *
 * Read from the 1.29.2 Warcraft III.exe: every GroupEnum native clears the group before it enumerates (setup
 * 0x00503310, or GroupClear's own method for GroupEnumUnitsSelected), so the group holds only what that call found.
 * A Counted native's limit stops the enumeration once that many adds have *failed* (per-unit callback 0x005028E0);
 * an add fails only for a unit already in the group, so the limit takes no effect unless the filter itself puts the
 * candidate into the group. An argument the native cannot resolve (unit name, rect, location, player) returns
 * before the clear. The engine suite runs these in its ROC and TFT shards.
 *
 * Covered:
 *   Replace   — all ten natives drop what the group held and keep exactly what they found
 *   Limit     — 1, 0 and -1 add every unit; only failed adds count, stopping a filter that adds its own unit
 *   Untouched — unknown name, null rect, null location, null player; Selected with nothing selected empties it
 */

#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void setup_test_world(void);
void reset_entities(void);

/* Shared script head: two Player(0) footmen near the origin (a, b), a Player(1) peasant away from it (c, the
 * sentinel no enumeration below finds), Count without clearing, and Fresh, which leaves only c in the group. */
#define GROUP_ENUM_HEAD \
    "globals\n" \
    "  unit a = null\n" \
    "  unit b = null\n" \
    "  unit c = null\n" \
    "  group target = null\n" \
    "  integer counted = 0\n" \
    "endglobals\n" \
    "function CountEnum takes nothing returns nothing\n" \
    "  set counted = counted + 1\n" \
    "endfunction\n" \
    "function Count takes group g returns integer\n" \
    "  set counted = 0\n" \
    "  call ForGroup(g, function CountEnum)\n" \
    "  return counted\n" \
    "endfunction\n" \
    "function Fresh takes group g returns group\n" \
    "  call GroupClear(g)\n" \
    "  call GroupAddUnit(g, c)\n" \
    "  return g\n" \
    "endfunction\n" \
    "function Found takes group g, string what returns nothing\n" \
    "  call BJassAssert(not IsUnitInGroup(c, g), what + \": the group is cleared first\")\n" \
    "  call BJassAssert((IsUnitInGroup(a, g) and IsUnitInGroup(b, g)), what + \": both footmen\")\n" \
    "  call BJassAssert(Count(g) == 2, what + \": nothing else\")\n" \
    "endfunction\n" \
    "function Spawn takes nothing returns nothing\n" \
    "  set a = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n" \
    "  set b = CreateUnit(Player(0), 'hfoo', 64.0, 0.0, 0.0)\n" \
    "  set c = CreateUnit(Player(1), 'hpea', 300.0, 300.0, 0.0)\n" \
    "endfunction\n"

/* Each native keeps what it found and nothing the group held before (retail setup 0x00503310 clears it). */
TEST(wc3_group_enum, every_native_replaces_the_group) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(GROUP_ENUM_HEAD
        "function main takes nothing returns nothing\n"
        "  local group g = CreateGroup()\n"
        "  local location l = Location(0.0, 0.0)\n"
        "  local rect r = Rect(-100.0, -100.0, 100.0, 100.0)\n"
        "  call Spawn()\n"
        "  call SelectUnit(a, true)\n"
        "  call SelectUnit(b, true)\n"
        "  call GroupEnumUnitsInRange(Fresh(g), 0.0, 0.0, 100.0, null)\n"
        "  call Found(g, \"InRange\")\n"
        "  call GroupEnumUnitsInRangeOfLoc(Fresh(g), l, 100.0, null)\n"
        "  call Found(g, \"InRangeOfLoc\")\n"
        "  call GroupEnumUnitsInRangeCounted(Fresh(g), 0.0, 0.0, 100.0, null, 5)\n"
        "  call Found(g, \"InRangeCounted\")\n"
        "  call GroupEnumUnitsInRangeOfLocCounted(Fresh(g), l, 100.0, null, 5)\n"
        "  call Found(g, \"InRangeOfLocCounted\")\n"
        "  call GroupEnumUnitsInRect(Fresh(g), r, null)\n"
        "  call Found(g, \"InRect\")\n"
        "  call GroupEnumUnitsInRectCounted(Fresh(g), r, null, 5)\n"
        "  call Found(g, \"InRectCounted\")\n"
        "  call GroupEnumUnitsOfPlayer(Fresh(g), Player(0), null)\n"
        "  call Found(g, \"OfPlayer\")\n"
        "  call GroupEnumUnitsOfType(Fresh(g), \"footman\", null)\n"
        "  call Found(g, \"OfType\")\n"
        "  call GroupEnumUnitsOfTypeCounted(Fresh(g), \"footman\", null, 5)\n"
        "  call Found(g, \"OfTypeCounted\")\n"
        "  call GroupEnumUnitsSelected(Fresh(g), Player(0), null)\n"
        "  call Found(g, \"Selected\")\n"
        "  call GroupEnumUnitsInRange(g, 0.0, 0.0, 10.0, null)\n"
        "  call BJassAssert((IsUnitInGroup(a, g) and Count(g) == 1), \"a second enumeration replaces the first\")\n"
        "endfunction\n"));
}

/* Retail's per-unit callback counts only failed adds, so a limit below the number of units still adds them all;
 * 0 skips the check and a negative limit is a huge unsigned one. The filter still decides. */
TEST(wc3_group_enum, counted_limit_takes_no_effect) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(GROUP_ENUM_HEAD
        "function IsFootman takes nothing returns boolean\n"
        "  return GetUnitTypeId(GetFilterUnit()) == 'hfoo'\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local group g = CreateGroup()\n"
        "  local location l = Location(0.0, 0.0)\n"
        "  local rect r = Rect(-400.0, -400.0, 400.0, 400.0)\n"
        "  local integer limit = 1\n"
        "  call Spawn()\n"
        "  loop\n"
        "    call GroupEnumUnitsInRangeCounted(g, 0.0, 0.0, 100.0, null, limit)\n"
        "    call Found(g, \"InRangeCounted \" + I2S(limit))\n"
        "    call GroupEnumUnitsInRangeOfLocCounted(g, l, 100.0, null, limit)\n"
        "    call Found(g, \"InRangeOfLocCounted \" + I2S(limit))\n"
        "    call GroupEnumUnitsInRectCounted(g, r, Condition(function IsFootman), limit)\n"
        "    call Found(g, \"InRectCounted \" + I2S(limit))\n"
        "    call GroupEnumUnitsOfTypeCounted(g, \"footman\", null, limit)\n"
        "    call Found(g, \"OfTypeCounted \" + I2S(limit))\n"
        "    exitwhen limit == -1\n"
        "    set limit = limit - 1\n"
        "  endloop\n"
        "  call GroupEnumUnitsInRectCounted(g, r, null, 1)\n"
        "  call BJassAssert(Count(g) == 3, \"the sentinel too, once the rect holds it\")\n"
        "endfunction\n"));
}

/* The one case where a limit acts: the filter adds its own unit, the native's add then fails and counts, and the
 * enumeration stops once the failures reach the limit (0x005029AC: test eax,eax; jne past the increment). */
TEST(wc3_group_enum, counted_limit_counts_failed_adds) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(GROUP_ENUM_HEAD
        "function AddSelf takes nothing returns boolean\n"
        "  call GroupAddUnit(target, GetFilterUnit())\n"
        "  return true\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set target = CreateGroup()\n"
        "  call Spawn()\n"
        "  call CreateUnit(Player(0), 'hfoo', 0.0, 64.0, 0.0)\n"
        "  call GroupEnumUnitsInRange(target, 0.0, 0.0, 100.0, Condition(function AddSelf))\n"
        "  call BJassAssert(Count(target) == 3, \"no limit: every unit\")\n"
        "  call GroupEnumUnitsInRangeCounted(target, 0.0, 0.0, 100.0, Condition(function AddSelf), 1)\n"
        "  call BJassAssert(Count(target) == 1, \"one failed add reaches a limit of 1\")\n"
        "  call GroupEnumUnitsInRangeCounted(target, 0.0, 0.0, 100.0, Condition(function AddSelf), 2)\n"
        "  call BJassAssert(Count(target) == 2, \"two failed adds reach a limit of 2\")\n"
        "  call GroupEnumUnitsOfTypeCounted(target, \"footman\", Condition(function AddSelf), 0)\n"
        "  call BJassAssert(Count(target) == 3, \"0 is no limit\")\n"
        "endfunction\n"));
}

/* Retail resolves the name, rect, location and player before the clear and returns when one is missing;
 * GroupEnumUnitsSelected clears once the player resolves, whatever that player has selected. */
TEST(wc3_group_enum, unresolved_arguments_leave_the_group_alone) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(GROUP_ENUM_HEAD
        "function Kept takes group g, string what returns nothing\n"
        "  call BJassAssert((IsUnitInGroup(c, g) and Count(g) == 1), what + \": the group is untouched\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local group g = CreateGroup()\n"
        "  call Spawn()\n"
        "  call GroupEnumUnitsOfType(Fresh(g), \"no such unit\", null)\n"
        "  call Kept(g, \"OfType unknown name\")\n"
        "  call GroupEnumUnitsOfTypeCounted(g, \"hfoo\", null, 5)\n"
        "  call Kept(g, \"OfTypeCounted rawcode\")\n"
        "  call GroupEnumUnitsInRect(g, null, null)\n"
        "  call Kept(g, \"InRect null rect\")\n"
        "  call GroupEnumUnitsInRectCounted(g, null, null, 5)\n"
        "  call Kept(g, \"InRectCounted null rect\")\n"
        "  call GroupEnumUnitsInRangeOfLoc(g, null, 100.0, null)\n"
        "  call Kept(g, \"InRangeOfLoc null location\")\n"
        "  call GroupEnumUnitsInRangeOfLocCounted(g, null, 100.0, null, 5)\n"
        "  call Kept(g, \"InRangeOfLocCounted null location\")\n"
        "  call GroupEnumUnitsOfPlayer(g, null, null)\n"
        "  call Kept(g, \"OfPlayer null player\")\n"
        "  call GroupEnumUnitsSelected(g, null, null)\n"
        "  call Kept(g, \"Selected null player\")\n"
        "  call ClearSelection()\n"
        "  call GroupEnumUnitsSelected(g, Player(1), null)\n"
        "  call BJassAssert(Count(g) == 0, \"Selected with nothing selected empties the group\")\n"
        "  call GroupEnumUnitsInRange(Fresh(g), 1000.0, 1000.0, 10.0, null)\n"
        "  call BJassAssert(Count(g) == 0, \"an enumeration that finds nothing empties the group\")\n"
        "endfunction\n"));
}

#endif /* BZ_TESTS */

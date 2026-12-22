#ifdef BZ_TESTS
#include "t_utils.h"

/* The jass-groups.j probe's Locust, hidden and dead footmen distinguish area queries from owner and type queries. */
TEST(wc3_group_enum_area, locust_is_excluded_only_from_area_queries) {
    slkTestData_t *rows = parse_slk_string(
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\n"
        "C;Y2;X1;K\"Aloc\"\nC;Y2;X2;K\"Aloc\"\nE\n");
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    bool ok;

    reset_entities();
    setup_test_world();
    ok = run_test_jass(
        "function CheckCandidate takes nothing returns boolean\n"
        "  call BJassAssert(GetUnitUserData(GetFilterUnit()) != 12, \"Locust is skipped before the filter\")\n"
        "  return true\n"
        "endfunction\n"
        "function CheckArea takes group g, unit dummy, unit hidden, unit corpse, string query returns nothing\n"
        "  call BJassAssert(not IsUnitInGroup(dummy, g), query + \" skips Locust\")\n"
        "  call BJassAssert(not IsUnitInGroup(hidden, g), query + \" skips hidden units\")\n"
        "  call BJassAssert(IsUnitInGroup(corpse, g), query + \" keeps corpses\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local group g = CreateGroup()\n"
        "  local unit dummy = CreateUnit(Player(0), 'hfoo', 200.0, 100.0, 0.0)\n"
        "  local unit hidden = CreateUnit(Player(0), 'hfoo', 120.0, 100.0, 0.0)\n"
        "  local unit corpse = CreateUnit(Player(0), 'hfoo', 280.0, 100.0, 0.0)\n"
        "  local rect r = Rect(0.0, 0.0, 400.0, 200.0)\n"
        "  local location at = Location(200.0, 100.0)\n"
        "  call BJassAssert(UnitAddAbility(dummy, 'Aloc'), \"the dummy has Locust\")\n"
        "  call SetUnitUserData(dummy, 12)\n"
        "  call ShowUnit(hidden, false)\n"
        "  call KillUnit(corpse)\n"
        "  call GroupEnumUnitsInRange(g, 200.0, 100.0, 200.0, null)\n"
        "  call CheckArea(g, dummy, hidden, corpse, \"InRange\")\n"
        "  call GroupEnumUnitsInRangeCounted(g, 200.0, 100.0, 200.0, Filter(function CheckCandidate), 5)\n"
        "  call CheckArea(g, dummy, hidden, corpse, \"InRangeCounted\")\n"
        "  call GroupEnumUnitsInRangeOfLoc(g, at, 200.0, null)\n"
        "  call CheckArea(g, dummy, hidden, corpse, \"InRangeOfLoc\")\n"
        "  call GroupEnumUnitsInRangeOfLocCounted(g, at, 200.0, null, 5)\n"
        "  call CheckArea(g, dummy, hidden, corpse, \"InRangeOfLocCounted\")\n"
        "  call GroupEnumUnitsInRect(g, r, null)\n"
        "  call CheckArea(g, dummy, hidden, corpse, \"InRect\")\n"
        "  call GroupEnumUnitsInRectCounted(g, r, Filter(function CheckCandidate), 5)\n"
        "  call CheckArea(g, dummy, hidden, corpse, \"InRectCounted\")\n"
        "  call GroupEnumUnitsOfPlayer(g, Player(0), null)\n"
        "  call BJassAssert(IsUnitInGroup(dummy, g) and IsUnitInGroup(hidden, g), \"OfPlayer keeps both\")\n"
        "  call GroupEnumUnitsOfType(g, \"footman\", null)\n"
        "  call BJassAssert(IsUnitInGroup(dummy, g) and IsUnitInGroup(hidden, g), \"OfType keeps both\")\n"
        "  call GroupEnumUnitsOfTypeCounted(g, \"footman\", null, 5)\n"
        "  call BJassAssert(IsUnitInGroup(dummy, g) and IsUnitInGroup(hidden, g), \"OfTypeCounted keeps both\")\n"
        "endfunction\n");
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
    T_ASSERT(ok);
}

/* A centre on any rectangle edge is outside, and a flat rectangle has no interior. */
TEST(wc3_group_enum_area, rectangle_requires_a_strict_interior) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit inside = null\n"
        "endglobals\n"
        "function CheckEdge takes nothing returns boolean\n"
        "  call BJassAssert(GetFilterUnit() == inside, \"rectangle edges are skipped before the filter\")\n"
        "  return true\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local group g = CreateGroup()\n"
        "  local rect r = Rect(100.0, 100.0, 500.0, 500.0)\n"
        "  local unit left = CreateUnit(Player(0), 'hfoo', 100.0, 200.0, 0.0)\n"
        "  local unit right = CreateUnit(Player(0), 'hfoo', 500.0, 300.0, 0.0)\n"
        "  local unit bottom = CreateUnit(Player(0), 'hfoo', 200.0, 100.0, 0.0)\n"
        "  local unit top = CreateUnit(Player(0), 'hfoo', 300.0, 500.0, 0.0)\n"
        "  set inside = CreateUnit(Player(0), 'hfoo', 300.0, 300.0, 0.0)\n"
        "  call GroupEnumUnitsInRect(g, r, null)\n"
        "  call BJassAssert(not IsUnitInGroup(left, g) and not IsUnitInGroup(right, g), \"both x edges are out\")\n"
        "  call BJassAssert(not IsUnitInGroup(bottom, g) and not IsUnitInGroup(top, g), \"both y edges are out\")\n"
        "  call BJassAssert(IsUnitInGroup(inside, g), \"the interior is included\")\n"
        "  call GroupEnumUnitsInRectCounted(g, r, Filter(function CheckEdge), 5)\n"
        "  call BJassAssert(FirstOfGroup(g) == inside, \"Counted includes the interior\")\n"
        "  call GroupEnumUnitsInRect(g, Rect(100.0, 300.0, 500.0, 300.0), null)\n"
        "  call BJassAssert(FirstOfGroup(g) == null, \"a flat rectangle is empty\")\n"
        "endfunction\n"));
}

/* Range uses centre-to-centre distance and includes a unit on the radius. */
TEST(wc3_group_enum_area, range_includes_the_radius) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local group g = CreateGroup()\n"
        "  local unit inside = CreateUnit(Player(0), 'hfoo', 999.0, 500.0, 0.0)\n"
        "  local unit edge = CreateUnit(Player(0), 'hfoo', 500.0, 0.0, 0.0)\n"
        "  local unit outside = CreateUnit(Player(0), 'hfoo', -1.0, 500.0, 0.0)\n"
        "  call GroupEnumUnitsInRange(g, 500.0, 500.0, 500.0, null)\n"
        "  call BJassAssert(IsUnitInGroup(inside, g), \"a unit at distance 499 is included\")\n"
        "  call BJassAssert(IsUnitInGroup(edge, g), \"a unit at distance 500 is included\")\n"
        "  call BJassAssert(not IsUnitInGroup(outside, g), \"a unit at distance 501 is excluded\")\n"
        "endfunction\n"));
}

/* An invisible ward or trap wears the flag of a unit ShowUnit hides, and area queries left it out with those; 1.29.2
 * finds a Sentry Ward (summon-spots.j, #3158). ShowUnit(ward, false) on it is not told apart. */
TEST(wc3_group_enum_area, an_invisible_ward_is_found) {
    static uint32_t const wards[] = {
        MAKEFOURCC('A', 'e', 'y', 'e'), // Sentry Ward
        MAKEFOURCC('A', 's', 't', 'a'), // Stasis Trap
    };
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit ward = null\n"
        "  group g = CreateGroup()\n"
        "endglobals\n"
        "function CheckWard takes nothing returns nothing\n"
        "  call GroupEnumUnitsInRange(g, 200.0, 100.0, 200.0, null)\n"
        "  call BJassAssert(IsUnitInGroup(ward, g), \"in range\")\n"
        "  call GroupEnumUnitsInRect(g, Rect(0.0, 0.0, 400.0, 200.0), null)\n"
        "  call BJassAssert(IsUnitInGroup(ward, g), \"in the rect\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set ward = CreateUnit(Player(0), 'hfoo', 200.0, 100.0, 0.0)\n"
        "endfunction\n"));
    FOR_LOOP(i, sizeof(wards) / sizeof(*wards)) {
        FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h', 'f', 'o', 'o'))
            ent->summon_ability = wards[i], ent->s.renderfx |= RF_HIDDEN;
        jass_callbyname(level.vm, "CheckWard", false);
        T_STREQ(jass_rterror_pending(level.vm) ? jass_rterror_message(level.vm) : "", "");
    }
}
#endif

#ifdef BZ_TESTS
#include "t_utils.h"

static char const gfo_script[] =
    "globals\n"
    "  group picked = null\n"
    "  unit departing = null\n"
    "  unit transferred = null\n"
    "  unit last = null\n"
    "  unit previous = null\n"
    "  string visits = \"\"\n"
    "  string members = \"\"\n"
    "endglobals\n"
    "function tagged takes integer tag, player owner, integer typ, real x, real y returns unit\n"
    "  local unit u = CreateUnit(owner, typ, x, y, 0.0)\n"
    "  call SetUnitUserData(u, tag)\n"
    "  return u\n"
    "endfunction\n"
    "function collect takes nothing returns boolean\n"
    "  set visits = visits + I2S(GetUnitUserData(GetFilterUnit())) + \",\"\n"
    "  return true\n"
    "endfunction\n"
    "function duplicate takes nothing returns boolean\n"
    "  call GroupAddUnit(picked, GetFilterUnit())\n"
    "  return collect()\n"
    "endfunction\n"
    "function collect_member takes nothing returns nothing\n"
    "  set members = members + I2S(GetUnitUserData(GetEnumUnit())) + \",\"\n"
    "endfunction\n"
    "function check_result takes string expected returns nothing\n"
    "  set members = \"\"\n"
    "  call BJassAssert(GetUnitUserData(FirstOfGroup(picked)) == 71, \"first result is the oldest Footman\")\n"
    "  call ForGroup(picked, function collect_member)\n"
    "  call BJassAssert(members == expected, \"result order is independent of filter visitation\")\n"
    "endfunction\n"
    "function edit_destination takes nothing returns boolean\n"
    "  if GetFilterUnit() == last then\n"
    "    call GroupAddUnit(picked, transferred)\n"
    "  elseif GetFilterUnit() == transferred then\n"
    "    call BJassAssert(IsUnitInGroup(transferred, picked), \"explicit destination addition remains visible\")\n"
    "    call BJassAssert(IsUnitInGroup(last, picked), \"earlier accepted unit remains visible\")\n"
    "    call GroupRemoveUnit(picked, last)\n"
    "  endif\n"
    "  return true\n"
    "endfunction\n"
    "function create_during_scan takes nothing returns boolean\n"
    "  if GetUnitUserData(GetFilterUnit()) == 64 then\n"
    "    set previous = GetFilterUnit()\n"
    "    call tagged(55, Player(0), 'hfoo', -400.0, -400.0)\n"
    "  elseif GetUnitUserData(GetFilterUnit()) == 35 then\n"
    "    call BJassAssert(IsUnitInGroup(previous, picked), \"an accepted unit is already in the destination\")\n"
    "  endif\n"
    "  return collect()\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  set picked = CreateGroup()\n"
    "  call tagged(71, Player(0), 'hfoo', 400.0, 100.0)\n"
    "  set departing = tagged(14, Player(0), 'hfoo', -80.0, 200.0)\n"
    "  set transferred = tagged(92, Player(1), 'hfoo', 200.0, 400.0)\n"
    "  set last = tagged(35, Player(0), 'hfoo', 0.0, -100.0)\n"
    "endfunction\n"
    "function check_initial takes nothing returns nothing\n"
    "  set visits = \"\"\n"
    "  call GroupEnumUnitsOfType(picked, \"footman\", Condition(function collect))\n"
    "  call BJassAssert(visits == \"35,92,14,71,\", \"type filter visits newest creation first\")\n"
    "  call check_result(\"71,14,92,35,\")\n"
    "  set visits = \"\"\n"
    "  call GroupEnumUnitsOfPlayer(picked, Player(0), Condition(function collect))\n"
    "  call BJassAssert(visits == \"35,14,71,\", \"owner filter visits newest creation first\")\n"
    "  call check_result(\"71,14,35,\")\n"
    "  call GroupEnumUnitsOfType(picked, \"footman\", Condition(function edit_destination))\n"
    "  call BJassAssert(IsUnitInGroup(transferred, picked) and not IsUnitInGroup(last, picked), \"keep explicit destination edits\")\n"
    "  call tagged(56, Player(0), 'hhou', -320.0, 100.0)\n"
    "  call tagged(64, Player(0), 'hfoo', -420.0, 100.0)\n"
    "  set visits = \"\"\n"
    "  call GroupEnumUnitsOfType(picked, \"footman\", Condition(function collect))\n"
    "  call BJassAssert(visits == \"64,35,92,14,71,\", \"mixed type filter visits newest creation first\")\n"
    "  call check_result(\"71,14,92,35,64,\")\n"
    "  call SetUnitOwner(transferred, Player(0), false)\n"
    "  call SetUnitY(transferred, -380.0)\n"
    "  set visits = \"\"\n"
    "  call GroupEnumUnitsOfPlayer(picked, Player(0), Condition(function collect))\n"
    "  call BJassAssert(visits == \"64,56,35,92,14,71,\", \"a transfer keeps the original creation order\")\n"
    "endfunction\n"
    "function retire takes nothing returns nothing\n"
    "  call RemoveUnit(departing)\n"
    "endfunction\n"
    "function check_reuse takes nothing returns nothing\n"
    "  call tagged(64, Player(0), 'hfoo', -100.0, -100.0)\n"
    "  set visits = \"\"\n"
    "  call GroupEnumUnitsOfTypeCounted(picked, \"footman\", Condition(function duplicate), 2)\n"
    "  call BJassAssert(visits == \"64,35,\", \"Counted stops after two failed adds in visit order\")\n"
    "  set visits = \"\"\n"
    "  call GroupEnumUnitsOfType(picked, \"footman\", Condition(function create_during_scan))\n"
    "  call BJassAssert(visits == \"64,35,92,71,\", \"scan starts with only the initial lifetimes\")\n"
    "  set visits = \"\"\n"
    "  call GroupEnumUnitsOfPlayer(picked, Player(0), Condition(function collect))\n"
    "  call BJassAssert(visits == \"55,64,35,71,\", \"a reused slot and a new unit appear by creation order\")\n"
    "endfunction\n";

static bool gfo_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    if (!jass_rterror_pending(level.vm)) return true;
    fprintf(stderr, "Group filter order: %s\n", jass_rterror_message(level.vm));
    return false;
}

TEST(wc3_group_filter_order, type_and_owner_callbacks_follow_creation_instead_of_position_or_add_order) {
    setup_test_world();
    T_ASSERT(run_test_jass(gfo_script));
    T_ASSERT(gfo_call("check_initial"));
}

TEST(wc3_group_filter_order, scans_use_starting_lifetimes_and_apply_counted_limit_in_visit_order) {
    setup_test_world();
    T_ASSERT(run_test_jass(gfo_script));
    edict_t *departing = NULL;
    FILTER_EDICTS(ent, ent->inuse && ent->s.origin2.x == -80.0f && ent->s.origin2.y == 200.0f)
        departing = ent;
    T_NOT_NULL(departing);
    if (!departing) return;
    T_ASSERT(gfo_call("retire"));
    G_RunDeferredFrees();
    T_ASSERT(!departing->inuse);
    level.time += 2000; /* Past the 1000 ms delay before G_Spawn reuses an edict. */
    T_ASSERT(gfo_call("check_reuse"));
    T_ASSERT(departing->inuse && departing->s.origin2.x == -100.0f && departing->s.origin2.y == -100.0f);
}
#endif

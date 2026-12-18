#ifdef BZ_TESTS
#include "t_utils.h"

bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

static char const gmr_script[] =
    "globals\n"
    "  group kept = null\n"
    "  group copy = null\n"
    "  unit removed = null\n"
    "  unit killed = null\n"
    "  unit other = null\n"
    "  unit reused = null\n"
    "  string visits = \"\"\n"
    "endglobals\n"
    "function record_member takes nothing returns nothing\n"
    "  set visits = visits + I2S(GetUnitUserData(GetEnumUnit())) + \",\"\n"
    "endfunction\n"
    "function check_members takes group g, string expected returns nothing\n"
    "  set visits = \"\"\n"
    "  call ForGroup(g, function record_member)\n"
    "  call BJassAssert(visits == expected, \"ForGroup visits the expected live group members\")\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  set kept = CreateGroup()\n"
    "  set copy = CreateGroup()\n"
    "  set removed = CreateUnit(Player(1), 'hfoo', 100.0, 100.0, 0.0)\n"
    "  set killed = CreateUnit(Player(1), 'hfoo', 200.0, 100.0, 0.0)\n"
    "  set other = CreateUnit(Player(1), 'hfoo', 300.0, 100.0, 0.0)\n"
    "  call SetUnitUserData(removed, 80)\n"
    "  call SetUnitUserData(killed, 81)\n"
    "  call SetUnitUserData(other, 82)\n"
    "  call GroupAddUnit(kept, removed)\n"
    "  call GroupAddUnit(kept, killed)\n"
    "  call GroupAddUnit(copy, removed)\n"
    "  call GroupAddUnit(copy, killed)\n"
    "endfunction\n"
    "function begin_removal takes nothing returns nothing\n"
    "  call RemoveUnit(removed)\n"
    "  call KillUnit(killed)\n"
    "endfunction\n"
    "function pending takes nothing returns nothing\n"
    "  local group scanned = CreateGroup()\n"
    "  call BJassAssert(FirstOfGroup(kept) == removed, \"a pending removal still heads the group\")\n"
    "  call BJassAssert(IsUnitInGroup(removed, kept), \"pending removal remains a member\")\n"
    "  call BJassAssert(GetUnitUserData(removed) == 80 and GetUnitTypeId(removed) == 'hfoo', \"pending handle still resolves\")\n"
    "  call BJassAssert(GetOwningPlayer(removed) == Player(1) and GetUnitState(removed, UNIT_STATE_LIFE) == 420.0, \"pending handle retains owner and life\")\n"
    "  call BJassAssert(IsUnitInGroup(killed, kept) and GetUnitState(killed, UNIT_STATE_LIFE) == 0.0, \"corpse membership is independent\")\n"
    "  call BJassAssert(not IsUnitInGroup(null, kept) and not IsUnitInGroup(other, kept), \"null and nonmember stay absent\")\n"
    "  call check_members(kept, \"80,81,\")\n"
    "  call GroupEnumUnitsOfType(scanned, \"footman\", null)\n"
    "  call BJassAssert(IsUnitInGroup(removed, scanned), \"a new type query includes pending removals\")\n"
    "  call GroupEnumUnitsOfPlayer(scanned, Player(1), null)\n"
    "  call BJassAssert(IsUnitInGroup(removed, scanned), \"a new owner query includes pending removals\")\n"
    "  call GroupEnumUnitsInRange(scanned, 100.0, 100.0, 20.0, null)\n"
    "  call BJassAssert(not IsUnitInGroup(removed, scanned), \"area query skips the hidden removed unit\")\n"
    "  call DestroyGroup(scanned)\n"
    "  call GroupRemoveUnit(copy, removed)\n"
    "  call BJassAssert(FirstOfGroup(copy) == killed, \"explicit group removal works during the pending frame\")\n"
    "  call GroupAddUnit(copy, removed)\n"
    "  call GroupAddUnit(copy, removed)\n"
    "  call BJassAssert(IsUnitInGroup(removed, copy), \"pending unit can be added back explicitly\")\n"
    "  call BJassAssert(BlzGroupGetSize(copy) == 2, \"explicit add cannot duplicate a member\")\n"
    "endfunction\n"
    "function after_expiry takes nothing returns nothing\n"
    "  call BJassAssert(FirstOfGroup(kept) == null, \"the expired head is null\")\n"
    "  call BJassAssert(BlzGroupUnitAt(kept, 1) == killed, \"the next slot still names the killed unit\")\n"
    "  call BJassAssert(not IsUnitInGroup(removed, kept) and not IsUnitInGroup(null, kept), \"the null slot is not a unit\")\n"
    "  call BJassAssert(GetUnitUserData(removed) == 0 and GetUnitTypeId(removed) == 0, \"expired getters read zero\")\n"
    "  call check_members(kept, \"81,\")\n"
    "  call GroupRemoveUnit(kept, removed)\n"
    "  call BJassAssert(FirstOfGroup(kept) == null, \"removing the expired handle cannot shift the group\")\n"
    "endfunction\n"
    "function after_reuse takes nothing returns nothing\n"
    "  set reused = CreateUnit(Player(2), 'hfoo', 128.0, -100.0, 0.0)\n"
    "  call SetUnitUserData(reused, 83)\n"
    "  call BJassAssert(reused != removed and not IsUnitInGroup(reused, kept), \"new lifetime is distinct and absent\")\n"
    "  call GroupAddUnit(kept, null)\n"
    "  call GroupAddUnit(kept, reused)\n"
    "  call BJassAssert(FirstOfGroup(kept) == null, \"adding a unit leaves the null head in place\")\n"
    /* 1.29.2 gives the new unit the removed one's id, held handle or not, so it goes before the later Footman (#2035) */
    "  call check_members(kept, \"83,81,\")\n"
    "  call BJassAssert(BlzGroupRemoveGroupFast(kept, copy) == 1, \"bulk remove skips the source hole\")\n"
    "  call BJassAssert(BlzGroupAddGroupFast(kept, copy) == 1, \"bulk add skips the source hole\")\n"
    "  call BJassAssert(BlzGroupGetSize(kept) == 3 and FirstOfGroup(kept) == null, \"bulk operations preserve the destination hole\")\n"
    "  call GroupClear(kept)\n"
    "  call GroupAddUnit(kept, reused)\n"
    "  call BJassAssert(FirstOfGroup(kept) == reused, \"clear discards the null slot\")\n"
    "  call check_members(kept, \"83,\")\n"
    "endfunction\n";

static bool gmr_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    if (!jass_rterror_pending(level.vm)) return true;
    fprintf(stderr, "Removed group members: %s\n", jass_rterror_message(level.vm));
    return false;
}

TEST(wc3_group_removed_members, removal_retains_the_current_frame_then_leaves_a_null_slot) {
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(gmr_script));
    edict_t *old = NULL;
    FILTER_EDICTS(ent, ent->inuse && ent->s.origin2.x == 100.0f && ent->s.origin2.y == 100.0f) old = ent;
    T_NOT_NULL(old);
    if (!old) return;
    uint32_t const serial = old->serial;
    T_ASSERT(gmr_call("begin_removal"));
    bool const pending = gmr_call("pending");
    T_ASSERT(pending);
    if (!pending) return;
    G_RunDeferredFrees();
    T_ASSERT(!old->inuse);
    T_ASSERT(gmr_call("after_expiry"));
    level.time += 2000; /* Past the 1000 ms freetime guard in G_Spawn. */
    T_ASSERT(gmr_call("after_reuse"));
    T_ASSERT(old->inuse && old->serial != serial);
    T_FEQ(old->s.origin2.x, 128.0f, 0.001f);
}

TEST(wc3_group_removed_members, pending_group_removal_round_trips_as_a_null_slot) {
    cstring_t file = Test_TempPath("wc3-pending-group-removal.bin");
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(gmr_script));
    T_ASSERT(gmr_call("begin_removal"));
    bool const saved = WriteGame(file);
    T_ASSERT(saved);
    G_RunDeferredFrees();
    bool const loaded = saved && ReadGame(file);
    T_ASSERT(loaded);
    if (loaded) T_ASSERT(gmr_call("after_expiry"));
    remove(file);
}

TEST(wc3_group_removed_members, a_filter_can_visit_a_candidate_removed_during_its_scan) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit newest = null\n"
        "  unit later = null\n"
        "  unit already_pending = null\n"
        "  string visits = \"\"\n"
        "endglobals\n"
        "function remove_later takes nothing returns boolean\n"
        "  local unit u = GetFilterUnit()\n"
        "  if u == newest then\n"
        "    call RemoveUnit(later)\n"
        "  endif\n"
        "  set visits = visits + I2S(GetUnitUserData(u)) + \",\"\n"
        "  return true\n"
        "endfunction\n"
        "function set_candidates takes player owner returns nothing\n"
        "  set already_pending = CreateUnit(owner, 'hfoo', 100.0, 100.0, 0.0)\n"
        "  set later = CreateUnit(owner, 'hfoo', 200.0, 100.0, 0.0)\n"
        "  set newest = CreateUnit(owner, 'hfoo', 300.0, 100.0, 0.0)\n"
        "  call SetUnitUserData(already_pending, 90)\n"
        "  call SetUnitUserData(later, 91)\n"
        "  call SetUnitUserData(newest, 92)\n"
        "  call RemoveUnit(already_pending)\n"
        "  set visits = \"\"\n"
        "endfunction\n"
        "function check_results takes group g returns nothing\n"
        "  call BJassAssert(visits == \"92,91,90,\", \"visit removals from before and during the scan\")\n"
        "  call BJassAssert(IsUnitInGroup(later, g), \"the removed candidate can still be accepted\")\n"
        "  call BJassAssert(IsUnitInGroup(already_pending, g), \"a pending unit remains in the starting set\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local group g = CreateGroup()\n"
        "  call set_candidates(Player(0))\n"
        "  call GroupEnumUnitsOfType(g, \"footman\", Condition(function remove_later))\n"
        "  call check_results(g)\n"
        "  call set_candidates(Player(1))\n"
        "  call GroupEnumUnitsOfPlayer(g, Player(1), Condition(function remove_later))\n"
        "  call check_results(g)\n"
        "endfunction\n"));
}

TEST(wc3_group_removed_members, a_null_slot_counts_against_the_point_and_target_order_cap) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  group orders = null\n"
        "  unit dest = null\n"
        "  integer count = 0\n"
        "endglobals\n"
        "function issued takes nothing returns nothing\n"
        "  set count = count + 1\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  local trigger t = CreateTrigger()\n"
        "  set orders = CreateGroup()\n"
        "  set dest = CreateUnit(Player(0), 'hfoo', 400.0, 400.0, 0.0)\n"
        "  loop\n"
        "    exitwhen i == 13\n"
        "    call GroupAddUnit(orders, CreateUnit(Player(0), 'hfoo', -800.0 + I2R(i) * 112.0, 0.0, 0.0))\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
        "  call TriggerAddAction(t, function issued)\n"
        "  call RemoveUnit(FirstOfGroup(orders))\n"
        "endfunction\n"
        "function check_orders takes nothing returns nothing\n"
        "  call BJassAssert(GroupPointOrder(orders, \"move\", 300.0, 350.0), \"point order accepted\")\n"
        "  call BJassAssert(count == 11, \"one of the first twelve point recipients is a null slot\")\n"
        "  set count = 0\n"
        "  call BJassAssert(GroupTargetOrder(orders, \"move\", dest), \"target order accepted\")\n"
        "  call BJassAssert(count == 11, \"target order uses the same slot cap\")\n"
        "  set count = 0\n"
        "  call BJassAssert(GroupImmediateOrder(orders, \"holdposition\"), \"immediate order accepted\")\n"
        "  call BJassAssert(count == 12, \"immediate order reaches all live members\")\n"
        "endfunction\n"));
    if (jass_rterror_pending(level.vm)) return;
    G_RunDeferredFrees();
    T_ASSERT(gmr_call("check_orders"));
}
#endif

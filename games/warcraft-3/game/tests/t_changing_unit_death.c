/*
 * t_changing_unit_death.c -- GetChangingUnit is null outside a change-owner event (#1727). Every World Editor drop
 * function (UnitNNNNNN_DropItems, ItemTableNNNNNN_DropItems) runs on EVENT_UNIT_DEATH and EVENT_UNIT_CHANGE_OWNER and
 * drops only when "GetChangingUnit() != null" is false or the previous owner was Neutral Hostile. Ours returned the
 * dying unit in a death event, so no creep ever dropped an item. 1.29.2 measured with
 * tools/parity/probes/drop-chain.j and event-getters.j: null in a death trigger, the unit in a change-owner trigger.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

TEST(wc3_changing_unit_death, world_editor_drop_function_drops_on_death) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer cu_drops = 0\n"
        "  boolean cu_owner_seen = false\n"
        "  unitevent cu_change = ConvertUnitEvent(290)\n" /* EVENT_UNIT_CHANGE_OWNER; the fixture's common.j lacks it */
        "endglobals\n"
        /* The canDrop test of World Editor's generated UnitNNNNNN_DropItems, item creation by CreateItem. */
        "function CU_DropItems takes nothing returns nothing\n"
        "  local unit trigUnit = GetTriggerUnit()\n"
        "  local boolean canDrop = not IsUnitHidden(trigUnit)\n"
        "  if (canDrop and GetChangingUnit() != null) then\n"
        "    set canDrop = (GetChangingUnitPrevOwner() == Player(PLAYER_NEUTRAL_AGGRESSIVE))\n"
        "  endif\n"
        "  if (canDrop) then\n"
        "    call CreateItem('spro', GetUnitX(trigUnit), GetUnitY(trigUnit))\n"
        "    set cu_drops = cu_drops + 1\n"
        "  endif\n"
        "endfunction\n"
        "function CU_Owner takes nothing returns nothing\n"
        "  call BJassAssert(GetChangingUnit() == GetTriggerUnit(), \"change owner: GetChangingUnit is the unit\")\n"
        "  call BJassAssert(GetChangingUnitPrevOwner() == Player(PLAYER_NEUTRAL_AGGRESSIVE), \"previous owner\")\n"
        "  set cu_owner_seen = true\n"
        "endfunction\n"
        "function CU_Death takes nothing returns nothing\n"
        "  call BJassAssert(GetChangingUnit() == null, \"death: GetChangingUnit must be null\")\n"
        "endfunction\n"
        "function CU_Verify takes nothing returns nothing\n"
        "  call BJassAssert(cu_drops == 1, \"the creep's drop function dropped \" + I2S(cu_drops) + \" items, not 1\")\n"
        "  call BJassAssert(cu_owner_seen, \"the change-owner trigger did not run\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local unit creep = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  local unit converted = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', 256.0, 0.0, 0.0)\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterUnitEvent(t, creep, EVENT_UNIT_DEATH)\n"
        "  call TriggerRegisterUnitEvent(t, creep, cu_change)\n"
        "  call TriggerAddAction(t, function CU_DropItems)\n"
        "  set t = CreateTrigger()\n"
        "  call TriggerRegisterUnitEvent(t, creep, EVENT_UNIT_DEATH)\n"
        "  call TriggerAddAction(t, function CU_Death)\n"
        "  set t = CreateTrigger()\n"
        "  call TriggerRegisterUnitEvent(t, converted, cu_change)\n"
        "  call TriggerAddAction(t, function CU_Owner)\n"
        "  call KillUnit(creep)\n"
        "  call SetUnitOwner(converted, Player(1), true)\n"
        "endfunction\n"));
    G_RunEvents();
    jass_runevents(level.vm);
    jass_callbyname(level.vm, "CU_Verify", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

#endif

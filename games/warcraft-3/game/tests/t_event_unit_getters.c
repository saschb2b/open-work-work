/*
 * t_event_unit_getters.c -- an event's own unit getter is null in a trigger of another event (#1736). 1.29.2 measured
 * with tools/parity/probes/event-getters.j: in a unit death, a player-unit death and a change-owner trigger, only
 * GetTriggerUnit (and GetDyingUnit in death, GetChangingUnit in change owner) answer the unit; GetEnteringUnit,
 * GetOrderedUnit, GetSpellAbilityUnit and the 18 others are null. Ours returned the trigger unit from all of them.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

TEST(wc3_event_unit_getters, other_events_getters_are_null) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer eg_runs = 0\n"
        "  unitevent eg_change = ConvertUnitEvent(290)\n" /* EVENT_UNIT_CHANGE_OWNER; the fixture's common.j lacks it */
        "endglobals\n"
        "function EG_Null takes unit u, string name returns nothing\n"
        "  call BJassAssert(u == null, name + \" must be null outside its own event\")\n"
        "endfunction\n"
        "function EG_Check takes nothing returns nothing\n"
        "  call EG_Null(GetEnteringUnit(), \"GetEnteringUnit\")\n"
        "  call EG_Null(GetLeavingUnit(), \"GetLeavingUnit\")\n"
        "  call EG_Null(GetLevelingUnit(), \"GetLevelingUnit\")\n"
        "  call EG_Null(GetLearningUnit(), \"GetLearningUnit\")\n"
        "  call EG_Null(GetRevivableUnit(), \"GetRevivableUnit\")\n"
        "  call EG_Null(GetRevivingUnit(), \"GetRevivingUnit\")\n"
        "  call EG_Null(GetRescuer(), \"GetRescuer\")\n"
        "  call EG_Null(GetDecayingUnit(), \"GetDecayingUnit\")\n"
        "  call EG_Null(GetConstructingStructure(), \"GetConstructingStructure\")\n"
        "  call EG_Null(GetCancelledStructure(), \"GetCancelledStructure\")\n"
        "  call EG_Null(GetConstructedStructure(), \"GetConstructedStructure\")\n"
        "  call EG_Null(GetResearchingUnit(), \"GetResearchingUnit\")\n"
        "  call EG_Null(GetDetectedUnit(), \"GetDetectedUnit\")\n"
        "  call EG_Null(GetSummoningUnit(), \"GetSummoningUnit\")\n"
        "  call EG_Null(GetTransportUnit(), \"GetTransportUnit\")\n"
        "  call EG_Null(GetLoadedUnit(), \"GetLoadedUnit\")\n"
        "  call EG_Null(GetManipulatingUnit(), \"GetManipulatingUnit\")\n"
        "  call EG_Null(GetOrderedUnit(), \"GetOrderedUnit\")\n"
        "  call EG_Null(GetSpellAbilityUnit(), \"GetSpellAbilityUnit\")\n"
        "  call EG_Null(GetSellingUnit(), \"GetSellingUnit\")\n"
        "  call EG_Null(GetTrainedUnit(), \"GetTrainedUnit\")\n"
        "  call BJassAssert(GetTriggerUnit() != null, \"GetTriggerUnit is the unit\")\n"
        "  set eg_runs = eg_runs + 1\n"
        "endfunction\n"
        "function EG_Death takes nothing returns nothing\n"
        "  call BJassAssert(GetDyingUnit() == GetTriggerUnit(), \"death: GetDyingUnit is the unit\")\n"
        "  call EG_Check()\n"
        "endfunction\n"
        "function EG_Owner takes nothing returns nothing\n"
        "  call EG_Null(GetDyingUnit(), \"change owner: GetDyingUnit\")\n"
        "  call EG_Check()\n"
        "endfunction\n"
        "function EG_Verify takes nothing returns nothing\n"
        "  call BJassAssert(eg_runs == 3, \"the triggers ran \" + I2S(eg_runs) + \" times, not 3\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local unit victim = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  local unit convert = CreateUnit(Player(0), 'hfoo', 256.0, 0.0, 0.0)\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterUnitEvent(t, victim, EVENT_UNIT_DEATH)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DEATH, null)\n"
        "  call TriggerAddAction(t, function EG_Death)\n"
        "  set t = CreateTrigger()\n"
        "  call TriggerRegisterUnitEvent(t, convert, eg_change)\n"
        "  call TriggerAddAction(t, function EG_Owner)\n"
        "  call KillUnit(victim)\n"
        "  call SetUnitOwner(convert, Player(1), true)\n"
        "endfunction\n"));
    G_RunEvents();
    jass_runevents(level.vm);
    jass_callbyname(level.vm, "EG_Verify", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

#endif

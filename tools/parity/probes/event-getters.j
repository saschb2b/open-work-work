// Event-context getters (#1727): every unit getter and GetChangingUnitPrevOwner inside a unit death trigger, a
// player-unit death trigger and a unit change-owner trigger. 1.29.2 returns null from a getter of another event;
// rows print 1 for the trigger unit, 0 for null, 2 for another unit.
// globals
//     unit probe_u = null
//     unit probe_v = null
// endglobals

function Probe_Id takes unit u returns integer
    if u == null then
        return 0
    elseif u == GetTriggerUnit() then
        return 1
    endif
    return 2
endfunction

function Probe_Log takes string tag returns nothing
    call Preload("PROBE " + tag + " GetEnteringUnit=" + I2S(Probe_Id(GetEnteringUnit())) + " GetLeavingUnit=" + I2S(Probe_Id(GetLeavingUnit())) + " GetLevelingUnit=" + I2S(Probe_Id(GetLevelingUnit())) + " GetLearningUnit=" + I2S(Probe_Id(GetLearningUnit())) + " GetRevivableUnit=" + I2S(Probe_Id(GetRevivableUnit())) + " GetRevivingUnit=" + I2S(Probe_Id(GetRevivingUnit())))
    call Preload("PROBE " + tag + " GetRescuer=" + I2S(Probe_Id(GetRescuer())) + " GetDyingUnit=" + I2S(Probe_Id(GetDyingUnit())) + " GetDecayingUnit=" + I2S(Probe_Id(GetDecayingUnit())) + " GetConstructingStructure=" + I2S(Probe_Id(GetConstructingStructure())) + " GetCancelledStructure=" + I2S(Probe_Id(GetCancelledStructure())) + " GetConstructedStructure=" + I2S(Probe_Id(GetConstructedStructure())))
    call Preload("PROBE " + tag + " GetResearchingUnit=" + I2S(Probe_Id(GetResearchingUnit())) + " GetDetectedUnit=" + I2S(Probe_Id(GetDetectedUnit())) + " GetSummoningUnit=" + I2S(Probe_Id(GetSummoningUnit())) + " GetTransportUnit=" + I2S(Probe_Id(GetTransportUnit())) + " GetLoadedUnit=" + I2S(Probe_Id(GetLoadedUnit())) + " GetChangingUnit=" + I2S(Probe_Id(GetChangingUnit())))
    call Preload("PROBE " + tag + " GetManipulatingUnit=" + I2S(Probe_Id(GetManipulatingUnit())) + " GetOrderedUnit=" + I2S(Probe_Id(GetOrderedUnit())) + " GetSpellAbilityUnit=" + I2S(Probe_Id(GetSpellAbilityUnit())) + " GetSellingUnit=" + I2S(Probe_Id(GetSellingUnit())) + " GetTriggerUnit=" + I2S(Probe_Id(GetTriggerUnit())) + " GetKillingUnit=" + I2S(Probe_Id(GetKillingUnit())))
    call Preload("PROBE " + tag + " GetAttacker=" + I2S(Probe_Id(GetAttacker())) + " GetSoldUnit=" + I2S(Probe_Id(GetSoldUnit())) + " GetSummonedUnit=" + I2S(Probe_Id(GetSummonedUnit())) + " GetTrainedUnit=" + I2S(Probe_Id(GetTrainedUnit())) + " GetBuyingUnit=" + I2S(Probe_Id(GetBuyingUnit())) + " GetEventDamageSource=" + I2S(Probe_Id(GetEventDamageSource())))
    call Preload("PROBE " + tag + " GetEventTargetUnit=" + I2S(Probe_Id(GetEventTargetUnit())) + " GetOrderTargetUnit=" + I2S(Probe_Id(GetOrderTargetUnit())) + " GetSpellTargetUnit=" + I2S(Probe_Id(GetSpellTargetUnit())))
    call Preload("PROBE " + tag + " prev=" + I2S(IntegerTertiaryOp(GetChangingUnitPrevOwner() == null, -1, GetPlayerId(GetChangingUnitPrevOwner()))))
endfunction

function Probe_UnitDeath takes nothing returns nothing
    call Probe_Log("udeath")
endfunction

function Probe_PlayerDeath takes nothing returns nothing
    call Probe_Log("pdeath")
endfunction

function Probe_Owner takes nothing returns nothing
    call Probe_Log("owner")
endfunction

function Probe_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("event-getters.txt")
endfunction

function Probe_Kill takes nothing returns nothing
    call SetUnitOwner(probe_v, Player(1), true)
    call KillUnit(probe_u)
    call TimerStart(GetExpiredTimer(), 1.0, false, function Probe_End)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    set probe_u = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nftb', 300.0, -4000.0, 0.0)
    set probe_v = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nftb', 600.0, -4000.0, 0.0)
    call TriggerRegisterUnitEvent(t, probe_u, EVENT_UNIT_DEATH)
    call TriggerAddAction(t, function Probe_UnitDeath)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerAddAction(t, function Probe_PlayerDeath)
    set t = CreateTrigger()
    call TriggerRegisterUnitEvent(t, probe_v, EVENT_UNIT_CHANGE_OWNER)
    call TriggerAddAction(t, function Probe_Owner)
    call TimerStart(CreateTimer(), 1.0, false, function Probe_Kill)
endfunction

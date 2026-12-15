// #2255 on TFT Lost Temple. Sample creation and three seconds of natural sleep, then try the script order forms.
// globals
//     unit array scs_creep
//     unit array scs_target
// endglobals

function Scs_Bit takes boolean value returns string
    if value then
        return "1"
    endif
    return "0"
endfunction

function Scs_Pair takes integer slot, real x, real gap returns nothing
    set scs_creep[slot] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nkog', x, -2000.0, 0)
    call Preload("PROBE create " + I2S(slot) + " sleep=" + Scs_Bit(UnitIsSleeping(scs_creep[slot])) + " canSleep=" + Scs_Bit(UnitCanSleep(scs_creep[slot])) + " hour=" + R2SW(GetFloatGameState(GAME_STATE_TIME_OF_DAY), 1, 3))
    set scs_target[slot] = CreateUnit(Player(0), 'hfoo', x, -2000.0 + gap, 0)
    call PauseUnit(scs_target[slot], true)
    call SetUnitInvulnerable(scs_creep[slot], true)
    call SetUnitAcquireRange(scs_creep[slot], 0)
    call SetUnitAcquireRange(scs_target[slot], 0)
    call BlzSetUnitMaxMana(scs_creep[slot], 1000)
    call SetUnitState(scs_creep[slot], UNIT_STATE_MANA, 1000)
    call Preload("PROBE setup " + I2S(slot) + " sleep=" + Scs_Bit(UnitIsSleeping(scs_creep[slot])) + " range=" + I2S(R2I(GetUnitAcquireRange(scs_creep[slot]))))
endfunction

function Scs_Order takes integer slot returns nothing
    local boolean asleep = UnitIsSleeping(scs_creep[slot])
    local boolean accepted = IssueTargetOrder(scs_creep[slot], "slow", scs_target[slot])
    call Preload("PROBE order " + I2S(slot) + " before=" + Scs_Bit(asleep) + " accepted=" + Scs_Bit(accepted) + " after=" + Scs_Bit(UnitIsSleeping(scs_creep[slot])) + " order=" + I2S(GetUnitCurrentOrder(scs_creep[slot])))
endfunction

function Scs_Toggle takes nothing returns nothing
    local boolean asleep = UnitIsSleeping(scs_creep[1])
    local boolean accepted = IssueImmediateOrder(scs_creep[1], "slowoff")
    call Preload("PROBE toggle before=" + Scs_Bit(asleep) + " accepted=" + Scs_Bit(accepted) + " after=" + Scs_Bit(UnitIsSleeping(scs_creep[1])))
endfunction

function Scs_Noon takes nothing returns nothing
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call Scs_Pair(3, 3000.0, 200.0)
    call Scs_Order(3)
    call Preload("PROBE done S end")
    call PreloadGenEnd("script-creep-sleep.txt")
endfunction

function Scs_Midnight takes nothing returns nothing
    local boolean asleep
    local boolean accepted
    call Scs_Order(0)
    call Scs_Order(1)
    call Scs_Order(2)
    call UnitWakeUp(scs_creep[2])
    call Scs_Order(2)
    set asleep = UnitIsSleeping(scs_creep[4])
    set accepted = IssueImmediateOrder(scs_creep[4], "stop")
    call Preload("PROBE stop before=" + Scs_Bit(asleep) + " accepted=" + Scs_Bit(accepted) + " after=" + Scs_Bit(UnitIsSleeping(scs_creep[4])))
    set asleep = UnitIsSleeping(scs_creep[5])
    set accepted = IssuePointOrder(scs_creep[5], "move", 4500.0, -1800.0)
    call Preload("PROBE move before=" + Scs_Bit(asleep) + " accepted=" + Scs_Bit(accepted) + " after=" + Scs_Bit(UnitIsSleeping(scs_creep[5])))
    set asleep = UnitIsSleeping(scs_creep[6])
    set accepted = IssueTargetOrder(scs_creep[6], "attack", scs_target[6])
    call Preload("PROBE attack before=" + Scs_Bit(asleep) + " accepted=" + Scs_Bit(accepted) + " after=" + Scs_Bit(UnitIsSleeping(scs_creep[6])))
    call TimerStart(CreateTimer(), 0.5, false, function Scs_Noon)
endfunction

function Scs_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group creeps = CreateGroup()
    call GroupEnumUnitsOfPlayer(creeps, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(creeps, function Scs_Remove)
    call DestroyGroup(creeps)
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 0.0)
    call SuspendTimeOfDay(true)
    call Scs_Pair(0, -3000.0, 200.0)
    call Scs_Pair(1, -1000.0, 200.0)
    call Scs_Pair(2, 1000.0, 1600.0)
    call Scs_Pair(4, -5000.0, 200.0)
    call Scs_Pair(5, 4600.0, 200.0)
    call Scs_Pair(6, 6300.0, 200.0)
    call TimerStart(CreateTimer(), 1.0, false, function Scs_Toggle)
    call TimerStart(CreateTimer(), 3.0, false, function Scs_Midnight)
endfunction

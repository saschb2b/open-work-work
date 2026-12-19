// PROBE (found with #3073): the events nothing here ever raised. Which 1.29.2 raises, and when. The map's own units go
// first. Logged with the seconds since the case began.
//   rescue  EVENT_PLAYER_UNIT_RESCUED (p<who registered>) and EVENT_UNIT_RESCUED (unit): the trigger unit, the rescuer,
//           their owners and the distance between them
//   detect  EVENT_PLAYER_UNIT_DETECTED and EVENT_UNIT_DETECTED: the trigger unit, GetDetectedUnit and
//           GetEventDetectingPlayer
//   hidden  EVENT_PLAYER_UNIT_HIDDEN and EVENT_UNIT_HIDDEN
//   ally    EVENT_PLAYER_ALLIANCE_CHANGED of the passive setting, registered for Player 1, with GetTriggerPlayer
// Run: tools/oww.py parity rescue-events --ensure --timeout 200
//
// globals
//     integer rse_case = -1
//     timer rse_clock = null
//     timer rse_step = null
//     group rse_units = null
//     unit rse_a = null
//     unit rse_b = null
//     trigger rse_unit = null
//     boolean rse_take = false
//     real rse_x = 0.0
//     real rse_y = 0.0
// endglobals

function Rse_Log takes string s returns nothing
    call Preload("PROBE t=" + R2SW(TimerGetElapsed(rse_clock), 1, 1) + " " + s)
endfunction

function Rse_Name takes unit u returns string
    if u == null then
        return "?"
    endif
    return UnitId2String(GetUnitTypeId(u)) + "/p" + I2S(GetPlayerId(GetOwningPlayer(u)))
endfunction

function Rse_Gap takes unit a, unit b returns string
    local real x = GetUnitX(a) - GetUnitX(b)
    local real y = GetUnitY(a) - GetUnitY(b)
    return R2SW(SquareRoot(x * x + y * y), 1, 0)
endfunction

function Rse_Player takes player p returns string
    if p == null then
        return "none"
    endif
    return "p" + I2S(GetPlayerId(p))
endfunction

function Rse_Rescued takes string who returns nothing
    call Rse_Log("rescue " + who + " trig=" + Rse_Name(GetTriggerUnit()) + " rescuer=" + Rse_Name(GetRescuer()) + " player=" + Rse_Player(GetTriggerPlayer()) + " gap=" + Rse_Gap(GetTriggerUnit(), GetRescuer()))
    if rse_take then
        call SetUnitOwner(GetTriggerUnit(), GetOwningPlayer(GetRescuer()), true)
    endif
endfunction

function Rse_OfOwner takes nothing returns nothing
    call Rse_Rescued("owner")
endfunction

function Rse_OfRescuer takes nothing returns nothing
    call Rse_Rescued("rescuer's")
endfunction

function Rse_Detected takes nothing returns nothing
    call Rse_Log("detect player trig=" + Rse_Name(GetTriggerUnit()) + " detected=" + Rse_Name(GetDetectedUnit()) + " by=" + Rse_Player(GetEventDetectingPlayer()) + " player=" + Rse_Player(GetTriggerPlayer()))
endfunction

function Rse_Hidden takes nothing returns nothing
    call Rse_Log("hidden player trig=" + Rse_Name(GetTriggerUnit()))
endfunction

function Rse_Unit takes nothing returns nothing
    if GetTriggerEventId() == EVENT_UNIT_RESCUED then
        call Rse_Rescued("unit")
    elseif GetTriggerEventId() == EVENT_UNIT_DETECTED then
        call Rse_Log("detect unit trig=" + Rse_Name(GetTriggerUnit()) + " detected=" + Rse_Name(GetDetectedUnit()) + " by=" + Rse_Player(GetEventDetectingPlayer()))
    else
        call Rse_Log("hidden unit trig=" + Rse_Name(GetTriggerUnit()))
    endif
endfunction

function Rse_Alliance takes nothing returns nothing
    local boolean on = GetPlayerAlliance(Player(1), Player(2), ALLIANCE_PASSIVE)
    if on then
        call Rse_Log("ally now on player=" + Rse_Player(GetTriggerPlayer()))
    else
        call Rse_Log("ally now off player=" + Rse_Player(GetTriggerPlayer()))
    endif
endfunction

function Rse_On takes player p, playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, e, null)
    call TriggerAddAction(t, c)
    set t = null
endfunction

function Rse_Make takes player p, integer id, real x, real y returns unit
    local unit u = CreateUnit(p, id, rse_x + x, rse_y + y, 270.0)
    call GroupAddUnit(rse_units, u)
    return u
endfunction

function Rse_Title takes integer i returns string
    if i < 4 then
        return SubString("default   range600  taken     other     ", i * 10, i * 10 + 10)
    elseif i < 8 then
        return SubString("notmarked created   air       building  ", (i - 4) * 10, (i - 4) * 10 + 10)
    elseif i < 12 then
        return SubString("detected  invisible showunit  alliance  ", (i - 8) * 10, (i - 8) * 10 + 10)
    endif
    return SubString("unmarked  paused    ", (i - 12) * 10, (i - 12) * 10 + 10)
endfunction

function Rse_Scene takes integer i returns nothing
    local player p = Player(11)
    set rse_a = null
    set rse_b = null
    set rse_take = i == 2
    if i == 8 then
        set rse_a = Rse_Make(Player(1), 'hfoo', 0.0, 0.0)
        call UnitAddAbility(rse_a, 'Apiv')
        set rse_b = Rse_Make(Player(0), 'hfoo', 400.0, 0.0)
        return
    elseif i == 9 then
        set rse_a = Rse_Make(Player(0), 'Obla', 0.0, 0.0)
        call SelectHeroSkill(rse_a, 'AOwk')
        return
    elseif i == 10 or i == 11 then
        set rse_a = Rse_Make(Player(0), 'hfoo', 0.0, 0.0)
        return
    endif
    set rse_a = Rse_Make(p, 'ogru', 0.0, 0.0)
    call SetUnitInvulnerable(rse_a, true)
    if i != 4 then
        call SetUnitRescuable(rse_a, Player(0), true)
    endif
    if i == 12 then
        call SetUnitRescuable(rse_a, Player(0), false)
    endif
    if i == 1 then
        call SetUnitRescueRange(rse_a, 600.0)
    elseif i == 13 then
        call PauseUnit(rse_a, true)
    endif
    if i == 3 then
        set rse_b = Rse_Make(Player(1), 'hfoo', 1000.0, 0.0)
    elseif i == 6 then
        set rse_b = Rse_Make(Player(0), 'hgry', 1000.0, 0.0)
    elseif i != 5 and i != 7 then
        set rse_b = Rse_Make(Player(0), 'hfoo', 1000.0, 0.0)
    endif
    set p = null
endfunction

function Rse_Act takes integer i returns real
    local real seconds = 6.0
    if i == 5 then
        set rse_b = Rse_Make(Player(0), 'hfoo', 100.0, 0.0)
    elseif i == 7 then
        set rse_b = Rse_Make(Player(0), 'hhou', 192.0, 0.0)
    elseif i == 8 then
        call UnitAddAbility(rse_b, 'Atru')
        call IssuePointOrder(rse_b, "move", rse_x + 200.0, rse_y)
    elseif i == 9 then
        call IssueImmediateOrder(rse_a, "windwalk")
    elseif i == 10 then
        call ShowUnit(rse_a, false)
    elseif i == 11 then
        call SetPlayerAlliance(Player(1), Player(2), ALLIANCE_PASSIVE, true)
        call Rse_Log("back")
        call SetPlayerAlliance(Player(1), Player(2), ALLIANCE_PASSIVE, true)
        call Rse_Log("back again")
        call SetPlayerAlliance(Player(1), Player(2), ALLIANCE_PASSIVE, false)
        call Rse_Log("back off")
        call SetPlayerAlliance(Player(2), Player(1), ALLIANCE_PASSIVE, true)
        call Rse_Log("back other way")
        call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_PASSIVE, true)
        call Rse_Log("back third")
        call SetPlayerAlliance(Player(1), Player(2), ALLIANCE_SHARED_VISION, true)
        call Rse_Log("back vision")
    else
        call IssuePointOrder(rse_b, "move", rse_x + 60.0, rse_y)
    endif
    call Rse_Log("ordered")
    return seconds
endfunction

function Rse_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Rse_Begin takes nothing returns nothing
    call TimerStart(rse_clock, 1000.0, false, null)
    call Preload("PROBE case " + I2S(rse_case) + " " + Rse_Title(rse_case))
    set rse_unit = CreateTrigger()
    call TriggerAddAction(rse_unit, function Rse_Unit)
    call TriggerRegisterUnitEvent(rse_unit, rse_a, EVENT_UNIT_RESCUED)
    call TriggerRegisterUnitEvent(rse_unit, rse_a, EVENT_UNIT_DETECTED)
    call TriggerRegisterUnitEvent(rse_unit, rse_a, EVENT_UNIT_HIDDEN)
    call TimerStart(rse_step, Rse_Act(rse_case), false, null)
endfunction

function Rse_Next takes nothing returns nothing
    if rse_case >= 0 then
        call Rse_Log("end " + Rse_Name(rse_a) + " gap=" + Rse_Gap(rse_a, rse_b))
        call DestroyTrigger(rse_unit)
        call ForGroup(rse_units, function Rse_RemoveOne)
        call GroupClear(rse_units)
    endif
    set rse_case = rse_case + 1
    if rse_case > 13 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("rescueevents.txt")
        return
    endif
    call Rse_Scene(rse_case)
    call TimerStart(CreateTimer(), 1.0, false, function Rse_Begin)
endfunction

function Rse_RemoveAll takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Rse_RemoveOne)
    call DestroyGroup(g)
    set g = null
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    set rse_clock = CreateTimer()
    set rse_step = CreateTimer()
    set rse_units = CreateGroup()
    set rse_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set rse_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    call Rse_RemoveAll()
    call Rse_On(Player(11), EVENT_PLAYER_UNIT_RESCUED, function Rse_OfOwner)
    call Rse_On(Player(0), EVENT_PLAYER_UNIT_RESCUED, function Rse_OfRescuer)
    loop
        exitwhen i > 1
        call Rse_On(Player(i), EVENT_PLAYER_UNIT_DETECTED, function Rse_Detected)
        call Rse_On(Player(i), EVENT_PLAYER_UNIT_HIDDEN, function Rse_Hidden)
        set i = i + 1
    endloop
    call TriggerRegisterPlayerAllianceChange(t, Player(1), ALLIANCE_PASSIVE)
    call TriggerAddAction(t, function Rse_Alliance)
    set t = CreateTrigger()
    call TriggerRegisterTimerExpireEvent(t, rse_step)
    call TriggerAddAction(t, function Rse_Next)
    call Rse_Next()
    set t = null
endfunction

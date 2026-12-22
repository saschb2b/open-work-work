// PROBE (issue #3201): the spell events 1.29.2 raises as a hold takes units in and lets them out. The map's own units go
// first. Every line has t, the hundredths of a second since the case's order, then
//   c CHANNEL, s CAST, e EFFECT, f FINISH, n ENDCAST: the unit, the ability's rawcode, GetSpellTargetUnit, the target
//     point from the case's middle ("0,0 of the map" reads none) and GetUnitCurrentOrder of the unit
//   o, p, t: an order event without a target, at a point and at a target
//   L a unit was loaded
//   back when the native that gave the order returns, with its answer
// Cases: Cse_Title. "cut" gives "stop" to the Zeppelin in the EFFECT event of its Load.
// Run: tools/oww.py parity cargo-spell-events --ensure --timeout 300
//
// globals
//     integer cse_case = -1
//     integer cse_step = 0
//     unit cse_a = null
//     unit cse_b = null
//     real cse_x = 0.0
//     real cse_y = 0.0
//     timer cse_clock = null
//     timer cse_wait = null
//     boolean cse_quiet = true
// endglobals

function Cse_Log takes string s returns nothing
    call Preload("PROBE t=" + I2S(R2I(TimerGetElapsed(cse_clock) * 100.0 + 0.5)) + " " + s)
endfunction

function Cse_Char takes integer i returns string
    if i >= 97 then
        return SubString("abcdefghijklmnopqrstuvwxyz", i - 97, i - 96)
    elseif i >= 65 then
        return SubString("ABCDEFGHIJKLMNOPQRSTUVWXYZ", i - 65, i - 64)
    endif
    return SubString("0123456789", i - 48, i - 47)
endfunction

function Cse_Code takes integer i returns string
    local string s = ""
    local integer n = 0
    if i == 0 then
        return "0"
    endif
    loop
        exitwhen n == 4
        set s = Cse_Char(i - (i / 256) * 256) + s
        set i = i / 256
        set n = n + 1
    endloop
    return s
endfunction

function Cse_Name takes unit u returns string
    if u == null then
        return "none"
    endif
    return Cse_Code(GetUnitTypeId(u))
endfunction

function Cse_Order takes nothing returns nothing
    local string s = "o "
    if cse_quiet then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = "p "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = "t "
    endif
    call Cse_Log(s + Cse_Name(GetTriggerUnit()) + " " + I2S(GetIssuedOrderId()))
endfunction

function Cse_Spell takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = "n "
    local string at = "none"
    if cse_quiet then
        return
    endif
    if e == EVENT_PLAYER_UNIT_SPELL_CHANNEL then
        set s = "c "
    elseif e == EVENT_PLAYER_UNIT_SPELL_CAST then
        set s = "s "
    elseif e == EVENT_PLAYER_UNIT_SPELL_EFFECT then
        set s = "e "
    elseif e == EVENT_PLAYER_UNIT_SPELL_FINISH then
        set s = "f "
    endif
    if GetSpellTargetX() != 0.0 or GetSpellTargetY() != 0.0 then
        set at = I2S(R2I(GetSpellTargetX() - cse_x)) + "," + I2S(R2I(GetSpellTargetY() - cse_y))
    endif
    call Cse_Log(s + Cse_Name(GetTriggerUnit()) + " " + Cse_Code(GetSpellAbilityId()) + " at " + Cse_Name(GetSpellTargetUnit()) + " " + at + " now " + I2S(GetUnitCurrentOrder(GetTriggerUnit())))
    if cse_case == 3 and e == EVENT_PLAYER_UNIT_SPELL_EFFECT then
        call IssueImmediateOrder(GetTriggerUnit(), "stop")
        call Cse_Log("cut")
    endif
    set e = null
endfunction

function Cse_Loaded takes nothing returns nothing
    if not cse_quiet then
        call Cse_Log("L " + Cse_Name(GetLoadedUnit()) + " in " + Cse_Name(GetTransportUnit()))
    endif
endfunction

function Cse_On takes playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    call TriggerAddAction(t, c)
    set t = null
endfunction

function Cse_Make takes integer id, real x, real y returns unit
    return CreateUnit(Player(0), id, cse_x + x, cse_y + y, 0.0)
endfunction

function Cse_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Cse_Clear takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Cse_RemoveOne)
    call DestroyGroup(g)
    set g = null
endfunction

function Cse_Title takes integer i returns string
    if i < 8 then
        return SubString("near    far     smart   cut     walks   unload  all     burrow  ", i * 8, i * 8 + 8)
    endif
    return SubString("burload battle  down    wisp    corpse  ", (i - 8) * 8, (i - 8) * 8 + 8)
endfunction

function Cse_Where takes string s returns nothing
    local string in = " out"
    if IsUnitInTransport(cse_b, cse_a) then
        set in = " in"
    endif
    call Cse_Log(s + " now " + I2S(GetUnitCurrentOrder(cse_a)) + " " + Cse_Name(cse_b) + in)
endfunction

function Cse_Back takes boolean ok returns nothing
    if ok then
        call Cse_Log("back true")
    else
        call Cse_Log("back false")
    endif
endfunction

// The units of a case; the seconds until its order.
function Cse_Scene takes integer i returns real
    local unit u
    if i <= 6 then
        set cse_a = Cse_Make('nzep', 0.0, 0.0)
        if i == 1 or i == 4 then
            set cse_b = Cse_Make('hfoo', 500.0, 0.0)
        else
            set cse_b = Cse_Make('hfoo', 100.0, 0.0)
        endif
        if i == 5 or i == 6 then
            call IssueTargetOrder(cse_a, "load", cse_b)
            return 2.0
        endif
    elseif i <= 10 then
        set cse_a = Cse_Make('otrb', 0.0, 0.0)
        set cse_b = Cse_Make('opeo', 300.0, 0.0)
        if i == 8 then
            call SetUnitPosition(cse_b, cse_x + 150.0, cse_y)
        elseif i == 10 then
            call IssueTargetOrder(cse_b, "smart", cse_a)
            return 4.0
        endif
    elseif i == 11 then
        set u = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', cse_x, cse_y, 270.0)
        call SetResourceAmount(u, 5000)
        set cse_a = Cse_Make('etol', 0.0, 640.0)
        set cse_b = Cse_Make('ewsp', 400.0, 0.0)
        call IssueTargetOrder(cse_a, "entangleinstant", u)
        set u = null
        return 6.0
    else
        set cse_a = Cse_Make('umtw', 0.0, 0.0)
        set cse_b = Cse_Make('hfoo', 300.0, 0.0)
        call KillUnit(cse_b)
        return 5.0
    endif
    return 1.0
endfunction

function Cse_FindMine takes nothing returns nothing
    if GetUnitTypeId(GetEnumUnit()) == 'egol' then
        set cse_a = GetEnumUnit()
    endif
endfunction

function Cse_First takes integer i returns real
    local group g
    if i == 0 or i == 1 or i == 3 or i == 8 then
        call Cse_Back(IssueTargetOrder(cse_a, "load", cse_b))
    elseif i == 2 then
        call Cse_Back(IssueTargetOrder(cse_a, "smart", cse_b))
    elseif i == 4 or i == 7 then
        call Cse_Back(IssueTargetOrder(cse_b, "smart", cse_a))
    elseif i == 5 then
        call Cse_Back(IssueTargetOrder(cse_a, "unload", cse_b))
    elseif i == 6 then
        call Cse_Back(IssuePointOrder(cse_a, "unloadall", cse_x + 300.0, cse_y))
    elseif i == 9 then
        call Cse_Back(IssueImmediateOrder(cse_a, "battlestations"))
    elseif i == 10 then
        call Cse_Back(IssueImmediateOrder(cse_a, "standdown"))
    elseif i == 11 then
        set g = CreateGroup()
        call GroupEnumUnitsInRange(g, cse_x, cse_y, 1000.0, null)
        call ForGroup(g, function Cse_FindMine)
        call DestroyGroup(g)
        set g = null
        call Cse_Back(IssueTargetOrder(cse_b, "harvest", cse_a))
    else
        call Cse_Back(IssueTargetOrder(cse_a, "loadcorpse", cse_b))
    endif
    return 4.0
endfunction

function Cse_Next takes nothing returns nothing
    local real wait = 0.0
    if cse_case >= 0 and cse_step == 0 then
        set cse_step = 1
        set cse_quiet = false
        call TimerStart(cse_clock, 1000.0, false, null)
        set wait = Cse_First(cse_case)
    elseif cse_case >= 0 then
        call Cse_Where("end")
    endif
    if wait == 0.0 then
        set cse_quiet = true
        call Cse_Clear()
        set cse_case = cse_case + 1
        set cse_step = 0
        if cse_case > 12 then
            call Preload("PROBE done S end")
            call PreloadGenEnd("cargospellevents.txt")
            return
        endif
        call Preload("PROBE case " + I2S(cse_case) + " " + Cse_Title(cse_case))
        call TimerStart(cse_clock, 1000.0, false, null)
        set wait = Cse_Scene(cse_case)
    endif
    call TimerStart(cse_wait, wait, false, function Cse_Next)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set cse_clock = CreateTimer()
    set cse_wait = CreateTimer()
    set cse_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set cse_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call Cse_On(EVENT_PLAYER_UNIT_ISSUED_ORDER, function Cse_Order)
    call Cse_On(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function Cse_Order)
    call Cse_On(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function Cse_Order)
    call Cse_On(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function Cse_Spell)
    call Cse_On(EVENT_PLAYER_UNIT_SPELL_CAST, function Cse_Spell)
    call Cse_On(EVENT_PLAYER_UNIT_SPELL_EFFECT, function Cse_Spell)
    call Cse_On(EVENT_PLAYER_UNIT_SPELL_FINISH, function Cse_Spell)
    call Cse_On(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function Cse_Spell)
    call Cse_On(EVENT_PLAYER_UNIT_LOADED, function Cse_Loaded)
    call Cse_Next()
endfunction

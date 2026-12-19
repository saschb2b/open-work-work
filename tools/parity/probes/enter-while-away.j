//===========================================================================
// PROBE (issue #3045): does a unit that was out of the world enter or leave a region it comes back on the other side
// of? The region lies 600 to 1400 east of a start location. A Zeppelin takes a Footman in outside, flies in and lets
// him out, takes him in again and lets him out outside. A Hero dies outside and is revived inside by ReviveHero, dies
// there and is revived outside. A hidden Footman is put inside and shown, hidden again, put outside and shown. Logged:
// the filter (f), the enter and leave actions, each step ("do") and whether the Footman is hidden at its end.
// Run: tools/oww.py parity tools/parity/probes/enter-while-away.j --record
//
// globals
//         integer ewa_step = 0
//         integer ewa_line = 0
//         real ewa_x = 0.0
//         real ewa_y = 0.0
//         unit ewa_zep = null
//         unit ewa_foot = null
//         unit ewa_hero = null
//         unit ewa_pale = null
// endglobals
//===========================================================================
function Ewa_Log takes string s returns nothing
    set ewa_line = ewa_line + 1
    call Preload("PROBE " + I2S(ewa_line) + " " + s)
endfunction

function Ewa_Name takes unit u returns string
    if u == ewa_foot then
        return "rider"
    elseif u == ewa_pale then
        return "hidden one"
    endif
    return UnitId2String(GetUnitTypeId(u))
endfunction

function Ewa_Filter takes nothing returns boolean
    call Ewa_Log("f " + Ewa_Name(GetFilterUnit()))
    return true
endfunction

function Ewa_Enter takes nothing returns nothing
    call Ewa_Log("enter " + Ewa_Name(GetTriggerUnit()))
endfunction

function Ewa_Leave takes nothing returns nothing
    call Ewa_Log("leave " + Ewa_Name(GetTriggerUnit()))
endfunction

function Ewa_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Ewa_Do takes string s returns nothing
    local string where = " rider out"
    if IsUnitHidden(ewa_foot) then
        set where = " rider in"
    endif
    call Ewa_Log("do " + s + where)
endfunction

function Ewa_Step takes nothing returns nothing
    local real inside = ewa_x + 1000.0
    set ewa_step = ewa_step + 1
    if ewa_step == 1 then
        call Ewa_Do("load outside")
        call IssueTargetOrder(ewa_zep, "load", ewa_foot)
    elseif ewa_step == 2 then
        call Ewa_Do("fly in")
        call SetUnitPosition(ewa_zep, inside, ewa_y)
    elseif ewa_step == 3 then
        call Ewa_Do("unload inside")
        call IssuePointOrder(ewa_zep, "unloadall", GetUnitX(ewa_zep), GetUnitY(ewa_zep))
    elseif ewa_step == 5 then
        call Ewa_Do("load inside")
        call IssueTargetOrder(ewa_zep, "load", ewa_foot)
    elseif ewa_step == 6 then
        call Ewa_Do("fly out")
        call SetUnitPosition(ewa_zep, ewa_x, ewa_y)
    elseif ewa_step == 7 then
        call Ewa_Do("unload outside")
        call IssuePointOrder(ewa_zep, "unloadall", GetUnitX(ewa_zep), GetUnitY(ewa_zep))
    elseif ewa_step == 9 then
        call Ewa_Do("hide, put inside, show")
        call ShowUnit(ewa_pale, false)
        call SetUnitPosition(ewa_pale, inside, ewa_y + 200.0)
        call Ewa_Log("put")
        call ShowUnit(ewa_pale, true)
        call Ewa_Log("shown")
    elseif ewa_step == 10 then
        call Ewa_Do("hide, put outside, show")
        call ShowUnit(ewa_pale, false)
        call SetUnitPosition(ewa_pale, ewa_x, ewa_y + 200.0)
        call Ewa_Log("put")
        call ShowUnit(ewa_pale, true)
        call Ewa_Log("shown")
    elseif ewa_step == 11 then
        call KillUnit(ewa_hero)
    elseif ewa_step == 14 then
        call Ewa_Do("revive inside")
        call ReviveHero(ewa_hero, inside, ewa_y - 200.0, false)
        call Ewa_Log("revived")
    elseif ewa_step == 15 then
        call KillUnit(ewa_hero)
    elseif ewa_step == 18 then
        call Ewa_Do("revive outside")
        call ReviveHero(ewa_hero, ewa_x, ewa_y - 200.0, false)
        call Ewa_Log("revived")
    elseif ewa_step == 19 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("enterwhileaway3045.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local region r = CreateRegion()
    local trigger t = CreateTrigger()
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Ewa_RemoveOne)
    set ewa_x = GetStartLocationX(0)
    set ewa_y = GetStartLocationY(0)
    if ewa_x > 0.0 then
        set ewa_x = ewa_x - 1000.0
    endif
    call RegionAddRect(r, Rect(ewa_x + 600.0, ewa_y - 600.0, ewa_x + 1400.0, ewa_y + 600.0))
    call TriggerRegisterEnterRegion(t, r, Filter(function Ewa_Filter))
    call TriggerAddAction(t, function Ewa_Enter)
    set t = CreateTrigger()
    call TriggerRegisterLeaveRegion(t, r, null)
    call TriggerAddAction(t, function Ewa_Leave)
    set ewa_zep = CreateUnit(Player(0), 'nzep', ewa_x, ewa_y, 0.0)
    set ewa_foot = CreateUnit(Player(0), 'hfoo', ewa_x + 80.0, ewa_y, 0.0)
    set ewa_pale = CreateUnit(Player(0), 'hfoo', ewa_x, ewa_y + 200.0, 0.0)
    set ewa_hero = CreateUnit(Player(0), 'Hamg', ewa_x, ewa_y - 200.0, 0.0)
    call TimerStart(CreateTimer(), 1.5, true, function Ewa_Step)
endfunction

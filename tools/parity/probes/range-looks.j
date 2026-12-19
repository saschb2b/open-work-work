//===========================================================================
// PROBE (#3072): how TriggerRegisterUnitInRange looks for units in 1.29.2. A paused Footman of Player 0 is watched with a
// range of 300. Every case has a fresh watched unit and a fresh registration. Logged with the seconds since the case
// began: the filter (f, with GetTriggerUnit when there is one) and the action (range), each with the arriving unit, and what the script does ("back" when a
// native returned). A name ends in + for a unit without life and in - for a hidden one.
//   stands    a Peasant that stands there before the registration
//   again     it goes 1000 away and comes back; then away and back inside one call
//   dies      a Hero there dies, and ReviveHero brings him back on the spot
//   shown     the Peasant is hidden and shown where it stands
//   loaded    it boards a Zeppelin that stands there, and gets out
//   refused   the filter answers false, for 2 s true after that, then the Peasant goes out and in
//   watched   the watched unit is hidden while a Peasant comes, then shown; then dies while another comes
//   corpse    CreateCorpse inside the range, a building, a flyer, an item is no unit
//   edge      Peasants put at 280, 290, 300, 310, 320, 330 and 340 on one axis, a Town Hall at 400, 440 and 480
//   two       two registrations of one trigger and one of a second, ranges 300, 200 and 300, with one Peasant
//   invis     Peasants with permanent invisibility (Apiv) come: one of Player 0, one of Neutral Hostile
//   off       the trigger is disabled while a Peasant comes, then enabled; then it goes out and in
//   delays    24 Peasants made there 0.73 s apart: how long until the action, in hundredths
// Run: tools/oww.py parity range-looks --ensure --timeout 180
//
// globals
//     integer rgl_case = -1
//     integer rgl_step = 0
//     timer rgl_clock = null
//     timer rgl_wait = null
//     group rgl_units = null
//     unit rgl_watch = null
//     unit rgl_a = null
//     unit rgl_b = null
//     trigger rgl_trigger = null
//     trigger rgl_second = null
//     boolean rgl_pass = true
//     boolean rgl_quiet = false
//     real rgl_x = 0.0
//     real rgl_y = 0.0
//     real rgl_put = 0.0
//     string rgl_delays = ""
// endglobals
//===========================================================================
function Rgl_Log takes string s returns nothing
    call Preload("PROBE t=" + R2SW(TimerGetElapsed(rgl_clock), 1, 1) + " " + s)
endfunction

function Rgl_Name takes unit u returns string
    local string s = UnitId2String(GetUnitTypeId(u))
    if GetUnitState(u, UNIT_STATE_LIFE) <= 0.0 then
        set s = s + "+"
    endif
    if IsUnitHidden(u) then
        set s = s + "-"
    endif
    return s + R2SW(RAbsBJ(GetUnitX(u) - rgl_x), 1, 0)
endfunction

function Rgl_Filter takes nothing returns boolean
    local string s = ""
    if not rgl_quiet then
        if GetTriggerUnit() != null then
            set s = " trig=" + Rgl_Name(GetTriggerUnit())
        endif
        if rgl_pass then
            call Rgl_Log("f " + Rgl_Name(GetFilterUnit()) + s)
        else
            call Rgl_Log("f refuses " + Rgl_Name(GetFilterUnit()) + s)
        endif
    endif
    return rgl_pass
endfunction

function Rgl_Range takes nothing returns nothing
    if rgl_quiet then
        set rgl_delays = rgl_delays + " " + I2S(R2I((TimerGetElapsed(rgl_clock) - rgl_put) * 100.0 + 0.5))
        return
    endif
    call Rgl_Log("range " + Rgl_Name(GetTriggerUnit()))
endfunction

function Rgl_Second takes nothing returns nothing
    call Rgl_Log("second " + Rgl_Name(GetTriggerUnit()))
endfunction

function Rgl_Make takes integer id, real x, real y returns unit
    local unit u = CreateUnit(Player(0), id, rgl_x + x, rgl_y + y, 270.0)
    call GroupAddUnit(rgl_units, u)
    return u
endfunction

function Rgl_Put takes unit u, real x returns nothing
    call SetUnitX(u, rgl_x + x)
    call SetUnitY(u, rgl_y)
endfunction

function Rgl_Watch takes nothing returns nothing
    set rgl_trigger = CreateTrigger()
    call TriggerAddAction(rgl_trigger, function Rgl_Range)
    call TriggerRegisterUnitInRange(rgl_trigger, rgl_watch, 300.0, Filter(function Rgl_Filter))
endfunction

function Rgl_Title takes integer i returns string
    if i < 6 then
        return SubString("stands  again   dies    shown   loaded  refused ", i * 8, i * 8 + 8)
    endif
    return SubString("watched corpse  edge    two     invis   off     delays  ", (i - 6) * 8, (i - 6) * 8 + 8)
endfunction

function Rgl_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

// One step of a case; returns the seconds until the next one, 0 when the case is over.
function Rgl_Do takes integer i, integer n returns real
    local real x
    if n == 0 then
        if i == 0 or i == 1 or i == 3 or i == 4 or i == 5 then
            set rgl_a = Rgl_Make('hpea', 150.0, 0.0)
        elseif i == 2 then
            set rgl_a = Rgl_Make('Hpal', 150.0, 0.0)
        endif
        if i == 4 then
            set rgl_b = Rgl_Make('nzep', 100.0, 100.0)
        endif
        return 1.0
    elseif n == 1 then
        set rgl_pass = i != 5
        if i == 12 then
            set rgl_quiet = true
        endif
        call Rgl_Watch()
        if i == 9 then
            call TriggerRegisterUnitInRange(rgl_trigger, rgl_watch, 200.0, null)
            set rgl_second = CreateTrigger()
            call TriggerAddAction(rgl_second, function Rgl_Second)
            call TriggerRegisterUnitInRange(rgl_second, rgl_watch, 300.0, null)
        endif
        call Rgl_Log("registered")
        return 1.5
    endif
    if i == 0 then
        return 0.0
    elseif i == 1 then
        if n == 2 then
            call Rgl_Put(rgl_a, 1000.0)
            call Rgl_Log("away")
            return 1.0
        elseif n == 3 then
            call Rgl_Put(rgl_a, 150.0)
            call Rgl_Log("back")
            return 1.0
        elseif n == 4 then
            call Rgl_Put(rgl_a, 1000.0)
            call Rgl_Put(rgl_a, 150.0)
            call Rgl_Log("away and back")
            return 1.0
        endif
    elseif i == 2 then
        if n == 2 then
            call KillUnit(rgl_a)
            call Rgl_Log("killed")
            return 6.0
        elseif n == 3 then
            call ReviveHero(rgl_a, rgl_x + 150.0, rgl_y, false)
            call Rgl_Log("revived")
            return 1.0
        endif
    elseif i == 3 then
        if n == 2 then
            call ShowUnit(rgl_a, false)
            call Rgl_Log("hidden")
            return 1.0
        elseif n == 3 then
            call ShowUnit(rgl_a, true)
            call Rgl_Log("shown")
            return 1.0
        endif
    elseif i == 4 then
        if n == 2 then
            call IssueTargetOrder(rgl_b, "load", rgl_a)
            call Rgl_Log("load")
            return 2.0
        elseif n == 3 then
            call Rgl_Log("aboard " + Rgl_Name(rgl_a))
            call IssuePointOrder(rgl_b, "unloadall", GetUnitX(rgl_b), GetUnitY(rgl_b))
            return 2.0
        endif
    elseif i == 5 then
        if n == 2 then
            set rgl_pass = true
            call Rgl_Log("passes now")
            return 1.0
        elseif n == 3 then
            call Rgl_Put(rgl_a, 1000.0)
            call Rgl_Log("away")
            return 1.0
        elseif n == 4 then
            call Rgl_Put(rgl_a, 150.0)
            call Rgl_Log("back")
            return 1.0
        endif
    elseif i == 6 then
        if n == 2 then
            call ShowUnit(rgl_watch, false)
            set rgl_a = Rgl_Make('hpea', 150.0, 0.0)
            call Rgl_Log("came to hidden")
            return 1.0
        elseif n == 3 then
            call ShowUnit(rgl_watch, true)
            call Rgl_Log("watched shown")
            return 1.0
        elseif n == 4 then
            call KillUnit(rgl_watch)
            set rgl_b = Rgl_Make('ogru', -150.0, 0.0)
            call Rgl_Log("came to dead")
            return 1.5
        endif
    elseif i == 7 then
        if n == 2 then
            call GroupAddUnit(rgl_units, CreateCorpse(Player(0), 'hfoo', rgl_x + 150.0, rgl_y, 0.0))
            call Rgl_Log("corpse")
            return 1.0
        elseif n == 3 then
            call Rgl_Make('hhou', -192.0, 0.0)
            call Rgl_Log("farm")
            return 1.0
        elseif n == 4 then
            call Rgl_Make('hgry', 0.0, 100.0)
            call Rgl_Log("gryphon")
            return 1.0
        elseif n == 5 then
            call UnitAddAbility(Rgl_Make('hpea', 0.0, -100.0), 'Aloc')
            call Rgl_Log("locust")
            return 1.0
        endif
    elseif i == 8 then
        if n >= 2 and n <= 8 then
            set x = 280.0 + 10.0 * I2R(n - 2)
            set rgl_a = Rgl_Make('hpea', 1000.0, 0.0)
            call Rgl_Put(rgl_a, x)
            call Rgl_Log("peasant at " + R2SW(x, 1, 0))
            return 0.5
        elseif n == 9 or n == 10 or n == 11 then
            set x = 400.0 + 40.0 * I2R(n - 9)
            set rgl_a = Rgl_Make('htow', 1200.0, 0.0)
            call Rgl_Put(rgl_a, x)
            call Rgl_Log("hall at " + R2SW(x, 1, 0))
            return 0.5
        endif
    elseif i == 9 then
        if n == 2 then
            set rgl_a = Rgl_Make('hpea', 250.0, 0.0)
            call Rgl_Log("at 250")
            return 1.0
        elseif n == 3 then
            call Rgl_Put(rgl_a, 150.0)
            call Rgl_Log("at 150")
            return 1.0
        endif
    elseif i == 10 then
        if n == 2 then
            set rgl_a = Rgl_Make('hpea', 1000.0, 0.0)
            call UnitAddAbility(rgl_a, 'Apiv')
            set rgl_b = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hpea', rgl_x + 1000.0, rgl_y + 100.0, 270.0)
            call GroupAddUnit(rgl_units, rgl_b)
            call UnitAddAbility(rgl_b, 'Apiv')
            return 4.0
        elseif n == 3 then
            call Rgl_Put(rgl_a, 150.0)
            call Rgl_Log("own comes")
            return 1.0
        elseif n == 4 then
            call Rgl_Put(rgl_b, 100.0)
            call Rgl_Log("hostile comes")
            return 1.0
        endif
    elseif i == 11 then
        if n == 2 then
            call DisableTrigger(rgl_trigger)
            set rgl_a = Rgl_Make('hpea', 150.0, 0.0)
            call Rgl_Log("comes, disabled")
            return 1.0
        elseif n == 3 then
            call EnableTrigger(rgl_trigger)
            call Rgl_Log("enabled")
            return 1.0
        elseif n == 4 then
            call Rgl_Put(rgl_a, 1000.0)
            return 1.0
        elseif n == 5 then
            call Rgl_Put(rgl_a, 150.0)
            call Rgl_Log("back")
            return 1.0
        endif
    elseif i == 12 then
        if n >= 2 and n < 26 then
            set rgl_put = TimerGetElapsed(rgl_clock)
            call Rgl_Make('hpea', 100.0, 0.0)
            return 0.73
        endif
        call Rgl_Log("delays" + rgl_delays)
    endif
    return 0.0
endfunction

function Rgl_Step takes nothing returns nothing
    local real wait
    if rgl_case >= 0 then
        set wait = Rgl_Do(rgl_case, rgl_step)
        set rgl_step = rgl_step + 1
        if wait > 0.0 then
            call TimerStart(rgl_wait, wait, false, function Rgl_Step)
            return
        endif
        if rgl_trigger != null then
            call DestroyTrigger(rgl_trigger)
        endif
        if rgl_second != null then
            call DestroyTrigger(rgl_second)
            set rgl_second = null
        endif
        call ForGroup(rgl_units, function Rgl_RemoveOne)
        call GroupClear(rgl_units)
    endif
    set rgl_case = rgl_case + 1
    set rgl_step = 0
    set rgl_quiet = false
    set rgl_pass = true
    if rgl_case > 12 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("rangelooks.txt")
        return
    endif
    call TimerStart(rgl_clock, 1000.0, false, null)
    call Preload("PROBE case " + I2S(rgl_case) + " " + Rgl_Title(rgl_case))
    set rgl_watch = Rgl_Make('hfoo', 0.0, 0.0)
    call PauseUnit(rgl_watch, true)
    call TimerStart(rgl_wait, 0.5, false, function Rgl_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    set rgl_clock = CreateTimer()
    set rgl_wait = CreateTimer()
    set rgl_units = CreateGroup()
    set rgl_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set rgl_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Rgl_RemoveOne)
    call DestroyGroup(g)
    set g = null
    call Rgl_Step()
endfunction

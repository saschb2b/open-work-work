// #2015. Two parallel walkers, two registrations. Distinguish filters from actions.
// globals
// string probe_trace = ""
// endglobals

function Probe_FilterA takes nothing returns boolean
    set probe_trace = probe_trace + "a" + I2S(GetUnitUserData(GetFilterUnit()))
    return true
endfunction

function Probe_FilterB takes nothing returns boolean
    set probe_trace = probe_trace + "b" + I2S(GetUnitUserData(GetFilterUnit()))
    return true
endfunction

function Probe_ActionA takes nothing returns nothing
    set probe_trace = probe_trace + "A" + I2S(GetUnitUserData(GetEnteringUnit()))
endfunction

function Probe_ActionB takes nothing returns nothing
    set probe_trace = probe_trace + "B" + I2S(GetUnitUserData(GetEnteringUnit()))
endfunction

function Probe_Finish takes nothing returns nothing
    call Preload("PROBE walk " + probe_trace)
    call Preload("PROBE done S end")
    call PreloadGenEnd("region-walk-order.txt")
endfunction

function Probe_Walker takes integer tag, real y returns nothing
    local unit u = CreateUnit(Player(0), 'hfoo', 800., y, 0.)
    call SetUnitPathing(u, false)
    call SetUnitX(u, 800.)
    call SetUnitY(u, y)
    call SetUnitUserData(u, tag)
    call IssuePointOrder(u, "move", 1500., y)
endfunction

function Probe_Start takes nothing returns nothing
    local region r = CreateRegion()
    local trigger a = CreateTrigger()
    local trigger b = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call RegionAddRect(r, Rect(1000., -600., 1300., -150.))
    call TriggerRegisterEnterRegion(a, r, Filter(function Probe_FilterA))
    call TriggerRegisterEnterRegion(b, r, Filter(function Probe_FilterB))
    call TriggerAddAction(a, function Probe_ActionA)
    call TriggerAddAction(b, function Probe_ActionB)
    call Probe_Walker(1, -512.)
    call Probe_Walker(2, -256.)
    call TimerStart(CreateTimer(), 3., false, function Probe_Finish)
endfunction

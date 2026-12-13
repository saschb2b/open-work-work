// The idle-order regression in t_current_order_idle.c, on the open lane from routes.j scene s5.
// globals
//     unit probe_walker = null
// endglobals

function Probe_Stop takes nothing returns nothing
    if GetUnitX(probe_walker) > -3540.0 then
        call Preload("PROBE arrived " + I2S(GetUnitCurrentOrder(probe_walker)))
    else
        call Preload("PROBE short " + I2S(GetUnitCurrentOrder(probe_walker)))
    endif
    call Preload("PROBE done S end")
    call PreloadGenEnd("current-order.txt")
endfunction

function Probe_Move takes nothing returns nothing
    call Preload("PROBE idle " + I2S(GetUnitCurrentOrder(probe_walker)))
    if IssuePointOrder(probe_walker, "move", -3500.0, -2880.0) then
        call Preload("PROBE moving " + I2S(GetUnitCurrentOrder(probe_walker)))
    else
        call Preload("PROBE refused")
    endif
    call TimerStart(CreateTimer(), 5.0, false, function Probe_Stop)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set probe_walker = CreateUnit(Player(0), 'hfoo', -3700.0, -2880.0, 0.0)
    call TimerStart(CreateTimer(), 1.0, false, function Probe_Move)
endfunction

// #2317, Lost Temple. A paused Giant below a cliff, one Archer above it ordered to fire at 1 s
// and removed at 2.1 s. Sample the Archer's row every 0.1 s and the surrounding tiles before
// release, in flight and after removal. Each bit is 128 units, west to east, centred on x=1600.
// python3 tools/oww.py parity tools/parity/probes/shot-sight.j --record
// globals
//     unit ss_a = null
//     unit ss_g = null
//     integer ss_tick = 0
// endglobals
function SS_Attack takes nothing returns nothing
    call Preload("PROBE swing " + I2S(ss_tick))
endfunction
function SS_Run takes nothing returns nothing
    local integer x
    local integer y = -1408
    local string row
    set ss_tick = ss_tick + 1
    if ss_tick == 10 then
        call PauseUnit(ss_a, false)
        call IssueTargetOrder(ss_a, "attack", ss_g)
    endif
    if ss_tick == 21 then
        call RemoveUnit(ss_a)
    endif
    loop
        exitwhen y < -2304
        set x = 1088
        set row = ""
        loop
            exitwhen x > 2112
            if IsVisibleToPlayer(x,y,Player(0)) then
                set row = row + "1"
            else
                set row = row + "0"
            endif
            set x = x + 128
        endloop
        if y == -1920 or ss_tick == 8 or ss_tick == 20 or ss_tick == 25 then
            call Preload("PROBE " + I2S(ss_tick) + " " + I2S(y) + " " + row + " hp=" + I2S(R2I(GetWidgetLife(ss_g))))
        endif
        set y = y - 128
    endloop
    if ss_tick >= 80 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("shot-sight.txt")
    endif
endfunction
function SS_Put takes integer p, integer id, real y returns unit
    local unit u = CreateUnit(Player(p), id, 1600, y, 270)
    call SetUnitPathing(u, false)
    call SetUnitX(u, 1600)
    call SetUnitY(u, y)
    call PauseUnit(u, true)
    return u
endfunction
function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    set ss_g = SS_Put(0, 'emtg', -2400)
    set ss_a = SS_Put(1, 'earc', -1910)
    call TriggerRegisterUnitEvent(t, ss_g, EVENT_UNIT_ATTACKED)
    call TriggerAddAction(t, function SS_Attack)
    call TimerStart(CreateTimer(), 0.1, true, function SS_Run)
endfunction

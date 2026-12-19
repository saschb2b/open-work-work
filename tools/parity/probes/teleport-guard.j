// #3007: where a unit goes back to after a fight once SetUnitPosition has moved it. Lost Temple's centre creeps are
// removed first. Player 0's Footmen stand 500 apart: 1 made and left alone, 2 told to stop, 3 set 500 north while idle,
// 4 set 500 north while walking, 5 stopped, then set 500 north, 6 set 500 north by SetUnitX and SetUnitY. At 2 s an
// enemy Footman stands 350 north of each one and is removed at 4.5 s.
// "PROBE at <ms> <n> <order> <y from where it was set> <x from there>" every 1.5 s from 4.5 s to 12 s.
// globals
//     unit array tg_unit
//     unit array tg_foe
//     real array tg_x
//     real array tg_y
//     integer tg_ms = 0
// endglobals

function Tg_Set takes integer n returns nothing
    if n == 6 then
        call SetUnitY(tg_unit[n], GetUnitY(tg_unit[n]) + 500.0)
    elseif n > 2 then
        call SetUnitPosition(tg_unit[n], GetUnitX(tg_unit[n]), GetUnitY(tg_unit[n]) + 500.0)
    endif
    set tg_x[n] = GetUnitX(tg_unit[n])
    set tg_y[n] = GetUnitY(tg_unit[n])
endfunction

function Tg_Tick takes nothing returns nothing
    local integer n = 1
    set tg_ms = tg_ms + 250
    if tg_ms == 500 then
        call IssueImmediateOrder(tg_unit[2], "stop")
        call IssueImmediateOrder(tg_unit[5], "stop")
        call IssuePointOrder(tg_unit[4], "move", GetUnitX(tg_unit[4]), 1200.0)
    endif
    loop
        exitwhen n > 6
        if tg_ms == 1000 then
            call Tg_Set(n)
        elseif tg_ms == 2000 then
            set tg_foe[n] = CreateUnit(Player(1), 'hfoo', tg_x[n], tg_y[n] + 350.0, 270.0)
        elseif tg_ms == 4500 then
            call RemoveUnit(tg_foe[n])
        endif
        if tg_ms >= 4500 and ModuloInteger(tg_ms, 1500) == 0 then
            call Preload("PROBE at " + I2S(tg_ms) + " " + I2S(n) + " " + I2S(GetUnitCurrentOrder(tg_unit[n])) + " " + I2S(R2I(GetUnitY(tg_unit[n]) - tg_y[n])) + " " + I2S(R2I(GetUnitX(tg_unit[n]) - tg_x[n])))
        endif
        set n = n + 1
    endloop
    if tg_ms == 12000 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("teleport-guard.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local integer n = 1
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 2500.0, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetOwningPlayer(u) == Player(PLAYER_NEUTRAL_AGGRESSIVE) then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
    loop
        exitwhen n > 6
        if n < 3 then
            set tg_unit[n] = CreateUnit(Player(0), 'hfoo', -1750.0 + 500.0 * I2R(n), -100.0, 90.0)
        else
            set tg_unit[n] = CreateUnit(Player(0), 'hfoo', -1750.0 + 500.0 * I2R(n), -600.0, 90.0)
        endif
        set n = n + 1
    endloop
    call TimerStart(CreateTimer(), 0.25, true, function Tg_Tick)
endfunction

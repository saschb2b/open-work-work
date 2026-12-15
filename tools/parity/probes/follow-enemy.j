// #1626, clear southbound lanes from follow-near.j. Compare smart without Aatk
// with armed Move. The near targets walk away after the followers settle.
// globals
//     unit array fe_unit
//     unit array fe_target
//     integer fe_tick = 0
// endglobals

function Fe_Tick takes nothing returns nothing
    local integer i = 0
    local unit u
    local unit v
    local real dx
    local real dy
    set fe_tick = fe_tick + 1
    loop
        exitwhen i == 4
        set u = fe_unit[i]
        set v = fe_target[i]
        if fe_tick == 4 then
            if i < 2 then
                call IssueTargetOrder(u, "smart", v)
            else
                call PauseUnit(u, false)
                call IssueTargetOrder(u, "move", v)
            endif
        elseif fe_tick == 16 and (i == 0 or i == 2) then
            call IssuePointOrder(v, "move", GetUnitX(v), GetUnitY(v) - 600.0)
        endif
        set dx = GetUnitX(u) - GetUnitX(v)
        set dy = GetUnitY(u) - GetUnitY(v)
        call Preload("PROBE " + I2S(fe_tick) + " lane=" + I2S(i) + " gap=" + I2S(R2I(SquareRoot(dx*dx+dy*dy)+0.5)) + " order=" + I2S(GetUnitCurrentOrder(u)) + " y=" + I2S(R2I(GetUnitY(u))))
        set i = i + 1
    endloop
    if fe_tick == 36 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("follow-enemy.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Fe_Lane takes integer i, real x, real distance returns nothing
    set fe_unit[i] = CreateUnit(Player(0), 'hfoo', x, -1200.0, 270.0)
    set fe_target[i] = CreateUnit(Player(1), 'hfoo', x, -1200.0 - distance, 270.0)
    call UnitRemoveAbility(fe_target[i], 'Aatk')
    if i < 2 then
        call UnitRemoveAbility(fe_unit[i], 'Aatk')
    else
        call PauseUnit(fe_unit[i], true)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Fe_Lane(0, -3700.0, 268.0)
    call Fe_Lane(1, -1500.0, 700.0)
    call Fe_Lane(2, -400.0, 268.0)
    call Fe_Lane(3, 700.0, 700.0)
    call TimerStart(CreateTimer(), 0.25, true, function Fe_Tick)
endfunction

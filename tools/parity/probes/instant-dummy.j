// globals
//     unit array id_target
//     unit array id_dummy
// endglobals

function ID_Test takes integer i, real lifetime returns nothing
    local real y = -2700.0 - 400.0 * i
    set id_target[i] = CreateUnit(Player(1), 'hfoo', -3300.0, y, 0.0)
    set id_dummy[i] = CreateUnit(Player(0), 'h000', -3600.0, y, 0.0)
    call SetUnitState(id_dummy[i], UNIT_STATE_MANA, 500.0)
    call UnitApplyTimedLife(id_dummy[i], 'BTLF', lifetime)
    if IssueTargetOrder(id_dummy[i], "slow", id_target[i]) then
        call Preload("PROBE order " + I2S(i) + " ok")
    else
        call Preload("PROBE order " + I2S(i) + " refused")
    endif
    call Preload("PROBE immediate " + I2S(i) + " " + I2S(GetUnitAbilityLevel(id_target[i], 'Bslo')))
endfunction

function ID_Stop takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 3
        call Preload("PROBE slowed " + I2S(i) + " " + I2S(GetUnitAbilityLevel(id_target[i], 'Bslo')))
        call Preload("PROBE life " + I2S(i) + " " + R2S(GetWidgetLife(id_dummy[i])))
        set i = i + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("instant-dummy.txt")
endfunction

function ID_Go takes nothing returns nothing
    call ID_Test(0, 2.00)
    call ID_Test(1, 0.01)
    call ID_Test(2, 0.00)
    call TimerStart(CreateTimer(), 4.0, false, function ID_Stop)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 1.0, false, function ID_Go)
endfunction

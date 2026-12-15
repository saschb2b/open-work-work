// #2044 on Lost Temple. One provider and one recipient per lane.
// globals
//     unit array ab_u
//     integer array ab_b
// endglobals
function AB_Pair takes integer i, integer hero, integer skill, integer buff, integer recipient returns nothing
    local real x = -4500.0 + 2400.0 * ModuloInteger(i, 4)
    local real y = -3300.0 + 2600.0 * (i / 4)
    local unit h
    if i == 6 then
        set x = -2750.0
        set y = -6200.0
    endif
    set h = CreateUnit(Player(0), hero, x, y, 0.0)
    if skill == 0 then
        call UnitAddItemById(h, 'ajen')
    else
        call SelectHeroSkill(h, skill)
    endif
    set ab_u[i] = CreateUnit(Player(0), recipient, x + 150.0, y, 0.0)
    set ab_b[i] = buff
endfunction

function AB_Log takes integer i returns nothing
    local unit u = ab_u[i]
    local integer n = UnitCountBuffsEx(u, true, false, false, false, false, true, false)
    local integer m = UnitCountBuffsEx(u, true, false, true, false, false, true, false)
    call Preload("PROBE " + I2S(i) + " level=" + I2S(GetUnitAbilityLevel(u, ab_b[i])) + " count=" + I2S(n) + " magic=" + I2S(m) + " speed=" + I2S(R2I(GetUnitMoveSpeed(u) + 0.5)))
endfunction

function AB_Done takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 8
        call AB_Log(i)
        set i = i + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("aura-buff-filters.txt")
endfunction

function AB_Clear takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 8
        call AB_Log(i)
        call UnitRemoveBuffsEx(ab_u[i], true, false, false, false, false, true, false)
        call AB_Log(i)
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 1.5, false, function AB_Done)
endfunction

function Probe_Start takes nothing returns nothing
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call PreloadGenClear()
    call PreloadGenStart()
    call AB_Pair(0, 'Hpal', 0, 'BOae', 'hfoo')
    call AB_Pair(1, 'Hpal', 'AHad', 'BHad', 'hfoo')
    call AB_Pair(2, 'Otch', 'AOae', 'BOae', 'hfoo')
    call AB_Pair(3, 'Udea', 'AUau', 'BUau', 'hfoo')
    call AB_Pair(4, 'Hamg', 'AHab', 'BHab', 'hmpr')
    call AB_Pair(5, 'Ekee', 'AEah', 'BEah', 'hfoo')
    call AB_Pair(6, 'Emoo', 'AEar', 'BEar', 'earc')
    call AB_Pair(7, 'Udre', 'AUav', 'BUav', 'hfoo')
    call TimerStart(CreateTimer(), 1.0, false, function AB_Clear)
endfunction

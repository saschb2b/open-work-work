// #1877. Two separate eastbound lanes on Lost Temple. Remove the sources
// after the first walk and wait for the aura to expire before measuring again.
// globals
//     unit array rt_u
//     real array rt_x
//     unit rt_hero
//     unit rt_sorc
//     boolean rt_clean = false
// endglobals
function RT_Log takes integer i, string phase returns nothing
    local unit u = rt_u[i]
    call Preload("PROBE " + I2S(i) + " " + phase + " speed10=" + I2S(R2I(10.0 * GetUnitMoveSpeed(u) + 0.5)) + " aura=" + I2S(GetUnitAbilityLevel(u, 'BOae')) + " slow=" + I2S(GetUnitAbilityLevel(u, 'Bslo')))
endfunction

function RT_Tick takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 2
        if rt_x[i] == 0.0 then
            set rt_x[i] = GetUnitX(rt_u[i])
            call RT_Log(i, "walking")
        else
            call Preload("PROBE " + I2S(i) + " walked=" + I2S(R2I(GetUnitX(rt_u[i]) - rt_x[i] + 0.5)))
        endif
        set i = i + 1
    endloop
    if rt_x[2] == 0.0 then
        set rt_x[2] = 1.0
        call TimerStart(GetExpiredTimer(), 1.0, false, function RT_Tick)
    elseif rt_clean then
        call Preload("PROBE done S end")
        call PreloadGenEnd("speed-round-trip.txt")
    else
        call RemoveUnit(rt_hero)
        call RemoveUnit(rt_sorc)
        call UnitRemoveAbility(rt_u[1], 'Bslo')
        set rt_clean = true
        set rt_x[0] = 0.0
        set rt_x[1] = 0.0
        set rt_x[2] = 0.0
        call TimerStart(GetExpiredTimer(), 6.0, false, function RT_Tick)
    endif
endfunction

function RT_Set takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 2
        call RT_Log(i, "before")
        call SetUnitMoveSpeed(rt_u[i], GetUnitMoveSpeed(rt_u[i]))
        call RT_Log(i, "after")
        call IssuePointOrder(rt_u[i], "move", 2000.0, GetUnitY(rt_u[i]))
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 0.5, false, function RT_Tick)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set rt_u[0] = CreateUnit(Player(0), 'hfoo', -2900.0, -3300.0, 0.0)
    set rt_u[1] = CreateUnit(Player(0), 'hfoo', -2900.0, -2100.0, 0.0)
    set rt_hero = CreateUnit(Player(0), 'Otch', -2900.0, -3500.0, 0.0)
    call SelectHeroSkill(rt_hero, 'AOae')
    set rt_sorc = CreateUnit(Player(1), 'hsor', -3300.0, -2100.0, 0.0)
    call UnitRemoveAbility(rt_sorc, 'Aatk')
    call IssueTargetOrder(rt_sorc, "slow", rt_u[1])
    call TimerStart(CreateTimer(), 2.0, false, function RT_Set)
endfunction

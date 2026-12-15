// #2478: four casts per rank. Reverse creation on even casts and mirror the last two.
// Register the two lateral targets in reverse order in the middle rank.
// globals
//     integer sw_cast = 0
//     unit array sw_unit
//     trigger sw_damage
// endglobals

function Sw_Hit takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > 4
        if sw_unit[i] == GetTriggerUnit() then
            call Preload("PROBE hit " + I2S(sw_cast) + " " + I2S(i) + " " + R2S(GetEventDamage()))
        endif
        set i = i + 1
    endloop
endfunction

function Sw_Target takes integer i, integer id, real x, real y returns nothing
    set sw_unit[i] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), id, x, y, 0.)
    call SetUnitPathing(sw_unit[i], false)
    call SetUnitX(sw_unit[i], x)
    call SetUnitY(sw_unit[i], y)
    call PauseUnit(sw_unit[i], true)
    call UnitRemoveAbility(sw_unit[i], 'Aatk')
endfunction

function Sw_Run takes nothing returns nothing
    local integer i = 0
    local integer rank = 1 + sw_cast / 4
    local real side = 1.
    if sw_cast > 0 then
        call DestroyTrigger(sw_damage)
        loop
            exitwhen i > 4
            call RemoveUnit(sw_unit[i])
            set i = i + 1
        endloop
    endif
    if sw_cast == 12 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("swarm-order.txt")
        return
    endif
    if ModuloInteger(sw_cast, 4) >= 2 then
        set side = -1.
    endif
    set sw_cast = sw_cast + 1
    set sw_damage = CreateTrigger()
    call TriggerAddAction(sw_damage, function Sw_Hit)
    set sw_unit[0] = CreateUnit(Player(0), 'Udre', -3700., -2880., 0.)
    call SetHeroLevel(sw_unit[0], 10, false)
    call UnitRemoveAbility(sw_unit[0], 'Aatk')
    call UnitAddAbility(sw_unit[0], 'AUcs')
    call SetUnitAbilityLevel(sw_unit[0], 'AUcs', rank)
    call Sw_Target(1, 'hfoo', -3500., -2880.)
    if ModuloInteger(sw_cast, 2) == 1 then
        call Sw_Target(2, 'Hamg', -3500., -2880. + 130. * side)
        call Sw_Target(3, 'hmtt', -3500., -2880. - 150. * side)
    else
        call Sw_Target(3, 'hmtt', -3500., -2880. - 150. * side)
        call Sw_Target(2, 'Hamg', -3500., -2880. + 130. * side)
    endif
    call SetHeroLevel(sw_unit[2], 5, false)
    call Sw_Target(4, 'hgry', -3370., -2950.)
    set i = 1
    loop
        exitwhen i > 4
        if rank == 2 then
            call TriggerRegisterUnitEvent(sw_damage, sw_unit[5-i], EVENT_UNIT_DAMAGED)
        else
            call TriggerRegisterUnitEvent(sw_damage, sw_unit[i], EVENT_UNIT_DAMAGED)
        endif
        set i = i + 1
    endloop
    if not IssuePointOrder(sw_unit[0], "carrionswarm", -3450., -2880.) then
        call Preload("PROBE refused " + I2S(sw_cast))
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 1.5, true, function Sw_Run)
endfunction

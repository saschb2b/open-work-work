// #1684. Two independent fights with two enemies each. Vary only the gap between hits.
// globals
// unit array si_c
// unit array si_f
// unit array si_x
// integer si_n = 0
// integer array si_gap
// endglobals

function Si_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Si_Order takes nothing returns nothing
    if GetIssuedOrderId() == 852227 then
        call Preload("PROBE " + I2S(si_gap[si_n]) + " sleep " + I2S(IntegerTertiaryOp(GetTriggerUnit() == si_c[0], 0, 1)))
    endif
endfunction

function Si_Second takes nothing returns nothing
    call UnitDamageTarget(si_f[1], si_c[1], 10., true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, null)
endfunction

function Si_First takes nothing returns nothing
    call UnitDamageTarget(si_f[0], si_c[0], 10., true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, null)
    call TimerStart(CreateTimer(), I2R(si_gap[si_n]) / 1000., false, function Si_Second)
endfunction

function Si_Start takes nothing returns nothing
    local integer i = 0
    local real x
    loop
        exitwhen i == 2
        call RemoveUnit(si_c[i])
        call RemoveUnit(si_f[i])
        call RemoveUnit(si_x[i])
        set i = i + 1
    endloop
    set si_n = si_n + 1
    if si_n > 5 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("creep-sleep-interval.txt")
        return
    endif
    set i = 0
    loop
        exitwhen i == 2
        set x = -3700. + 4400. * i
        set si_c[i] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), IntegerTertiaryOp(i == 0, 'nhrh', 'ndth'), x, -1200., 0.)
        set si_f[i] = CreateUnit(Player(0), 'hfoo', x + 200., -1200., 180.)
        set si_x[i] = CreateUnit(Player(0), 'hfoo', x + 400., -1200., 180.)
        call IssueImmediateOrder(si_f[i], "holdposition")
        call IssueImmediateOrder(si_x[i], "holdposition")
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 0.6, false, function Si_First)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Si_Clear)
    call DestroyGroup(g)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.)
    call SetTimeOfDayScale(0.)
    call FogEnable(false)
    call FogMaskEnable(false)
    set si_gap[1] = 100
    set si_gap[2] = 999
    set si_gap[3] = 1000
    set si_gap[4] = 1001
    set si_gap[5] = 1200
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function Si_Order)
    call TimerStart(CreateTimer(), 2.5, true, function Si_Start)
endfunction

// #1684. Extra held Footman west, primary held target east. Alternate lone and supported.
// globals
// unit sr_c = null
// unit sr_f = null
// unit sr_g = null
// unit sr_x = null
// integer sr_n = 0
// integer sr_tick = 0
// integer array sr_d
// endglobals

function Sr_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Sr_Order takes nothing returns nothing
    if GetTriggerUnit() == sr_c and GetIssuedOrderId() == 852227 then
        call Preload("PROBE " + I2S(sr_n) + " sleep " + I2S(sr_tick) + " dx " + I2S(R2I(GetUnitX(GetOrderTargetUnit()) - GetUnitX(sr_c))))
    endif
endfunction

function Sr_Tick takes nothing returns nothing
    local integer d = sr_d[sr_n / 2]
    set sr_tick = sr_tick + 1
    if sr_tick == 1 then
        set sr_c = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ndth', 700., -1200., 0.)
        if ModuloInteger(sr_n, 2) == 1 then
            set sr_g = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ngno', 600., -1200., 0.)
        endif
        if d > 0 then
            set sr_x = CreateUnit(Player(0), 'hfoo', 700. - d, -1200., 0.)
            call IssueImmediateOrder(sr_x, "holdposition")
        endif
        set sr_f = CreateUnit(Player(0), IntegerTertiaryOp(d == 0, 'Hpal', 'hfoo'), 900., -1200., 180.)
        call IssueImmediateOrder(sr_f, "holdposition")
        call Preload("PROBE " + I2S(sr_n) + " west " + I2S(R2I(GetUnitX(sr_c) - GetUnitX(sr_x))))
    elseif sr_tick == 10 then
        call UnitDamageTarget(sr_f, sr_c, 1., true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, null)
    elseif sr_tick == 16 then
        call RemoveUnit(sr_c)
        call RemoveUnit(sr_f)
        call RemoveUnit(sr_g)
        call RemoveUnit(sr_x)
        set sr_tick = 0
        set sr_n = sr_n + 1
        if sr_n == 16 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("creep-sleep-range.txt")
        endif
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Sr_Clear)
    call DestroyGroup(g)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.)
    call SetTimeOfDayScale(0.)
    call FogEnable(false)
    call FogMaskEnable(false)
    set sr_d[0] = 0
    set sr_d[1] = 750
    set sr_d[2] = 800
    set sr_d[3] = 801
    set sr_d[4] = 825
    set sr_d[5] = 900
    set sr_d[6] = 1000
    set sr_d[7] = 1100
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function Sr_Order)
    call TimerStart(CreateTimer(), 0.1, true, function Sr_Tick)
endfunction

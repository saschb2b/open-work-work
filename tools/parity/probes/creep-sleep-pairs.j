// #1684, #2267. One held enemy, with a second enemy to the west or a Gnoll.
// Each pair tests the hag then the priest. Scripted damage follows acquisition.
// globals
// unit sp_c = null
// unit sp_f = null
// unit sp_extra = null
// integer sp_case = 0
// integer sp_tick = 0
// endglobals

function Sp_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Sp_Log takes string s returns nothing
    call Preload("PROBE " + I2S(sp_case) + " " + s + " " + I2S(sp_tick))
endfunction

function Sp_Order takes nothing returns nothing
    if GetTriggerUnit() == sp_c and GetIssuedOrderId() == 852227 then
        if GetOrderTargetUnit() == sp_f then
            call Sp_Log("sleep primary")
        else
            call Sp_Log("sleep extra")
        endif
    endif
endfunction

function Sp_Acq takes nothing returns nothing
    if GetTriggerUnit() == sp_c then
        call Sp_Log("acquire")
    else
        call Sp_Log("ally")
    endif
endfunction

function Sp_Tick takes nothing returns nothing
    local integer mode = sp_case / 2
    local integer id = IntegerTertiaryOp(ModuloInteger(sp_case, 2) == 0, 'nhrh', 'ndth')
    local trigger a
    set sp_tick = sp_tick + 1
    if sp_tick == 1 then
        set a = CreateTrigger()
        call TriggerAddAction(a, function Sp_Acq)
        set sp_c = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), id, 700., -1200., 0.)
        call TriggerRegisterUnitEvent(a, sp_c, EVENT_UNIT_ACQUIRED_TARGET)
        if mode == 1 then
            set sp_extra = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ngno', 600., -1200., 0.)
            call TriggerRegisterUnitEvent(a, sp_extra, EVENT_UNIT_ACQUIRED_TARGET)
        elseif mode >= 2 then
            set sp_extra = CreateUnit(Player(0), 'hfoo', 700. - IntegerTertiaryOp(mode == 2, 750, 350), -1200., 0.)
            call IssueImmediateOrder(sp_extra, "holdposition")
        endif
        set sp_f = CreateUnit(Player(0), 'hfoo', 900., -1200., 180.)
        call IssueImmediateOrder(sp_f, "holdposition")
        call Sp_Log("start")
    elseif sp_tick >= 10 and sp_tick < 25 then
        call UnitDamageTarget(sp_f, sp_c, 1., true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, null)
    elseif sp_tick == 30 then
        call RemoveUnit(sp_c)
        call RemoveUnit(sp_f)
        call RemoveUnit(sp_extra)
        set sp_tick = 0
        set sp_case = sp_case + 1
        if sp_case == 8 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("creep-sleep-pairs.txt")
        endif
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Sp_Clear)
    call DestroyGroup(g)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.)
    call SetTimeOfDayScale(0.)
    call FogEnable(false)
    call FogMaskEnable(false)
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function Sp_Order)
    call TimerStart(CreateTimer(), 0.1, true, function Sp_Tick)
endfunction

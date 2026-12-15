// #1684 and #2267. Isolate acquisition from a hit or camp support. A lone Storm-hag or Dark Troll
// Shadow Priest faces a Footman on Hold Position 350 east, then a free Footman 200 east.
// globals
//     unit sa_c = null
//     unit sa_f = null
//     integer sa_tick = 0
//     integer sa_case = 0
// endglobals

function SA_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function SA_Log takes string eventName returns nothing
    call Preload("PROBE case=" + I2S(sa_case) + " " + eventName + " tick=" + I2S(sa_tick))
endfunction

function SA_Order takes nothing returns nothing
    if GetTriggerUnit() == sa_c and GetIssuedOrderId() == 852227 then
        call SA_Log("sleep")
    endif
endfunction

function SA_Acquire takes nothing returns nothing
    if GetTriggerUnit() == sa_c and GetEventTargetUnit() == sa_f then
        call SA_Log("acquire")
    endif
endfunction

function SA_Hit takes nothing returns nothing
    if GetTriggerUnit() == sa_c and GetEventDamageSource() == sa_f then
        call SA_Log("hit")
    endif
endfunction

function SA_Tick takes nothing returns nothing
    local boolean held = sa_case < 2
    local trigger t
    local integer id = IntegerTertiaryOp(ModuloInteger(sa_case, 2) == 0, 'nhrh', 'ndth')
    set sa_tick = sa_tick + 1
    if sa_tick == 1 then
        set sa_c = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), id, 700.0, -1200.0, 0.0)
        set sa_f = CreateUnit(Player(0), 'hfoo', 700.0 + IntegerTertiaryOp(held, 350, 200), -1200.0, 180.0)
        if held then
            call IssueImmediateOrder(sa_f, "holdposition")
        endif
        set t = CreateTrigger()
        call TriggerRegisterUnitEvent(t, sa_c, EVENT_UNIT_ACQUIRED_TARGET)
        call TriggerAddAction(t, function SA_Acquire)
        set t = CreateTrigger()
        call TriggerRegisterUnitEvent(t, sa_c, EVENT_UNIT_DAMAGED)
        call TriggerAddAction(t, function SA_Hit)
        call SA_Log("start")
    elseif sa_tick == 40 then
        call RemoveUnit(sa_c)
        call RemoveUnit(sa_f)
        set sa_tick = 0
        set sa_case = sa_case + 1
        if sa_case == 4 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("creep-sleep-acquire.txt")
        endif
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function SA_Clear)
    call DestroyGroup(g)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call FogEnable(false)
    call FogMaskEnable(false)
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function SA_Order)
    call TimerStart(CreateTimer(), 0.1, true, function SA_Tick)
endfunction

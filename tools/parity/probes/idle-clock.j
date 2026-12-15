// globals
//     timer ic_time = null
//     integer ic_tick = 0
//     unit array ic_a
//     unit array ic_v
// endglobals
function IC_Event takes nothing returns nothing
    local integer i = 0
    local string k = "scan"
    if GetTriggerEventId() == EVENT_UNIT_ATTACKED then
        set k = "swing"
    elseif GetTriggerEventId() == EVENT_UNIT_DAMAGED then
        set k = "hit"
    endif
    loop
        exitwhen i >= 16
        if GetTriggerUnit() == ic_a[i] or GetTriggerUnit() == ic_v[i] then
            call Preload("PROBE " + I2S(i) + " " + k + " " + R2SW(TimerGetElapsed(ic_time),1,3))
        endif
        set i = i + 1
    endloop
endfunction
function IC_Pos takes unit u returns string
    return I2S(R2I(GetUnitX(u))) + "," + I2S(R2I(GetUnitY(u))) + "," + I2S(R2I(GetUnitFacing(u))) + "," + I2S(GetUnitCurrentOrder(u))
endfunction
function IC_Tick takes nothing returns nothing
    local integer i = 0
    if ic_tick <= 25 then
        loop
            exitwhen i >= 4
            call Preload("PROBE pos " + I2S(i) + " " + I2S(ic_tick) + " " + IC_Pos(ic_a[i]) + " " + IC_Pos(ic_v[i]))
            set i = i + 1
        endloop
    endif
    if ic_tick == 110 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("idle-clock.txt")
        call PauseTimer(GetExpiredTimer())
    endif
    set ic_tick = ic_tick + 1
endfunction
function IC_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction
function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    local integer i = 0
    local real x
    local real y
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function IC_Remove)
    call PreloadGenClear()
    call PreloadGenStart()
    set ic_time = CreateTimer()
    call TimerStart(ic_time, 100.0, false, null)
    loop
        exitwhen i >= 16
        if i < 4 then
            set x = -3000.0 + I2R(i) * 700.0
            set ic_a[i] = CreateUnit(Player(0), 'Hmkg', x, -2000.0, 90.0 * I2R(ModuloInteger(i,2)))
            set ic_v[i] = CreateUnit(Player(1), 'hfoo', x, -1700.0, 270.0)
            if i < 2 then
                call SetUnitAcquireRange(ic_a[i], 0.0)
                call SetUnitAcquireRange(ic_v[i], 0.0)
            endif
        else
            set x = -2800.0 + I2R(ModuloInteger(i,4))*1500.0
            set y = -500.0 + I2R(i/4-1)*1300.0
            set ic_a[i] = CreateUnit(Player(0), 'hsor', x, y, 0.0)
            call IssueImmediateOrder(ic_a[i], "slowoff")
            set ic_v[i] = CreateUnit(Player(1), 'hfoo', x+200.0, y, 180.0)
            call PauseUnit(ic_v[i], true)
        endif
        call TriggerRegisterUnitEvent(t, ic_a[i], EVENT_UNIT_ACQUIRED_TARGET)
        call TriggerRegisterUnitEvent(t, ic_v[i], EVENT_UNIT_ATTACKED)
        call TriggerRegisterUnitEvent(t, ic_v[i], EVENT_UNIT_DAMAGED)
        set i = i + 1
    endloop
    call TriggerAddAction(t, function IC_Event)
    call IC_Tick()
    call TimerStart(CreateTimer(), 0.02, true, function IC_Tick)
endfunction

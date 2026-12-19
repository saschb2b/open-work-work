//===========================================================================
// PROBE (#3070): what 1.29.2 does with each order id from 851970 to 852004, named or not, on a Footman that has no ability
// for it. One id every 3 s: three Footmen 600 apart, each with a paused enemy Footman 300 east of it, get it by
// IssueTargetOrderById (t), IssuePointOrderById at the enemy's place (p) and IssueImmediateOrderById (i). A row holds
// the id, its name, then per native the answer, the issued events (kind and id), the current order in the call, and 2.8 s
// later the current order, the blows dealt and how far the Footman stands from its start, in 50s.
//
// globals
//     integer oi_id = 851969
//     unit array oi_unit
//     unit array oi_foe
//     string array oi_row
//     string array oi_log
//     integer array oi_blows
//     trigger oi_hurt = null
// endglobals
//===========================================================================
function OI_Event takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = " i"
    local integer i = 0
    if e == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = " p"
    elseif e == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = " t"
    endif
    loop
        exitwhen i > 2
        if oi_unit[i] != null and GetTriggerUnit() == oi_unit[i] then
            set oi_log[i] = oi_log[i] + s + I2S(GetIssuedOrderId())
        endif
        set i = i + 1
    endloop
endfunction

function OI_Hurt takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 2
        if oi_unit[i] != null and GetEventDamageSource() == oi_unit[i] then
            set oi_blows[i] = oi_blows[i] + 1
        endif
        set i = i + 1
    endloop
endfunction

function OI_Close takes nothing returns nothing
    local integer i = 0
    local string s = "PROBE " + I2S(oi_id) + " " + OrderId2String(oi_id)
    loop
        exitwhen i > 2
        set s = s + " |" + oi_row[i] + " > " + I2S(GetUnitCurrentOrder(oi_unit[i])) + " blows=" + I2S(oi_blows[i]) + " off=" + I2S(50 * R2I((GetUnitX(oi_unit[i]) + 1000.0) / 50.0 + 100.5) - 5000)
        set i = i + 1
    endloop
    call Preload(s)
endfunction

function OI_Next takes nothing returns nothing
    local integer i = 0
    local boolean b
    local unit u
    if oi_unit[0] != null then
        call OI_Close()
    endif
    loop
        exitwhen i > 2
        set u = oi_unit[i]
        set oi_unit[i] = null
        call RemoveUnit(u)
        call RemoveUnit(oi_foe[i])
        set i = i + 1
    endloop
    set oi_id = oi_id + 1
    if oi_id > 852004 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("order-ids.txt")
        return
    endif
    set i = 0
    loop
        exitwhen i > 2
        set oi_foe[i] = CreateUnit(Player(1), 'hfoo', -700.0, -600.0 + 600.0 * i, 180.0)
        call PauseUnit(oi_foe[i], true)
        call TriggerRegisterUnitEvent(oi_hurt, oi_foe[i], EVENT_UNIT_DAMAGED)
        set oi_log[i] = ""
        set oi_blows[i] = 0
        set oi_unit[i] = CreateUnit(Player(0), 'hfoo', -1000.0, -600.0 + 600.0 * i, 0.0)
        call SetUnitAcquireRange(oi_unit[i], 0.0)
        if i == 0 then
            set b = IssueTargetOrderById(oi_unit[i], oi_id, oi_foe[i])
            set oi_row[i] = " t"
        elseif i == 1 then
            set b = IssuePointOrderById(oi_unit[i], oi_id, -700.0, 0.0)
            set oi_row[i] = " p"
        else
            set b = IssueImmediateOrderById(oi_unit[i], oi_id)
            set oi_row[i] = " i"
        endif
        if b then
            set oi_row[i] = oi_row[i] + " T"
        else
            set oi_row[i] = oi_row[i] + " F"
        endif
        set oi_row[i] = oi_row[i] + oi_log[i] + " " + I2S(GetUnitCurrentOrder(oi_unit[i]))
        set i = i + 1
    endloop
    set u = null
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set oi_hurt = CreateTrigger()
    call TriggerAddAction(oi_hurt, function OI_Hurt)
    call PreloadGenClear()
    call PreloadGenStart()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function OI_Event)
    call TimerStart(CreateTimer(), 3.0, true, function OI_Next)
endfunction

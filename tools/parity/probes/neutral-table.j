//===========================================================================
// PROBE (#3097): order-table.j with the neutral natives. Player(1), who has nothing to do with the unit, gives every id
// 851970 to 852700 to one unit of Player(0) by IssueNeutral*OrderById, in the same four forms and with the same rows, so
// the rows of the two probes show what a stranger's unit refuses.
// Run: tools/oww.py parity neutral-table --ensure --timeout 400
//
// globals
//     integer array ntb_type
//     integer ntb_types = 0
//     integer ntb_at = 0
//     integer ntb_form = 0
//     integer ntb_id = 851970
//     unit ntb_unit = null
//     unit ntb_fresh = null
//     unit ntb_foe = null
//     unit ntb_own = null
//     string ntb_log = ""
//     string ntb_row = ""
//     string ntb_head = ""
//     timer ntb_timer = null
// endglobals
//===========================================================================
function NTB_Add takes integer id returns nothing
    set ntb_type[ntb_types] = id
    set ntb_types = ntb_types + 1
endfunction

function NTB_Event takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = "i"
    if ntb_unit == null or GetTriggerUnit() != ntb_unit then
        return
    endif
    if e == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = "p"
    elseif e == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = "t"
    endif
    if GetIssuedOrderId() != ntb_id then
        set s = s + I2S(GetIssuedOrderId())
    endif
    set ntb_log = ntb_log + s
endfunction

function NTB_Flush takes nothing returns nothing
    if ntb_row != "" then
        call Preload("PROBE " + ntb_head + ntb_row)
    endif
    set ntb_row = ""
endfunction

function NTB_One takes nothing returns nothing
    local boolean b
    local integer now
    local unit u = ntb_fresh
    if u == null then
        set u = CreateUnit(Player(0), ntb_type[ntb_at], -1000.0, 0.0, 0.0)
        call SetUnitState(u, UNIT_STATE_MANA, GetUnitState(u, UNIT_STATE_MAX_MANA))
        set ntb_fresh = u
    endif
    set ntb_log = ""
    set ntb_unit = u
    if ntb_form == 0 then
        set b = IssueNeutralImmediateOrderById(Player(1), u, ntb_id)
    elseif ntb_form == 1 then
        set b = IssueNeutralPointOrderById(Player(1), u, ntb_id, -700.0, 0.0)
    elseif ntb_form == 2 then
        set b = IssueNeutralTargetOrderById(Player(1), u, ntb_id, ntb_foe)
    else
        set b = IssueNeutralTargetOrderById(Player(1), u, ntb_id, ntb_own)
    endif
    set ntb_unit = null
    if b or ntb_log != "" then
        set now = GetUnitCurrentOrder(u)
        set ntb_row = ntb_row + " " + I2S(ntb_id)
        if b then
            set ntb_row = ntb_row + "T"
        else
            set ntb_row = ntb_row + "F"
        endif
        set ntb_row = ntb_row + ntb_log
        if now == ntb_id then
            set ntb_row = ntb_row + ">="
        elseif now != 0 then
            set ntb_row = ntb_row + ">" + I2S(now)
        endif
        if StringLength(ntb_row) > 150 then
            call NTB_Flush()
        endif
        call RemoveUnit(u)
        set ntb_fresh = null
    endif
    set u = null
endfunction

function NTB_Sweep takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

// What an order left behind (a summoned unit, a started building) goes before the next form.
function NTB_Clear takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsInRange(g, -1000.0, 0.0, 1500.0, null)
    call ForGroup(g, function NTB_Sweep)
    set ntb_fresh = null
    call DestroyGroup(g)
    set g = null
    set ntb_foe = CreateUnit(Player(1), 'hfoo', -700.0, 0.0, 180.0)
    call PauseUnit(ntb_foe, true)
    set ntb_own = CreateUnit(Player(0), 'hfoo', -700.0, 200.0, 180.0)
    call SetUnitState(ntb_own, UNIT_STATE_LIFE, 100.0)
    call PauseUnit(ntb_own, true)
    set ntb_head = UnitId2String(ntb_type[ntb_at]) + " " + SubString("ipeo", ntb_form, ntb_form + 1)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
endfunction

function NTB_Step takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= 40
        call NTB_One()
        set ntb_id = ntb_id + 1
        set i = i + 1
        if ntb_id > 852700 then
            call NTB_Flush()
            set ntb_id = 851970
            set ntb_form = ntb_form + 1
            if ntb_form > 3 then
                set ntb_form = 0
                set ntb_at = ntb_at + 1
            endif
            if ntb_at >= ntb_types then
                call PauseTimer(ntb_timer)
                call Preload("PROBE done S end")
                call PreloadGenEnd("neutral-table.txt")
                return
            endif
            call NTB_Clear()
            return
        endif
    endloop
endfunction

function NTB_Types takes nothing returns nothing
    call NTB_Add('hfoo')
    call NTB_Add('hpea')
    call NTB_Add('hmtm')
    call NTB_Add('hmpr')
    call NTB_Add('hdhw')
    call NTB_Add('Hpal')
    call NTB_Add('htow')
    call NTB_Add('halt')
    call NTB_Add('opeo')
    call NTB_Add('ohun')
    call NTB_Add('okod')
    call NTB_Add('otrb')
    call NTB_Add('uaco')
    call NTB_Add('ugho')
    call NTB_Add('unec')
    call NTB_Add('umtw')
    call NTB_Add('uobs')
    call NTB_Add('ewsp')
    call NTB_Add('earc')
    call NTB_Add('edoc')
    call NTB_Add('etol')
    call NTB_Add('nzep')
    call NTB_Add('nshe')
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function NTB_Event)
    call NTB_Types()
    call NTB_Clear()
    set ntb_timer = CreateTimer()
    call TimerStart(ntb_timer, 0.03, true, function NTB_Step)
    set t = null
endfunction

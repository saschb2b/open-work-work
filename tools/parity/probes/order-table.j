//===========================================================================
// PROBE (#3096, #3132): the whole order table, ids 851970 to 852700, on one unit of many types. Every id goes to a unit
// with full mana that no earlier id has moved, in four forms: without a target (i), at a point 300 away (p), at a paused enemy Footman there (e) and
// at an own wounded one (o). A row holds the type, the form and every id that answered true or raised an issued event:
// the id, T or F for the answer, the events (kind, and the id if it is another one), and ">" with the current order in the
// call when there is one: "=" for the same id. Ids that answer false without an event are left out.
// The order events run inside the native, so nothing waits between two ids.
// Run: tools/oww.py parity order-table --ensure --timeout 400
//
// globals
//     integer array ot_type
//     integer ot_types = 0
//     integer ot_at = 0
//     integer ot_form = 0
//     integer ot_id = 851970
//     unit ot_unit = null
//     unit ot_fresh = null
//     unit ot_foe = null
//     unit ot_own = null
//     string ot_log = ""
//     string ot_row = ""
//     string ot_head = ""
//     timer ot_timer = null
// endglobals
//===========================================================================
function OT_Add takes integer id returns nothing
    set ot_type[ot_types] = id
    set ot_types = ot_types + 1
endfunction

function OT_Event takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = "i"
    if ot_unit == null or GetTriggerUnit() != ot_unit then
        return
    endif
    if e == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = "p"
    elseif e == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = "t"
    endif
    if GetIssuedOrderId() != ot_id then
        set s = s + I2S(GetIssuedOrderId())
    endif
    set ot_log = ot_log + s
endfunction

function OT_Flush takes nothing returns nothing
    if ot_row != "" then
        call Preload("PROBE " + ot_head + ot_row)
    endif
    set ot_row = ""
endfunction

function OT_One takes nothing returns nothing
    local boolean b
    local integer now
    local unit u = ot_fresh
    if u == null then
        set u = CreateUnit(Player(0), ot_type[ot_at], -1000.0, 0.0, 0.0)
        call SetUnitState(u, UNIT_STATE_MANA, GetUnitState(u, UNIT_STATE_MAX_MANA))
        set ot_fresh = u
    endif
    set ot_log = ""
    set ot_unit = u
    if ot_form == 0 then
        set b = IssueImmediateOrderById(u, ot_id)
    elseif ot_form == 1 then
        set b = IssuePointOrderById(u, ot_id, -700.0, 0.0)
    elseif ot_form == 2 then
        set b = IssueTargetOrderById(u, ot_id, ot_foe)
    else
        set b = IssueTargetOrderById(u, ot_id, ot_own)
    endif
    set ot_unit = null
    if b or ot_log != "" then
        set now = GetUnitCurrentOrder(u)
        set ot_row = ot_row + " " + I2S(ot_id)
        if b then
            set ot_row = ot_row + "T"
        else
            set ot_row = ot_row + "F"
        endif
        set ot_row = ot_row + ot_log
        if now == ot_id then
            set ot_row = ot_row + ">="
        elseif now != 0 then
            set ot_row = ot_row + ">" + I2S(now)
        endif
        if StringLength(ot_row) > 150 then
            call OT_Flush()
        endif
        call RemoveUnit(u)
        set ot_fresh = null
    endif
    set u = null
endfunction

function OT_Sweep takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

// What an order left behind (a summoned unit, a started building) goes before the next form.
function OT_Clear takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsInRange(g, -1000.0, 0.0, 1500.0, null)
    call ForGroup(g, function OT_Sweep)
    set ot_fresh = null
    call DestroyGroup(g)
    set g = null
    set ot_foe = CreateUnit(Player(1), 'hfoo', -700.0, 0.0, 180.0)
    call PauseUnit(ot_foe, true)
    set ot_own = CreateUnit(Player(0), 'hfoo', -700.0, 200.0, 180.0)
    call SetUnitState(ot_own, UNIT_STATE_LIFE, 100.0)
    call PauseUnit(ot_own, true)
    set ot_head = UnitId2String(ot_type[ot_at]) + " " + SubString("ipeo", ot_form, ot_form + 1)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
endfunction

function OT_Step takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= 40
        call OT_One()
        set ot_id = ot_id + 1
        set i = i + 1
        if ot_id > 852700 then
            call OT_Flush()
            set ot_id = 851970
            set ot_form = ot_form + 1
            if ot_form > 3 then
                set ot_form = 0
                set ot_at = ot_at + 1
            endif
            if ot_at >= ot_types then
                call PauseTimer(ot_timer)
                call Preload("PROBE done S end")
                call PreloadGenEnd("order-table.txt")
                return
            endif
            call OT_Clear()
            return
        endif
    endloop
endfunction

function OT_Types takes nothing returns nothing
    call OT_Add('hfoo')
    call OT_Add('hpea')
    call OT_Add('hmtm')
    call OT_Add('hmpr')
    call OT_Add('hdhw')
    call OT_Add('Hpal')
    call OT_Add('htow')
    call OT_Add('halt')
    call OT_Add('opeo')
    call OT_Add('ohun')
    call OT_Add('okod')
    call OT_Add('otrb')
    call OT_Add('uaco')
    call OT_Add('ugho')
    call OT_Add('unec')
    call OT_Add('umtw')
    call OT_Add('uobs')
    call OT_Add('ewsp')
    call OT_Add('earc')
    call OT_Add('edoc')
    call OT_Add('etol')
    call OT_Add('nzep')
    call OT_Add('nshe')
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
    call TriggerAddAction(t, function OT_Event)
    call OT_Types()
    call OT_Clear()
    set ot_timer = CreateTimer()
    call TimerStart(ot_timer, 0.03, true, function OT_Step)
    set t = null
endfunction

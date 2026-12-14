// PROBE (issue #1553): the order id a patrolling unit reads. One Footman of player 0 per case; at 1 s:
//   point     IssuePointOrder(u, "patrol", a point 400 south)
//   byid      IssuePointOrderById(u, 851991, a point 400 south): the id order-returns.j read back
//   group     GroupPointOrder of a group of the Footman alone, "patrol", a point 400 south
//   unit      IssueTargetOrder(u, "patrol", a paused own Footman 400 south)
// Logged per case: the native's result ("NAME ok B"), "NAME order N T" at every change of GetUnitCurrentOrder (10 ms
// samples, the first right after the call; a patrol walks back and forth over 6 s) and "NAME issued KIND N T" for each
// issued-order event, T in hundredths of a second since the call.
// Run: tools/oww.py parity tools/parity/probes/patrol-order-id.j --record
// globals
//     unit array po_unit
//     unit array po_ally
//     string array po_name
//     integer array po_last
//     integer po_count = 0
//     timer po_clock = null
//     integer po_ticks = 0
//     boolean po_started = false
// endglobals

function Po_Time takes nothing returns string
    return I2S(R2I(TimerGetElapsed(po_clock) * 100.0 + 0.5))
endfunction

function Po_Index takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= po_count
        if po_unit[i] == u then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function Po_Sample takes nothing returns nothing
    local integer i = 0
    local integer o
    loop
        exitwhen i >= po_count
        set o = GetUnitCurrentOrder(po_unit[i])
        if o != po_last[i] then
            set po_last[i] = o
            call Preload("PROBE " + po_name[i] + " order " + I2S(o) + " " + Po_Time())
        endif
        set i = i + 1
    endloop
endfunction

function Po_Tick takes nothing returns nothing
    set po_ticks = po_ticks + 1
    call Po_Sample()
    if po_ticks == 600 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("patrol-order-id.txt")
    endif
endfunction

function Po_Event takes string kind returns nothing
    local integer i = Po_Index(GetTriggerUnit())
    if i >= 0 and po_started then
        call Preload("PROBE " + po_name[i] + " issued " + kind + " " + I2S(GetIssuedOrderId()) + " " + Po_Time())
    endif
endfunction

function Po_OnImm takes nothing returns nothing
    call Po_Event("imm")
endfunction

function Po_OnPoint takes nothing returns nothing
    call Po_Event("point")
endfunction

function Po_OnTarget takes nothing returns nothing
    call Po_Event("target")
endfunction

function Po_Ok takes integer i, boolean ok returns nothing
    if ok then
        call Preload("PROBE " + po_name[i] + " ok 1")
    else
        call Preload("PROBE " + po_name[i] + " ok 0")
    endif
endfunction

function Po_Go takes nothing returns nothing
    local real x
    local real y
    local integer i = 0
    local group g = CreateGroup()
    call TimerStart(po_clock, 1000.0, false, null)
    set po_started = true
    loop
        exitwhen i >= po_count
        set x = GetUnitX(po_unit[i])
        set y = GetUnitY(po_unit[i])
        if po_name[i] == "byid" then
            call Po_Ok(i, IssuePointOrderById(po_unit[i], 851991, x, y - 400.0))
        elseif po_name[i] == "group" then
            call GroupClear(g)
            call GroupAddUnit(g, po_unit[i])
            call Po_Ok(i, GroupPointOrder(g, "patrol", x, y - 400.0))
        elseif po_name[i] == "unit" then
            call Po_Ok(i, IssueTargetOrder(po_unit[i], "patrol", po_ally[i]))
        else
            call Po_Ok(i, IssuePointOrder(po_unit[i], "patrol", x, y - 400.0))
        endif
        set i = i + 1
    endloop
    call DestroyGroup(g)
    call Po_Sample()
    call TimerStart(CreateTimer(), 0.01, true, function Po_Tick)
endfunction

function Po_Case takes string name returns nothing
    local integer i = po_count
    local real x = -3700.0 + 500.0 * i
    local real y = -3000.0
    set po_name[i] = name
    set po_unit[i] = CreateUnit(Player(0), 'hfoo', x, y, 270.0)
    set po_ally[i] = CreateUnit(Player(0), 'hfoo', x, y - 400.0, 90.0)
    call PauseUnit(po_ally[i], true)
    set po_last[i] = GetUnitCurrentOrder(po_unit[i])
    set po_count = po_count + 1
endfunction

function Probe_Start takes nothing returns nothing
    local trigger imm = CreateTrigger()
    local trigger pt = CreateTrigger()
    local trigger tg = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    set po_clock = CreateTimer()
    call Po_Case("point")
    call Po_Case("byid")
    call Po_Case("group")
    call Po_Case("unit")
    call TriggerRegisterPlayerUnitEvent(imm, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerAddAction(imm, function Po_OnImm)
    call TriggerRegisterPlayerUnitEvent(pt, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(pt, function Po_OnPoint)
    call TriggerRegisterPlayerUnitEvent(tg, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(tg, function Po_OnTarget)
    call TimerStart(CreateTimer(), 1.0, false, function Po_Go)
endfunction

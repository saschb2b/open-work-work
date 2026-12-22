// PROBE (issue #3328): a script's build order for a Peasant that is inside a Gold Mine. When is the Farm paid, when does
// the Peasant come out, and what becomes of the order when another one follows while it is still inside?
// A case at a time, each with a new Peasant of Player 0 and 1000 gold and lumber. 0.3 s after the Peasant went in:
//   plain    a Farm 400 below the mine
//   two      the same, and 0.2 s later a Farm 700 below it
//   stop     the same, and 0.2 s later "stop"
//   move     the same, and 0.2 s later "move"
//   last     "move", and 0.2 s later the Farm
//   poor     the Farm with 10 gold in hand
//   blocked  a Farm on the mine itself
//   out      no order inside; the Farm 0.3 s after the Peasant came out
// Rows: "said" what the order's call returned, the order the Peasant reads and the purse right after it; "issued" an
// issued-order event with the order and the purse in it; every 0.05 s the changes of "inside", the order and the purse,
// with the time since the Peasant went in; "site" the start of a building and "site at" how far below the mine.
// Run: tools/oww.py parity build-from-mine --ensure --timeout 200
//
// globals
//     timer bfm_wait = null
//     timer bfm_poll = null
//     timer bfm_clock = null
//     integer bfm_case = 0
//     integer bfm_step = 0
//     string bfm_name = ""
//     unit bfm_u = null
//     unit bfm_mine = null
//     unit bfm_site = null
//     real bfm_x = 0.0
//     real bfm_y = 0.0
//     boolean bfm_in = false
//     string bfm_order = ""
//     string bfm_purse = ""
//     string array bfm_names
//     string array bfm_first
//     string array bfm_second
// endglobals

function Bfm_Name takes integer id returns string
    if id == 0 then
        return "none"
    elseif id == 'hhou' then
        return "Farm"
    elseif OrderId2String(id) == null or OrderId2String(id) == "" then
        return I2S(id)
    endif
    return OrderId2String(id)
endfunction

function Bfm_Purse takes nothing returns string
    return I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)) + "/" + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER))
endfunction

function Bfm_Row takes string s returns nothing
    call Preload("PROBE " + bfm_name + " " + s)
endfunction

function Bfm_At takes nothing returns string
    return " at " + R2SW(TimerGetElapsed(bfm_clock), 1, 1)
endfunction

function Bfm_Give takes string what returns nothing
    local boolean ok = false
    if what == "farm" then
        set ok = IssueBuildOrderById(bfm_u, 'hhou', bfm_x, bfm_y - 400.0)
    elseif what == "far" then
        set ok = IssueBuildOrderById(bfm_u, 'hhou', bfm_x, bfm_y - 700.0)
    elseif what == "onmine" then
        set ok = IssueBuildOrderById(bfm_u, 'hhou', bfm_x, bfm_y)
    elseif what == "move" then
        set ok = IssuePointOrder(bfm_u, "move", bfm_x + 500.0, bfm_y - 400.0)
    elseif what == "stop" then
        set ok = IssueImmediateOrder(bfm_u, "stop")
    else
        return
    endif
    if ok then
        call Bfm_Row(what + " said yes, now " + Bfm_Name(GetUnitCurrentOrder(bfm_u)) + " with " + Bfm_Purse())
    else
        call Bfm_Row(what + " said no, now " + Bfm_Name(GetUnitCurrentOrder(bfm_u)) + " with " + Bfm_Purse())
    endif
endfunction

function Bfm_Second takes nothing returns nothing
    call Bfm_Give(bfm_second[bfm_case])
endfunction

function Bfm_First takes nothing returns nothing
    call Bfm_Give(bfm_first[bfm_case])
    call TimerStart(bfm_wait, 0.2, false, function Bfm_Second)
endfunction

function Bfm_Event takes nothing returns nothing
    if GetTriggerUnit() == bfm_u then
        call Bfm_Row("issued " + Bfm_Name(GetIssuedOrderId()) + " with " + Bfm_Purse())
    endif
endfunction

function Bfm_Site takes nothing returns nothing
    set bfm_site = GetTriggerUnit()
    call Bfm_Row("site at " + R2SW(bfm_y - GetUnitY(bfm_site), 1, 0))
endfunction

function Bfm_Next takes nothing returns nothing
    if bfm_u != null then
        call RemoveUnit(bfm_u)
        set bfm_u = null
    endif
    if bfm_site != null then
        call RemoveUnit(bfm_site)
        set bfm_site = null
    endif
    set bfm_case = bfm_case + 1
    set bfm_step = 0
    if bfm_names[bfm_case] == null or bfm_names[bfm_case] == "" then
        call Preload("PROBE done S end")
        call PreloadGenEnd("buildfrommine.txt")
        call PauseTimer(bfm_poll)
        return
    endif
    set bfm_name = bfm_names[bfm_case]
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 1000)
    if bfm_name == "poor" then
        call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 10)
    else
        call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 1000)
    endif
    set bfm_u = CreateUnit(Player(0), 'hpea', bfm_x, bfm_y - 300.0, 90.0)
    set bfm_in = false
    set bfm_order = ""
    set bfm_purse = Bfm_Purse()
    call TimerStart(bfm_clock, 100.0, false, null)
    call IssueTargetOrder(bfm_u, "harvest", bfm_mine)
endfunction

function Bfm_Poll takes nothing returns nothing
    local string s
    set bfm_step = bfm_step + 1
    if bfm_u == null then
        return
    endif
    if IsUnitHidden(bfm_u) != bfm_in then
        set bfm_in = not bfm_in
        if bfm_in then
            call TimerStart(bfm_clock, 100.0, false, null)
            call Bfm_Row("goes in")
            if bfm_name != "out" then
                call TimerStart(bfm_wait, 0.3, false, function Bfm_First)
            endif
        else
            call Bfm_Row("comes out" + Bfm_At())
            if bfm_name == "out" then
                call TimerStart(bfm_wait, 0.3, false, function Bfm_First)
            endif
        endif
    endif
    set s = Bfm_Name(GetUnitCurrentOrder(bfm_u))
    if s != bfm_order then
        set bfm_order = s
        call Bfm_Row("order " + s + Bfm_At())
    endif
    set s = Bfm_Purse()
    if s != bfm_purse then
        set bfm_purse = s
        call Bfm_Row("purse " + s + Bfm_At())
    endif
    if bfm_step >= 160 then
        call Bfm_Next()
    endif
endfunction

function Bfm_Case takes integer i, string name, string first, string second returns nothing
    set bfm_names[i] = name
    set bfm_first[i] = first
    set bfm_second[i] = second
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set bfm_x = GetStartLocationX(0)
    set bfm_y = GetStartLocationY(0) + 200.0
    call PreloadGenClear()
    call PreloadGenStart()
    set bfm_wait = CreateTimer()
    set bfm_poll = CreateTimer()
    set bfm_clock = CreateTimer()
    call Bfm_Case(1, "plain", "farm", "")
    call Bfm_Case(2, "two", "farm", "far")
    call Bfm_Case(3, "stop", "farm", "stop")
    call Bfm_Case(4, "move", "farm", "move")
    call Bfm_Case(5, "last", "move", "farm")
    call Bfm_Case(6, "poor", "farm", "")
    call Bfm_Case(7, "blocked", "onmine", "")
    call Bfm_Case(8, "out", "farm", "")
    set bfm_mine = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', bfm_x, bfm_y, 270.0)
    call SetResourceAmount(bfm_mine, 12500)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function Bfm_Event)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_CONSTRUCT_START, null)
    call TriggerAddAction(t, function Bfm_Site)
    call TimerStart(bfm_poll, 0.05, true, function Bfm_Poll)
    set t = null
    call Bfm_Next()
endfunction

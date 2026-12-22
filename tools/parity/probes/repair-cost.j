// PROBE (#3322): a worker ordered to repair by a player who has little or no gold and lumber. 1.29.2 answered false to
// `repair` on a damaged Farm at 0 gold and 0 lumber (input-lit-buttons.j, stage 30), ours true.
// Every case has a player of its own, whose resources are set when it begins, a worker and a damaged target. All
// players are allies. Six rounds of up to 12 cases, 10 s each. Needs open flat ground of 4000 by 2000 round the middle:
// run it on an empty map (docs/retail-measurement.md, "A probe map") with --stock. Rows: the case, the seconds since its
// round began, then
//   said     the answer to the order, with what the worker does right after it and what the player has left
//   event    an order event of the worker
//   now      the worker's order, the player's gold and lumber and the target's life, when the order or the gold or
//            lumber changed (at most eight of these), and again at 1, 4 and 9.5 s
// Cases: farm-G-L the resources; far 560 away; smart a right-click; full a target without damage; scratch 4 life short;
//   on `repairon` instead of an order; tank a Siege Engine; wisp, acolyte and peon with their own repair;
//   spent-* the resources taken away at the second named; mill a Lumber Mill, whose repair costs gold alone; hut a Forest
//   Troll Hut, whose repair is free; haven a Draenei Haven, 31 gold and 15 lumber a second; castle 2.1 and 1.2 a second;
//   two the same with two Peasants; join a second Peasant at a Farm that is being built, at 3 s; pair a second and a
//   third; trio a fourth too; mill-join at a Lumber Mill; lone the builder alone; resume a second Peasant at a Farm
//   whose builder was stopped at 2.5 s; leave-* two or three helpers, one of whom stops at 6 s, leave-first the builder
// Run: tools/oww.py parity repair-cost --stock "$PWD/build/flat.w3x" --ensure --timeout 300
//
// globals
//     timer rc_clock = null
//     unit array rc_u
//     unit array rc_t
//     string array rc_name
//     string array rc_order
//     string array rc_last
//     integer array rc_rows
//     integer array rc_spend
//     unit array rc_builder
//     unit array rc_second
//     unit array rc_third
//     integer rc_n = 0
//     integer rc_i = 0
//     integer rc_round = 0
//     integer rc_step = 0
//     real rc_x = 0.0
//     real rc_y = 0.0
// endglobals

function RC_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function RC_State takes integer i returns string
    local player p = Player(i)
    return I2S(GetUnitCurrentOrder(rc_u[i])) + " gold " + I2S(GetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD)) + " lumber " + I2S(GetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER))
endfunction

function RC_Row takes integer i, string what returns nothing
    call Preload("PROBE " + rc_name[i] + " " + R2SW(TimerGetElapsed(rc_clock), 1, 1) + " " + what)
endfunction

function RC_Life takes integer i returns string
    return " life " + I2S(R2I(GetUnitState(rc_t[i], UNIT_STATE_LIFE) + 0.5))
endfunction

function RC_Event takes nothing returns nothing
    local integer i = GetPlayerId(GetOwningPlayer(GetTriggerUnit()))
    if GetTriggerUnit() == rc_u[i] then
        call RC_Row(i, "event " + I2S(GetIssuedOrderId()))
    endif
endfunction

function RC_Money takes integer i, integer gold, integer lumber returns nothing
    call SetPlayerState(Player(i), PLAYER_STATE_RESOURCE_GOLD, gold)
    call SetPlayerState(Player(i), PLAYER_STATE_RESOURCE_LUMBER, lumber)
endfunction

// A worker of player rc_n and a target `away` east of it, `short` of its full life.
function RC_Case takes string name, integer worker, integer target, real away, real short, integer gold, integer lumber returns nothing
    local player p = Player(rc_n)
    local real x = rc_x + 700.0 * ModuloInteger(rc_n, 4)
    local real y = rc_y - 450.0 * (rc_n / 4)
    if away > 500.0 then
        set y = y - 200.0
    endif
    call RC_Money(rc_n, gold, lumber)
    set rc_u[rc_n] = CreateUnit(p, worker, x, y, 0.0)
    if target != 0 then
        set rc_t[rc_n] = CreateUnit(p, target, x + away, y, 270.0)
        call SetUnitState(rc_t[rc_n], UNIT_STATE_LIFE, GetUnitState(rc_t[rc_n], UNIT_STATE_MAX_LIFE) - short)
    endif
    set rc_second[rc_n] = null
    set rc_third[rc_n] = null
    set rc_name[rc_n] = name
    set rc_order[rc_n] = "repair"
    set rc_last[rc_n] = ""
    set rc_rows[rc_n] = 0
    set rc_spend[rc_n] = 0
    set rc_n = rc_n + 1
endfunction

// Another worker for case i, which gets the same order right after the first.
function RC_Second takes integer i returns nothing
    set rc_second[i] = CreateUnit(Player(i), 'hpea', GetUnitX(rc_u[i]) + 100.0, GetUnitY(rc_u[i]) + 100.0, 0.0)
endfunction

function RC_Third takes integer i returns nothing
    set rc_third[i] = CreateUnit(Player(i), 'hpea', GetUnitX(rc_u[i]) + 100.0, GetUnitY(rc_u[i]), 0.0)
endfunction

// A worker beside another of the player who builds. The worker gets its order at 3 s, with `left` gold and lumber.
function RC_Site takes string name, integer building, integer left returns nothing
    local integer i = rc_n
    call RC_Case(name, 'hpea', 0, 0.0, 0.0, 500, 500)
    set rc_order[i] = ""
    set rc_spend[i] = left
    set rc_builder[i] = CreateUnit(Player(i), 'hpea', GetUnitX(rc_u[i]) + 100.0, GetUnitY(rc_u[i]) - 100.0, 0.0)
    set rc_t[i] = rc_builder[i]
    call IssueBuildOrderById(rc_builder[i], building, GetUnitX(rc_u[i]) + 192.0, GetUnitY(rc_u[i]))
endfunction

function RC_Said takes integer i, boolean b returns nothing
    if b then
        call RC_Row(i, "said true " + RC_State(i))
    else
        call RC_Row(i, "said false " + RC_State(i))
    endif
endfunction

function RC_Give takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == rc_n
        if rc_order[i] == "repairon" then
            call RC_Said(i, IssueImmediateOrder(rc_u[i], "repairon"))
        elseif rc_order[i] != "" then
            call RC_Said(i, IssueTargetOrder(rc_u[i], rc_order[i], rc_t[i]))
            if rc_second[i] != null then
                call IssueTargetOrder(rc_second[i], rc_order[i], rc_t[i])
            endif
        endif
        set rc_last[i] = RC_State(i)
        set i = i + 1
    endloop
endfunction

function RC_Setup takes nothing returns nothing
    set rc_n = 0
    if rc_round == 0 then
        call RC_Case("farm-0-0", 'hpea', 'hhou', 180.0, 400.0, 0, 0)
        call RC_Case("farm-500-0", 'hpea', 'hhou', 180.0, 400.0, 500, 0)
        call RC_Case("farm-0-500", 'hpea', 'hhou', 180.0, 400.0, 0, 500)
        call RC_Case("farm-1-0", 'hpea', 'hhou', 180.0, 400.0, 1, 0)
        call RC_Case("farm-0-1", 'hpea', 'hhou', 180.0, 400.0, 0, 1)
        call RC_Case("farm-1-1", 'hpea', 'hhou', 180.0, 400.0, 1, 1)
        call RC_Case("farm-2-1", 'hpea', 'hhou', 180.0, 400.0, 2, 1)
        call RC_Case("farm-3-3", 'hpea', 'hhou', 180.0, 400.0, 3, 3)
        call RC_Case("farm-500-500", 'hpea', 'hhou', 180.0, 400.0, 500, 500)
        call RC_Case("full-500-500", 'hpea', 'hhou', 180.0, 0.0, 500, 500)
        call RC_Case("full-0-0", 'hpea', 'hhou', 180.0, 0.0, 0, 0)
        call RC_Case("scratch-0-0", 'hpea', 'hhou', 180.0, 4.0, 0, 0)
    elseif rc_round == 1 then
        call RC_Case("smart-0-0", 'hpea', 'hhou', 180.0, 400.0, 0, 0)
        set rc_order[0] = "smart"
        call RC_Case("smart-500-500", 'hpea', 'hhou', 180.0, 400.0, 500, 500)
        set rc_order[1] = "smart"
        call RC_Case("tank-0-0", 'hpea', 'hmtt', 180.0, 400.0, 0, 0)
        call RC_Case("tank-500-0", 'hpea', 'hmtt', 180.0, 400.0, 500, 0)
        call RC_Case("tank-1-1", 'hpea', 'hmtt', 180.0, 400.0, 1, 1)
        call RC_Case("tank-500-500", 'hpea', 'hmtt', 180.0, 400.0, 500, 500)
        call RC_Case("wisp-0-0", 'ewsp', 'emow', 180.0, 300.0, 0, 0)
        set rc_order[6] = "renew"
        call RC_Case("acolyte-0-0", 'uaco', 'uzig', 180.0, 300.0, 0, 0)
        set rc_order[7] = "restoration"
        call RC_Case("peon-0-0", 'opeo', 'otrb', 180.0, 400.0, 0, 0)
        call RC_Case("peon-500-0", 'opeo', 'otrb', 180.0, 400.0, 500, 0)
        call RC_Case("on-0-0", 'hpea', 'hhou', 180.0, 400.0, 0, 0)
        set rc_order[10] = "repairon"
        call RC_Case("on-500-500", 'hpea', 'hhou', 180.0, 400.0, 500, 500)
        set rc_order[11] = "repairon"
    elseif rc_round == 2 then
        call RC_Case("far-0-0", 'hpea', 'hhou', 560.0, 400.0, 0, 0)
        call RC_Case("far-spent-1", 'hpea', 'hhou', 560.0, 400.0, 500, 500)
        set rc_spend[1] = 10
        call RC_Case("spent-4", 'hpea', 'hhou', 180.0, 400.0, 500, 500)
        set rc_spend[2] = 40
        call RC_Case("gold-spent-4", 'hpea', 'hhou', 180.0, 400.0, 500, 500)
        set rc_spend[3] = 41
        call RC_Case("lumber-spent-4", 'hpea', 'hhou', 180.0, 400.0, 500, 500)
        set rc_spend[4] = 42
        call RC_Case("two-500-500", 'hpea', 'hhou', 180.0, 400.0, 500, 500)
        call RC_Second(5)
        call RC_Case("two-3-3", 'hpea', 'hhou', 180.0, 400.0, 3, 3)
        call RC_Second(6)
        call RC_Case("two-1-1", 'hpea', 'hhou', 180.0, 400.0, 1, 1)
        call RC_Second(7)
    elseif rc_round == 3 then
        call RC_Case("mill-0-0", 'hpea', 'hlum', 200.0, 400.0, 0, 0)
        call RC_Case("mill-1-0", 'hpea', 'hlum', 200.0, 400.0, 1, 0)
        call RC_Case("mill-0-1", 'hpea', 'hlum', 200.0, 400.0, 0, 1)
        call RC_Case("mill-500-500", 'hpea', 'hlum', 200.0, 400.0, 500, 500)
        call RC_Case("hut-0-0", 'hpea', 'nfh0', 200.0, 50.0, 0, 0)
        call RC_Case("haven-500-500", 'hpea', 'ndh2', 220.0, 1000.0, 500, 500)
        call RC_Case("haven-20-20", 'hpea', 'ndh2', 220.0, 1000.0, 20, 20)
        call RC_Case("haven-1-1", 'hpea', 'ndh2', 220.0, 1000.0, 1, 1)
        call RC_Case("haven-100-10", 'hpea', 'ndh2', 220.0, 1000.0, 100, 10)
        call RC_Case("castle-500-500", 'hpea', 'hcas', 260.0, 1000.0, 500, 500)
        call RC_Case("castle-1-1", 'hpea', 'hcas', 260.0, 1000.0, 1, 1)
        call RC_Case("castle-3-3", 'hpea', 'hcas', 260.0, 1000.0, 3, 3)
    elseif rc_round == 4 then
        call RC_Site("join-0-0", 'hhou', 0)
        call RC_Site("join-1-1", 'hhou', 1)
        call RC_Site("join-500-500", 'hhou', 500)
        call RC_Site("resume-0-0", 'hhou', 0)
        call RC_Site("resume-500-500", 'hhou', 500)
        call RC_Site("pair-500-500", 'hhou', 500)
        call RC_Second(5)
        call RC_Site("lone-500-500", 'hhou', 500)
        call RC_Site("mill-join-500", 'hlum', 500)
        call RC_Site("pair-3-3", 'hhou', 3)
        call RC_Second(8)
        call RC_Site("trio-500-500", 'hhou', 500)
        call RC_Second(9)
        call RC_Third(9)
    elseif rc_round == 5 then
        call RC_Site("leave-pair", 'hhou', 500)
        call RC_Second(0)
        call RC_Site("leave-trio", 'hhou', 500)
        call RC_Second(1)
        call RC_Third(1)
        call RC_Site("leave-first", 'hhou', 500)
        call RC_Second(2)
        call RC_Site("leave-mill", 'hlum', 500)
        call RC_Second(3)
        call RC_Site("leave-altar", 'halt', 500)
        call RC_Second(4)
        call RC_Third(4)
    endif
endfunction

function RC_FindSite takes nothing returns nothing
    if IsUnitType(GetEnumUnit(), UNIT_TYPE_STRUCTURE) and GetOwningPlayer(GetEnumUnit()) == Player(rc_i) then
        set rc_t[rc_i] = GetEnumUnit()
    endif
endfunction

function RC_Join takes nothing returns nothing
    local group g
    set rc_i = 0
    loop
        exitwhen rc_i == rc_n
        set g = CreateGroup()
        call GroupEnumUnitsInRange(g, GetUnitX(rc_u[rc_i]), GetUnitY(rc_u[rc_i]), 400.0, null)
        call ForGroup(g, function RC_FindSite)
        call DestroyGroup(g)
        call RC_Money(rc_i, rc_spend[rc_i], rc_spend[rc_i])
        call RC_Row(rc_i, "site " + GetUnitName(rc_t[rc_i]) + RC_Life(rc_i))
        if rc_round != 4 or rc_i != 6 then
            call RC_Said(rc_i, IssueTargetOrder(rc_u[rc_i], "repair", rc_t[rc_i]))
        endif
        if rc_second[rc_i] != null then
            call IssueTargetOrder(rc_second[rc_i], "repair", rc_t[rc_i])
        endif
        if rc_third[rc_i] != null then
            call IssueTargetOrder(rc_third[rc_i], "repair", rc_t[rc_i])
        endif
        set rc_last[rc_i] = RC_State(rc_i)
        set rc_i = rc_i + 1
    endloop
    set g = null
endfunction

// One worker stops, the first builder in case 2. Every case may write eight more rows.
function RC_Leave takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == rc_n
        if i == 2 then
            call IssueImmediateOrder(rc_builder[i], "stop")
        else
            call IssueImmediateOrder(rc_second[i], "stop")
        endif
        set rc_rows[i] = 0
        call RC_Row(i, "leaves " + RC_State(i) + RC_Life(i))
        set rc_last[i] = RC_State(i)
        set i = i + 1
    endloop
endfunction

function RC_Watch takes nothing returns nothing
    local integer i = 0
    local boolean at = rc_step == 10 or rc_step == 40 or rc_step == 95
    local string s
    loop
        exitwhen i == rc_n
        if rc_round == 2 and rc_spend[i] != 0 and rc_step == rc_spend[i] / 10 * 10 then
            if ModuloInteger(rc_spend[i], 10) != 2 then
                call SetPlayerState(Player(i), PLAYER_STATE_RESOURCE_GOLD, 0)
            endif
            if ModuloInteger(rc_spend[i], 10) != 1 then
                call SetPlayerState(Player(i), PLAYER_STATE_RESOURCE_LUMBER, 0)
            endif
        endif
        set s = RC_State(i)
        if at or s != rc_last[i] and rc_rows[i] < 8 then
            if not at then
                set rc_rows[i] = rc_rows[i] + 1
            endif
            call RC_Row(i, "now " + s + RC_Life(i))
        endif
        set rc_last[i] = s
        set i = i + 1
    endloop
endfunction

// Every 0.1 s; a round is 100 steps.
function RC_Tick takes nothing returns nothing
    local group g
    if rc_step == 0 then
        call RC_Setup()
        call TimerStart(rc_clock, 100.0, false, null)
    elseif rc_step == 1 then
        call RC_Give()
    elseif rc_step == 25 and rc_round == 4 then
        call IssueImmediateOrder(rc_builder[3], "stop")
        call IssueImmediateOrder(rc_builder[4], "stop")
    elseif rc_step == 30 and rc_round >= 4 then
        call RC_Join()
    elseif rc_step == 60 and rc_round == 5 then
        call RC_Leave()
    endif
    if rc_step > 1 then
        call RC_Watch()
    endif
    set rc_step = rc_step + 1
    if rc_step == 100 then
        set g = CreateGroup()
        call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
        call ForGroup(g, function RC_Clear)
        call DestroyGroup(g)
        set rc_step = 0
        set rc_round = rc_round + 1
        if rc_round == 6 then
            call Preload("PROBE done S end")
            call PreloadGenEnd("repair-cost.txt")
            call PauseTimer(GetExpiredTimer())
        endif
    endif
    set g = null
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    local integer i = 0
    local integer k
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function RC_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i == 12
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
        set k = 0
        loop
            exitwhen k == 12
            if k != i then
                call SetPlayerAlliance(Player(i), Player(k), ALLIANCE_PASSIVE, true)
            endif
            set k = k + 1
        endloop
        set i = i + 1
    endloop
    call TriggerAddAction(t, function RC_Event)
    set rc_clock = CreateTimer()
    set rc_x = -1050.0
    set rc_y = 500.0
    call TimerStart(CreateTimer(), 0.1, true, function RC_Tick)
    set g = null
    set t = null
endfunction

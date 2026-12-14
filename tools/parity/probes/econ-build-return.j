// What a worker does when its building finishes (#1705), on Lost Temple (neutral hostiles removed), 5000 gold and
// lumber each. Player 0 has a Town Hall and Peasants, Player 1 a Great Hall and Peons, each at its start; u is the unit
// vector from the player's nearest Gold Mine to its start, v the perpendicular one. At 1 s, from no order:
//   P1 peo0 Burrow at start + (700, 0) (econ-build's Peon that went back to mining), peo1 Burrow at mine + 500 v,
//   peo2 Burrow at start - 900 u (behind the hall), peo4 War Mill at mine - 600 v;
//   P0 pea0 Farm at mine + 500 v, pea1 Farm at start - 900 u, pea3 Farm at start + (700, 0).
// peo3 and pea2 harvest the mine from 0 s and get their build order at 9 s: a Burrow or a Farm at start - 900 u + 300 v.
// Rows: "b <t> <name> <type> ok=<0|1> dm=<site to mine>", "e <t> p<n> construct-start|finish <type> x= y=",
// "u <t> <name> ord=<order> hid=<0|1> dm=<worker to mine>" whenever a worker's order or hidden state changes
// (polled every 0.25 s from 1 s), and the same row for every worker at 90 s (oww.py parity gives retail 120 s, #1889).
// globals
//     timer probe_clock = null
//     unit array probe_bu
//     string array probe_bn
//     string array probe_last
//     integer probe_nb = 0
//     integer probe_tick = 0
//     unit array probe_mine
//     real array probe_ux
//     real array probe_uy
// endglobals

function Probe_T takes nothing returns string
    return R2SW(TimerGetElapsed(probe_clock), 1, 2)
endfunction

function Probe_Log takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Probe_Mine takes integer p returns unit
    local group g = CreateGroup()
    local unit u
    local unit best = null
    local real bd = 0.0
    local real d
    local real x = GetStartLocationX(p)
    local real y = GetStartLocationY(p)
    call GroupEnumUnitsInRange(g, x, y, 2000.0, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetUnitTypeId(u) == 'ngol' then
            set d = (GetUnitX(u) - x) * (GetUnitX(u) - x) + (GetUnitY(u) - y) * (GetUnitY(u) - y)
            if best == null or d < bd then
                set best = u
                set bd = d
            endif
        endif
    endloop
    call DestroyGroup(g)
    set g = null
    return best
endfunction

function Probe_Dm takes integer p, real x, real y returns string
    local real dx = x - GetUnitX(probe_mine[p])
    local real dy = y - GetUnitY(probe_mine[p])
    return I2S(R2I(SquareRoot(dx * dx + dy * dy)))
endfunction

function Probe_Ev takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local unit s = GetConstructingStructure()
    local string what = "construct-start "
    if e == EVENT_PLAYER_UNIT_CONSTRUCT_FINISH then
        set s = GetConstructedStructure()
        set what = "construct-finish "
    endif
    call Probe_Log("e " + Probe_T() + " p" + I2S(GetPlayerId(GetTriggerPlayer())) + " " + what + UnitId2String(GetUnitTypeId(s)) + " x=" + I2S(R2I(GetUnitX(s))) + " y=" + I2S(R2I(GetUnitY(s))))
    set s = null
endfunction

function Probe_Builder takes integer p, integer id, string name returns unit
    local unit u = CreateUnit(Player(p), id, GetStartLocationX(p), GetStartLocationY(p) - 350.0, 270.0)
    set probe_bu[probe_nb] = u
    set probe_bn[probe_nb] = name
    set probe_last[probe_nb] = ""
    set probe_nb = probe_nb + 1
    return u
endfunction

// Builds building id with builder k at the player's start + a u + b v + (dx, 0), or at its mine when atmine is true.
function Probe_Build takes integer k, integer id, boolean atmine, real a, real b, real dx returns nothing
    local integer p = GetPlayerId(GetOwningPlayer(probe_bu[k]))
    local real ox = GetStartLocationX(p)
    local real oy = GetStartLocationY(p)
    local real x
    local real y
    if atmine then
        set ox = GetUnitX(probe_mine[p])
        set oy = GetUnitY(probe_mine[p])
    endif
    set x = ox + a * probe_ux[p] - b * probe_uy[p] + dx
    set y = oy + a * probe_uy[p] + b * probe_ux[p]
    if IssueBuildOrderById(probe_bu[k], id, x, y) then
        call Probe_Log("b " + Probe_T() + " " + probe_bn[k] + " " + UnitId2String(id) + " ok=1 dm=" + Probe_Dm(p, x, y))
    else
        call Probe_Log("b " + Probe_T() + " " + probe_bn[k] + " " + UnitId2String(id) + " ok=0 dm=" + Probe_Dm(p, x, y))
    endif
endfunction

function Probe_Look takes boolean all returns nothing
    local integer k = 0
    local unit u
    local string s
    loop
        exitwhen k >= probe_nb
        set u = probe_bu[k]
        set s = "ord=" + OrderId2String(GetUnitCurrentOrder(u)) + " hid=" + I2S(IntegerTertiaryOp(IsUnitHidden(u), 1, 0))
        if all or s != probe_last[k] then
            call Probe_Log("u " + Probe_T() + " " + probe_bn[k] + " " + s + " dm=" + Probe_Dm(GetPlayerId(GetOwningPlayer(u)), GetUnitX(u), GetUnitY(u)))
            set probe_last[k] = s
        endif
        set k = k + 1
    endloop
    set u = null
endfunction

function Probe_Tick takes nothing returns nothing
    set probe_tick = probe_tick + 1
    if probe_tick == 4 then
        call Probe_Build(0, 'otrb', false, 0.0, 0.0, 700.0)
        call Probe_Build(1, 'otrb', true, 0.0, 500.0, 0.0)
        call Probe_Build(2, 'otrb', false, -900.0, 0.0, 0.0)
        call Probe_Build(4, 'ofor', true, 0.0, -600.0, 0.0)
        call Probe_Build(5, 'hhou', true, 0.0, 500.0, 0.0)
        call Probe_Build(6, 'hhou', false, -900.0, 0.0, 0.0)
        call Probe_Build(8, 'hhou', false, 0.0, 0.0, 700.0)
    elseif probe_tick == 36 then
        call Probe_Build(3, 'otrb', false, -900.0, 300.0, 0.0)
        call Probe_Build(7, 'hhou', false, -900.0, 300.0, 0.0)
    elseif probe_tick == 360 then
        call Probe_Look(true)
        call Probe_Log("done S end")
        call PreloadGenEnd("econ-build-return.txt")
        call PauseTimer(GetExpiredTimer())
        return
    endif
    if probe_tick >= 4 then
        call Probe_Look(false)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local trigger t = CreateTrigger()
    local integer p = 0
    local real dx
    local real dy
    local real d
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    loop
        exitwhen p > 1
        set probe_mine[p] = Probe_Mine(p)
        set dx = GetStartLocationX(p) - GetUnitX(probe_mine[p])
        set dy = GetStartLocationY(p) - GetUnitY(probe_mine[p])
        set d = SquareRoot(dx * dx + dy * dy)
        set probe_ux[p] = dx / d
        set probe_uy[p] = dy / d
        call SetPlayerState(Player(p), PLAYER_STATE_RESOURCE_GOLD, 5000)
        call SetPlayerState(Player(p), PLAYER_STATE_RESOURCE_LUMBER, 5000)
        call TriggerRegisterPlayerUnitEvent(t, Player(p), EVENT_PLAYER_UNIT_CONSTRUCT_START, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(p), EVENT_PLAYER_UNIT_CONSTRUCT_FINISH, null)
        call Probe_Log("m p" + I2S(p) + " start=" + I2S(R2I(GetStartLocationX(p))) + "," + I2S(R2I(GetStartLocationY(p))) + " mine=" + I2S(R2I(GetUnitX(probe_mine[p]))) + "," + I2S(R2I(GetUnitY(probe_mine[p]))))
        set p = p + 1
    endloop
    call CreateUnit(Player(0), 'htow', GetStartLocationX(0), GetStartLocationY(0), 270.0)
    call CreateUnit(Player(1), 'ogre', GetStartLocationX(1), GetStartLocationY(1), 270.0)
    // 0-4 Peons, 5-8 Peasants
    call Probe_Builder(1, 'opeo', "peo0")
    call Probe_Builder(1, 'opeo', "peo1")
    call Probe_Builder(1, 'opeo', "peo2")
    call Probe_Builder(1, 'opeo', "peo3")
    call Probe_Builder(1, 'opeo', "peo4")
    call Probe_Builder(0, 'hpea', "pea0")
    call Probe_Builder(0, 'hpea', "pea1")
    call Probe_Builder(0, 'hpea', "pea2")
    call Probe_Builder(0, 'hpea', "pea3")
    call IssueTargetOrder(probe_bu[3], "harvest", probe_mine[1])
    call IssueTargetOrder(probe_bu[7], "harvest", probe_mine[0])
    call TriggerAddAction(t, function Probe_Ev)
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.25, true, function Probe_Tick)
endfunction

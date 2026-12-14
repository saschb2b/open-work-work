// Construction probe: what a Wisp and a Mur'gul Slave do when the building they built from inside is finished (#1960).
// Lost Temple, neutral hostiles removed, 5000 gold and lumber each. Player 3 gets its Night Elf melee start (a Tree of
// Life that entangles the nearest Gold Mine) and Player 2 a Temple of Tides beside its start. Each gets one builder
// 350 below its start: Wisp 0 (Player 3) builds a Moon Well, Mur'gul 1 (Player 2) a Coral Bed. Rows: "e <kind> <t> <builder>
// <order> unit=<target type>" for every issued-order event of a builder (kind i immediate, p point, t target),
// "w <builder> <t> ord=<order> hid=<0|1>" on each change, "p <builder> <t> x=<x> y=<y> mine=<distance to the nearest
// mine>" every 2 s, "c <t> <structure>" and "f <t> <structure>" at construct-start and construct-finish. Ends at 85 s.
// globals
//     timer probe_clock = null
//     unit array probe_w
//     string array probe_last
//     integer probe_nw = 0
//     integer probe_tick = 0
// endglobals

function Probe_T takes nothing returns string
    return R2SW(TimerGetElapsed(probe_clock), 1, 2)
endfunction

function Probe_Log takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Probe_Index takes unit u returns integer
    local integer k = 0
    loop
        exitwhen k >= probe_nw
        if probe_w[k] == u then
            return k
        endif
        set k = k + 1
    endloop
    return -1
endfunction

function Probe_UnitName takes unit u returns string
    if u == null then
        return "none"
    endif
    return UnitId2String(GetUnitTypeId(u))
endfunction

function Probe_Event takes string kind returns nothing
    local integer k = Probe_Index(GetTriggerUnit())
    if k >= 0 then
        call Probe_Log("e " + kind + " " + Probe_T() + " " + I2S(k) + " " + OrderId2String(GetIssuedOrderId()) + " unit=" + Probe_UnitName(GetOrderTargetUnit()))
    endif
endfunction

function Probe_EventI takes nothing returns nothing
    call Probe_Event("i")
endfunction

function Probe_EventP takes nothing returns nothing
    call Probe_Event("p")
endfunction

function Probe_EventT takes nothing returns nothing
    call Probe_Event("t")
endfunction

function Probe_Start2 takes nothing returns nothing
    call Probe_Log("c " + Probe_T() + " " + Probe_UnitName(GetConstructingStructure()))
endfunction

function Probe_Finish takes nothing returns nothing
    call Probe_Log("f " + Probe_T() + " " + Probe_UnitName(GetConstructedStructure()))
endfunction

function Probe_MineDist takes unit u returns integer
    local group g = CreateGroup()
    local unit m
    local real best = 99999.0
    local real d
    call GroupEnumUnitsInRange(g, GetUnitX(u), GetUnitY(u), 3000.0, null)
    loop
        set m = FirstOfGroup(g)
        exitwhen m == null
        call GroupRemoveUnit(g, m)
        if GetUnitTypeId(m) == 'ngol' or GetUnitTypeId(m) == 'egol' then
            set d = SquareRoot((GetUnitX(m) - GetUnitX(u)) * (GetUnitX(m) - GetUnitX(u)) + (GetUnitY(m) - GetUnitY(u)) * (GetUnitY(m) - GetUnitY(u)))
            if d < best then
                set best = d
            endif
        endif
    endloop
    call DestroyGroup(g)
    set g = null
    return R2I(best)
endfunction

function Probe_Watch takes nothing returns nothing
    local integer k = 0
    local string s
    set probe_tick = probe_tick + 1
    loop
        exitwhen k >= probe_nw
        set s = "ord=" + OrderId2String(GetUnitCurrentOrder(probe_w[k])) + " hid=" + I2S(IntegerTertiaryOp(IsUnitHidden(probe_w[k]), 1, 0))
        if s != probe_last[k] then
            call Probe_Log("w " + I2S(k) + " " + Probe_T() + " " + s)
            set probe_last[k] = s
        endif
        if ModuloInteger(probe_tick, 40) == 0 then
            call Probe_Log("p " + I2S(k) + " " + Probe_T() + " x=" + I2S(R2I(GetUnitX(probe_w[k]))) + " y=" + I2S(R2I(GetUnitY(probe_w[k]))) + " mine=" + I2S(Probe_MineDist(probe_w[k])))
        endif
        set k = k + 1
    endloop
endfunction

function Probe_Builder takes integer p, integer id returns unit
    local unit u = CreateUnit(Player(p), id, GetStartLocationX(p), GetStartLocationY(p) - 350.0, 270.0)
    set probe_w[probe_nw] = u
    set probe_last[probe_nw] = ""
    set probe_nw = probe_nw + 1
    return u
endfunction

function Probe_Build takes integer k, integer id, real dx, real dy returns nothing
    local integer p = GetPlayerId(GetOwningPlayer(probe_w[k]))
    call Probe_Log("o " + Probe_T() + " " + I2S(k) + " " + UnitId2String(id) + " ok=" + I2S(IntegerTertiaryOp(IssueBuildOrderById(probe_w[k], id, GetStartLocationX(p) + dx, GetStartLocationY(p) + dy), 1, 0)))
endfunction

function Probe_End takes nothing returns nothing
    call Probe_Log("done S end")
    call PreloadGenEnd("econ-build-return-inside.txt")
endfunction

function Probe_Go takes nothing returns nothing
    call Probe_Build(0, 'emow', -500.0, -500.0)
    call Probe_Build(1, 'nnfm', -500.0, -500.0)
    call TimerStart(CreateTimer(), 0.05, true, function Probe_Watch)
    call TimerStart(GetExpiredTimer(), 84.0, false, function Probe_End)
endfunction

function Probe_Register takes playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    local integer p = 0
    loop
        exitwhen p > 3
        call TriggerRegisterPlayerUnitEvent(t, Player(p), e, null)
        set p = p + 1
    endloop
    call TriggerAddAction(t, c)
    set t = null
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local integer p = 0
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
        exitwhen p > 3
        call SetPlayerState(Player(p), PLAYER_STATE_RESOURCE_GOLD, 5000)
        call SetPlayerState(Player(p), PLAYER_STATE_RESOURCE_LUMBER, 5000)
        set p = p + 1
    endloop
    call MeleeStartingUnitsNightElf(Player(3), GetStartLocationLoc(3), false, false, false)
    call CreateUnit(Player(2), 'nntt', GetStartLocationX(2), GetStartLocationY(2), 270.0)
    call Probe_Builder(3, 'ewsp')
    call Probe_Builder(2, 'nmpe')
    call Probe_Register(EVENT_PLAYER_UNIT_ISSUED_ORDER, function Probe_EventI)
    call Probe_Register(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function Probe_EventP)
    call Probe_Register(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function Probe_EventT)
    call Probe_Register(EVENT_PLAYER_UNIT_CONSTRUCT_START, function Probe_Start2)
    call Probe_Register(EVENT_PLAYER_UNIT_CONSTRUCT_FINISH, function Probe_Finish)
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 1.0, false, function Probe_Go)
endfunction

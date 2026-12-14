// Economy probe: a harvesting worker's order on the way back (#1721). Players 0 and 2 get their melee start on Lost
// Temple (neutral hostiles removed). At 1 s a Peasant harvests Player 0's mine, a Peasant the nearest tree and a Ghoul
// Player 2's nearest tree. Every issued-order event of players 0 and 2 is logged as
// "e <kind> <t> <worker> <order> unit=<target type> tree=<0|1>" (kind i immediate, p point, t target), and each worker's
// current order and whether it is hidden on change as "w <worker> <t> ord=<order> hid=<0|1>". Workers: 0 Peasant on
// gold, 1 Peasant on lumber, 2 Ghoul on lumber. Ends at 30 s.
// globals
//     timer probe_clock = null
//     unit array probe_w
//     string array probe_last
//     integer probe_nw = 0
//     destructable probe_best = null
//     real probe_bestd = 0.0
//     real probe_x = 0.0
//     real probe_y = 0.0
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
    local unit u = GetTriggerUnit()
    local integer k = Probe_Index(u)
    if k >= 0 then
        call Probe_Log("e " + kind + " " + Probe_T() + " " + I2S(k) + " " + OrderId2String(GetIssuedOrderId()) + " unit=" + Probe_UnitName(GetOrderTargetUnit()) + " tree=" + I2S(IntegerTertiaryOp(GetOrderTargetDestructable() != null, 1, 0)))
    endif
    set u = null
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

function Probe_Watch takes nothing returns nothing
    local integer k = 0
    local unit u
    local string s
    loop
        exitwhen k >= probe_nw
        set u = probe_w[k]
        set s = "ord=" + OrderId2String(GetUnitCurrentOrder(u)) + " hid=" + I2S(IntegerTertiaryOp(IsUnitHidden(u), 1, 0))
        if s != probe_last[k] then
            call Probe_Log("w " + I2S(k) + " " + Probe_T() + " " + s)
            set probe_last[k] = s
        endif
        set k = k + 1
    endloop
    set u = null
endfunction

function Probe_TreeEnum takes nothing returns nothing
    local destructable d = GetEnumDestructable()
    local real dx = GetDestructableX(d) - probe_x
    local real dy = GetDestructableY(d) - probe_y
    local real dd = dx * dx + dy * dy
    if GetDestructableLife(d) > 0 and GetDestructableTypeId(d) != 'LTba' and (probe_best == null or dd < probe_bestd) then
        set probe_best = d
        set probe_bestd = dd
    endif
    set d = null
endfunction

function Probe_Tree takes real x, real y returns destructable
    local rect r = Rect(x - 1600, y - 1600, x + 1600, y + 1600)
    set probe_best = null
    set probe_x = x
    set probe_y = y
    call EnumDestructablesInRect(r, null, function Probe_TreeEnum)
    call RemoveRect(r)
    return probe_best
endfunction

function Probe_Mine takes real x, real y returns unit
    local group g = CreateGroup()
    local unit u
    local unit best = null
    local real bd = 0.0
    local real d
    call GroupEnumUnitsInRange(g, x, y, 1500.0, null)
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

function Probe_Pick takes integer p, integer id returns unit
    local group g = CreateGroup()
    local unit u
    local unit r = null
    call GroupEnumUnitsOfPlayer(g, Player(p), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if r == null and GetUnitTypeId(u) == id and Probe_Index(u) < 0 then
            set r = u
        endif
    endloop
    call DestroyGroup(g)
    set g = null
    set probe_w[probe_nw] = r
    set probe_last[probe_nw] = ""
    set probe_nw = probe_nw + 1
    return r
endfunction

function Probe_End takes nothing returns nothing
    call Probe_Log("done S end")
    call PreloadGenEnd("econ-return-order.txt")
endfunction

function Probe_Go takes nothing returns nothing
    local unit u
    set u = Probe_Pick(0, 'hpea')
    call Probe_Log("o 0 " + I2S(IntegerTertiaryOp(IssueTargetOrder(u, "harvest", Probe_Mine(GetStartLocationX(0), GetStartLocationY(0))), 1, 0)))
    set u = Probe_Pick(0, 'hpea')
    call Probe_Log("o 1 " + I2S(IntegerTertiaryOp(IssueTargetOrder(u, "harvest", Probe_Tree(GetStartLocationX(0), GetStartLocationY(0))), 1, 0)))
    set u = Probe_Pick(2, 'ugho')
    call Probe_Log("o 2 " + I2S(IntegerTertiaryOp(IssueTargetOrder(u, "harvest", Probe_Tree(GetStartLocationX(2), GetStartLocationY(2))), 1, 0)))
    set u = null
    call TimerStart(CreateTimer(), 0.05, true, function Probe_Watch)
    call TimerStart(GetExpiredTimer(), 29.0, false, function Probe_End)
endfunction

function Probe_Register takes integer p returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(p), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerAddAction(t, function Probe_EventI)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(p), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function Probe_EventP)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(p), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function Probe_EventT)
    set t = null
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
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
    call MeleeStartingUnitsHuman(Player(0), GetStartLocationLoc(0), false, false, false)
    call MeleeStartingUnitsUndead(Player(2), GetStartLocationLoc(2), false, false, false)
    call Probe_Register(0)
    call Probe_Register(2)
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 1.0, false, function Probe_Go)
endfunction

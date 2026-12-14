// Economy probe: the phases of one worker's trip (order, hidden, position) for a Peasant on gold, a Peasant, a Ghoul
// and a Wisp on lumber, a Wisp and an Acolyte on gold, from the standard melee starts on Lost Temple.
// Players 0-3 get MeleeStartingUnitsHuman/Orc/Undead/NightElf at their start locations (neutral hostiles removed).
// At 1 s one worker per player harvests its mine and one (an extra Peasant, Peon, the Ghoul, an extra Wisp) the
// nearest tree; at 40 s four more harvest the mine (5 in all); at 90 s Player 0 gets 23 Footmen (52 food) and
// Player 1 26 Grunts (84 food) to test upkeep. Rows: "g <player> <t> gold=<n>" and "l <player> <t> lumber=<n>" on
// each change (polled every 0.05 s), "f <player> <t> used=<n> cap=<n> upkeep..." and the mines' gold at phases.
// globals
//     timer probe_clock = null
//     integer array probe_gold
//     integer array probe_wood
//     unit array probe_mine
//     unit array probe_hall
//     destructable probe_best = null
//     real probe_bestd = 0.0
//     real probe_x = 0.0
//     real probe_y = 0.0
//     integer probe_phase = 0
//     unit array probe_w
//     integer array probe_ord
//     boolean array probe_hid
//     integer probe_nw = 0
// endglobals

function Probe_T takes nothing returns string
    return R2SW(TimerGetElapsed(probe_clock), 1, 2)
endfunction

function Probe_Log takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Probe_Food takes integer p returns nothing
    local player pl = Player(p)
    call Probe_Log("f " + I2S(p) + " " + Probe_T() + " used=" + I2S(GetPlayerState(pl, PLAYER_STATE_RESOURCE_FOOD_USED)) + " cap=" + I2S(GetPlayerState(pl, PLAYER_STATE_RESOURCE_FOOD_CAP)) + " mine=" + I2S(GetResourceAmount(probe_mine[p])) + " minetype=" + UnitId2String(GetUnitTypeId(probe_mine[p])))
endfunction

function Probe_Poll takes nothing returns nothing
    local integer p = 0
    local integer g
    local integer w
    loop
        exitwhen p > 3
        set g = GetPlayerState(Player(p), PLAYER_STATE_RESOURCE_GOLD)
        set w = GetPlayerState(Player(p), PLAYER_STATE_RESOURCE_LUMBER)
        if g != probe_gold[p] then
            call Probe_Log("g " + I2S(p) + " " + Probe_T() + " gold=" + I2S(g) + " d=" + I2S(g - probe_gold[p]))
            set probe_gold[p] = g
        endif
        if w != probe_wood[p] then
            call Probe_Log("l " + I2S(p) + " " + Probe_T() + " lumber=" + I2S(w) + " d=" + I2S(w - probe_wood[p]))
            set probe_wood[p] = w
        endif
        set p = p + 1
    endloop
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

function Probe_Nearest takes integer p, integer id, real x, real y returns unit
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
        if GetUnitTypeId(u) == id and (p < 0 or GetOwningPlayer(u) == Player(p)) then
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

// Orders the first n idle workers of type id of player p to harvest target (unit) or tree.
function Probe_Send takes integer p, integer id, integer n, unit target, destructable tree returns nothing
    local group g = CreateGroup()
    local unit u
    local integer k = 0
    call GroupEnumUnitsOfPlayer(g, Player(p), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null or k >= n
        call GroupRemoveUnit(g, u)
        if GetUnitTypeId(u) == id and GetUnitCurrentOrder(u) == 0 then
            if tree != null then
                call Probe_Log("o " + I2S(p) + " " + Probe_T() + " tree " + UnitId2String(id) + " " + I2S(GetDestructableTypeId(tree)) + " ok=" + I2S(IntegerTertiaryOp(IssueTargetOrder(u, "harvest", tree), 1, 0)) + " d=" + I2S(R2I(SquareRoot(probe_bestd))))
            else
                call Probe_Log("o " + I2S(p) + " " + Probe_T() + " mine " + UnitId2String(id) + " ok=" + I2S(IntegerTertiaryOp(IssueTargetOrder(u, "harvest", target), 1, 0)))
            endif
            set k = k + 1
        endif
    endloop
    call DestroyGroup(g)
    set g = null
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
        if r == null and GetUnitTypeId(u) == id and GetUnitCurrentOrder(u) == 0 then
            set r = u
        endif
    endloop
    call DestroyGroup(g)
    set g = null
    set probe_w[probe_nw] = r
    set probe_ord[probe_nw] = -1
    set probe_nw = probe_nw + 1
    return r
endfunction

function Probe_Watch takes nothing returns nothing
    local integer k = 0
    local unit u
    local boolean full = ModuloInteger(R2I(TimerGetElapsed(probe_clock) * 10.0 + 0.5), 5) == 0
    call Probe_Poll()
    loop
        exitwhen k >= probe_nw
        set u = probe_w[k]
        if full or GetUnitCurrentOrder(u) != probe_ord[k] or IsUnitHidden(u) != probe_hid[k] then
            call Probe_Log("w " + I2S(k) + " " + Probe_T() + " ord=" + OrderId2String(GetUnitCurrentOrder(u)) + " hid=" + I2S(IntegerTertiaryOp(IsUnitHidden(u), 1, 0)) + " x=" + I2S(R2I(GetUnitX(u))) + " y=" + I2S(R2I(GetUnitY(u))))
            set probe_ord[k] = GetUnitCurrentOrder(u)
            set probe_hid[k] = IsUnitHidden(u)
        endif
        set k = k + 1
    endloop
    set u = null
endfunction

function Probe_End takes nothing returns nothing
    call Probe_Log("done S end")
    call PreloadGenEnd("econ-trip.txt")
endfunction

function Probe_Go takes nothing returns nothing
    local integer p = 0
    local unit u
    loop
        exitwhen p > 3
        set probe_mine[p] = Probe_Nearest(-1, 'ngol', GetStartLocationX(p), GetStartLocationY(p))
        set probe_hall[p] = null
        set p = p + 1
    endloop
    set probe_mine[2] = Probe_Nearest(-1, 'ugol', GetStartLocationX(2), GetStartLocationY(2))
    set probe_mine[3] = Probe_Nearest(-1, 'egol', GetStartLocationX(3), GetStartLocationY(3))
    // 0 peasant gold, 1 peasant lumber, 2 ghoul lumber, 3 wisp lumber, 4 wisp gold, 5 acolyte gold
    set u = Probe_Pick(0, 'hpea')
    call Probe_Log("o 0 " + I2S(IntegerTertiaryOp(IssueTargetOrder(u, "harvest", probe_mine[0]), 1, 0)) + " mine x=" + I2S(R2I(GetUnitX(probe_mine[0]))) + " y=" + I2S(R2I(GetUnitY(probe_mine[0]))))
    set u = Probe_Pick(0, 'hpea')
    call Probe_Tree(GetStartLocationX(0), GetStartLocationY(0))
    call Probe_Log("o 1 " + I2S(IntegerTertiaryOp(IssueTargetOrder(u, "harvest", probe_best), 1, 0)) + " tree x=" + I2S(R2I(GetDestructableX(probe_best))) + " y=" + I2S(R2I(GetDestructableY(probe_best))))
    set u = Probe_Pick(2, 'ugho')
    call Probe_Tree(GetStartLocationX(2), GetStartLocationY(2))
    call Probe_Log("o 2 " + I2S(IntegerTertiaryOp(IssueTargetOrder(u, "harvest", probe_best), 1, 0)) + " tree x=" + I2S(R2I(GetDestructableX(probe_best))) + " y=" + I2S(R2I(GetDestructableY(probe_best))))
    set u = Probe_Pick(3, 'ewsp')
    call Probe_Tree(GetStartLocationX(3), GetStartLocationY(3))
    call Probe_Log("o 3 " + I2S(IntegerTertiaryOp(IssueTargetOrder(u, "harvest", probe_best), 1, 0)) + " tree x=" + I2S(R2I(GetDestructableX(probe_best))) + " y=" + I2S(R2I(GetDestructableY(probe_best))))
    set u = Probe_Pick(3, 'ewsp')
    call Probe_Log("o 4 " + I2S(IntegerTertiaryOp(IssueTargetOrder(u, "harvest", probe_mine[3]), 1, 0)) + " mine x=" + I2S(R2I(GetUnitX(probe_mine[3]))) + " y=" + I2S(R2I(GetUnitY(probe_mine[3]))))
    set u = Probe_Pick(2, 'uaco')
    call Probe_Log("o 5 " + I2S(IntegerTertiaryOp(IssueTargetOrder(u, "harvest", probe_mine[2]), 1, 0)) + " mine x=" + I2S(R2I(GetUnitX(probe_mine[2]))) + " y=" + I2S(R2I(GetUnitY(probe_mine[2]))))
    set u = null
    call TimerStart(CreateTimer(), 0.1, true, function Probe_Watch)
    call TimerStart(GetExpiredTimer(), 45.0, false, function Probe_End)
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
    call MeleeStartingUnitsHuman(Player(0), GetStartLocationLoc(0), false, false, false)
    call MeleeStartingUnitsUndead(Player(2), GetStartLocationLoc(2), false, false, false)
    call MeleeStartingUnitsNightElf(Player(3), GetStartLocationLoc(3), false, false, false)
    loop
        exitwhen p > 3
        call SetPlayerState(Player(p), PLAYER_STATE_RESOURCE_GOLD, 0)
        call SetPlayerState(Player(p), PLAYER_STATE_RESOURCE_LUMBER, 0)
        set probe_gold[p] = 0
        set probe_wood[p] = 0
        set p = p + 1
    endloop
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 1.0, false, function Probe_Go)
endfunction

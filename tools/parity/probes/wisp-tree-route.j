// Route probe: why player 3's Wisp goes round to the west on its way to a tree (#1871). Lost Temple, neutral hostiles
// removed, Player 3's Night Elf melee start. The nearest tree to the start (as econ-trip.j picks it) is the target. At
// 1 s, from the same spot (the first starting Wisp's), Wisp 0 is ordered to harvest the tree, Wisp 1 (made there) to
// move to the tree's point, and Footman 2 (made there) to move to the tree's point. Rows: "u <name> x=<x> y=<y>" for
// every unit of Player 3 and the mines near the start, once; "t x=<x> y=<y>" the tree; "p <unit> <t> x=<x> y=<y>
// ord=<order>" every 0.25 s for 10 s.
// globals
//     timer probe_clock = null
//     unit array probe_w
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

function Probe_Watch takes nothing returns nothing
    local integer k = 0
    loop
        exitwhen k >= probe_nw
        call Probe_Log("p " + I2S(k) + " " + Probe_T() + " x=" + I2S(R2I(GetUnitX(probe_w[k]))) + " y=" + I2S(R2I(GetUnitY(probe_w[k]))) + " ord=" + OrderId2String(GetUnitCurrentOrder(probe_w[k])))
        set k = k + 1
    endloop
endfunction

function Probe_End takes nothing returns nothing
    call Probe_Log("done S end")
    call PreloadGenEnd("wisp-tree-route.txt")
endfunction

function Probe_Go takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local unit first = null
    local destructable tree = Probe_Tree(GetStartLocationX(3), GetStartLocationY(3))
    local real tx = GetDestructableX(tree)
    local real ty = GetDestructableY(tree)
    call Probe_Log("t x=" + I2S(R2I(tx)) + " y=" + I2S(R2I(ty)))
    call GroupEnumUnitsInRange(g, GetStartLocationX(3), GetStartLocationY(3), 1800.0, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call Probe_Log("u " + UnitId2String(GetUnitTypeId(u)) + " x=" + I2S(R2I(GetUnitX(u))) + " y=" + I2S(R2I(GetUnitY(u))))
        if first == null and GetUnitTypeId(u) == 'ewsp' then
            set first = u
        endif
    endloop
    call DestroyGroup(g)
    set probe_w[0] = first
    set probe_w[1] = CreateUnit(Player(3), 'ewsp', GetUnitX(first), GetUnitY(first), 270.0)
    set probe_w[2] = CreateUnit(Player(3), 'hfoo', GetUnitX(first), GetUnitY(first), 270.0)
    set probe_nw = 3
    call Probe_Watch()
    call Probe_Log("o 0 " + I2S(IntegerTertiaryOp(IssueTargetOrder(probe_w[0], "harvest", tree), 1, 0)))
    call Probe_Log("o 1 " + I2S(IntegerTertiaryOp(IssuePointOrder(probe_w[1], "move", tx, ty), 1, 0)))
    call Probe_Log("o 2 " + I2S(IntegerTertiaryOp(IssuePointOrder(probe_w[2], "move", tx, ty), 1, 0)))
    call TimerStart(CreateTimer(), 0.25, true, function Probe_Watch)
    call TimerStart(GetExpiredTimer(), 10.0, false, function Probe_End)
    set g = null
    set first = null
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
    call MeleeStartingUnitsNightElf(Player(3), GetStartLocationLoc(3), false, false, false)
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 1.0, false, function Probe_Go)
endfunction

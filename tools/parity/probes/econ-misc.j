// Economy probe on Lost Temple (neutral hostiles removed), standard melee starts: Player 0's mine is set to 40 gold
// and two Peasants mine it (when does it collapse, what do they do then); a third Peasant cuts lumber with Improved
// Lumber Harvesting researched (SetPlayerTechResearched Rhlh 1); the Town Hall upgrades to a Keep at 1 s. Player 3's
// Ancient of War at half life eats a tree at 2 s. Player 1's Peon cuts lumber. Rows as in econ-harvest.j plus
// "m <t> mine alive= gold=" each second for Player 0's mine, "x <t> <what>" for events, "a <t> ancient life= ord="
// and "w <k> <t> ord= hid=" for the Peasants.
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


function Probe_UnitOf takes integer p, integer id, integer skip returns unit
    local group g = CreateGroup()
    local unit u
    local unit r = null
    local integer n = 0
    call GroupEnumUnitsOfPlayer(g, Player(p), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if r == null and GetUnitTypeId(u) == id then
            if n == skip then
                set r = u
            endif
            set n = n + 1
        endif
    endloop
    call DestroyGroup(g)
    set g = null
    return r
endfunction

function Probe_Ev takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    if e == EVENT_PLAYER_UNIT_UPGRADE_START then
        call Probe_Log("x " + Probe_T() + " upgrade-start " + UnitId2String(GetUnitTypeId(GetTriggerUnit())))
    elseif e == EVENT_PLAYER_UNIT_UPGRADE_FINISH then
        call Probe_Log("x " + Probe_T() + " upgrade-finish " + UnitId2String(GetUnitTypeId(GetTriggerUnit())) + " life=" + I2S(R2I(GetUnitState(GetTriggerUnit(), UNIT_STATE_LIFE))) + "/" + I2S(R2I(GetUnitState(GetTriggerUnit(), UNIT_STATE_MAX_LIFE))) + " cap=" + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP)))
    else
        call Probe_Log("x " + Probe_T() + " death " + UnitId2String(GetUnitTypeId(GetTriggerUnit())))
    endif
endfunction

function Probe_Each takes nothing returns nothing
    local unit u
    local integer k = 0
    call Probe_Log("m " + Probe_T() + " mine alive=" + I2S(IntegerTertiaryOp(GetWidgetLife(probe_mine[0]) > 0.405, 1, 0)) + " gold=" + I2S(GetResourceAmount(probe_mine[0])))
    loop
        exitwhen k > 1
        set u = probe_hall[k]
        call Probe_Log("w " + I2S(k) + " " + Probe_T() + " ord=" + OrderId2String(GetUnitCurrentOrder(u)) + " hid=" + I2S(IntegerTertiaryOp(IsUnitHidden(u), 1, 0)) + " x=" + I2S(R2I(GetUnitX(u))) + " y=" + I2S(R2I(GetUnitY(u))))
        set k = k + 1
    endloop
    set u = probe_hall[3]
    call Probe_Log("a " + Probe_T() + " ancient life=" + I2S(R2I(GetUnitState(u, UNIT_STATE_LIFE))) + " ord=" + OrderId2String(GetUnitCurrentOrder(u)) + " tree=" + R2SW(GetDestructableLife(probe_best), 1, 0))
    set u = null
endfunction

function Probe_End takes nothing returns nothing
    call Probe_Log("done S end")
    call PreloadGenEnd("econ-misc.txt")
endfunction

function Probe_Go takes nothing returns nothing
    local unit u
    local unit th = Probe_UnitOf(0, 'htow', 0)
    local trigger t = CreateTrigger()
    set probe_mine[0] = Probe_Nearest(-1, 'ngol', GetStartLocationX(0), GetStartLocationY(0))
    call SetResourceAmount(probe_mine[0], 40)
    call TriggerRegisterUnitEvent(t, probe_mine[0], EVENT_UNIT_DEATH)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_UPGRADE_START, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_UPGRADE_FINISH, null)
    call TriggerAddAction(t, function Probe_Ev)
    set probe_hall[0] = Probe_UnitOf(0, 'hpea', 0)
    set probe_hall[1] = Probe_UnitOf(0, 'hpea', 1)
    call Probe_Log("o " + Probe_T() + " p0 " + I2S(IntegerTertiaryOp(IssueTargetOrder(probe_hall[0], "harvest", probe_mine[0]), 1, 0)) + I2S(IntegerTertiaryOp(IssueTargetOrder(probe_hall[1], "harvest", probe_mine[0]), 1, 0)))
    call SetPlayerTechResearched(Player(0), 'Rhlh', 1)
    call Probe_Tree(GetStartLocationX(0), GetStartLocationY(0))
    call Probe_Log("o " + Probe_T() + " p0 lumber " + I2S(IntegerTertiaryOp(IssueTargetOrder(Probe_UnitOf(0, 'hpea', 2), "harvest", probe_best), 1, 0)))
    call Probe_Tree(GetStartLocationX(1), GetStartLocationY(1))
    call Probe_Log("o " + Probe_T() + " p1 lumber " + I2S(IntegerTertiaryOp(IssueTargetOrder(Probe_UnitOf(1, 'opeo', 0), "harvest", probe_best), 1, 0)))
    call Probe_Log("o " + Probe_T() + " keep " + I2S(IntegerTertiaryOp(IssueImmediateOrderById(th, 'hkee'), 1, 0)))
    set probe_hall[3] = CreateUnit(Player(3), 'eaom', GetStartLocationX(3) - 500.0, GetStartLocationY(3) - 300.0, 270.0)
    call SetUnitState(probe_hall[3], UNIT_STATE_LIFE, GetUnitState(probe_hall[3], UNIT_STATE_MAX_LIFE) * 0.5)
    call Probe_Tree(GetUnitX(probe_hall[3]), GetUnitY(probe_hall[3]))
    call Probe_Log("o " + Probe_T() + " eattree " + I2S(IntegerTertiaryOp(IssueTargetOrder(probe_hall[3], "eattree", probe_best), 1, 0)) + " d=" + I2S(R2I(SquareRoot(probe_bestd))))
    set th = null
    call TimerStart(CreateTimer(), 0.05, true, function Probe_Poll)
    call TimerStart(CreateTimer(), 1.0, true, function Probe_Each)
    call TimerStart(GetExpiredTimer(), 159.0, false, function Probe_End)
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
    call MeleeStartingUnitsOrc(Player(1), GetStartLocationLoc(1), false, false, false)
    call MeleeStartingUnitsNightElf(Player(3), GetStartLocationLoc(3), false, false, false)
    loop
        exitwhen p > 3
        call SetPlayerState(Player(p), PLAYER_STATE_RESOURCE_GOLD, 1000)
        call SetPlayerState(Player(p), PLAYER_STATE_RESOURCE_LUMBER, 1000)
        set probe_gold[p] = 1000
        set probe_wood[p] = 1000
        set p = p + 1
    endloop
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 1.0, false, function Probe_Go)
endfunction

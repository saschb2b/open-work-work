// #3008: from how far an artillery's minimum range lets it attack a tree, and what a group order at a tree does. Lost
// Temple's centre creeps are removed first. Every tree has 50 life.
//   1 to 12: a Mortar Team each, 240 to 372 south of its own tree, IssueTargetOrder "attack" at 0.5 s
//   21 a Footman and 22 a Peasant, GroupTargetOrder "attack" at one tree; 23 and 24 two Footmen, the same at another
// "PROBE ev <n> <target|point> <distance to the tree>" for each order event, "PROBE group <a|b> <answer>", and
// "PROBE t=<ms> <n> <current order> <distance to the tree> <tree life>" for 21 to 24 at 1, 3 and 6 s.
// globals
//     unit array ag_unit
//     destructable array ag_tree
//     integer ag_ms = 0
// endglobals

function Ag_Distance takes integer n returns string
    local real dx = GetUnitX(ag_unit[n]) - GetDestructableX(ag_tree[n])
    local real dy = GetUnitY(ag_unit[n]) - GetDestructableY(ag_tree[n])
    return I2S(R2I(SquareRoot(dx * dx + dy * dy) + 0.5))
endfunction

function Ag_Event takes nothing returns nothing
    local integer n = GetUnitUserData(GetTriggerUnit())
    local string kind = "target"
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set kind = "point"
    endif
    call Preload("PROBE ev " + I2S(n) + " " + kind + " " + Ag_Distance(n))
endfunction

function Ag_Group takes integer a, string name returns nothing
    local group g = CreateGroup()
    local string answer = "0"
    call GroupAddUnit(g, ag_unit[a])
    call GroupAddUnit(g, ag_unit[a + 1])
    if GroupTargetOrder(g, "attack", ag_tree[a]) then
        set answer = "1"
    endif
    call Preload("PROBE group " + name + " " + answer)
    call DestroyGroup(g)
endfunction

function Ag_Tick takes nothing returns nothing
    local integer n = 1
    set ag_ms = ag_ms + 500
    if ag_ms == 500 then
        loop
            exitwhen n > 12
            call IssueTargetOrder(ag_unit[n], "attack", ag_tree[n])
            set n = n + 1
        endloop
        call Ag_Group(21, "a")
        call Ag_Group(23, "b")
    elseif ag_ms == 1000 or ag_ms == 3000 or ag_ms == 6000 then
        set n = 21
        loop
            exitwhen n > 24
            call Preload("PROBE t=" + I2S(ag_ms) + " " + I2S(n) + " " + I2S(GetUnitCurrentOrder(ag_unit[n])) + " " + Ag_Distance(n) + " " + I2S(R2I(GetWidgetLife(ag_tree[n]))))
            set n = n + 1
        endloop
    endif
    if ag_ms == 6000 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("attack-tree-group.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Ag_Make takes integer n, integer id, real x, real y returns nothing
    set ag_unit[n] = CreateUnit(Player(0), id, x, y, 90.0)
    call SetUnitUserData(ag_unit[n], n)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local integer n = 1
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 2500.0, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetOwningPlayer(u) == Player(PLAYER_NEUTRAL_AGGRESSIVE) then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
    loop
        exitwhen n > 12
        set ag_tree[n] = CreateDestructable('LTlt', -1536.0 + 192.0 * I2R(n), 384.0, 270.0, 1.0, 0)
        call Ag_Make(n, 'hmtm', -1536.0 + 192.0 * I2R(n), 384.0 - 228.0 - 12.0 * I2R(n))
        set n = n + 1
    endloop
    set ag_tree[21] = CreateDestructable('LTlt', -512.0, -896.0, 270.0, 1.0, 0)
    set ag_tree[22] = ag_tree[21]
    set ag_tree[23] = CreateDestructable('LTlt', 512.0, -896.0, 270.0, 1.0, 0)
    set ag_tree[24] = ag_tree[23]
    call Ag_Make(21, 'hfoo', -640.0, -512.0)
    call Ag_Make(22, 'hpea', -384.0, -512.0)
    call Ag_Make(23, 'hfoo', 384.0, -512.0)
    call Ag_Make(24, 'hfoo', 640.0, -512.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function Ag_Event)
    call TimerStart(CreateTimer(), 0.5, true, function Ag_Tick)
endfunction

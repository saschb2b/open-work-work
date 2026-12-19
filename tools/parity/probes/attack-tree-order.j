// #3004: what a script's attack order at a tree answers, by the weapon's target list. Lost Temple's centre creeps are
// removed first; each Player 0 unit stands 130 south of its own tree (life 50) and gets IssueTargetOrder "attack" at
// 0.5 s: 1 Footman (targs1 without tree), 2 Peasant and 3 Ghoul (targs2 tree), 4 Mortar Team (targs1 tree), 5 Archer.
// 600 south, past an artillery's minimum range: 6 Mortar Team, 7 Catapult, 8 Glaive Thrower, 9 a Player 2 Glaive Thrower
// with Repb (targs2 tree).
// "PROBE order <n> <answer> <current order>", "PROBE ev <ms> <n> <order id> <target|point>" for each order event, and
// "PROBE t=<ms> <n> <current order> <tree life>" at 1, 3 and 6 s.
// globals
//     unit array at_unit
//     destructable array at_tree
//     integer at_ms = 0
// endglobals

function At_Event takes nothing returns nothing
    local string kind = "target"
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set kind = "point"
    endif
    call Preload("PROBE ev " + I2S(at_ms) + " " + I2S(GetUnitUserData(GetTriggerUnit())) + " " + I2S(GetIssuedOrderId()) + " " + kind + " " + I2S(R2I(GetOrderPointX())) + " " + I2S(R2I(GetOrderPointY())))
endfunction

function At_Tick takes nothing returns nothing
    local integer n = 1
    local string answer
    set at_ms = at_ms + 500
    loop
        exitwhen n > 9
        if at_ms == 500 then
            set answer = "0"
            if IssueTargetOrder(at_unit[n], "attack", at_tree[n]) then
                set answer = "1"
            endif
            call Preload("PROBE order " + I2S(n) + " " + answer + " " + I2S(GetUnitCurrentOrder(at_unit[n])))
        elseif at_ms == 1000 or at_ms == 3000 or at_ms == 6000 then
            call Preload("PROBE t=" + I2S(at_ms) + " " + I2S(n) + " " + I2S(GetUnitCurrentOrder(at_unit[n])) + " " + I2S(R2I(GetWidgetLife(at_tree[n]))))
        endif
        set n = n + 1
    endloop
    if at_ms == 6000 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("attack-tree-order.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function At_Make takes integer n, integer id, real away, integer owner returns nothing
    local real x = -1900.0 + 400.0 * I2R(n)
    set at_tree[n] = CreateDestructable('LTlt', x, 0.0, 270.0, 1.0, 0)
    set at_unit[n] = CreateUnit(Player(owner), id, x, -away, 90.0)
    call SetUnitUserData(at_unit[n], n)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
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
    call At_Make(1, 'hfoo', 130.0, 0)
    call At_Make(2, 'hpea', 130.0, 0)
    call At_Make(3, 'ugho', 130.0, 0)
    call At_Make(4, 'hmtm', 130.0, 0)
    call At_Make(5, 'earc', 130.0, 0)
    call SetPlayerTechResearched(Player(1), 'Repb', 1)
    call At_Make(6, 'hmtm', 600.0, 0)
    call At_Make(7, 'ocat', 600.0, 0)
    call At_Make(8, 'ebal', 600.0, 0)
    call At_Make(9, 'ebal', 600.0, 1)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function At_Event)
    call TimerStart(CreateTimer(), 0.5, true, function At_Tick)
endfunction

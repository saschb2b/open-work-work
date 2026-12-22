// SCENE for input-probe.py (#2139): a player's clicks for a unit that is held where it is. The hold comes 0.3 s into a
// stage, the click 1.6 s in (input-held-clicks.txt), at something 320 east of the unit.
//   net     s1 Footman, right click on a hostile Farm             s2 Attack on it
//           s3 Footman, right click on the ground                 s4 Patrol there
//           s5 Peasant, right click on a tree                     s6 Gather on it
//           s7 Peasant, right click on a tree beside it (110)     s8 right click on an own hurt Farm
//           s9 Peasant, Repair on it                              s10 a Farm to build there
//           s11 Paladin, right click on an item                   s12 Peasant, right click on a gold mine
//   Purge   s13 Footman, right click on the hostile Farm          s14 Attack on it
//           s15 Peasant, Repair on the own hurt Farm              s16 right click on the tree
//   roots   s17 Footman, right click on the hostile Farm          s18 Peasant, right click on the tree
//   a Footman's right click on a hostile Footman under s19 a net, s20 Purge, s21 roots
//   a Warden's Blink to the ground there under s22 a net, s23 roots, s24 Purge
// Rows: "EV" for an order's event, "NOW" for the unit's order and facing (tens of degrees) as either changes, "END
// <stage>" 3.6 s into the stage with the order and how far east the unit stands, in tens. The shots have the message of
// the click and the unit's card.
// globals
//     unit hk_unit = null
//     unit hk_cast = null
//     string hk_order = ""
//     integer hk_now = 0
//     integer hk_turn = 0
// endglobals

function Hk_Order takes integer id returns string
    local string s = OrderId2String(id)
    if id == 0 then
        return "none"
    elseif s == null or s == "" then
        return I2S(id)
    endif
    return s
endfunction

function Hk_Event takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = "order"
    if e == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = "point " + I2S(R2I((GetOrderPointX() - GetStartLocationX(0)) / 50.0 + 0.5) * 50)
    elseif e == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = "target"
    endif
    call IP_Row("EV " + IP_Name(GetTriggerUnit()) + " " + Hk_Order(GetIssuedOrderId()) + " " + s)
endfunction

function Hk_Watch takes nothing returns nothing
    local integer id = GetUnitCurrentOrder(hk_unit)
    local integer turn = R2I(GetUnitFacing(hk_unit) / 10.0 + 0.5) * 10
    if id != hk_now or turn != hk_turn then
        set hk_now = id
        set hk_turn = turn
        call IP_Row("NOW " + Hk_Order(id) + " " + I2S(turn))
    endif
endfunction

function Hk_End takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    call IP_Row("END " + I2S(ip_stage) + " " + Hk_Order(GetUnitCurrentOrder(hk_unit)) + ", " + I2S(R2I((GetUnitX(hk_unit) - GetStartLocationX(0)) / 10.0)))
endfunction

function Hk_Cast takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    call PauseUnit(hk_cast, false)
    if not IssueTargetOrder(hk_cast, hk_order, hk_unit) then
        call IP_Row(hk_order + " refused")
    endif
endfunction

function Hk_Farm takes integer p, real life returns nothing
    local unit u = IP_Make(Player(p), 'hhou', GetStartLocationX(0) + 320.0, GetStartLocationY(0), "farm")
    call SetUnitState(u, UNIT_STATE_LIFE, life)
    set u = null
endfunction

// The hostile Farm stands there from now on: a free Footman goes for one at once.
function Hk_Gone takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    call ShowUnit(hk_cast, false)
    if ip_stage == 1 or ip_stage == 2 or ip_stage == 13 or ip_stage == 14 or ip_stage == 17 then
        call Hk_Farm(1, 500.0)
    elseif ip_stage > 18 and ip_stage < 22 then
        call PauseUnit(IP_Make(Player(1), 'hfoo', GetStartLocationX(0) + 320.0, GetStartLocationY(0), "foe"), true)
    endif
endfunction

function Hk_Holder takes integer id, integer skill, string order returns nothing
    set hk_order = order
    set hk_cast = IP_Make(Player(1), id, GetStartLocationX(0) - 250.0, GetStartLocationY(0), "caster")
    call SelectHeroSkill(hk_cast, skill)
    call SetUnitState(hk_cast, UNIT_STATE_MANA, 500.0)
    call SetUnitInvulnerable(hk_cast, true)
    call PauseUnit(hk_cast, true)
endfunction

function Scene_Stage takes nothing returns nothing
    local integer id = 'hfoo'
    local integer s = ip_stage
    if s == 11 then
        set id = 'Hpal'
    elseif (s >= 5 and s <= 12) or s == 15 or s == 16 or s == 18 then
        set id = 'hpea'
    elseif s > 21 then
        set id = 'Ewar'
    endif
    set hk_unit = IP_Make(Player(0), id, GetStartLocationX(0), GetStartLocationY(0), "unit")
    if s > 21 then
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0) // at night she melds with the shadows, out of the nets' sight
        call SelectHeroSkill(hk_unit, 'AEbl')
        call SetUnitState(hk_unit, UNIT_STATE_MANA, 500.0)
    endif
    call SelectUnit(hk_unit, true)
    if s <= 12 or s == 19 or s == 22 then
        call Hk_Holder('orai', 'Aens', "ensnare")
    elseif s <= 16 or s == 20 or s == 24 then
        call Hk_Holder('oshm', 'Apg2', "purge")
    else
        call Hk_Holder('Ekee', 'AEer', "entanglingroots")
    endif
    if s == 8 or s == 9 or s == 15 then
        call Hk_Farm(0, 200.0)
    elseif s == 5 or s == 6 or s == 16 or s == 18 then
        call IP_Tree(GetStartLocationX(0) + 320.0, GetStartLocationY(0))
    elseif s == 7 then
        call IP_Tree(GetStartLocationX(0) + 110.0, GetStartLocationY(0))
    elseif s == 11 then
        call IP_Item('ratf', GetStartLocationX(0) + 320.0, GetStartLocationY(0))
    elseif s == 12 then
        call SetResourceAmount(IP_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', GetStartLocationX(0) + 400.0, GetStartLocationY(0), "mine"), 5000)
    endif
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 1000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 1000)
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
    call TimerStart(CreateTimer(), 0.3, false, function Hk_Cast)
    call TimerStart(CreateTimer(), 1.2, false, function Hk_Gone)
    call TimerStart(CreateTimer(), 3.6, false, function Hk_End)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call IP_Clean()
    call SetPlayerTechResearched(Player(1), 'Roen', 1)
    call SetPlayerTechResearched(Player(1), 'Rost', 2)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function Hk_Event)
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
    call TimerStart(CreateTimer(), 0.05, true, function Hk_Watch)
    call IP_Begin(160.0)
endfunction

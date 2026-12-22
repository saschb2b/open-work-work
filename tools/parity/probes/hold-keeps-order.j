// What a hold leaves of the order a player's unit had (#2139): Footmen on a move (scene 1) and Peasants chopping a tree
// (2) under a net, Entangling Roots, Cyclone, Purge, Sleep and a Storm Bolt, Archmages in their Blizzard under a net and
// roots (3), standing Footmen told to move while the hold is on them (4), Footmen attacking a Farm (5), and standing ones
// told to move one way and a second later the other, with their facings (6). A row is written when a unit's order, its
// walking, the hold's buff or its tree's life change, and for each order event of theirs (o none, p point with how far
// east of the start it is, t target). In scene 5 each two seconds have a row with the Farms' lives. ensnare-order.j has
// the same nets on a computer's units.
// Run with: python3 tools/oww.py parity hold-keeps-order --timeout 300 --stock "Maps/(2)PlunderIsle.w3m"
// globals
//     unit array ho_unit
//     unit array ho_cast
//     string array ho_name
//     string array ho_spell
//     integer array ho_buff
//     integer array ho_type
//     integer array ho_order
//     boolean array ho_walks
//     boolean array ho_held
//     real array ho_px
//     real array ho_py
//     destructable array ho_tree
//     unit array ho_farm
//     integer array ho_life
//     timer ho_clock = null
//     real ho_x = 0.0
//     real ho_y = 0.0
//     integer ho_step = 0
//     integer ho_n = 6
// endglobals

function HO_Clear takes player p returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, p, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
endfunction

function HO_Row takes string s returns nothing
    call Preload("PROBE " + R2SW(TimerGetElapsed(ho_clock), 1, 1) + " " + s)
endfunction

function HO_Order takes integer id returns string
    if id == 0 then
        return "none"
    endif
    if OrderId2String(id) == null or OrderId2String(id) == "" then
        return I2S(id)
    endif
    return OrderId2String(id)
endfunction

function HO_Event takes nothing returns nothing
    local integer i = 1
    local string s = " gets o "
    loop
        exitwhen i > ho_n or GetTriggerUnit() == ho_unit[i]
        set i = i + 1
    endloop
    if i > ho_n then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = " gets p "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = " gets t "
    endif
    set s = ho_name[i] + s + HO_Order(GetIssuedOrderId())
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = s + " at " + I2S(R2I(GetOrderPointX() - ho_x))
    endif
    call HO_Row(s)
endfunction

function HO_Poll takes nothing returns nothing
    local integer i = 1
    local integer order
    local integer life
    local boolean walks
    local boolean held
    local string s
    loop
        exitwhen i > ho_n
        set order = GetUnitCurrentOrder(ho_unit[i])
        set walks = RAbsBJ(GetUnitX(ho_unit[i]) - ho_px[i]) + RAbsBJ(GetUnitY(ho_unit[i]) - ho_py[i]) > 4.0
        set held = GetUnitAbilityLevel(ho_unit[i], ho_buff[i]) > 0
        set life = 0
        if ho_tree[i] != null then
            set life = R2I(GetDestructableLife(ho_tree[i]))
        endif
        if order != ho_order[i] or walks != ho_walks[i] or held != ho_held[i] or life != ho_life[i] then
            set s = ho_name[i] + ": " + HO_Order(order)
            if walks then
                set s = s + ", walks"
            else
                set s = s + ", stays"
            endif
            if ho_tree[i] != null then
                set s = s + ", tree " + I2S(life)
            endif
            if held then
                set s = s + ", held"
            endif
            call HO_Row(s)
        endif
        set ho_order[i] = order
        set ho_walks[i] = walks
        set ho_held[i] = held
        set ho_life[i] = life
        set ho_px[i] = GetUnitX(ho_unit[i])
        set ho_py[i] = GetUnitY(ho_unit[i])
        set i = i + 1
    endloop
endfunction

function HO_Hold takes integer i, string name, string spell, integer buff, integer caster returns nothing
    set ho_name[i] = name
    set ho_spell[i] = spell
    set ho_buff[i] = buff
    set ho_type[i] = caster
endfunction

function HO_Lane takes integer i returns real
    return ho_y + 600.0 - 220.0 * i
endfunction

function HO_Units takes integer id returns nothing
    local integer i = 1
    loop
        exitwhen i > ho_n
        set ho_unit[i] = CreateUnit(Player(0), id, ho_x - 200.0, HO_Lane(i), 180.0)
        set ho_cast[i] = CreateUnit(Player(1), ho_type[i], ho_x + 50.0, HO_Lane(i), 180.0)
        call SelectHeroSkill(ho_cast[i], 'AEer')
        call SelectHeroSkill(ho_cast[i], 'AUsl')
        call SelectHeroSkill(ho_cast[i], 'AHtb')
        call SetUnitState(ho_cast[i], UNIT_STATE_MANA, 500.0)
        call PauseUnit(ho_cast[i], true)
        call SetUnitInvulnerable(ho_cast[i], true)
        call SetUnitAcquireRange(ho_unit[i], 0.0)
        set ho_px[i] = GetUnitX(ho_unit[i])
        set ho_py[i] = GetUnitY(ho_unit[i])
        set i = i + 1
    endloop
endfunction

// 0 a caster beside each unit, half a second before its order: 1.29.2 refuses a target in the fog. 1 the order. 2 the
// casters stand still again. 3 a move, 4 the harvest, 5 a Blizzard, 6 a move with its answer, 7 an attack at a Farm, 8 the
// casters go, 9 a move the other way.
function HO_All takes integer what returns nothing
    local integer i = 1
    loop
        exitwhen i > ho_n
        if what == 0 then
            call SetUnitPosition(ho_cast[i], GetUnitX(ho_unit[i]) + 150.0, GetUnitY(ho_unit[i]))
        elseif what == 1 then
            call PauseUnit(ho_cast[i], false)
            if not IssueTargetOrder(ho_cast[i], ho_spell[i], ho_unit[i]) then
                call HO_Row(ho_name[i] + ": " + ho_spell[i] + " refused")
            endif
        elseif what == 2 then
            call PauseUnit(ho_cast[i], true)
        elseif what == 3 then
            call IssuePointOrder(ho_unit[i], "move", ho_x - 2500.0, GetUnitY(ho_unit[i]))
        elseif what == 4 then
            set ho_tree[i] = CreateDestructable('LTlt', ho_x - 360.0, GetUnitY(ho_unit[i]), 0.0, 1.0, 0)
            call IssueTargetOrder(ho_unit[i], "harvest", ho_tree[i])
        elseif what == 5 then
            call SelectHeroSkill(ho_unit[i], 'AHbz')
            call IssuePointOrder(ho_unit[i], "blizzard", ho_x - 700.0, GetUnitY(ho_unit[i]))
        elseif what == 6 then
            if IssuePointOrder(ho_unit[i], "move", ho_x - 1200.0, GetUnitY(ho_unit[i])) then
                call HO_Row(ho_name[i] + " takes the move")
            else
                call HO_Row(ho_name[i] + " refuses the move")
            endif
        elseif what == 8 then
            call RemoveUnit(ho_cast[i])
        elseif what == 9 then
            call IssuePointOrder(ho_unit[i], "move", ho_x + 800.0, GetUnitY(ho_unit[i]))
        else
            set ho_farm[i] = CreateUnit(Player(1), 'hhou', ho_x - 400.0, HO_Lane(i), 270.0)
            call IssueTargetOrder(ho_unit[i], "attack", ho_farm[i])
        endif
        set i = i + 1
    endloop
endfunction

function HO_Farms takes nothing returns nothing
    local integer i = 1
    local string s = "Farms"
    loop
        exitwhen i > ho_n
        set s = s + " " + I2S(R2I(GetUnitState(ho_farm[i], UNIT_STATE_LIFE)))
        set i = i + 1
    endloop
    call HO_Row(s)
endfunction

function HO_Faces takes nothing returns nothing
    local integer i = 1
    local string s = "facings"
    loop
        exitwhen i > ho_n
        set s = s + " " + I2S(R2I(GetUnitFacing(ho_unit[i]) + 0.5))
        set i = i + 1
    endloop
    call HO_Row(s)
endfunction

// Quarter seconds.
function HO_Step takes nothing returns nothing
    set ho_step = ho_step + 1
    if ho_step == 1 then
        call HO_Row("scene 1")
        call HO_Units('hfoo')
    elseif ho_step == 4 then
        call HO_All(3)
    elseif ho_step == 10 or ho_step == 150 or ho_step == 286 or ho_step == 332 or ho_step == 454 or ho_step == 564 then
        call HO_All(0)
    elseif ho_step == 12 or ho_step == 152 or ho_step == 288 or ho_step == 334 or ho_step == 456 or ho_step == 566 then
        call HO_Row("holds")
        call HO_All(1)
    elseif ho_step == 24 or ho_step == 164 or ho_step == 300 or ho_step == 345 or ho_step == 468 then
        call HO_All(2)
    elseif ho_step == 130 then
        call HO_Clear(Player(0))
        call HO_Clear(Player(1))
        call HO_Row("scene 2")
        call HO_Units('hpea')
    elseif ho_step == 134 then
        call HO_All(4)
    elseif ho_step == 270 then
        call HO_Clear(Player(0))
        call HO_Clear(Player(1))
        call HO_Row("scene 3")
        set ho_n = 2
        call HO_Units('Hamg')
    elseif ho_step == 280 then
        call HO_All(5)
    elseif ho_step == 330 then
        call HO_Clear(Player(0))
        call HO_Clear(Player(1))
        call HO_Row("scene 4")
        set ho_n = 6
        call HO_Units('hfoo')
    elseif ho_step == 346 then
        call HO_All(6)
    elseif ho_step == 440 then
        call HO_Clear(Player(0))
        call HO_Clear(Player(1))
        call HO_Row("scene 5")
        call HO_Units('hfoo')
    elseif ho_step == 442 then
        call HO_All(7)
    elseif ho_step == 560 then
        call HO_Clear(Player(0))
        call HO_Clear(Player(1))
        call HO_Row("scene 6")
        call HO_Units('hfoo')
    elseif ho_step == 574 then
        call HO_All(8)
        call HO_All(9)
    elseif ho_step == 578 then
        call HO_Faces()
        call HO_All(6)
    elseif ho_step == 582 then
        call HO_Faces()
        call HO_All(9)
    elseif ho_step == 586 or ho_step == 594 or ho_step == 660 then
        call HO_Faces()
    elseif ho_step == 664 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("hold-keeps-order.txt")
    endif
    if ho_step > 442 and ho_step < 560 and ho_step - ho_step / 8 * 8 == 0 then
        call HO_Farms()
    endif
endfunction

function HO_First takes nothing returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function HO_Event)
    call TimerStart(CreateTimer(), 0.25, true, function HO_Step)
    call TimerStart(CreateTimer(), 0.1, true, function HO_Poll)
endfunction

function Probe_Start takes nothing returns nothing
    set ho_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set ho_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set ho_clock = CreateTimer()
    call TimerStart(ho_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call HO_Clear(Player(0))
    call HO_Clear(Player(1))
    call HO_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call SetPlayerTechResearched(Player(1), 'Roen', 1)
    call SetPlayerTechResearched(Player(1), 'Redt', 2)
    call SetPlayerTechResearched(Player(1), 'Rost', 2)
    call HO_Hold(1, "net", "ensnare", 'Beng', 'orai')
    call HO_Hold(2, "roots", "entanglingroots", 'BEer', 'Ekee')
    call HO_Hold(3, "cyclone", "cyclone", 'Bcyc', 'edot')
    call HO_Hold(4, "purge", "purge", 'Bprg', 'oshm')
    call HO_Hold(5, "sleep", "sleep", 'BUsl', 'Udre')
    call HO_Hold(6, "bolt", "thunderbolt", 'BPSE', 'Hmkg')
    call TimerStart(CreateTimer(), 3.0, false, function HO_First)
endfunction

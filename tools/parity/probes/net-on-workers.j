// What a net (scenes 1 and 3) and Entangling Roots (scenes 2 and 4) end of a human player's Peasants at work (#2139).
//   scenes 1 and 2  one on its way to a tree, one bringing its wood home by itself, one repairing a Farm, one building
//                   one. The hold comes 5 s after the order, or 1 s after the way home began.
//   scenes 3 and 4  one on its way to a far mine and eight at a near one, held 1.5 s after the order: some wait their
//                   turn, one is inside, some bring gold home
// A row is written when what a unit does changes (its order, whether it walks, is hidden or held), and for each order
// event of theirs (o none, p point, t target). Every two seconds a row has the lives of the damaged Farm and the new one.
// net-on-errands.j has the other ways, hold-keeps-order.j the chopping, ensnare-order.j a computer's units.
// Run with: python3 tools/oww.py parity net-on-workers --timeout 300 --stock "Maps/(2)PlunderIsle.w3m"
// globals
//     unit array nw_unit
//     unit array nw_cast
//     string array nw_name
//     string array nw_does
//     real array nw_px
//     real array nw_py
//     integer array nw_at
//     timer nw_clock = null
//     real nw_x = 0.0
//     real nw_y = 0.0
//     integer nw_step = 0
//     integer nw_scene = 0
//     integer nw_n = 0
//     unit nw_farm = null
//     unit nw_site = null
//     destructable nw_near = null
//     destructable nw_wide = null
// endglobals

function NW_Clear takes player p returns nothing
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

function NW_Row takes string s returns nothing
    call Preload("PROBE " + R2SW(TimerGetElapsed(nw_clock), 1, 1) + " " + s)
endfunction

function NW_Order takes integer id returns string
    if id == 0 then
        return "none"
    endif
    if OrderId2String(id) == null or OrderId2String(id) == "" then
        return I2S(id)
    endif
    return OrderId2String(id)
endfunction

function NW_Roots takes nothing returns boolean
    return ModuloInteger(nw_scene, 2) == 0
endfunction

function NW_Event takes nothing returns nothing
    local integer i = 1
    local string s = " gets o "
    loop
        exitwhen i > nw_n or GetTriggerUnit() == nw_unit[i]
        set i = i + 1
    endloop
    if i > nw_n then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = " gets p "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = " gets t "
    endif
    call NW_Row(nw_name[i] + s + NW_Order(GetIssuedOrderId()))
endfunction

function NW_Site takes nothing returns nothing
    set nw_site = GetTriggerUnit()
endfunction

function NW_Does takes integer i returns string
    local string s = NW_Order(GetUnitCurrentOrder(nw_unit[i]))
    if RAbsBJ(GetUnitX(nw_unit[i]) - nw_px[i]) + RAbsBJ(GetUnitY(nw_unit[i]) - nw_py[i]) > 4.0 then
        set s = s + ", walks"
    else
        set s = s + ", stays"
    endif
    if IsUnitHidden(nw_unit[i]) then
        set s = s + ", hidden"
    endif
    if GetUnitAbilityLevel(nw_unit[i], 'Beng') > 0 or GetUnitAbilityLevel(nw_unit[i], 'BEer') > 0 then
        set s = s + ", held"
    endif
    return s
endfunction

function NW_Poll takes nothing returns nothing
    local integer i = 1
    local string s
    loop
        exitwhen i > nw_n
        set s = NW_Does(i)
        if s != nw_does[i] then
            call NW_Row(nw_name[i] + ": " + s)
            set nw_does[i] = s
        endif
        set nw_px[i] = GetUnitX(nw_unit[i])
        set nw_py[i] = GetUnitY(nw_unit[i])
        set i = i + 1
    endloop
endfunction

function NW_Lane takes integer i returns real
    return nw_y + 600.0 - 220.0 * i
endfunction

function NW_Unit takes real x, integer lane, string name returns nothing
    local integer id = 'orai'
    local integer i = nw_n + 1
    if NW_Roots() then
        set id = 'Ekee'
    endif
    set nw_n = i
    set nw_name[i] = name
    set nw_at[i] = 0
    set nw_unit[i] = CreateUnit(Player(0), 'hpea', x, NW_Lane(lane), 180.0)
    set nw_cast[i] = CreateUnit(Player(1), id, nw_x + 50.0 + 100.0 * (i / 7), NW_Lane(ModuloInteger(i, 7)), 180.0)
    call SelectHeroSkill(nw_cast[i], 'AEer')
    call SetUnitState(nw_cast[i], UNIT_STATE_MANA, 500.0)
    call PauseUnit(nw_cast[i], true)
    call SetUnitInvulnerable(nw_cast[i], true)
    set nw_px[i] = GetUnitX(nw_unit[i])
    set nw_py[i] = GetUnitY(nw_unit[i])
endfunction

function NW_Mine takes real x, integer lane returns unit
    local unit u = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', x, NW_Lane(lane), 270.0)
    call SetResourceAmount(u, 5000)
    return u
endfunction

function NW_Took takes integer i, string order, boolean took returns nothing
    if not took then
        call NW_Row(nw_name[i] + " refuses " + order)
    endif
endfunction

function NW_Begin takes integer scene returns nothing
    call NW_Clear(Player(0))
    call NW_Clear(Player(1))
    call NW_Clear(Player(PLAYER_NEUTRAL_PASSIVE))
    set nw_scene = scene
    set nw_step = 0
    set nw_n = 0
    set nw_site = null
    set nw_farm = null
    call NW_Row("scene " + I2S(scene))
    call CreateUnit(Player(0), 'htow', nw_x - 2700.0, NW_Lane(3), 270.0)
    if scene > 2 then
        call NW_Unit(nw_x - 200.0, 1, "to a mine")
        call NW_Unit(nw_x - 200.0, 2, "miner 2")
        call NW_Unit(nw_x - 200.0, 3, "miner 3")
        call NW_Unit(nw_x - 200.0, 4, "miner 4")
        call NW_Unit(nw_x - 200.0, 5, "miner 5")
        call NW_Unit(nw_x - 120.0, 2, "miner 6")
        call NW_Unit(nw_x - 120.0, 3, "miner 7")
        call NW_Unit(nw_x - 120.0, 4, "miner 8")
        call NW_Unit(nw_x - 120.0, 5, "miner 9")
        return
    endif
    call NW_Unit(nw_x - 200.0, 1, "to a tree")
    call NW_Unit(nw_x - 200.0, 2, "wood home")
    call NW_Unit(nw_x - 200.0, 3, "repairs")
    call NW_Unit(nw_x - 200.0, 4, "builds")
    set nw_farm = CreateUnit(Player(0), 'hhou', nw_x - 400.0, NW_Lane(3), 270.0)
    call SetUnitState(nw_farm, UNIT_STATE_LIFE, 100.0)
endfunction

function NW_Orders takes nothing returns nothing
    local integer i = 2
    local unit near
    if nw_scene > 2 then
        call NW_Took(1, "harvest", IssueTargetOrder(nw_unit[1], "harvest", NW_Mine(nw_x - 2000.0, 1)))
        set near = NW_Mine(nw_x - 650.0, 4)
        loop
            exitwhen i > nw_n
            call NW_Took(i, "harvest", IssueTargetOrder(nw_unit[i], "harvest", near))
            set i = i + 1
        endloop
        return
    endif
    call NW_Took(1, "harvest", IssueTargetOrder(nw_unit[1], "harvest", nw_wide))
    call NW_Took(2, "harvest", IssueTargetOrder(nw_unit[2], "harvest", nw_near))
    call NW_Took(3, "repair", IssueTargetOrder(nw_unit[3], "repair", nw_farm))
    call NW_Took(4, "to build", IssueBuildOrderById(nw_unit[4], 'hhou', nw_x - 512.0, NW_Lane(4)))
endfunction

// 0 a caster beside the unit, half a second before its order: 1.29.2 refuses a target in the fog. 1 the order. 2 the
// caster is gone.
function NW_Cast takes integer i, integer what returns nothing
    local string order = "ensnare"
    if NW_Roots() then
        set order = "entanglingroots"
    endif
    if what == 0 then
        call SetUnitPosition(nw_cast[i], GetUnitX(nw_unit[i]) + 150.0, GetUnitY(nw_unit[i]))
    elseif what == 1 then
        call NW_Row("a hold for " + nw_name[i])
        call PauseUnit(nw_cast[i], false)
        if not IssueTargetOrder(nw_cast[i], order, nw_unit[i]) then
            call NW_Row(nw_name[i] + ": " + order + " refused")
        endif
    else
        call RemoveUnit(nw_cast[i])
    endif
endfunction

// Quarter seconds.
function NW_Step takes nothing returns nothing
    local integer i = 1
    set nw_step = nw_step + 1
    if nw_step == 4 then
        call NW_Orders()
    endif
    loop
        exitwhen i > nw_n
        if nw_scene > 2 then
            set nw_at[i] = 8
        elseif nw_at[i] == 0 and GetUnitCurrentOrder(nw_unit[i]) == 852017 then // the way home
            set nw_at[i] = nw_step + 2
        elseif nw_step == 22 and i != 2 then
            set nw_at[i] = nw_step
        endif
        if nw_at[i] > 0 and nw_step == nw_at[i] then
            call NW_Cast(i, 0)
        elseif nw_at[i] > 0 and nw_step == nw_at[i] + 2 then
            call NW_Cast(i, 1)
        elseif nw_at[i] > 0 and nw_step == nw_at[i] + 10 then
            call NW_Cast(i, 2)
        endif
        set i = i + 1
    endloop
    if nw_scene < 3 and ModuloInteger(nw_step, 8) == 0 then
        call NW_Row("lives " + I2S(R2I(GetUnitState(nw_farm, UNIT_STATE_LIFE))) + " " + I2S(R2I(GetUnitState(nw_site, UNIT_STATE_LIFE))))
    endif
    if nw_scene < 3 and nw_step == 180 then
        call NW_Begin(nw_scene + 1)
    elseif nw_scene > 2 and nw_step == 100 then
        if nw_scene == 3 then
            call NW_Begin(4)
        else
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("net-on-workers.txt")
        endif
    endif
endfunction

function NW_First takes nothing returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function NW_Event)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_CONSTRUCT_START, null)
    call TriggerAddAction(t, function NW_Site)
    call NW_Begin(1)
    call TimerStart(CreateTimer(), 0.25, true, function NW_Step)
    call TimerStart(CreateTimer(), 0.1, true, function NW_Poll)
endfunction

function Probe_Start takes nothing returns nothing
    set nw_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set nw_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set nw_clock = CreateTimer()
    call TimerStart(nw_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call NW_Clear(Player(0))
    call NW_Clear(Player(1))
    call NW_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call SetPlayerTechResearched(Player(1), 'Roen', 1)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 1000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 1000)
    set nw_near = CreateDestructable('LTlt', nw_x - 360.0, NW_Lane(2), 0.0, 1.0, 0)
    set nw_wide = CreateDestructable('LTlt', nw_x - 1900.0, NW_Lane(1), 0.0, 1.0, 0)
    call TimerStart(CreateTimer(), 3.0, false, function NW_First)
endfunction

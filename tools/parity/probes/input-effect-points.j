// SCENE for input-probe.py (#3133, #3135): what AddSpecialEffectTarget and a buff's art do where the unit, item or
// destructable lacks the point they name, and what becomes of art whose unit goes. Two rows of four; chat line sN.
//   s1  Footman art on: a runed item's origin and overhead, a treasure chest item's overhead, a barrel's origin /
//       a barrel's overhead, a crate's origin, a tree's origin and overhead
//   s2  a chest on Footmen twice as large, named: "", "nosuch", "hand nosuch", "left hand ref" /
//       "second" on a Farm, "sprite second" on a Farm, "HAND LEFT", " hand  left "
//   s3  Bloodlust (hand,left and hand,right) on a Frost Wyrm and a Spirit Wolf, which have no hands, a Wisp and a Footman
//   s4  Footman art overhead on eight Footmen; s5 one frame later: DestroyEffect, then after 0.4 s RemoveUnit /
//       RemoveUnit alone / DestroyEffect, then after 0.4 s ShowUnit false / ShowUnit false alone //
//       DestroyEffect, then KillUnit / KillUnit alone / DestroyEffect alone / nothing
// globals
//     real ep_x = 0.0
//     real ep_y = 0.0
//     unit array ep_u
//     effect array ep_e
//     destructable ep_d = null
// endglobals

function EP_X takes integer slot returns real
    return ep_x - 690.0 + 460.0 * ModuloInteger(slot, 4)
endfunction

function EP_Y takes integer slot returns real
    return ep_y + 290.0 - 520.0 * (slot / 4)
endfunction

function EP_Unit takes integer slot, integer id, real scale returns unit
    local unit u = IP_Make(Player(0), id, EP_X(slot), EP_Y(slot), "u" + I2S(slot))
    call UnitRemoveAbility(u, 'Aatk')
    if scale > 0.0 then
        call SetUnitScale(u, scale, scale, scale)
    endif
    set ep_u[slot] = u
    return u
endfunction

function EP_Art takes integer slot, widget target, string where returns nothing
    set ep_e[slot] = AddSpecialEffectTarget("units\\human\\Footman\\Footman.mdl", target, where)
endfunction

function EP_Chest takes integer slot, integer id, string where returns nothing
    set ep_e[slot] = AddSpecialEffectTarget("Objects\\InventoryItems\\TreasureChest\\treasurechest.mdl", EP_Unit(slot, id, 2.0), where)
endfunction

function EP_Dest takes integer slot, integer id, string where returns nothing
    set ep_d = CreateDestructable(id, EP_X(slot), EP_Y(slot), 270.0, 1.0, 0)
    call EP_Art(slot, ep_d, where)
endfunction

function EP_Lust takes integer slot, integer id returns nothing
    local unit s = CreateUnit(Player(0), 'oshm', EP_X(slot) + 60.0, EP_Y(slot) - 260.0, 90.0)
    call SetPlayerTechResearched(Player(0), 'Rost', 2)
    call SetUnitState(s, UNIT_STATE_MANA, 200.0)
    call IssueTargetOrder(s, "bloodlust", EP_Unit(slot, id, 0.0))
endfunction

function EP_Late takes nothing returns nothing
    call RemoveUnit(ep_u[0])
    call ShowUnit(ep_u[2], false)
    call DestroyTimer(GetExpiredTimer())
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    local integer i = 0
    set ip_keep = n == 4
    if n == 1 then
        call EP_Art(0, IP_Item('rhe1', EP_X(0), EP_Y(0)), "origin")
        call EP_Art(1, IP_Item('rhe1', EP_X(1), EP_Y(1)), "overhead")
        call EP_Art(2, IP_Item('ratc', EP_X(2), EP_Y(2)), "overhead")
        call EP_Dest(3, 'LTbr', "origin")
        call EP_Dest(4, 'LTbr', "overhead")
        call EP_Dest(5, 'LTcr', "origin")
        call EP_Dest(6, 'LTlt', "origin")
        call EP_Dest(7, 'LTlt', "overhead")
    elseif n == 2 then
        call EP_Chest(0, 'hfoo', "")
        call EP_Chest(1, 'hfoo', "nosuch")
        call EP_Chest(2, 'hfoo', "hand nosuch")
        call EP_Chest(3, 'hfoo', "left hand ref")
        call EP_Chest(4, 'hhou', "second")
        call EP_Chest(5, 'hhou', "sprite second")
        call EP_Chest(6, 'hfoo', "HAND LEFT")
        call EP_Chest(7, 'hfoo', " hand  left ")
    elseif n == 3 then
        call EP_Lust(0, 'ufro')
        call EP_Lust(1, 'ewsp')
        call EP_Lust(2, 'osw1')
        call EP_Lust(3, 'hfoo')
    elseif n == 4 then
        loop
            exitwhen i == 8
            call EP_Art(i, EP_Unit(i, 'hfoo', 1.0), "overhead")
            set i = i + 1
        endloop
    elseif n == 5 then
        call DestroyEffect(ep_e[0])
        call RemoveUnit(ep_u[1])
        call DestroyEffect(ep_e[2])
        call ShowUnit(ep_u[3], false)
        call DestroyEffect(ep_e[4])
        call KillUnit(ep_u[4])
        call KillUnit(ep_u[5])
        call DestroyEffect(ep_e[6])
        call TimerStart(CreateTimer(), 0.4, false, function EP_Late)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set ep_x = GetStartLocationX(0)
    set ep_y = GetStartLocationY(0)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetCameraPosition(ep_x, ep_y)
    call IP_Begin(60.0)
endfunction

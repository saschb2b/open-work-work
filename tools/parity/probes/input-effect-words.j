// SCENE for input-probe.py (#3135): which point AddSpecialEffectTarget takes when a model has some of the words of a
// name, and where a net lies on flyers whose model has no "Mount". Two rows of four; chat line sN.
//   s1  a chest on Footmen twice as large, named: "chest mount", "chest", "head mount", "hand first" /
//       "mount", "foot left"; on Knights: "chest", "chest mount"
//   s2  Ensnare (Bena, chest,mount) on a Frost Wyrm, a Gargoyle, a Gryphon Rider and a Black Dragon
// globals
//     real ew_x = 0.0
//     real ew_y = 0.0
// endglobals

function EW_X takes integer slot returns real
    return ew_x - 690.0 + 460.0 * ModuloInteger(slot, 4)
endfunction

function EW_Y takes integer slot returns real
    return ew_y + 290.0 - 520.0 * (slot / 4)
endfunction

function EW_Unit takes integer slot, integer id, real scale returns unit
    local unit u = IP_Make(Player(0), id, EW_X(slot), EW_Y(slot), "u" + I2S(slot))
    call UnitRemoveAbility(u, 'Aatk')
    if scale > 0.0 then
        call SetUnitScale(u, scale, scale, scale)
    endif
    return u
endfunction

function EW_Chest takes integer slot, integer id, string where returns nothing
    call AddSpecialEffectTarget("Objects\\InventoryItems\\TreasureChest\\treasurechest.mdl", EW_Unit(slot, id, 2.0), where)
endfunction

function EW_Net takes integer slot, integer id returns nothing
    local unit r = CreateUnit(Player(1), 'orai', EW_X(slot) + 60.0, EW_Y(slot) - 330.0, 90.0)
    call SetPlayerTechResearched(Player(1), 'Roen', 1)
    call IssueTargetOrder(r, "ensnare", EW_Unit(slot, id, 0.0))
endfunction

function Scene_Stage takes nothing returns nothing
    if ip_stage == 1 then
        call EW_Chest(0, 'hfoo', "chest mount")
        call EW_Chest(1, 'hfoo', "chest")
        call EW_Chest(2, 'hfoo', "head mount")
        call EW_Chest(3, 'hfoo', "hand first")
        call EW_Chest(4, 'hfoo', "mount")
        call EW_Chest(5, 'hfoo', "foot left")
        call EW_Chest(6, 'hkni', "chest")
        call EW_Chest(7, 'hkni', "chest mount")
    elseif ip_stage == 2 then
        call EW_Net(0, 'ufro')
        call EW_Net(1, 'ugar')
        call EW_Net(2, 'hgry')
        call EW_Net(3, 'nbdr')
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set ew_x = GetStartLocationX(0)
    set ew_y = GetStartLocationY(0)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetCameraPosition(ew_x, ew_y)
    call IP_Begin(40.0)
endfunction

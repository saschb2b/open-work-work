// SCENE for input-probe.py (#3135): art whose name no point of the unit has, on a unit whose model the game has not
// drawn yet, and on one it has. Two rows of four; chat line sN.
//   s1  a chest named "nosuch" on Farms twice as large / on Grunts, both the first of their kind
//   s2  the same again
//   s3  the units of s2 get a second chest, named "nosuch" on the first two of each row and "head" on the others
// globals
//     real ef_x = 0.0
//     real ef_y = 0.0
//     unit array ef_u
// endglobals

function EF_X takes integer slot returns real
    return ef_x - 690.0 + 460.0 * ModuloInteger(slot, 4)
endfunction

function EF_Y takes integer slot returns real
    return ef_y + 230.0 - 480.0 * (slot / 4)
endfunction

function EF_Unit takes integer slot returns unit
    local integer id = 'hhou'
    if slot > 3 then
        set id = 'ogru'
    endif
    set ef_u[slot] = IP_Make(Player(0), id, EF_X(slot), EF_Y(slot), "u" + I2S(slot))
    call UnitRemoveAbility(ef_u[slot], 'Aatk')
    call SetUnitScale(ef_u[slot], 2.0, 2.0, 2.0)
    return ef_u[slot]
endfunction

function EF_Chest takes unit u, string where returns nothing
    local effect e = AddSpecialEffectTarget("Objects\\InventoryItems\\TreasureChest\\treasurechest.mdl", u, where)
    if e == null then
        call IP_Row("NULL " + where)
    else
        call IP_Row("MADE " + where)
    endif
endfunction

function Scene_Stage takes nothing returns nothing
    local integer i = 0
    set ip_keep = ip_stage == 2
    loop
        exitwhen i == 8
        if ip_stage < 3 then
            call EF_Chest(EF_Unit(i), "nosuch")
        elseif ModuloInteger(i, 4) < 2 then
            call EF_Chest(ef_u[i], "nosuch")
        else
            call EF_Chest(ef_u[i], "head")
        endif
        set i = i + 1
    endloop
    if ip_stage == 3 then
        call EF_Chest(ef_u[4], "")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set ef_x = GetStartLocationX(0)
    set ef_y = GetStartLocationY(0)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetCameraPosition(ef_x, ef_y)
    call IP_Begin(40.0)
endfunction

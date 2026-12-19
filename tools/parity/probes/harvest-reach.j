//===========================================================================
// PROBE (#3096): how far autoharvestgold (852021) and autoharvestlumber (852022) look for a mine or a tree.
// All mines, trees and creeps of the map go first. Each case halves the distance between a worker that found its goal
// and one that did not, eight times; a row has the two distances, centre to centre, and the answers near and far. With
// fog the worker and its goal stand for 1.2 s before the order, so the player sees what the worker sees.
// Run: tools/oww.py parity harvest-reach --ensure --timeout 120
//
// globals
//     integer hrp_case = 0
//     integer hrp_step = 0
//     integer hrp_hold = 0
//     real hrp_d = 0.0
//     real hrp_near = 0.0
//     real hrp_far = 0.0
//     unit hrp_unit = null
//     unit hrp_mine = null
//     destructable hrp_tree = null
//     timer hrp_wait = null
// endglobals
//===========================================================================
function Hrp_Log takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Hrp_Fell takes nothing returns nothing
    call RemoveDestructable(GetEnumDestructable())
endfunction

function Hrp_Clear takes nothing returns boolean
    call RemoveUnit(GetFilterUnit())
    return false
endfunction

function Hrp_Name takes integer i returns string
    if i == 0 then
        return "peasant, gold mine"
    elseif i == 1 then
        return "acolyte, haunted mine"
    elseif i == 2 then
        return "wisp, entangled mine"
    elseif i == 3 then
        return "peasant, tree"
    elseif i == 4 then
        return "ghoul, tree"
    elseif i == 5 then
        return "wisp, tree"
    elseif i == 6 then
        return "peasant, gold mine in the fog"
    elseif i == 7 then
        return "peasant, tree in the fog"
    elseif i == 8 then
        return "wisp, tree in the fog"
    elseif i == 9 then
        return "peasant, unexplored gold mine"
    elseif i == 10 then
        return "peasant, unexplored tree"
    endif
    return ""
endfunction

// The goal at `d` east of the worker; its real distance, as a mine and a tree take the next free place.
function Hrp_Try takes real d returns real
    local real x = -2600.0
    local real gx
    local real gy
    local integer id = 'hpea'
    local integer kind = hrp_case
    if kind == 6 or kind == 9 then
        set kind = 0
    elseif kind == 7 or kind == 10 then
        set kind = 3
    elseif kind == 8 then
        set kind = 5
    endif
    call FogEnable(hrp_case > 5)
    call FogMaskEnable(hrp_case > 8)
    if kind == 1 then
        set id = 'uaco'
    elseif kind == 2 or kind == 5 then
        set id = 'ewsp'
    elseif kind == 4 then
        set id = 'ugho'
    endif
    set hrp_unit = CreateUnit(Player(0), id, x, 0.0, 0.0)
    call SetUnitX(hrp_unit, x)
    call SetUnitY(hrp_unit, 0.0)
    if kind < 3 then
        if kind == 0 then
            set hrp_mine = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', x + d, 0.0, 270.0)
        elseif kind == 1 then
            set hrp_mine = CreateUnit(Player(0), 'ugol', x + d, 0.0, 270.0)
        else
            set hrp_mine = CreateUnit(Player(0), 'egol', x + d, 0.0, 270.0)
        endif
        call SetResourceAmount(hrp_mine, 5000)
        set gx = GetUnitX(hrp_mine)
        set gy = GetUnitY(hrp_mine)
    else
        set hrp_tree = CreateDestructable('LTlt', x + d, 0.0, 0.0, 1.0, 0)
        set gx = GetDestructableX(hrp_tree)
        set gy = GetDestructableY(hrp_tree)
    endif
    set gx = gx - GetUnitX(hrp_unit)
    set gy = gy - GetUnitY(hrp_unit)
    return SquareRoot(gx * gx + gy * gy)
endfunction

function Hrp_Drop takes nothing returns nothing
    call RemoveUnit(hrp_unit)
    if hrp_mine != null then
        call RemoveUnit(hrp_mine)
        set hrp_mine = null
    endif
    if hrp_tree != null then
        call RemoveDestructable(hrp_tree)
        set hrp_tree = null
    endif
endfunction

function Hrp_Seen takes nothing returns string
    if hrp_mine != null and IsUnitVisible(hrp_mine, Player(0)) then
        return " seen"
    elseif hrp_tree != null and IsVisibleToPlayer(GetDestructableX(hrp_tree), GetDestructableY(hrp_tree), Player(0)) then
        return " seen"
    endif
    return " unseen"
endfunction

// Put the next pair up.
function Hrp_Place takes nothing returns nothing
    local real d = (hrp_near + hrp_far) * 0.5
    call Hrp_Drop()
    if hrp_step == 0 then
        set hrp_near = 0.0
        set hrp_far = 0.0
        set d = 600.0
        if hrp_case > 5 then
            set d = 300.0
        endif
    elseif hrp_step == 1 then
        set d = 5000.0
    endif
    set hrp_d = Hrp_Try(d)
    set hrp_hold = 0
    if hrp_case > 5 then
        set hrp_hold = 4
    endif
endfunction

function Hrp_Next takes nothing returns nothing
    if Hrp_Name(hrp_case) == "" then
        call Hrp_Log("done S end")
        call PreloadGenEnd("harvest-reach.txt")
        call DestroyTimer(hrp_wait)
        return
    endif
    if hrp_hold == 0 then
        call Hrp_Place()
    else
        set hrp_hold = hrp_hold - 1
    endif
    if hrp_hold > 0 then
        return
    endif
    call IssueImmediateOrderById(hrp_unit, 852021)
    if GetUnitCurrentOrder(hrp_unit) != 852018 then
        call IssueImmediateOrderById(hrp_unit, 852022)
    endif
    if hrp_step < 2 or hrp_case > 5 then
        call Hrp_Log("case " + Hrp_Name(hrp_case) + " at " + I2S(R2I(hrp_d)) + Hrp_Seen() + " now " + I2S(GetUnitCurrentOrder(hrp_unit)))
    endif
    if GetUnitCurrentOrder(hrp_unit) == 852018 then
        set hrp_near = hrp_d
    else
        set hrp_far = hrp_d
    endif
    set hrp_step = hrp_step + 1
    if hrp_step == 10 or hrp_near == 0.0 or (hrp_step == 2 and hrp_far == 0.0) then
        call Hrp_Log("case " + Hrp_Name(hrp_case) + " found at " + I2S(R2I(hrp_near)) + " not at " + I2S(R2I(hrp_far)))
        set hrp_step = 0
        set hrp_case = hrp_case + 1
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call EnumDestructablesInRect(GetWorldBounds(), null, function Hrp_Fell)
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), Filter(function Hrp_Clear))
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_PASSIVE), Filter(function Hrp_Clear))
    call GroupEnumUnitsOfPlayer(g, Player(0), Filter(function Hrp_Clear))
    call DestroyGroup(g)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call PreloadGenClear()
    call PreloadGenStart()
    call Hrp_Log("start")
    set hrp_wait = CreateTimer()
    call TimerStart(hrp_wait, 0.3, true, function Hrp_Next)
endfunction

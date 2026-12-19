// SCENE for input-probe.py on the map of water-depths.py --deep (#3213): submerged Naga in deep water. From west to east a
// Myrmidon, a Royal Guard and a Snap Dragon a script creates submerged, then the same three created on the surface.
// The eastern ones get `submerge` at 1 s, all six get `unsubmerge` at 6 s. Rows: ORDER what an order returned, and
// STATE whenever a unit's type, order or invisibility to an enemy changes.
// globals
//     unit array cw_unit
//     string array cw_last
// endglobals

function CW_B takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function CW_Order takes integer from, string order returns nothing
    local integer i = from
    loop
        exitwhen i > 5
        call IP_Row("ORDER " + I2S(i) + " " + order + " " + CW_B(IssueImmediateOrder(cw_unit[i], order)))
        set i = i + 1
    endloop
endfunction

function CW_Down takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    call CW_Order(3, "submerge")
endfunction

function CW_Up takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    call CW_Order(0, "unsubmerge")
endfunction

function CW_Poll takes nothing returns nothing
    local integer i = 0
    local string s
    loop
        exitwhen i > 5
        set s = UnitId2String(GetUnitTypeId(cw_unit[i])) + " inv=" + CW_B(IsUnitInvisible(cw_unit[i], Player(PLAYER_NEUTRAL_AGGRESSIVE))) + " ord=" + I2S(GetUnitCurrentOrder(cw_unit[i]))
        if s != cw_last[i] then
            set cw_last[i] = s
            call IP_Row("STATE " + I2S(i) + " " + s)
        endif
        set i = i + 1
    endloop
endfunction

function CW_Unit takes integer i, integer id returns nothing
    set cw_unit[i] = CreateUnit(Player(0), id, -750.0 + 300.0 * I2R(i), -2650.0, 270.0)
    call SetUnitAcquireRange(cw_unit[i], 0.0)
    call IP_Row("AT " + I2S(i) + " " + R2S(GetUnitX(cw_unit[i])) + " " + R2S(GetUnitY(cw_unit[i])))
endfunction

function Scene_Stage takes nothing returns nothing
    if ip_stage == 1 then
        call CW_Unit(0, 'nmys')
        call CW_Unit(1, 'nnrs')
        call CW_Unit(2, 'nsbs')
        call CW_Unit(3, 'nmyr')
        call CW_Unit(4, 'nnrg')
        call CW_Unit(5, 'nsnp')
        call TimerStart(CreateTimer(), 0.05, true, function CW_Poll)
        call TimerStart(CreateTimer(), 1.0, false, function CW_Down)
        call TimerStart(CreateTimer(), 6.0, false, function CW_Up)
    endif
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1400.0, 0.0)
    call SetCameraPosition(0.0, -2600.0)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetPlayerTechResearched(Player(0), 'Rnsb', 1)
    call IP_Begin(16.0)
endfunction

// SCENE for input-probe.py on the map of shadow-strength.py --plain (#3188): which cell of the ground's shadow grid the
// red texel of a building's shadow texture lies on. From straight above, two buildings a stage, vertex alpha 0.
//   s1        the ground alone
//   s2..s12   two types a stage at (-512, 64) and (256, 64)
//   s13..s16  the Guard Tower and the Barracks 32, 64 and 96 units further, then moved there by script
// globals
//     unit array sa_unit
// endglobals

function SA_Unit takes integer i, integer id, real x, real y returns nothing
    set sa_unit[i] = CreateUnit(Player(0), id, x, y, 270.0)
    call SetUnitVertexColor(sa_unit[i], 255, 255, 255, 0)
    call IP_Row("UNIT " + I2S(ip_stage) + " " + GetObjectName(id) + " " + R2S(GetUnitX(sa_unit[i])) + " " + R2S(GetUnitY(sa_unit[i])))
endfunction

function SA_Pair takes integer a, integer b, real off returns nothing
    call SA_Unit(0, a, -512.0 + off, 64.0 + off)
    call SA_Unit(1, b, 256.0 + off, 64.0 + off)
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    call ClearSelection()
    call RemoveUnit(sa_unit[0])
    call RemoveUnit(sa_unit[1])
    if n == 2 then
        call SA_Pair('hbar', 'hgtw', 0.0)
    elseif n == 3 then
        call SA_Pair('hhou', 'htow', 0.0)
    elseif n == 4 then
        call SA_Pair('hcas', 'halt', 0.0)
    elseif n == 5 then
        call SA_Pair('hbla', 'hlum', 0.0)
    elseif n == 6 then
        call SA_Pair('hars', 'hvlt', 0.0)
    elseif n == 7 then
        call SA_Pair('unpl', 'uzig', 0.0)
    elseif n == 8 then
        call SA_Pair('etol', 'emow', 0.0)
    elseif n == 9 then
        call SA_Pair('edob', 'ogre', 0.0)
    elseif n == 10 then
        call SA_Pair('otrb', 'ngme', 0.0)
    elseif n == 11 then
        call SA_Pair('usep', 'uslh', 0.0)
    elseif n == 12 then
        call SA_Pair('eate', 'hgra', 0.0)
    elseif n == 13 then
        call SA_Pair('hbar', 'hgtw', 32.0)
    elseif n == 14 then
        call SA_Pair('hbar', 'hgtw', 64.0)
    elseif n == 15 then
        call SA_Pair('hbar', 'hgtw', 96.0)
    elseif n == 16 then
        call SA_Pair('hbar', 'hgtw', 0.0)
        call SetUnitX(sa_unit[0], -440.0)
        call SetUnitX(sa_unit[1], 328.0)
    endif
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 270.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ZOFFSET, 0.0, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1650.0, 0.0)
    call SetCameraPosition(0.0, 150.0)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call IP_Begin(64.0)
endfunction

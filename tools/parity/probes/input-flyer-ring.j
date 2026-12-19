// SCENE for input-probe.py on the map of flyer-ground-map.py (#3118): where the ring of a selected flyer lies. Seven
// selected units stand in a row from west to east, 256 apart, over the raised vertex (16, 8) or over the plateau.
//   s1, s2   vultures over the raised vertex, at even and at odd offsets to it
//   s3, s4   vultures over the plateau, at even and at odd offsets to its middle
//   s5       Banshees, which hover, over the raised vertex
//   s6       sentry wards (nws1), whose data gives another ring height, over the raised vertex
//   s7       Flying Machines lifted to 400 over the raised vertex
//   s8       Footmen lifted to 240 over the raised vertex
//   s9       Flying Machines lowered to 100 over the raised vertex
//   s10      Locusts (uloc), which fly at 150 with no ring height in their data, over the raised vertex
//   s11, s12 vultures and Banshees across the pool
//   s13 to s15  over flat ground at 90, 130, 170, 210, 250, 300 and 400: Flying Machines (280 by their data), Gryphon
//               Riders (240) and sentry wards
// globals
//     unit array fr_unit
//     real array fr_height
// endglobals

function FR_X takes integer vertex returns real
    return -4096.0 + vertex * 128.0
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    local integer i = 0
    local integer vx = 16
    local integer vy = 8
    local integer odd = 0
    local integer id = 'nvul'
    if n == 2 or n == 4 then
        set odd = 1
    endif
    if n == 3 or n == 4 then
        set vx = 42
        set vy = 32
    elseif n == 5 then
        set id = 'uban'
    elseif n == 6 then
        set id = 'nws1'
    elseif n == 7 or n == 9 then
        set id = 'hgyr'
    elseif n == 8 then
        set id = 'hfoo'
    elseif n == 10 then
        set id = 'uloc'
    elseif n >= 13 then
        set vx = 29
        set vy = 12
        set id = 'hgyr'
        if n == 14 then
            set id = 'hgry'
        elseif n == 15 then
            set id = 'nws1'
        endif
        set fr_height[0] = 90.0
        set fr_height[1] = 130.0
        set fr_height[2] = 170.0
        set fr_height[3] = 210.0
        set fr_height[4] = 250.0
        set fr_height[5] = 300.0
        set fr_height[6] = 400.0
    elseif n >= 11 then
        set vx = 54
        set vy = 32
        if n == 12 then
            set id = 'uban'
        endif
    endif
    call ClearSelection()
    loop
        exitwhen i > 6
        if fr_unit[i] != null then
            call RemoveUnit(fr_unit[i])
        endif
        set fr_unit[i] = CreateUnit(Player(0), id, FR_X(vx - 6 + 2 * i + odd), FR_X(vy), 270.0)
        if n == 8 then
            call UnitAddAbility(fr_unit[i], 'Amrf')
            call UnitRemoveAbility(fr_unit[i], 'Amrf')
            call SetUnitFlyHeight(fr_unit[i], 240.0, 0.0)
        elseif n == 7 then
            call SetUnitFlyHeight(fr_unit[i], 400.0, 0.0)
        elseif n == 9 then
            call SetUnitFlyHeight(fr_unit[i], 100.0, 0.0)
        elseif n >= 13 then
            call SetUnitFlyHeight(fr_unit[i], fr_height[i], 0.0)
        endif
        call SetUnitX(fr_unit[i], FR_X(vx - 6 + 2 * i + odd))
        call SetUnitY(fr_unit[i], FR_X(vy))
        call PauseUnit(fr_unit[i], true)
        call SetUnitAnimationByIndex(fr_unit[i], 0)
        call SelectUnit(fr_unit[i], true)
        set i = i + 1
    endloop
    call SetCameraField(CAMERA_FIELD_FARZ, 10000.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 340.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ZOFFSET, 200.0, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 2200.0, 0.0)
    call SetCameraPosition(FR_X(vx), FR_X(vy))
    call IP_Row("ROW " + I2S(n) + " " + R2S(GetUnitX(fr_unit[0])) + " " + R2S(GetUnitY(fr_unit[0])) + " " + R2S(GetUnitFlyHeight(fr_unit[0])))
endfunction

function Probe_Start takes nothing returns nothing
    local rect w = GetWorldBounds()
    call IP_Clean()
    call SetCameraBounds(GetRectMinX(w), GetRectMinY(w), GetRectMinX(w), GetRectMaxY(w), GetRectMaxX(w), GetRectMaxY(w), GetRectMaxX(w), GetRectMinY(w))
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call IP_Begin(60.0)
endfunction

// SCENE for input-probe.py on the map of flyer-ground-map.py (#3118): which ground a flyer stands on. Seventeen vultures
// hang in a row from west to east, 128 apart, and the camera looks at them level from the south, so the height of each
// one's life bar is its own height, in one scale for the whole picture.
//   s1 to s17   rows through the raised vertex (16, 8) of the map and 8 cells to both sides of it, south to north
//   s18 to s20  rows through the vertices (17, 24), (18, 40) and (19, 56)
//   s21, s22    across the plateau, at its middle and at its south end
//   s23         s9 again with Footmen lifted to the vultures' height
//   s24, s25    s9 again with Banshees, which hover, and with Footmen on the ground
//   s26, s27    s9 with the row half a cell further east, and half a cell further north
//   s28 to s32  rows through the vertex (29, 41) and 1 and 2 cells to both sides of it, south to north
//   s33 to s35  across the pool at its middle: vultures, Banshees, and a row 3 cells south of its edge
//   s36, s37    across the pool with edges at odd vertices: vultures and Banshees
//   s38, s39    across the dry ground whose vertices keep a water level above it: vultures and Banshees
//   s40 to s42  s37 with the row a quarter, a half and three quarters of a cell further east
// globals
//     unit array fg_unit
// endglobals

function FG_X takes integer vertex returns real
    return -4096.0 + vertex * 128.0
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    local integer i = 0
    local integer vx = 16
    local integer vy = n - 1
    local integer id = 'nvul'
    local real ox = 0.0
    local real oy = 0.0
    if n >= 18 and n <= 20 then
        set vx = n - 1
        set vy = 8 + 16 * (n - 17)
    elseif n == 21 then
        set vx = 42
        set vy = 32
    elseif n == 22 then
        set vx = 42
        set vy = 8
    elseif n == 23 then
        set vy = 8
        set id = 'hfoo'
    elseif n == 24 then
        set vy = 8
        set id = 'uban'
    elseif n == 25 then
        set vy = 8
        set id = 'hfoo'
    elseif n == 26 then
        set vy = 8
        set ox = 64.0
    elseif n == 27 then
        set vy = 8
        set oy = 64.0
    elseif n >= 28 and n <= 32 then
        set vx = 29
        set vy = 39 + n - 28
    elseif n == 33 or n == 34 then
        set vx = 54
        set vy = 32
        if n == 34 then
            set id = 'uban'
        endif
    elseif n == 35 then
        set vx = 54
        set vy = 21
    elseif n == 36 or n == 37 or n >= 40 then
        set vx = 54
        set vy = 52
    elseif n == 38 or n == 39 then
        set vx = 29
        set vy = 24
    endif
    if n == 37 or n >= 39 then
        set id = 'uban'
    endif
    if n >= 40 then
        set ox = 32.0 * (n - 39)
    endif
    loop
        exitwhen i > 16
        if fg_unit[i] != null then
            call RemoveUnit(fg_unit[i])
        endif
        set fg_unit[i] = CreateUnit(Player(0), id, FG_X(vx - 8 + i) + ox, FG_X(vy) + oy, 270.0)
        if n == 23 then
            call UnitAddAbility(fg_unit[i], 'Amrf')
            call UnitRemoveAbility(fg_unit[i], 'Amrf')
            call SetUnitFlyHeight(fg_unit[i], 240.0, 0.0)
        endif
        call SetUnitX(fg_unit[i], FG_X(vx - 8 + i) + ox)
        call SetUnitY(fg_unit[i], FG_X(vy) + oy)
        call PauseUnit(fg_unit[i], true)
        call SetUnitAnimationByIndex(fg_unit[i], 0)
        set i = i + 1
    endloop
    call SetCameraField(CAMERA_FIELD_FARZ, 10000.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 350.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ZOFFSET, 300.0, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 2600.0, 0.0)
    call SetCameraPosition(FG_X(vx), FG_X(vy))
    call IP_Row("ROW " + I2S(n) + " " + R2S(GetUnitX(fg_unit[0])) + " " + R2S(GetUnitY(fg_unit[0])) + " " + R2S(GetUnitX(fg_unit[16])))
endfunction

function Probe_Start takes nothing returns nothing
    local rect w = GetWorldBounds()
    call IP_Clean()
    call SetCameraBounds(GetRectMinX(w), GetRectMinY(w), GetRectMinX(w), GetRectMaxY(w), GetRectMaxX(w), GetRectMaxY(w), GetRectMaxX(w), GetRectMinY(w))
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call IP_Begin(160.0)
endfunction

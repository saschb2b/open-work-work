// SCENE for input-probe.py on the map of water-depths.py (#3130): the ground, the rings and the shadows under water of
// ten depths. Odd stages look at the five shallow plates, even ones at the five deep plates.
//   s1, s2    from straight above, the water made invisible: the tint of the ground alone
//   s3, s4    the same with the water
//   s5, s6    selected Footmen on every plate of both rows, from the usual camera
//   s7, s8    selected Banshees, which hover
//   s9, s10   vultures (nvul), which fly, not selected
//   s11, s12  the Footmen of s5 and s6 with the water made invisible
//   s13, s14  selected Transport Ships (hbot), whose data lays the ring on the water
//   s15, s16  selected Footmen and vultures down the beach, half a cell lower from one to the next
// globals
//     unit array wd_unit
// endglobals

function WD_X takes real vertex returns real
    return -4096.0 + vertex * 128.0
endfunction

function WD_Units takes integer id, boolean select returns nothing
    local integer i = 0
    local real y
    loop
        exitwhen i > 19
        set y = WD_X(35.0)
        if i > 9 then
            set y = WD_X(28.0)
        endif
        if wd_unit[i] != null then
            call RemoveUnit(wd_unit[i])
        endif
        if id != 0 then
            set wd_unit[i] = CreateUnit(Player(0), id, WD_X(11.0 + 4.0 * ModuloInteger(i, 10)), y, 270.0)
            call SetUnitX(wd_unit[i], WD_X(11.0 + 4.0 * ModuloInteger(i, 10)))
            call SetUnitY(wd_unit[i], y)
            call PauseUnit(wd_unit[i], true)
            call SetUnitAnimationByIndex(wd_unit[i], 0)
            // A selection holds twelve, so it takes the five plates in the picture.
            if select and (ModuloInteger(i, 10) < 5) == (ModuloInteger(ip_stage, 2) == 1) then
                call SelectUnit(wd_unit[i], true)
            endif
        endif
        set i = i + 1
    endloop
endfunction

function WD_Beach takes integer id returns nothing
    local integer i = 0
    call WD_Units(0, false)
    loop
        exitwhen i > 10
        set wd_unit[i] = CreateUnit(Player(0), id, WD_X(14.0 + i), WD_X(20.5 - 0.5 * i), 270.0)
        call SetUnitX(wd_unit[i], WD_X(14.0 + i))
        call SetUnitY(wd_unit[i], WD_X(20.5 - 0.5 * i))
        call PauseUnit(wd_unit[i], true)
        call SetUnitAnimationByIndex(wd_unit[i], 0)
        call SelectUnit(wd_unit[i], true)
        set i = i + 1
    endloop
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    local real x = 19.0
    local real y = 31.0
    local real distance = 3000.0
    local real aoa = 304.0
    if ModuloInteger(n, 2) == 0 then
        set x = 39.0
    endif
    call ClearSelection()
    if n == 5 or n == 6 or n == 11 or n == 12 then
        call WD_Units('hfoo', true)
    elseif n == 7 or n == 8 then
        call WD_Units('uban', true)
    elseif n == 9 or n == 10 then
        call WD_Units('nvul', false)
    elseif n == 13 or n == 14 then
        call WD_Units('hbot', true)
    elseif n == 15 then
        call WD_Beach('hfoo')
    elseif n == 16 then
        call WD_Beach('nvul')
    else
        call WD_Units(0, false)
        set aoa = 270.0
    endif
    if n >= 15 then
        set x = 19.0
        set y = 17.0
        set distance = 1800.0
    endif
    if n <= 2 or n == 11 or n == 12 then
        call SetWaterBaseColor(255, 255, 255, 0)
    else
        call SetWaterBaseColor(255, 255, 255, 255)
    endif
    call SetCameraField(CAMERA_FIELD_FARZ, 10000.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, aoa, 0.0)
    call SetCameraField(CAMERA_FIELD_ZOFFSET, 0.0, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, distance, 0.0)
    call SetCameraPosition(WD_X(x), WD_X(y))
    call IP_Row("ROW " + I2S(n) + " " + R2S(GetCameraTargetPositionX()) + " " + R2S(GetCameraTargetPositionY()))
endfunction

function Probe_Start takes nothing returns nothing
    local rect w = GetWorldBounds()
    call IP_Clean()
    call SetCameraBounds(GetRectMinX(w), GetRectMinY(w), GetRectMinX(w), GetRectMaxY(w), GetRectMaxX(w), GetRectMaxY(w), GetRectMaxX(w), GetRectMinY(w))
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call IP_Begin(65.0)
endfunction

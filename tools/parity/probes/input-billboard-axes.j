// SCENE for input-probe.py on the map of billboard-axes.py (#3145): crosses on bones that turn to the camera, wholly or
// about one axis. Five kinds of bone from west to east (FLAGS there) and thirteen rows from north to south (ROWS there) in
// three fields of five, five and three.
//   s1   first field            s2   second field
//   s3   s1 with the camera 700 further east, so each cross stands elsewhere on the screen
//   s4   s1 from straight above
//   s5   s1 with the camera turned by 50 degrees
//   s6   s2 with the camera turned by 50 degrees
//   s7   s1 from low: 340 degrees
//   s8   s2 with the camera 700 further east
//   s9   third field            s10  s9 with the camera turned by 50 degrees
// globals
//     boolean bb_made = false
// endglobals

function Scene_Stage takes nothing returns nothing
    local integer r = 0
    local integer c
    local real y
    local effect e
    if not bb_made then
        set bb_made = true
        loop
            exitwhen r > 12
            set c = 0
            loop
                exitwhen c > 4
                set y = (2 - ModuloInteger(r, 5)) * 220.0
                if r > 9 then
                    set y = y + 2500.0
                elseif r > 4 then
                    set y = y - 2500.0
                endif
                set e = AddSpecialEffect("bb" + I2S(r) + "_" + I2S(c) + ".mdx", (c - 2) * 260.0, y)
                if r == 8 then
                    call BlzSetSpecialEffectYaw(e, 0.9)
                elseif r == 9 then
                    call BlzSetSpecialEffectOrientation(e, 0.9, 0.5, 0.3)
                endif
                set c = c + 1
            endloop
            set r = r + 1
        endloop
    endif
    call SetTimeOfDay(12.0)
    call SetCameraField(CAMERA_FIELD_FARZ, 10000.0, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1650.0, 0.0)
    if ip_stage == 4 then
        call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 270.0, 0.0)
    elseif ip_stage == 7 then
        call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 340.0, 0.0)
    else
        call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 304.0, 0.0)
    endif
    if ip_stage == 5 or ip_stage == 6 or ip_stage == 10 then
        call SetCameraField(CAMERA_FIELD_ROTATION, 140.0, 0.0)
    else
        call SetCameraField(CAMERA_FIELD_ROTATION, 90.0, 0.0)
    endif
    set y = 0.0
    if ip_stage == 2 or ip_stage == 6 or ip_stage == 8 then
        set y = -2500.0
    elseif ip_stage > 8 then
        set y = 2500.0
    endif
    if ip_stage == 3 or ip_stage == 8 then
        call SetCameraPosition(700.0, y)
    else
        call SetCameraPosition(0.0, y)
    endif
    call IP_Row("stage " + I2S(ip_stage))
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call IP_Begin(45.0)
endfunction

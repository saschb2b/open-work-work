// SCENE for input-probe.py on the second map of splat-water.py (#3152): the rows of TIMED there, on dry land from west to
// east. They begin together, so the first, which goes through its pictures once, is the clock of the others.
// globals
//     integer st_count = 9
// endglobals

function Scene_Stage takes nothing returns nothing
    local integer n = 0
    call SetCameraField(CAMERA_FIELD_FARZ, 10000.0, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1600.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 270.0, 0.0)
    call SetCameraPosition(0.0, 1800.0)
    loop
        exitwhen n == st_count
        call AddSpecialEffect("sw_t" + I2S(n) + ".mdx", -680.0 + 170.0 * n, 1800.0)
        set n = n + 1
    endloop
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call IP_Begin(40.0)
endfunction

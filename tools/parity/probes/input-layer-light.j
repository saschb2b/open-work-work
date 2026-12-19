// SCENE for input-probe.py on the map of layer-light.py (#3105): squares of every filter mode, shaded and unshaded, with
// normals every way and on billboarded bones, seen from straight above. Seven modes from north to south, eight kinds from
// west to east (KINDS there).
//   s1   effects at noon          s2   effects at midnight
//   s3   effects at 6 o'clock
//   s4   s1 from the camera's usual angle
//   s5   s2 from there
//   s6   the second field, squares of other scales (SCALED, SCALES, PAIRS and CROWDS there), at midnight
//   s7   the second field at noon
//   s8   the third field, squares in meshes of several groups (GROUPS, SCALES and TWOS there), at midnight
// globals
//     boolean ll_made = false
//     real array ll_scale
//     effect ll_effect
// endglobals

function Scene_Stage takes nothing returns nothing
    local integer m = 0
    local integer k
    if not ll_made then
        set ll_made = true
        loop
            exitwhen m > 6
            set k = 0
            loop
                exitwhen k > 7
                call AddSpecialEffect("under.mdx", (k - 3.5) * 160.0, (3 - m) * 160.0)
                call AddSpecialEffect("ll" + I2S(m) + "_" + I2S(k) + ".mdx", (k - 3.5) * 160.0, (3 - m) * 160.0)
                set k = k + 1
            endloop
            set m = m + 1
        endloop
        set ll_scale[0] = 0.25
        set ll_scale[1] = 0.5
        set ll_scale[2] = 1.0
        set ll_scale[3] = 1.5
        set ll_scale[4] = 2.0
        set ll_scale[5] = 4.0
        set ll_scale[6] = 1.0
        set ll_scale[7] = 1.0
        set m = 0
        loop
            exitwhen m > 6
            set k = 0
            loop
                exitwhen k > 9
                set ll_effect = AddSpecialEffect("ls" + I2S(m) + "_" + I2S(k) + ".mdx", (k - 3.5) * 160.0, (3 - m) * 160.0 - 2000.0)
                if m == 3 and k < 8 then
                    call BlzSetSpecialEffectScale(ll_effect, ll_scale[k])
                endif
                set ll_effect = AddSpecialEffect("lg" + I2S(m) + "_" + I2S(k) + ".mdx", (k - 3.5) * 160.0, (3 - m) * 160.0 + 2000.0)
                if k == 8 and m == 3 then
                    call BlzSetSpecialEffectScale(ll_effect, 0.5)
                elseif k == 8 and m == 4 then
                    call BlzSetSpecialEffectScale(ll_effect, 4.0)
                endif
                set k = k + 1
            endloop
            set m = m + 1
        endloop
    endif
    if ip_stage == 1 or ip_stage == 4 or ip_stage == 7 then
        call SetTimeOfDay(12.0)
    elseif ip_stage == 2 or ip_stage == 5 or ip_stage == 6 or ip_stage == 8 then
        call SetTimeOfDay(0.0)
    else
        call SetTimeOfDay(6.0)
    endif
    call SetCameraField(CAMERA_FIELD_FARZ, 10000.0, 0.0)
    if ip_stage == 4 or ip_stage == 5 then
        call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 304.0, 0.0)
    else
        call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 270.0, 0.0)
    endif
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 2000.0, 0.0)
    if ip_stage < 6 then
        call SetCameraPosition(0.0, 0.0)
    elseif ip_stage == 8 then
        call SetCameraPosition(0.0, 2000.0)
    else
        call SetCameraPosition(0.0, -2000.0)
    endif
    call IP_Row("TOD " + R2S(GetFloatGameState(GAME_STATE_TIME_OF_DAY)))
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call IP_Begin(40.0)
endfunction

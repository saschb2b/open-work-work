// SCENE for input-probe.py on (4)LostTemple (#3130): shallow water in front of cliffs, where the ground and the cliff
// meshes below the surface show whether the depth colours them.
//   s1, s2  from the usual camera, the water made invisible and shown
//   s3, s4  from straight above
// globals
// endglobals

function Scene_Stage takes nothing returns nothing
    local real aoa = 304.0
    if ip_stage >= 3 then
        set aoa = 270.0
    endif
    if ModuloInteger(ip_stage, 2) == 1 then
        call SetWaterBaseColor(255, 255, 255, 0)
    else
        call SetWaterBaseColor(255, 255, 255, 255)
    endif
    call SetCameraField(CAMERA_FIELD_FARZ, 10000.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, aoa, 0.0)
    call SetCameraField(CAMERA_FIELD_ZOFFSET, 0.0, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 2500.0, 0.0)
    call SetCameraPosition(3300.0, -6000.0)
    call IP_Row("ROW " + I2S(ip_stage) + " " + R2S(GetCameraTargetPositionX()) + " " + R2S(GetCameraTargetPositionY()))
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call IP_Begin(20.0)
endfunction

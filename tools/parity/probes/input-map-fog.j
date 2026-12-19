// SCENE for input-probe.py on the maps of map-fog.py (#3131): the fog a map starts in, over flat ground seen from above.
//   s1  as the map starts, from 2500     s2  without fog     s3  after ResetTerrainFog
//   s4  green fog of the script          s5  after ResetTerrainFog     s6  the same from 4000
function Scene_Stage takes nothing returns nothing
    if ip_stage == 2 then
        call SetTerrainFogEx(0, 90000.0, 100000.0, 0.0, 0.0, 0.0, 0.0)
    elseif ip_stage == 3 or ip_stage == 5 then
        call ResetTerrainFog()
    elseif ip_stage == 4 then
        call SetTerrainFogEx(0, 1000.0, 3000.0, 0.5, 0.0, 1.0, 0.0)
    endif
    call SetCameraField(CAMERA_FIELD_FARZ, 10000.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 270.0, 0.0)
    if ip_stage == 6 then
        call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 4000.0, 0.0)
    else
        call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 2500.0, 0.0)
    endif
    call SetCameraPosition(0.0, 0.0)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call SuspendTimeOfDay(true)
    call SetTimeOfDay(12.0)
    call FogEnable(false)
    call FogMaskEnable(false)
    call IP_Begin(40.0)
endfunction

// SCENE for input-probe.py on the map of shadow-strength.py --plain (#3188): are the shadows of trees, gates and other
// destructables in the ground's shadow grid too. From straight above.
//   s1  two Summer trees side by side, whose shadows overlap, one alone, a city tree and the Dalaran building
//   s2  a gate of each of the four directions
//   s3  the four walls, a barrel and an Egg Sack
// globals
//     destructable array st_thing
// endglobals

function ST_Put takes integer i, integer id, real x, real y returns nothing
    if st_thing[i] != null then
        call RemoveDestructable(st_thing[i])
    endif
    set st_thing[i] = CreateDestructable(id, x, y, 270.0, 1.0, 0)
    call IP_Row("THING " + I2S(ip_stage) + " " + GetObjectName(id) + " " + R2S(GetDestructableX(st_thing[i])) + " " + R2S(GetDestructableY(st_thing[i])))
endfunction

function Scene_Stage takes nothing returns nothing
    if ip_stage == 1 then
        call ST_Put(0, 'LTlt', -576.0, 64.0)
        call ST_Put(1, 'LTlt', -512.0, 64.0)
        call ST_Put(2, 'LTlt', -192.0, 64.0)
        call ST_Put(3, 'YTct', 64.0, 64.0)
        call ST_Put(4, 'XTbd', 448.0, 64.0)
    elseif ip_stage == 2 then
        call ST_Put(0, 'LTg1', -512.0, 384.0)
        call ST_Put(1, 'LTg2', 128.0, 384.0)
        call ST_Put(2, 'LTg3', -512.0, -64.0)
        call ST_Put(3, 'LTg4', 128.0, -64.0)
        call RemoveDestructable(st_thing[4])
    elseif ip_stage == 3 then
        call ST_Put(0, 'LTw0', -512.0, 320.0)
        call ST_Put(1, 'LTw1', 0.0, 320.0)
        call ST_Put(2, 'LTw2', 448.0, 320.0)
        call ST_Put(3, 'LTw3', -512.0, 0.0)
        call ST_Put(4, 'LTbr', 0.0, 0.0)
        call ST_Put(5, 'DTes', 448.0, 0.0)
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
    call IP_Begin(14.0)
endfunction

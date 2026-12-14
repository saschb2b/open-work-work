// #1305: which camera field values 1.29.2 caps, and where. Sets each field through SetCameraField, reads it back
// with GetCameraField 1 s later, then does the same through a camerasetup (CameraSetupGetField before applying,
// GetCameraField after CameraSetupApply). camera-caps.txt holds one line per probe: field, value, then what each read
// gives. Results: docs/games/warcraft-3/camera-zoom.md.
//   maptool -script new.w3x -data War3.mpq -data War3x.mpq -j camera-field-caps.j -save caps.w3x
//   tools/oww.py retail caps.w3x --result camera-caps.txt --timeout 200 --fullscreen --size 800x600
globals
    integer step = 0
    string array LINE
    camerafield array F
    string array N
    real array V
    integer count = 0
    camerasetup setup
endglobals
function Add takes camerafield f, string n, real v returns nothing
    set F[count] = f
    set N[count] = n
    set V[count] = v
    set count = count + 1
endfunction
function R takes real v returns string
    return R2S(v)
endfunction
function Step takes nothing returns nothing
    local integer i = step / 2
    local integer k = 0
    if i >= count then
        call PreloadGenClear()
        call PreloadGenStart()
        loop
            exitwhen k >= count
            call Preload(LINE[k])
            set k = k + 1
        endloop
        call PreloadGenEnd("camera-caps.txt")
        set step = -1000
        return
    endif
    if step < 0 then
        return
    endif
    if step - i * 2 == 0 then
        call SetCameraField(F[i], V[i], 0)
    else
        set LINE[i] = N[i] + " " + R(V[i]) + " get " + R(GetCameraField(F[i]))
        set setup = CreateCameraSetup()
        call CameraSetupSetField(setup, F[i], V[i], 0)
        set LINE[i] = LINE[i] + " setup " + R(CameraSetupGetField(setup, F[i]))
        call CameraSetupApply(setup, false, false)
        set LINE[i] = LINE[i] + " applied " + R(GetCameraField(F[i]))
    endif
    set step = step + 1
endfunction
function config takes nothing returns nothing
    call SetMapName("camera field caps")
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction
function main takes nothing returns nothing
    call InitBlizzard()
    call Add(CAMERA_FIELD_TARGET_DISTANCE, "dist", 12000)
    call Add(CAMERA_FIELD_TARGET_DISTANCE, "dist", 10001)
    call Add(CAMERA_FIELD_TARGET_DISTANCE, "dist", 9999)
    call Add(CAMERA_FIELD_TARGET_DISTANCE, "dist", 50)
    call Add(CAMERA_FIELD_TARGET_DISTANCE, "dist", -100)
    call Add(CAMERA_FIELD_FARZ, "farz", 100000)
    call Add(CAMERA_FIELD_FARZ, "farz", 10)
    call Add(CAMERA_FIELD_FIELD_OF_VIEW, "fov", 170)
    call Add(CAMERA_FIELD_FIELD_OF_VIEW, "fov", 5)
    call Add(CAMERA_FIELD_ANGLE_OF_ATTACK, "aoa", 400)
    call Add(CAMERA_FIELD_ANGLE_OF_ATTACK, "aoa", 304)
    call Add(CAMERA_FIELD_ANGLE_OF_ATTACK, "aoa", 200)
    call Add(CAMERA_FIELD_FIELD_OF_VIEW, "fov", 70)
    call Add(CAMERA_FIELD_ROTATION, "rot", 90)
    call Add(CAMERA_FIELD_ROLL, "roll", 30)
    call Add(CAMERA_FIELD_ZOFFSET, "zoff", 100000)
    call Add(CAMERA_FIELD_ZOFFSET, "zoff", -100000)
    call Add(CAMERA_FIELD_TARGET_DISTANCE, "dist", 1650)
    call TimerStart(CreateTimer(), 0.5, true, function Step)
endfunction

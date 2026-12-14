// #1265: the playable short/long ratio at which 1.29.2 stops drawing the minimap's MinimapColorBorder edge lines. On
// `maptool -newmap`'s 64x64 map (camera margins 512 512 256 256) SetCameraBounds moves the minimap area with it, the
// margins kept, so the area is (r-l+1024) x (t-b+512). Every 3 s the area is 9216 wide and RATIO[step] of that high.
//   maptool -script new.w3x -data War3.mpq -data War3x.mpq -j minimap-edge-cutoff.j -save cutoff.w3x
//   STEP_SHOTS=DIR STEP_READY=cutoff-ready.txt STEP_SECONDS=3 STEP_COUNT=12 tools/oww.py retail cutoff.w3x
//     --result cutoff.txt --fullscreen --size 800x600 --driver "python3 tools/parity/probes/step-shots-driver.py"
// Count the pixels of exactly (60,60,70) per minimap row. Results: docs/games/warcraft-3/minimap-playable-area.md.
globals
    integer step = 0
    real array RATIO
    string log = ""
endglobals
function Mark takes string file, string line returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload(line)
    call PreloadGenEnd(file)
endfunction
function Step takes nothing returns nothing
    local real h
    if step < 12 then
        set h = (9216 * RATIO[step] - 512) / 2
        call SetCameraBounds(-4096, -h, 4096, h, -4096, h, 4096, -h)
        call SetCameraPosition(0, 0)
        set log = log + " " + I2S(R2I(GetCameraBoundMaxY()))
        if step == 0 then
            call Mark("cutoff-ready.txt", "ready")
        endif
    else
        call Mark("cutoff.txt", "maxy" + log)
    endif
    set step = step + 1
endfunction
function config takes nothing returns nothing
    call SetMapName("minimap edge cutoff")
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
    // the camera bounds World Editor writes for `maptool -newmap`'s 64x64 map (margins 6 6 4 8)
    call SetCameraBounds(-3328.0 + GetCameraMargin(CAMERA_MARGIN_LEFT), -3584.0 + GetCameraMargin(CAMERA_MARGIN_BOTTOM), 3328.0 - GetCameraMargin(CAMERA_MARGIN_RIGHT), 3072.0 - GetCameraMargin(CAMERA_MARGIN_TOP), -3328.0 + GetCameraMargin(CAMERA_MARGIN_LEFT), 3072.0 - GetCameraMargin(CAMERA_MARGIN_TOP), 3328.0 - GetCameraMargin(CAMERA_MARGIN_RIGHT), -3584.0 + GetCameraMargin(CAMERA_MARGIN_BOTTOM))
    call InitBlizzard()
    set RATIO[0] = 0.944
    set RATIO[1] = 0.946
    set RATIO[2] = 0.948
    set RATIO[3] = 0.949
    set RATIO[4] = 0.950
    set RATIO[5] = 0.951
    set RATIO[6] = 0.952
    set RATIO[7] = 0.953
    set RATIO[8] = 0.954
    set RATIO[9] = 0.956
    set RATIO[10] = 0.929
    set RATIO[11] = 0.96
    call TimerStart(CreateTimer(), 3, true, function Step)
endfunction

// #1206: where 1.29.2 draws a clipped minimap camera outline, on `maptool -newmap`'s square 64x64 map. Every 3 s the
// camera goes to the next of: the centre; the camera bounds' left, right, bottom and top edge (middle of the other
// axis); the same four after SetCameraBounds to the whole world; a view 12000 away at (0,0) and (-1500,800); 30000
// away at the same two (1.29.2 caps both at 10000). edges.txt lists the last steps' targets and distances.
//   maptool -script new.w3x -data War3.mpq -data War3x.mpq -j outline-edges.j -save outline-edges.w3x
//   STEP_SHOTS=DIR STEP_READY=edges-ready.txt STEP_SECONDS=3 STEP_COUNT=13 tools/oww.py retail outline-edges.w3x
//     --result edges.txt --fullscreen --size 800x600 --driver "python3 tools/parity/probes/step-shots-driver.py"
// The minimap picture is columns 9..148, rows 455..593. Results: docs/games/warcraft-3/alerts-and-minimap-pings.md.
globals
    integer step = 0
    real cx
    real cy
    string log = ""
endglobals
function Mark takes string file, string line returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload(line)
    call PreloadGenEnd(file)
endfunction
function Step takes nothing returns nothing
    local real l = GetCameraBoundMinX()
    local real r = GetCameraBoundMaxX()
    local real b = GetCameraBoundMinY()
    local real t = GetCameraBoundMaxY()
    local rect w = GetWorldBounds()
    if step == 5 then
        call SetCameraBounds(GetRectMinX(w), GetRectMinY(w), GetRectMaxX(w), GetRectMaxY(w), GetRectMinX(w), GetRectMaxY(w), GetRectMaxX(w), GetRectMinY(w))
        set l = GetCameraBoundMinX()
        set r = GetCameraBoundMaxX()
        set b = GetCameraBoundMinY()
        set t = GetCameraBoundMaxY()
    endif
    set cx = (l + r) / 2
    set cy = (b + t) / 2
    if step == 0 then
        call SetCameraPosition(cx, cy)
        call Mark("edges-ready.txt", "ready")
    elseif step == 1 or step == 5 then
        call SetCameraPosition(l, cy)
    elseif step == 2 or step == 6 then
        call SetCameraPosition(r, cy)
    elseif step == 3 or step == 7 then
        call SetCameraPosition(cx, b)
    elseif step == 4 or step == 8 then
        call SetCameraPosition(cx, t)
    elseif step == 9 then
        // a view wider than the whole picture: at the centre, then off it
        call SetCameraField(CAMERA_FIELD_FARZ, 100000, 0)
        call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 12000, 0)
        call SetCameraPosition(0, 0)
    elseif step == 10 then
        call SetCameraPosition(-1500, 800)
    elseif step == 11 then
        // far wider than the picture: at the centre, then off it
        call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 30000, 0)
        call SetCameraPosition(0, 0)
    elseif step == 12 then
        call SetCameraPosition(-1500, 800)
    else
        call Mark("edges.txt", "bounds " + R2S(l) + " " + R2S(b) + " " + R2S(r) + " " + R2S(t) + log)
    endif
    if step > 9 then
        set log = log + " | " + I2S(step - 1) + ": " + I2S(R2I(GetCameraTargetPositionX())) + " " + I2S(R2I(GetCameraTargetPositionY())) + " " + I2S(R2I(GetCameraField(CAMERA_FIELD_TARGET_DISTANCE)))
    endif
    set step = step + 1
endfunction
function config takes nothing returns nothing
    call SetMapName("outline edges")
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
    call TimerStart(CreateTimer(), 3, true, function Step)
endfunction

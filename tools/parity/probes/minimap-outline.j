// #1141 on (4)Borderlands.w3m. Capture every three seconds after outline-ready.txt.
// The original camera bounds and four Barracks stay fixed.
globals
    integer step = 0
endglobals

function Next takes nothing returns nothing
    set step = step + 1
    if step == 1 then
        call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE,825,0)
    elseif step == 2 then
        call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE,2475,0)
    elseif step == 3 then
        call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE,1650,0)
        call SetCameraField(CAMERA_FIELD_ROTATION,45,0)
    elseif step == 4 then
        call SetCameraField(CAMERA_FIELD_ROTATION,0,0)
    elseif step == 5 then
        call SetCameraField(CAMERA_FIELD_ROTATION,90,0)
        call SetCameraField(CAMERA_FIELD_FIELD_OF_VIEW,40,0)
    elseif step == 6 then
        call SetCameraField(CAMERA_FIELD_FIELD_OF_VIEW,100,0)
    elseif step == 7 then
        call SetCameraField(CAMERA_FIELD_FIELD_OF_VIEW,70,0)
        call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK,320,0)
    elseif step == 8 then
        call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK,285,0)
    else
        call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK,304,0)
        call PanCameraToTimed(1800,1800,0)
        call DestroyTimer(GetExpiredTimer())
    endif
endfunction

function main takes nothing returns nothing
    call SetCameraBounds(-3968,-4224,3968,4224,-3968,4224,3968,-4224)
    call InitBlizzard()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY,12)
    call SuspendTimeOfDay(true)
    call CreateUnit(Player(1),'hbar',1800,1800,270)
    call CreateUnit(Player(1),'hbar',-1800,1800,270)
    call CreateUnit(Player(1),'hbar',-1800,-1200,270)
    call CreateUnit(Player(1),'hbar',1800,-1200,270)
    call SetFogStateRect(Player(0),FOG_OF_WAR_VISIBLE,Rect(-2200,-1600,2200,2200),false)
    call PanCameraToTimed(0,0,0)
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload("ready")
    call PreloadGenEnd("outline-ready.txt")
    call TimerStart(CreateTimer(),3,true,function Next)
endfunction

function config takes nothing returns nothing
    call SetPlayers(2)
    call SetTeams(2)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0,1800,1800)
    call DefineStartLocation(1,-1800,1800)
    call SetPlayerStartLocation(Player(0),0)
    call SetPlayerStartLocation(Player(1),1)
    call SetPlayerColor(Player(0),ConvertPlayerColor(0))
    call SetPlayerColor(Player(1),ConvertPlayerColor(1))
    call SetPlayerRacePreference(Player(0),RACE_PREF_HUMAN)
    call SetPlayerRacePreference(Player(1),RACE_PREF_HUMAN)
    call SetPlayerController(Player(0),MAP_CONTROL_USER)
    call SetPlayerController(Player(1),MAP_CONTROL_COMPUTER)
    call SetPlayerTeam(Player(0),0)
    call SetPlayerTeam(Player(1),1)
    call SetPlayerSlotAvailable(Player(0),MAP_CONTROL_USER)
    call SetPlayerSlotAvailable(Player(1),MAP_CONTROL_COMPUTER)
endfunction

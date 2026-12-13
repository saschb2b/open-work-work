// #1106 on (4)Borderlands.w3m. Capture at 1.5, 4.5, 7.5 and 10.5 seconds after bounds-ready.txt.
// Same two Barracks, camera target and revealed square. Only the camera limits change.
globals
    integer step = 0
endglobals

function Bounds takes real x, real y, real w, real h returns nothing
    call SetCameraBounds(x,y,x+w,y+h,x,y+h,x+w,y)
endfunction

function Next takes nothing returns nothing
    set step = step + 1
    if step == 1 then
        call Bounds(-6000,-6000,12000,12000)
    elseif step == 2 then
        call Bounds(-2400,-1600,6400,4000)
    else
        call Bounds(-3968,-4224,7936,8448)
        call DestroyTimer(GetExpiredTimer())
    endif
endfunction

function main takes nothing returns nothing
    call Bounds(-3968,-4224,7936,8448)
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
    call PreloadGenEnd("bounds-ready.txt")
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

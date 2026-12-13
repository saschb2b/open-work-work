// #1108, (4)Borderlands.w3m. One stationary enemy Barracks. Capture every three seconds after ready.
globals
    integer step = 0
    rect field
endglobals

function Next takes nothing returns nothing
    set step = step + 1
    if step == 1 then
        call FogMaskEnable(false)
    elseif step == 2 then
        call FogMaskEnable(true)
        call SetFogStateRect(Player(0),FOG_OF_WAR_FOGGED,field,false)
    elseif step == 3 then
        call SetFogStateRect(Player(0),FOG_OF_WAR_VISIBLE,field,false)
    elseif step == 4 then
        call SetFogStateRect(Player(0),FOG_OF_WAR_FOGGED,field,false)
    elseif step == 5 then
        call SetFogStateRect(Player(0),FOG_OF_WAR_MASKED,field,false)
    elseif step == 6 then
        call SetFogStateRect(Player(0),FOG_OF_WAR_FOGGED,field,false)
    else
        call DestroyTimer(GetExpiredTimer())
    endif
endfunction

function main takes nothing returns nothing
    call SetCameraBounds(-3968,-4224,3968,4224,-3968,4224,3968,-4224)
    call InitBlizzard()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY,12)
    call SuspendTimeOfDay(true)
    call CreateUnit(Player(1),'hbar',1800,1800,270)
    set field = Rect(256,256,3456,3456)
    call PanCameraToTimed(1800,1800,0)
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload("ready")
    call PreloadGenEnd("unseen-ready.txt")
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

// #1096, packed onto (4)Borderlands.w3m. Player 6, absent from the map's player list, shares its sight
// with Player 0. DotA 6.83c creates and immediately destroys a visible rectangle for each base owner.
// The two enemy Barracks belong to a listed and an absent player. Camps use the classic slot and the constant.
globals
    string first = ""
endglobals

function State takes real x, real y returns string
    if IsVisibleToPlayer(x,y,Player(0)) then
        return "visible"
    elseif IsFoggedToPlayer(x,y,Player(0)) then
        return "fogged"
    endif
    return "masked"
endfunction

function Report takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload("PR hostile " + I2S(PLAYER_NEUTRAL_AGGRESSIVE))
    call Preload("PR " + first + " settled " + State(1800,1800) + " radius " + State(0,4800))
    call PreloadGenEnd("minimap-ready.txt")
endfunction

function main takes nothing returns nothing
    local fogmodifier m
    call SetCameraBounds(-6000,-6000,-6000,6000,6000,6000,6000,-6000)
    call InitBlizzard()
    call SetCreepCampFilterState(true)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY,12)
    call SuspendTimeOfDay(true)
    call SetPlayerAlliance(Player(6),Player(0),ALLIANCE_SHARED_VISION,true)
    call CreateUnit(Player(7),'hbar',1800,1800,270)
    call CreateUnit(Player(1),'hbar',-1800,1800,270)
    call CreateUnit(Player(6),'hbar',-4800,-4800,270)
    call CreateUnitAtLoc(Player(12),'nwlt',Location(2600,-2400),0)
    call CreateUnitAtLoc(Player(12),'nwlt',Location(2640,-2400),0)
    call CreateUnitAtLoc(Player(PLAYER_NEUTRAL_AGGRESSIVE),'nwlt',Location(0,0),0)
    call PanCameraToTimed(1800,1800,0)
    set first = "before " + State(1800,1800)
    set m = CreateFogModifierRect(Player(6),FOG_OF_WAR_VISIBLE,Rect(-4000,-4000,4000,4000),true,true)
    set first = first + " create " + State(1800,1800)
    call DestroyFogModifier(m)
    set first = first + " destroy " + State(1800,1800)
    call DestroyFogModifier(CreateFogModifierRadiusLoc(Player(0),FOG_OF_WAR_VISIBLE,Location(0,4800),500,false,false))
    call TimerStart(CreateTimer(),2,false,function Report)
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

// #1096: camp discs and the mine marker on `maptool -newmap` maps (64, 96 or 128 tiles): a weak, a middle and a tough
// camp and a gold mine, made in main, out of Player 0's sight. disc-ready.txt is written 4 s in, disc.txt 7 s in.
//   maptool -script new.w3x -data War3.mpq -data War3x.mpq -j camp-discs.j -save discs.w3x
//   STEP_SHOTS=DIR STEP_READY=disc-ready.txt STEP_SECONDS=0.2 STEP_COUNT=13 tools/oww.py retail discs.w3x
//     --result disc.txt --fullscreen --size 800x600 --driver "python3 tools/parity/probes/step-shots-driver.py"
// Results: docs/games/warcraft-3/minimap-markers.md (sizes, the pulse).
function Ready takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload("ready")
    call PreloadGenEnd("disc-ready.txt")
endfunction
function Done takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload("DISC done "+R2S(GetCameraBoundMinX())+" "+R2S(GetCameraBoundMaxX()))
    call PreloadGenEnd("disc.txt")
endfunction
function Start takes nothing returns nothing
    call SetCameraPosition(-1400,-1400)
    call TimerStart(CreateTimer(),3,false,function Ready)
    call TimerStart(CreateTimer(),6,false,function Done)
endfunction
function main takes nothing returns nothing
    local rect w = GetWorldBounds()
    local player h = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    local real l = GetRectMinX(w)+GetCameraMargin(CAMERA_MARGIN_LEFT)
    local real r = GetRectMaxX(w)-GetCameraMargin(CAMERA_MARGIN_RIGHT)
    local real b = GetRectMinY(w)+GetCameraMargin(CAMERA_MARGIN_BOTTOM)
    local real t = GetRectMaxY(w)-GetCameraMargin(CAMERA_MARGIN_TOP)
    call SetCameraBounds(l,b,r,t,l,t,r,b)
    call CreateUnit(h,'ngno',1200,1200,0)
    call CreateUnit(h,'nogm',-1200,1200,0)
    call CreateUnit(h,'nogm',-1200,1300,0)
    call CreateUnit(h,'nbal',1200,-1200,0)
    call CreateUnit(h,'nbal',1300,-1200,0)
    call CreateUnit(h,'nbal',1200,-1300,0)
    call CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE),'ngol',0,1400,0)
    call InitBlizzard()
    call TimerStart(CreateTimer(),1,false,function Start)
endfunction
function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, -1400.0, -1400.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction

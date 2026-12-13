// #1096 camp tier boundary. A: 3 Doom Guards made in main. B: the same from a 0 s timer. C: a Gnoll in main and two
// Doom Guards from a 1 s timer. E: 2 Doom Guards and a Gnoll in main, the Doom Guards killed at 6.5 s.
// 1.29.2: A red, B green, C green, E orange before and after.
// Pack onto a 64-tile `maptool -newmap` map: maptool -script new.w3x -data War3.mpq -data War3x.mpq
// -j camp-tier.j -save camp-tier.w3x. Run with STEP_SHOTS=DIR STEP_READY=tier-ready.txt STEP_SECONDS=3
// STEP_COUNT=2 tools/oww.py retail camp-tier.w3x --result tier.txt --size 800x600
// --driver "python3 tools/parity/probes/step-shots-driver.py"; the minimap is (0,440)-(160,600).
globals
    unit array E
endglobals
function Ready takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload("ready")
    call PreloadGenEnd("tier-ready.txt")
endfunction
function Kill takes nothing returns nothing
    call KillUnit(E[0])
    call KillUnit(E[1])
endfunction
function Done takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload("TIER done")
    call PreloadGenEnd("tier.txt")
endfunction
function ZeroB takes nothing returns nothing
    local player h = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    call CreateUnit(h,'nbal',0,2000,0)
    call CreateUnit(h,'nbal',100,2000,0)
    call CreateUnit(h,'nbal',0,2100,0)
endfunction
function Start takes nothing returns nothing
    local player h = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    call CreateUnit(h,'nbal',2000,2000,0)
    call CreateUnit(h,'nbal',2100,2000,0)
    call SetCameraPosition(-1400,-1400)
    call TimerStart(CreateTimer(),3,false,function Ready)
    call TimerStart(CreateTimer(),5.5,false,function Kill)
    call TimerStart(CreateTimer(),9,false,function Done)
endfunction
function main takes nothing returns nothing
    local rect w = GetWorldBounds()
    local player h = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    local real l = GetRectMinX(w)+GetCameraMargin(CAMERA_MARGIN_LEFT)
    local real r = GetRectMaxX(w)-GetCameraMargin(CAMERA_MARGIN_RIGHT)
    local real b = GetRectMinY(w)+GetCameraMargin(CAMERA_MARGIN_BOTTOM)
    local real t = GetRectMaxY(w)-GetCameraMargin(CAMERA_MARGIN_TOP)
    call SetCameraBounds(l,b,r,t,l,t,r,b)
    call CreateUnit(h,'nbal',-2000,2000,0)
    call CreateUnit(h,'nbal',-1900,2000,0)
    call CreateUnit(h,'nbal',-2000,2100,0)
    call CreateUnit(h,'ngno',2000,2100,0)
    set E[0] = CreateUnit(h,'nbal',2000,0,0)
    set E[1] = CreateUnit(h,'nbal',2100,0,0)
    call CreateUnit(h,'ngno',2000,100,0)
    call InitBlizzard()
    call TimerStart(CreateTimer(),0,false,function ZeroB)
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

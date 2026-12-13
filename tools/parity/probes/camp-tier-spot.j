// #1096: does a later camp take a remembered disc's rank or spot? X (-2000,2000): 3 Doom Guards made and removed
// in main, 3 more at 1 s. Y (0,2000): a Gnoll made and removed in main, 3 Doom Guards at 1 s. W (2000,2000):
// 3 Doom Guards made in main and killed at 0.5 s, a Gnoll at 1.5 s. 1.29.2: red under green, green, red under green.
// Pack onto a 64-tile `maptool -newmap` map: maptool -script new.w3x -data War3.mpq -data War3x.mpq
// -j camp-tier-spot.j -save camp-tier-spot.w3x. Run with STEP_SHOTS=DIR STEP_READY=tier-ready.txt STEP_SECONDS=3
// STEP_COUNT=2 tools/oww.py retail camp-tier-spot.w3x --result tier.txt --size 800x600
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
    call KillUnit(E[2])
endfunction
function Late takes nothing returns nothing
    local player h = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    call CreateUnit(h,'nbal',-2000,2000,0)
    call CreateUnit(h,'nbal',-1900,2000,0)
    call CreateUnit(h,'nbal',-2000,2100,0)
    call CreateUnit(h,'nbal',0,2000,0)
    call CreateUnit(h,'nbal',100,2000,0)
    call CreateUnit(h,'nbal',0,2100,0)
endfunction
function LateW takes nothing returns nothing
    local player h = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    call CreateUnit(h,'ngno',2000,2000,0)
endfunction
function Done takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload("TIER done")
    call PreloadGenEnd("tier.txt")
endfunction
function Start takes nothing returns nothing
    call SetCameraPosition(-1400,-1400)
    call TimerStart(CreateTimer(),3,false,function Ready)
    call TimerStart(CreateTimer(),8,false,function Done)
endfunction
function main takes nothing returns nothing
    local rect w = GetWorldBounds()
    local player h = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    local real l = GetRectMinX(w)+GetCameraMargin(CAMERA_MARGIN_LEFT)
    local real r = GetRectMaxX(w)-GetCameraMargin(CAMERA_MARGIN_RIGHT)
    local real b = GetRectMinY(w)+GetCameraMargin(CAMERA_MARGIN_BOTTOM)
    local real t = GetRectMaxY(w)-GetCameraMargin(CAMERA_MARGIN_TOP)
    call SetCameraBounds(l,b,r,t,l,t,r,b)
    call RemoveUnit(CreateUnit(h,'nbal',-2000,2000,0))
    call RemoveUnit(CreateUnit(h,'nbal',-1900,2000,0))
    call RemoveUnit(CreateUnit(h,'nbal',-2000,2100,0))
    call RemoveUnit(CreateUnit(h,'ngno',0,2000,0))
    set E[0] = CreateUnit(h,'nbal',2000,2000,0)
    set E[1] = CreateUnit(h,'nbal',2100,2000,0)
    set E[2] = CreateUnit(h,'nbal',2000,2100,0)
    call InitBlizzard()
    call TimerStart(CreateTimer(),0.5,false,function Kill)
    call TimerStart(CreateTimer(),1,false,function Late)
    call TimerStart(CreateTimer(),1.5,false,function LateW)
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

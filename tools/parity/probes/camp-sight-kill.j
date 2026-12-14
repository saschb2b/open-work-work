// #1096: does killing creeps in sight lower a camp's rank on the minimap, and does fog dim mines and neutral
// buildings? Camps S (seen, at (2000,0)) and U (unseen, at (-2000,0)) are each 2 Doom Guards and a Gnoll made in main:
// orange; each has a gold mine 400 below and a Goblin Merchant 400 above. A VISIBLE fog modifier over S starts at 1 s;
// both camps' Doom Guards die at 5.5 s; the modifier is removed at 8.5 s, leaving S fogged. Shots every 3 s from 3 s:
// before the kill, after it in sight, then twice fogged. Pack onto a 64-tile `maptool -newmap` map: maptool -script new.w3x -data War3.mpq -data War3x.mpq
// -j camp-sight-kill.j -save sight-kill.w3x. Run with STEP_SHOTS=DIR STEP_READY=sight-ready.txt STEP_SECONDS=3
// STEP_COUNT=4 tools/oww.py retail sight-kill.w3x --result sight.txt --fullscreen --size 800x600
// --driver "python3 tools/parity/probes/step-shots-driver.py"; the minimap is (0,440)-(160,600).
globals
    unit array E
    fogmodifier seen
endglobals
function Mark takes string file, string line returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload(line)
    call PreloadGenEnd(file)
endfunction
function Ready takes nothing returns nothing
    call Mark("sight-ready.txt", "ready")
endfunction
function Kill takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= 4
        call KillUnit(E[i])
        set i = i + 1
    endloop
endfunction
function Unsee takes nothing returns nothing
    call DestroyFogModifier(seen)
endfunction
function Done takes nothing returns nothing
    call Mark("sight.txt", "SIGHT done")
endfunction
function Start takes nothing returns nothing
    set seen = CreateFogModifierRadius(Player(0), FOG_OF_WAR_VISIBLE, 2050, 50, 600, true, false)
    call FogModifierStart(seen)
    call SetCameraPosition(-1400,-1400)
    call TimerStart(CreateTimer(),2,false,function Ready)
    call TimerStart(CreateTimer(),4.5,false,function Kill)
    call TimerStart(CreateTimer(),7.5,false,function Unsee)
    call TimerStart(CreateTimer(),14,false,function Done)
endfunction
function main takes nothing returns nothing
    local rect w = GetWorldBounds()
    local player h = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    local real l = GetRectMinX(w)+GetCameraMargin(CAMERA_MARGIN_LEFT)
    local real r = GetRectMaxX(w)-GetCameraMargin(CAMERA_MARGIN_RIGHT)
    local real b = GetRectMinY(w)+GetCameraMargin(CAMERA_MARGIN_BOTTOM)
    local real t = GetRectMaxY(w)-GetCameraMargin(CAMERA_MARGIN_TOP)
    call SetCameraBounds(l,b,r,t,l,t,r,b)
    set E[0] = CreateUnit(h,'nbal',2000,0,0)
    set E[1] = CreateUnit(h,'nbal',2100,0,0)
    call CreateUnit(h,'ngno',2000,100,0)
    set E[2] = CreateUnit(h,'nbal',-2000,0,0)
    set E[3] = CreateUnit(h,'nbal',-1900,0,0)
    call CreateUnit(h,'ngno',-2000,100,0)
    set h = Player(PLAYER_NEUTRAL_PASSIVE)
    call CreateUnit(h,'ngol',2000,-400,0)
    call CreateUnit(h,'ngme',2000,400,0)
    call CreateUnit(h,'ngol',-2000,-400,0)
    call CreateUnit(h,'ngme',-2000,400,0)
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

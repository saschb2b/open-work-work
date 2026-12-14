// #1353: how does 1.29.2 draw gold mines and neutral buildings on BootyBay's minimap, whose war3map.w3i sets 0x0010
// (masked areas partially visible)? Main makes, all as the map does, Neutral Passive's six mines and its two neutral
// buildings ('ngad' at (-320,256), 'nmoo' at (-256,-2240)), and the map's creep camps beside four of the mines and both
// buildings (paused, Neutral Hostile). The two start mines have no camp. Player 1 sees only around its start. Shots
// every 3 s from 1 s: never seen (2.5 s); a VISIBLE fog modifier over the whole map from 4 s (5.5 s); the modifier
// removed at 7 s, leaving everything explored and fogged (8.5 s and 11.5 s). With STEP_SECONDS=0.29 STEP_COUNT=9 the
// shots instead sample the camp discs' 2 s pulse over never-seen ground.
// Pack: maptool -script "(2)BootyBay.w3m" -data War3.mpq -data War3x.mpq -j booty-minimap.j -save booty.w3m. Run with
// STEP_SHOTS=DIR STEP_READY=booty-ready.txt STEP_SECONDS=3 STEP_COUNT=4 STEP_CONTINUE=400,535 tools/oww.py retail
// booty.w3m --result booty.txt --fullscreen --size 800x600 --driver "python3 tools/parity/probes/step-shots-driver.py";
// the minimap is (0,440)-(160,600).
globals
    fogmodifier all
endglobals

function Mark takes string file, string line returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload(line)
    call PreloadGenEnd(file)
endfunction

function Ready takes nothing returns nothing
    call Mark("booty-ready.txt", "ready")
endfunction

function Reveal takes nothing returns nothing
    set all = CreateFogModifierRect(Player(0), FOG_OF_WAR_VISIBLE, GetWorldBounds(), true, false)
    call FogModifierStart(all)
endfunction

function Unreveal takes nothing returns nothing
    call FogModifierStop(all)
    call DestroyFogModifier(all)
endfunction

function Creep takes integer id, real x, real y returns nothing
    call PauseUnit(CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), id, x, y, 270.0), true)
endfunction

function Camps takes nothing returns nothing
    call Creep('nftt', -4717.3, -389.5)
    call Creep('nfsp', -4627.5, -249.4)
    call Creep('nftb', -4437.3, -486.5)
    call Creep('nftb', -4964.7, -472.0)
    call Creep('nfsp', -4877.9, -243.5)
    call Creep('nfsp', 3886.2, -518.7)
    call Creep('nftb', 4129.5, -336.7)
    call Creep('nfsp', 3871.8, -768.9)
    call Creep('nftb', 4097.2, -863.3)
    call Creep('nftt', 4023.1, -613.3)
    call Creep('nggr', -2967.2, 2003.0)
    call Creep('ngns', -3027.2, 1728.3)
    call Creep('ngns', -3145.0, 2239.4)
    call Creep('ngns', 3599.4, 2077.1)
    call Creep('nggr', 3389.1, 2173.5)
    call Creep('ngns', 3420.8, 2474.1)
    call Creep('nogl', -291.1, 1.3)
    call Creep('nogr', -514.1, 14.0)
    call Creep('nogr', -130.3, 11.9)
    call Creep('nftk', -263.4, -2508.8)
    call Creep('nftr', -438.9, -2488.1)
    call Creep('nftr', -73.5, -2507.4)
    call Creep('nftb', -520.7, -2265.8)
    call Creep('nftb', 28.7, -2310.5)
endfunction

function Start takes nothing returns nothing
    call SetCameraPosition(-8384.0, 1792.0)
    call TimerStart(CreateTimer(), 1.0, false, function Ready)
    call TimerStart(CreateTimer(), 4.0, false, function Reveal)
    call TimerStart(CreateTimer(), 7.0, false, function Unreveal)
endfunction

function main takes nothing returns nothing
    local player p = Player(PLAYER_NEUTRAL_PASSIVE)
    call SetCameraBounds(-10240.0 + GetCameraMargin(CAMERA_MARGIN_LEFT), -5376.0 + GetCameraMargin(CAMERA_MARGIN_BOTTOM), 10240.0 - GetCameraMargin(CAMERA_MARGIN_RIGHT), 3840.0 - GetCameraMargin(CAMERA_MARGIN_TOP), -10240.0 + GetCameraMargin(CAMERA_MARGIN_LEFT), 3840.0 - GetCameraMargin(CAMERA_MARGIN_TOP), 10240.0 - GetCameraMargin(CAMERA_MARGIN_RIGHT), -5376.0 + GetCameraMargin(CAMERA_MARGIN_BOTTOM))
    call SetDayNightModels("Environment\\DNC\\DNCLordaeron\\DNCLordaeronTerrain\\DNCLordaeronTerrain.mdl", "Environment\\DNC\\DNCLordaeron\\DNCLordaeronUnit\\DNCLordaeronUnit.mdl")
    call CreateUnit(p, 'ngad', -320.0, 256.0, 270.0)
    call CreateUnit(p, 'nmoo', -256.0, -2240.0, 270.0)
    call CreateUnit(p, 'ngol', 3584.0, -640.0, 270.0)
    call CreateUnit(p, 'ngol', -4736.0, 0.0, 270.0)
    call CreateUnit(p, 'ngol', -3328.0, 1920.0, 270.0)
    call CreateUnit(p, 'ngol', 3712.0, 2432.0, 270.0)
    call CreateUnit(p, 'ngol', -7936.0, 2432.0, 270.0)
    call CreateUnit(p, 'ngol', 9216.0, 2048.0, 270.0)
    call Camps()
    call CreateUnit(Player(0), 'htow', -8384.0, 1792.0, 270.0)
    call InitBlizzard()
    call TimerStart(CreateTimer(), 0.0, false, function Start)
endfunction

function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, -8384.0, 1792.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction

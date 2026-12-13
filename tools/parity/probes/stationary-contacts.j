// #1187. maptool -newmap, then -objects -obj ushd.ucol=0 -obj ushd.uabi=
// No SetCameraBounds. Sample the seven stationary Shades and the initial camera limits.
globals
    unit array shades
endglobals

function Sample takes nothing returns nothing
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload("area "+R2S(GetRectMinX(bj_mapInitialPlayableArea))+" "+R2S(GetRectMinY(bj_mapInitialPlayableArea))+" "+R2S(GetRectMaxX(bj_mapInitialPlayableArea))+" "+R2S(GetRectMaxY(bj_mapInitialPlayableArea)))
    call Preload("camera "+R2S(GetCameraBoundMinX())+" "+R2S(GetCameraBoundMinY())+" "+R2S(GetCameraBoundMaxX())+" "+R2S(GetCameraBoundMaxY()))
    call Preload("margin "+R2S(GetCameraMargin(0))+" "+R2S(GetCameraMargin(1))+" "+R2S(GetCameraMargin(2))+" "+R2S(GetCameraMargin(3)))
    loop
        exitwhen i > 6
        call Preload("unit "+R2S(GetUnitX(shades[i]))+" "+R2S(GetUnitY(shades[i])))
        set i = i+1
    endloop
    call PreloadGenEnd("stationary.txt")
endfunction

function Start takes nothing returns nothing
    local integer i = -3
    call SetCameraPosition(0,0)
    loop
        exitwhen i > 3
        set shades[i+3] = CreateUnit(Player(0),'ushd',128*i,64*i,0)
        set i = i+1
    endloop
    call TimerStart(CreateTimer(),6,false,function Sample)
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call FogEnable(false)
    call FogMaskEnable(false)
    call TimerStart(CreateTimer(), 2.0, false, function Start)
endfunction

function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, -2048.0, 2048.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_UNDEAD)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction

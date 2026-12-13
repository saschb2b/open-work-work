//===========================================================================
// PROBE (issue #969): do walking units of collision 0 and no Ghost block each other? The map sets the Shade's
// collision to 0 and clears its abilities (maptool -obj ushd.ucol=0 -obj ushd.uabi=), as Wintermaul DV 4 does.
// Scenes, each on its own row of the map, every walker ordered "move" by IssuePointOrder; a Shade is the edited one
// unless it says Footman:
//   A (y=0): a Shade stands at (512,0); another walks from (0,0) to (1024,0).
//   B0, B16, B20, B24, B28, B32, B48 (y=-320 to -2240): two Shades walk head-on between x=0 and x=1024, the
//     west-bound one's line 0 to 48 north of the east-bound one's.
//   F (y=320): a Shade stands at (512,320); a Footman walks from (0,320) to (1024,320).
//   P (y=640): a Footman stands at (512,640); a Shade walks from (0,640) to (1024,640).
//   O (y=960): a Shade slowed to 150 walks from (256,960), a Shade from (0,960) behind it, both to (1024,960).
//   Q (y=1280): a Footman and a Shade walk head-on, the Footman east-bound.
//   X (y=1600): a Shade walks east from (256,1600); another walks north from (512,1344) to (512,2112): they cross.
//   C (y=1920 + 640): 10 Shades made on (0,2560) walk to (2048,2560).
//   D (y=-2560): 35 Shades made on (0,-2560), one Wintermaul spawn, walk to (2560,-2560).
// Rows "PW <scene> <who> t=.. x=.. y=.. a=.. o=..", every 0.1 s for pairs and centered, 0.5 s for C and D, then
// "PW bounds ..". The result is in crowd.txt and docs/games/warcraft-3/unit-placement-cells.md.
//===========================================================================
globals
    // Set true for the 35 walkers alone, approaching the camera centre from the west (#969).
    boolean centered = false
    timer clock = null
    unit array units
    string array names
    integer count = 0
    integer pairs = 0
    integer ticks = 0
endglobals

function Now takes nothing returns string
    return R2SW(TimerGetElapsed(clock), 1, 2)
endfunction

function Tick takes nothing returns nothing
    local integer i = 0
    local integer last = pairs
    if centered or ModuloInteger(ticks, 5) == 0 then
        set last = count
    endif
    loop
        exitwhen i >= last
        call Preload("PW " + names[i] + " t=" + Now() + " x=" + R2SW(GetUnitX(units[i]), 1, 1) + " y=" + R2SW(GetUnitY(units[i]), 1, 1) + " a=" + R2SW(GetUnitFacing(units[i]), 1, 1) + " o=" + I2S(GetUnitCurrentOrder(units[i])))
        set i = i + 1
    endloop
    set ticks = ticks + 1
    if ticks > 250 then
        call Preload("PW bounds " + R2S(GetRectMinX(bj_mapInitialPlayableArea)) + " " + R2S(GetRectMaxX(bj_mapInitialPlayableArea)) + " " + R2S(GetRectMinY(bj_mapInitialPlayableArea)) + " " + R2S(GetRectMaxY(bj_mapInitialPlayableArea)))
        call PreloadGenEnd("crowd.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Make takes integer id, string what, real x, real y, real tx, real ty returns unit
    local unit u = CreateUnit(Player(0), id, x, y, 0.0)
    set units[count] = u
    set names[count] = what
    set count = count + 1
    if tx != x or ty != y then
        call IssuePointOrder(u, "move", tx, ty)
    endif
    return u
endfunction

function HeadOn takes string what, real y, real off returns nothing
    call Make('ushd', what + " east", 0.0, y, 1024.0, y)
    call Make('ushd', what + " west", 1024.0, y + off, 0.0, y + off)
endfunction

function Many takes string what, integer n, real x, real y, real tx returns nothing
    local integer i = 0
    loop
        exitwhen i >= n
        call Make('ushd', what + " " + I2S(i), x, y, tx, y)
        set i = i + 1
    endloop
endfunction

function AllScenes takes nothing returns nothing
    call Make('ushd', "A stand", 512.0, 0.0, 512.0, 0.0)
    call Make('ushd', "A walk", 0.0, 0.0, 1024.0, 0.0)
    call HeadOn("B0", -320.0, 0.0)
    call HeadOn("B16", -640.0, 16.0)
    call HeadOn("B20", -960.0, 20.0)
    call HeadOn("B24", -1280.0, 24.0)
    call HeadOn("B28", -1600.0, 28.0)
    call HeadOn("B32", -1920.0, 32.0)
    call HeadOn("B48", -2240.0, 48.0)
    call Make('ushd', "F stand", 512.0, 320.0, 512.0, 320.0)
    call Make('hfoo', "F walk", 0.0, 320.0, 1024.0, 320.0)
    call Make('hfoo', "P stand", 512.0, 640.0, 512.0, 640.0)
    call Make('ushd', "P walk", 0.0, 640.0, 1024.0, 640.0)
    call SetUnitMoveSpeed(Make('ushd', "O slow", 256.0, 960.0, 1024.0, 960.0), 150.0)
    call Make('ushd', "O fast", 0.0, 960.0, 1024.0, 960.0)
    call Make('hfoo', "Q east", 0.0, 1280.0, 1024.0, 1280.0)
    call Make('ushd', "Q west", 1024.0, 1280.0, 0.0, 1280.0)
    call Make('ushd', "X east", 256.0, 1600.0, 1024.0, 1600.0)
    call Make('ushd', "X north", 512.0, 1344.0, 512.0, 2112.0)
    set pairs = count
    call Many("C", 10, 0.0, 2560.0, 2048.0)
    call Many("D", 35, 0.0, -2560.0, 2560.0)
endfunction

function Start takes nothing returns nothing
    if centered then
        call SetCameraPosition(0., 0.)
        call Many("D", 35, -2560., 0., 0.)
    else
        call AllScenes()
    endif
    call Tick()
    call TimerStart(CreateTimer(), 0.1, true, function Tick)
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    set clock = CreateTimer()
    call TimerStart(clock, 1000.0, false, null)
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

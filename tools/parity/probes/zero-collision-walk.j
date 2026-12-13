//===========================================================================
// PROBE (issue #703): do units with collision 0 made on one point walk as one stack? The map sets the Shade's
// collision to 0 (maptool -obj ushd.ucol=0); the stock Shade has Ghost, so CreateUnit leaves them all on the point
// (zero-collision-cells.j). docs/games/warcraft-3/unit-placement-cells.md has the results.
// Batches of 10 Shades from (0, y) to (2048, y): G by one GroupPointOrder "move" (y=0), I by IssuePointOrder "move"
// to each (y=-1024), K by IssuePointOrder "attack" to each (y=1024); H, 10 stock Ghouls by one GroupPointOrder
// (y=-2048), as a control. Rows "PW <batch> <n> t=.. x=.. y=.." every 0.5 s for 5 s. The result is in walk.txt.
//===========================================================================
globals
    timer clock = null
    unit array units
    string array names
    integer count = 0
    integer ticks = 0
endglobals

function Now takes nothing returns string
    return R2SW(TimerGetElapsed(clock), 1, 2)
endfunction

function Tick takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= count
        call Preload("PW " + names[i] + " t=" + Now() + " x=" + R2SW(GetUnitX(units[i]), 1, 2) + " y=" + R2SW(GetUnitY(units[i]), 1, 2))
        set i = i + 1
    endloop
    set ticks = ticks + 1
    if ticks > 10 then
        call PreloadGenEnd("walk.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Batch takes integer id, real y, string what, string order returns group
    local group g = CreateGroup()
    local unit u
    local integer i = 0
    loop
        exitwhen i >= 10
        set u = CreateUnit(Player(0), id, 0.0, y, 0.0)
        set units[count] = u
        set names[count] = what + " " + I2S(i)
        set count = count + 1
        call GroupAddUnit(g, u)
        if order != "" then
            call IssuePointOrder(u, order, 2048.0, y)
        endif
        set i = i + 1
    endloop
    return g
endfunction

function Start takes nothing returns nothing
    call GroupPointOrder(Batch('ushd', 0.0, "G", ""), "move", 2048.0, 0.0)
    call Batch('ushd', -1024.0, "I", "move")
    call Batch('ushd', 1024.0, "K", "attack")
    call GroupPointOrder(Batch('ugho', -2048.0, "H", ""), "move", 2048.0, -2048.0)
    call Tick()
    call TimerStart(CreateTimer(), 0.5, true, function Tick)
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

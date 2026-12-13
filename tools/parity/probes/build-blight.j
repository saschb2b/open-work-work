//===========================================================================
// PROBE (issue #768): whether a Necropolis an Acolyte starts building blights its ground at once or only when done.
// An Acolyte is ordered to build a Necropolis on unblighted ground; its construct-start event writes a row, and then a
// row every 0.04 s whenever it differs, for 10 s. Each row is "PR <what> t=<game s> +x=.. -x=.. +y=.. -y=.. d=..":
// along each ray from the site's point, the first distance (16 steps up to 1200) that is not blighted, -1 when the
// point itself is not; d is the +x+y diagonal. At 14 s the probe writes build-blight.txt. Pack it into a flat map
// maptool -newmap made; the commands are in docs/games/warcraft-3/blight.md#measured-in-1292.
//===========================================================================
globals
    timer clock = null
    unit site = null
    string last = ""
endglobals

function Edge takes real x, real y, real dx, real dy returns integer
    local integer d = 0
    if not IsPointBlighted(x, y) then
        return -1
    endif
    loop
        set d = d + 16
        exitwhen d > 1200
        if not IsPointBlighted(x + dx * d, y + dy * d) then
            return d
        endif
    endloop
    return 9999
endfunction

function Rays takes real x, real y returns string
    local string s = " +x=" + I2S(Edge(x, y, 1.0, 0.0)) + " -x=" + I2S(Edge(x, y, -1.0, 0.0))
    set s = s + " +y=" + I2S(Edge(x, y, 0.0, 1.0)) + " -y=" + I2S(Edge(x, y, 0.0, -1.0))
    return s + " d=" + I2S(Edge(x, y, 0.70710678, 0.70710678))
endfunction

function Now takes nothing returns string
    return R2SW(TimerGetElapsed(clock), 1, 2)
endfunction

function Tick takes nothing returns nothing
    local string s
    if site == null then
        return
    endif
    set s = Rays(GetUnitX(site), GetUnitY(site))
    if s != last then
        call Preload("PR site t=" + Now() + s)
        set last = s
    endif
endfunction

function OnStart takes nothing returns nothing
    set site = GetConstructingStructure()
    set last = Rays(GetUnitX(site), GetUnitY(site))
    call Preload("PR start t=" + Now() + " at=" + R2S(GetUnitX(site)) + "," + R2S(GetUnitY(site)) + last)
    call TimerStart(CreateTimer(), 0.04, true, function Tick)
endfunction

function Order takes nothing returns nothing
    local unit aco = CreateUnit(Player(0), 'uaco', 512.0, 512.0, 0.0)
    call Preload("PR ground t=" + Now() + Rays(1024.0, 1024.0))
    call Preload("PR order ok=" + I2S(IntegerTertiaryOp(IssueBuildOrderById(aco, 'unpl', 1024.0, 1024.0), 1, 0)))
endfunction

function Done takes nothing returns nothing
    if site == null then
        call Preload("PR site none")
    endif
    call PreloadGenEnd("build-blight.txt")
endfunction

function main takes nothing returns nothing
    local trigger t = CreateTrigger()
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    set clock = CreateTimer()
    call TimerStart(clock, 1000.0, false, null)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_CONSTRUCT_START, null)
    call TriggerAddAction(t, function OnStart)
    call TimerStart(CreateTimer(), 1.0, false, function Order)
    call TimerStart(CreateTimer(), 14.0, false, function Done)
endfunction

function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_UNDEAD)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction

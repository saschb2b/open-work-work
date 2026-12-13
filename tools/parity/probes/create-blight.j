//===========================================================================
// PROBE (issue #768): the Blight a structure made by CreateUnit lays, in the frame it is made and as it grows. A
// Ziggurat (Abgs: 64 every 0.08 s up to 768), a Necropolis and a Haunted Gold Mine (Abgl: up to 960) are made and
// kept; a second Ziggurat is made and removed at once. Each row is "PR <site> t=<game s> +x=.. -x=.. +y=.. -y=.. d=..":
// along each ray from the unit's own point, the first distance (16 steps up to 1200) that is not blighted, -1 when
// the point itself is not; d is the +x+y diagonal. Rows come in the creating frame (t=now), every 0.04 s to 1.4 s and
// at 3 s; at 4 s the probe writes create-blight.txt. Pack it into a flat map maptool -newmap made; the commands are
// in docs/games/warcraft-3/blight.md#measured-in-1292.
//===========================================================================
globals
    timer clock = null
    unit zig = null
    unit necro = null
    unit mine = null
    real gx = 0.0
    real gy = 0.0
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

function Rays takes string site, real x, real y, string when returns nothing
    local string s = "PR " + site + " t=" + when
    set s = s + " +x=" + I2S(Edge(x, y, 1.0, 0.0)) + " -x=" + I2S(Edge(x, y, -1.0, 0.0))
    set s = s + " +y=" + I2S(Edge(x, y, 0.0, 1.0)) + " -y=" + I2S(Edge(x, y, 0.0, -1.0))
    set s = s + " d=" + I2S(Edge(x, y, 0.70710678, 0.70710678))
    call Preload(s)
endfunction

function All takes string when returns nothing
    call Rays("zig", GetUnitX(zig), GetUnitY(zig), when)
    call Rays("necro", GetUnitX(necro), GetUnitY(necro), when)
    call Rays("mine", GetUnitX(mine), GetUnitY(mine), when)
    call Rays("gone", gx, gy, when)
endfunction

function Tick takes nothing returns nothing
    call All(R2SW(TimerGetElapsed(clock), 1, 2))
    if TimerGetElapsed(clock) > 1.39 then
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Late takes nothing returns nothing
    call All(R2SW(TimerGetElapsed(clock), 1, 2))
endfunction

function Done takes nothing returns nothing
    call PreloadGenEnd("create-blight.txt")
endfunction

function Start takes nothing returns nothing
    local unit u
    set clock = CreateTimer()
    call TimerStart(clock, 1000.0, false, null)
    set zig = CreateUnit(Player(0), 'uzig', -2048.0, 1536.0, 270.0)
    set necro = CreateUnit(Player(0), 'unpl', 1536.0, 1280.0, 270.0)
    set mine = CreateUnit(Player(0), 'ugol', 1536.0, -1792.0, 270.0)
    set u = CreateUnit(Player(0), 'uzig', -2048.0, -1792.0, 270.0)
    set gx = GetUnitX(u)
    set gy = GetUnitY(u)
    call Preload("PR made zig=" + R2S(GetUnitX(zig)) + "," + R2S(GetUnitY(zig)) + " necro=" + R2S(GetUnitX(necro)) + "," + R2S(GetUnitY(necro)) + " mine=" + R2S(GetUnitX(mine)) + "," + R2S(GetUnitY(mine)) + " gone=" + R2S(gx) + "," + R2S(gy))
    call Rays("gone-before-remove", gx, gy, "now")
    call RemoveUnit(u)
    call All("now")
    call TimerStart(CreateTimer(), 0.04, true, function Tick)
    call TimerStart(CreateTimer(), 3.0, false, function Late)
    call TimerStart(CreateTimer(), 4.0, false, function Done)
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call Rays("ground", -2048.0, 1536.0, "before")
    call TimerStart(CreateTimer(), 1.0, false, function Start)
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

//===========================================================================
// PROBE (issue #984): when a structure with Blight Dispel (Abli with DataB 0: Abds on the Farm and Lumber Mill, Abdl
// on the Town Hall) made by CreateUnit on Blight takes its first step. SetBlight lays a disc of radius 1024 round each
// of four sites; then a Lumber Mill, a Farm and a Town Hall are made and kept, and a second Lumber Mill is made and
// removed at once. Each row is "PR <site> t=<game s> +x=.. -x=.. +y=.. -y=.. d=..": along each ray from the unit's
// own point, the first distance (16 steps up to 1200) that is blighted, -1 when the point itself is; d is the +x+y
// diagonal. Rows come in the creating frame (t=now), every 0.04 s to 1.4 s and at 3, 6 and 10 s; at 11 s the probe
// writes create-dispel.txt. Pack it into a flat map maptool -newmap made; the commands are in
// docs/games/warcraft-3/blight.md#measured-in-1292.
//===========================================================================
globals
    timer clock = null
    unit mill = null
    unit farm = null
    unit hall = null
    real gx = 0.0
    real gy = 0.0
endglobals

function Hole takes real x, real y, real dx, real dy returns integer
    local integer d = 0
    if IsPointBlighted(x, y) then
        return -1
    endif
    loop
        set d = d + 16
        exitwhen d > 1200
        if IsPointBlighted(x + dx * d, y + dy * d) then
            return d
        endif
    endloop
    return 9999
endfunction

function Rays takes string site, real x, real y, string when returns nothing
    local string s = "PR " + site + " t=" + when
    set s = s + " +x=" + I2S(Hole(x, y, 1.0, 0.0)) + " -x=" + I2S(Hole(x, y, -1.0, 0.0))
    set s = s + " +y=" + I2S(Hole(x, y, 0.0, 1.0)) + " -y=" + I2S(Hole(x, y, 0.0, -1.0))
    set s = s + " d=" + I2S(Hole(x, y, 0.70710678, 0.70710678))
    call Preload(s)
endfunction

function All takes string when returns nothing
    call Rays("mill", GetUnitX(mill), GetUnitY(mill), when)
    call Rays("farm", GetUnitX(farm), GetUnitY(farm), when)
    call Rays("hall", GetUnitX(hall), GetUnitY(hall), when)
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
    call PreloadGenEnd("create-dispel.txt")
endfunction

function Start takes nothing returns nothing
    local unit u
    set clock = CreateTimer()
    call TimerStart(clock, 1000.0, false, null)
    set mill = CreateUnit(Player(0), 'hlum', -2048.0, 1536.0, 270.0)
    set farm = CreateUnit(Player(0), 'hhou', 1536.0, 1280.0, 270.0)
    set hall = CreateUnit(Player(0), 'htow', 1536.0, -1792.0, 270.0)
    set u = CreateUnit(Player(0), 'hlum', -2048.0, -1792.0, 270.0)
    set gx = GetUnitX(u)
    set gy = GetUnitY(u)
    call Preload("PR made mill=" + R2S(GetUnitX(mill)) + "," + R2S(GetUnitY(mill)) + " farm=" + R2S(GetUnitX(farm)) + "," + R2S(GetUnitY(farm)) + " hall=" + R2S(GetUnitX(hall)) + "," + R2S(GetUnitY(hall)) + " gone=" + R2S(gx) + "," + R2S(gy))
    call Rays("gone-before-remove", gx, gy, "now")
    call RemoveUnit(u)
    call All("now")
    call TimerStart(CreateTimer(), 0.04, true, function Tick)
    call TimerStart(CreateTimer(), 3.0, false, function Late)
    call TimerStart(CreateTimer(), 6.0, false, function Late)
    call TimerStart(CreateTimer(), 10.0, false, function Late)
    call TimerStart(CreateTimer(), 11.0, false, function Done)
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call SetBlight(Player(0), -2048.0, 1536.0, 1024.0, true)
    call SetBlight(Player(0), 1536.0, 1280.0, 1024.0, true)
    call SetBlight(Player(0), 1536.0, -1792.0, 1024.0, true)
    call SetBlight(Player(0), -2048.0, -1792.0, 1024.0, true)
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
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction

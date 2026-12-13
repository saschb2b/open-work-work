//===========================================================================
// PROBE (issue #768): how SetBlight (a radius) and SetBlightPoint paint and IsPointBlighted reads, to calibrate the
// create-blight.j rows. On a flat map each site gets one call: a radius of 0 to 256 or a point, at a terrain corner
// (offset 0), 32 past one on both axes, or 64 past (a tile's centre). Each row is "PR <call> r=<radius> o=<offset>
// +x=.. -x=.. +y=.. -y=.. d=..": along each ray from the call's point, the first distance (8 steps up to 640) that is
// not blighted, -1 when the point itself is not; d is the +x+y diagonal. Writes blight-raster.txt. Pack it into a
// flat map maptool -newmap made; the commands are in docs/games/warcraft-3/blight.md#measured-in-1292.
//===========================================================================
globals
    integer site = 0
endglobals

function Edge takes real x, real y, real dx, real dy returns integer
    local integer d = 0
    if not IsPointBlighted(x, y) then
        return -1
    endif
    loop
        set d = d + 8
        exitwhen d > 640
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

// Sites on a 1024 grid: x -2560 to 2560, y -3072 to 2048; every site is a terrain corner.
function SiteX takes nothing returns real
    return -2560.0 + 1024.0 * ModuloInteger(site, 6)
endfunction
function SiteY takes nothing returns real
    return -3072.0 + 1024.0 * (site / 6)
endfunction

function Radius takes real r, real o returns nothing
    local real x = SiteX() + o
    local real y = SiteY() + o
    call SetBlight(Player(0), x, y, r, true)
    call Preload("PR radius r=" + I2S(R2I(r)) + " o=" + I2S(R2I(o)) + Rays(x, y))
    set site = site + 1
endfunction

function Point takes real o returns nothing
    local real x = SiteX() + o
    local real y = SiteY() + o
    call SetBlightPoint(Player(0), x, y, true)
    call Preload("PR point r=0 o=" + I2S(R2I(o)) + Rays(x, y))
    set site = site + 1
endfunction

function Start takes nothing returns nothing
    local real array radii
    local integer i = 0
    set radii[0] = 0.0
    set radii[1] = 32.0
    set radii[2] = 64.0
    set radii[3] = 96.0
    set radii[4] = 128.0
    set radii[5] = 192.0
    set radii[6] = 256.0
    loop
        exitwhen i > 6
        call Radius(radii[i], 0.0)
        call Radius(radii[i], 32.0)
        call Radius(radii[i], 64.0)
        set i = i + 1
    endloop
    call Point(0.0)
    call Point(32.0)
    call Point(64.0)
    call PreloadGenEnd("blight-raster.txt")
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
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

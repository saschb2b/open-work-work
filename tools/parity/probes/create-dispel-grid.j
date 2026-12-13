//===========================================================================
// PROBE (issues #984, #1029): which Blight a Blight Dispel structure (Abds, Abdl) made by CreateUnit clears, and what
// SetBlight and SetBlightPoint clear. Each scene prints rows "PR <scene> y=<cell row> <bits>": 1 where IsPointBlighted
// reads a 32-unit cell's centre blighted, 24 cells from 12 west of the site, rows 12 north to 12 south. Scenes:
//   zig, mill      a Ziggurat made and removed at (1056, 1056), then a Lumber Mill made and removed there, one frame
//   disc           SetBlight radius 640 at (-1056, -1056), then a Lumber Mill made and removed there
//   point          SetBlightPoint at (-1024, 1024), then a Lumber Mill made and removed at (-1056, 1056)
//   hall           SetBlight radius 640 at (1056, -1056), then a Town Hall made and removed there
//   off-64, off-192, point-off  SetBlight radius 640, then SetBlight radius 64 or 192 or SetBlightPoint, false
//   later          (at 1.5 s) a Lumber Mill made and removed where a Ziggurat was made and removed at 0 s
//   living         (at 1.5 s) a Farm made and removed 512 east of a Ziggurat standing since 0 s
//   living-kept    (at 3.5 s) the Blight round a Farm made at 1.5 s 512 north of that Ziggurat and kept
// Writes create-dispel-grid.txt at 4 s. Pack it into a flat map maptool -newmap made; the commands are in
// docs/games/warcraft-3/blight.md#measured-in-1292.
//===========================================================================
globals
endglobals

function Grid takes string scene, real cx, real cy returns nothing
    local integer tx0 = R2I((cx + 8192.0) / 32.0) - 12
    local integer ty = R2I((cy + 8192.0) / 32.0) + 12
    local integer tx
    local string s
    loop
        exitwhen ty < R2I((cy + 8192.0) / 32.0) - 12
        set s = "PR " + scene + " y=" + I2S(ty * 32 - 8192) + " "
        set tx = tx0
        loop
            exitwhen tx > tx0 + 23
            if IsPointBlighted(tx * 32.0 - 8192.0 + 16.0, ty * 32.0 - 8192.0 + 16.0) then
                set s = s + "1"
            else
                set s = s + "0"
            endif
            set tx = tx + 1
        endloop
        call Preload(s)
        set ty = ty - 1
    endloop
endfunction

function Make takes integer id, real x, real y returns nothing
    local unit u = CreateUnit(Player(0), id, x, y, 270.0)
    call Preload("PR made " + I2S(id) + " " + R2S(GetUnitX(u)) + "," + R2S(GetUnitY(u)))
    call RemoveUnit(u)
    set u = null
endfunction

function Later takes nothing returns nothing
    call Make('hlum', 2080.0, 2080.0)
    call Grid("later", 2080.0, 2080.0)
    call Make('hhou', 1536.0, -2080.0)
    call Grid("living", 1536.0, -2080.0)
    call CreateUnit(Player(0), 'hhou', 1024.0, -1568.0, 270.0)
endfunction

function Latest takes nothing returns nothing
    call Grid("living-kept", 1024.0, -1568.0)
endfunction

function Done takes nothing returns nothing
    call PreloadGenEnd("create-dispel-grid.txt")
endfunction

function Start takes nothing returns nothing
    call Make('uzig', 1056.0, 1056.0)
    call Grid("zig", 1056.0, 1056.0)
    call Make('hlum', 1056.0, 1056.0)
    call Grid("mill", 1056.0, 1056.0)
    call SetBlight(Player(0), -1056.0, -1056.0, 640.0, true)
    call Make('hlum', -1056.0, -1056.0)
    call Grid("disc", -1056.0, -1056.0)
    call SetBlightPoint(Player(0), -1024.0, 1024.0, true)
    call Grid("point-before", -1024.0, 1024.0)
    call Make('hlum', -1056.0, 1056.0)
    call Grid("point", -1024.0, 1024.0)
    call SetBlight(Player(0), 1056.0, -1056.0, 640.0, true)
    call Make('htow', 1056.0, -1056.0)
    call Grid("hall", 1056.0, -1056.0)
    call SetBlight(Player(0), -2080.0, 2080.0, 640.0, true)
    call SetBlight(Player(0), -2080.0, 2080.0, 64.0, false)
    call Grid("off-64", -2080.0, 2080.0)
    call SetBlight(Player(0), 0.0, 2600.0, 640.0, true)
    call SetBlight(Player(0), 0.0, 2600.0, 192.0, false)
    call Grid("off-192", 0.0, 2600.0)
    call SetBlight(Player(0), -2080.0, -2600.0, 640.0, true)
    call SetBlightPoint(Player(0), -2080.0, -2600.0, false)
    call Grid("point-off", -2080.0, -2600.0)
    call Make('uzig', 2080.0, 2080.0)
    call CreateUnit(Player(0), 'uzig', 1024.0, -2080.0, 270.0)
    call TimerStart(CreateTimer(), 1.5, false, function Later)
    call TimerStart(CreateTimer(), 3.5, false, function Latest)
    call TimerStart(CreateTimer(), 4.0, false, function Done)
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
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction

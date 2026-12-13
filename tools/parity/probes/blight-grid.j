//===========================================================================
// PROBE (issue #932): which tiles SetBlight and SetBlightPoint blight round a terrain corner. On a flat map, at two
// corners A (-512, -1024) and B (1536, 1024), one call at a time, each cleared with SetBlight(.., 2400, false) before
// the next. The cases: SetBlight radii 0 to 1200 at the corner, SetBlightPoint at the corner and off it, and a few
// radii off the corner. After each call 24 rows "PG <site> <case> y=<t> <bits>" read IsPointBlighted at the tile
// centres (C + 64 + 128 t) for t = 11 down to -12 (rows) and -12 to 11 (bits), 1 for blighted; <case> is
// "r=<radius>" or "p" (SetBlightPoint), then "@<dx>,<dy>" when the call's point is off C. Writes blight-grid.txt.
// Packed into a flat map as blight-raster.j is (docs/games/warcraft-3/blight.md#measured-in-1292).
//===========================================================================
globals
    integer step = 0
    integer cases = 0
    real array rad
    real array ox
    real array oy
    boolean array point
endglobals

function Row takes real cx, real y returns string
    local string s = ""
    local integer i = 0
    loop
        exitwhen i >= 24
        if IsPointBlighted(cx - 1472.0 + 128.0 * i, y) then
            set s = s + "1"
        else
            set s = s + "0"
        endif
        set i = i + 1
    endloop
    return s
endfunction

function Grid takes string site, string what, real cx, real cy returns nothing
    local integer t = 11
    loop
        exitwhen t < -12
        call Preload("PG " + site + " " + what + " y=" + I2S(t) + " " + Row(cx, cy + 64.0 + 128.0 * t))
        set t = t - 1
    endloop
endfunction

function Case takes real r, real dx, real dy, boolean p returns nothing
    set rad[cases] = r
    set ox[cases] = dx
    set oy[cases] = dy
    set point[cases] = p
    set cases = cases + 1
endfunction

function Step takes nothing returns nothing
    local integer i = step / 2
    local real cx = -512.0
    local real cy = -1024.0
    local string site = "A"
    local string what
    if i >= cases then
        call PauseTimer(GetExpiredTimer())
        call PreloadGenEnd("blight-grid.txt")
        return
    endif
    if ModuloInteger(step, 2) == 1 then
        set cx = 1536.0
        set cy = 1024.0
        set site = "B"
    endif
    if point[i] then
        set what = "p"
        call SetBlightPoint(Player(0), cx + ox[i], cy + oy[i], true)
    else
        set what = "r=" + I2S(R2I(rad[i]))
        call SetBlight(Player(0), cx + ox[i], cy + oy[i], rad[i], true)
    endif
    if ox[i] != 0.0 or oy[i] != 0.0 then
        set what = what + "@" + I2S(R2I(ox[i])) + "," + I2S(R2I(oy[i]))
    endif
    call Grid(site, what, cx, cy)
    call SetBlight(Player(0), cx, cy, 2400.0, false)
    set step = step + 1
endfunction

function main takes nothing returns nothing
    local integer i = 0
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    set rad[0] = 0.0
    set rad[1] = 128.0
    set rad[2] = 160.0
    set rad[3] = 191.0
    set rad[4] = 193.0
    set rad[5] = 224.0
    set rad[6] = 256.0
    set rad[7] = 288.0
    set rad[8] = 319.0
    set rad[9] = 321.0
    set rad[10] = 384.0
    set rad[11] = 448.0
    set rad[12] = 512.0
    set rad[13] = 576.0
    set rad[14] = 640.0
    set rad[15] = 704.0
    set rad[16] = 768.0
    set rad[17] = 832.0
    set rad[18] = 896.0
    set rad[19] = 960.0
    set rad[20] = 1024.0
    set rad[21] = 1100.0
    set rad[22] = 1200.0
    loop
        exitwhen i > 22
        call Case(rad[i], 0.0, 0.0, false)
        set i = i + 1
    endloop
    call Case(0.0, 0.0, 0.0, true)
    call Case(0.0, 64.0, 64.0, true)
    call Case(0.0, -64.0, -64.0, true)
    call Case(0.0, 32.0, -32.0, true)
    call Case(0.0, -96.0, 96.0, true)
    call Case(192.0, -64.0, 64.0, false)
    call Case(512.0, 64.0, 64.0, false)
    call Case(512.0, -64.0, -64.0, false)
    call Case(768.0, 32.0, -32.0, false)
    call Case(768.0, -96.0, 96.0, false)
    call TimerStart(CreateTimer(), 0.1, true, function Step)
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

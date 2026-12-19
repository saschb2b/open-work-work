//===========================================================================
// PROBE (#3092): which ground corners Blight turns to dirt, round it as well as under it, and when. Single corners are
// blighted with SetBlightPoint, 7 corners apart, on places of the map whose 49 corners hold other ground; then discs.
//   PROBE ground <the types of ground the sites had before>
//   PROBE tile <type at the middle of the first site that turned>
//   PROBE when <seconds after SetBlightPoint> <corners of the first 8 sites turned so far>
//   PROBE one <site>: <dx>,<dy> ...            the corners that turned within 1 s of one blighted corner
//   PROBE again <site>: <dx>,<dy> ...          what SetBlightPoint on the same corner turns besides, 1 s later
//   PROBE gone <site>: <dx>,<dy> ...           what clearing and laying it once more turns besides
// globals
//     real array bg_x
//     real array bg_y
//     integer bg_n = 0
//     integer array bg_type
//     integer array bg_was
//     integer array bg_seen
//     integer bg_seens = 0
//     integer bg_step = 0
//     integer bg_tick = 0
//     real bg_row = 0.0
//     string bg_table = "0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[/]^_`abcdefghijklmnopqrstuvwxyz"
// endglobals
//===========================================================================
function BG_Code takes integer id returns string
    local string s = ""
    local integer c
    loop
        exitwhen id <= 0
        set c = ModuloInteger(id, 256) - 48
        set s = SubString(bg_table, c, c + 1) + s
        set id = id / 256
    endloop
    return s
endfunction

function BG_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

// Remembers the ground of a site, or tells the corners that changed since and remembers them anew.
function BG_Look takes integer site, string what returns integer
    local integer i = 0
    local integer n = 0
    local integer id
    local string s = ""
    loop
        exitwhen i == 49
        set id = GetTerrainType(bg_x[site] + 128.0 * (ModuloInteger(i, 7) - 3), bg_y[site] + 128.0 * (i / 7 - 3))
        if what != "" and id != bg_type[site * 49 + i] then
            set s = s + " " + I2S(ModuloInteger(i, 7) - 3) + "," + I2S(i / 7 - 3)
            set n = n + 1
        endif
        if what != "when" then
            set bg_type[site * 49 + i] = id
        endif
        set i = i + 1
    endloop
    if what != "" and what != "when" then
        call Preload("PROBE " + what + " " + I2S(site) + ":" + s)
    endif
    return n
endfunction

// Every type of ground once, in the order it is met.
function BG_Types takes nothing returns nothing
    local integer i = 0
    local integer k
    local string s = "PROBE ground"
    loop
        exitwhen i == bg_n * 49
        set k = 0
        loop
            exitwhen k == bg_seens or bg_seen[k] == bg_type[i]
            set k = k + 1
        endloop
        if k == bg_seens then
            set bg_seen[k] = bg_type[i]
            set bg_seens = bg_seens + 1
            set s = s + " " + BG_Code(bg_type[i])
        endif
        set i = i + 1
    endloop
    call Preload(s)
endfunction

function BG_All takes string what returns nothing
    local integer i = 0
    loop
        exitwhen i == bg_n
        call BG_Look(i, what)
        set i = i + 1
    endloop
endfunction

function BG_Lay takes boolean on returns nothing
    local integer i = 0
    loop
        exitwhen i == bg_n
        call SetBlightLoc(Player(0), Location(bg_x[i], bg_y[i]), 64.0, on)
        set i = i + 1
    endloop
endfunction

function BG_Step takes nothing returns nothing
    set bg_step = bg_step + 1
    if bg_step == 1 then
        call BG_All("one")
        set bg_tick = 0
        loop
            exitwhen bg_tick == bg_n - 1 or GetTerrainType(bg_x[bg_tick], bg_y[bg_tick]) != bg_was[bg_tick]
            set bg_tick = bg_tick + 1
        endloop
        call Preload("PROBE tile " + BG_Code(GetTerrainType(bg_x[bg_tick], bg_y[bg_tick])))
        call BG_Lay(true)
    elseif bg_step == 2 then
        call BG_All("again")
        call BG_Lay(false)
        call BG_Lay(true)
    elseif bg_step == 3 then
        call BG_All("gone")
        call BG_Lay(false)
    elseif bg_step == 4 then
        call BG_Lay(true)
    elseif bg_step == 5 then
        call BG_All("later")
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("blight-ground.txt")
    endif
endfunction

function BG_Watch takes nothing returns nothing
    local integer i = 0
    local integer n = 0
    loop
        exitwhen i == 8 or i == bg_n
        set n = n + BG_Look(i, "when")
        set i = i + 1
    endloop
    call Preload("PROBE when " + R2SW(0.02 * bg_tick, 1, 2) + " " + I2S(n))
    set bg_tick = bg_tick + 1
    if bg_tick == 30 then
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function BG_Free takes real x, real y returns boolean
    local integer i = 0
    local real u
    local real v
    loop
        exitwhen i == 49
        set u = x + 128.0 * (ModuloInteger(i, 7) - 3)
        set v = y + 128.0 * (i / 7 - 3)
        if GetTerrainCliffLevel(u, v) != GetTerrainCliffLevel(x, y) or IsPointBlighted(u, v) or IsTerrainPathable(u, v, PATHING_TYPE_WALKABILITY) and IsTerrainPathable(u, v, PATHING_TYPE_FLYABILITY) then
            return false
        endif
        set i = i + 1
    endloop
    return true
endfunction

// The sites of one row, in a thread of its own for the sake of the operation limit.
function BG_Row takes nothing returns nothing
    local real x = I2R(R2I(GetRectMinX(bj_mapInitialPlayableArea) / 128.0)) * 128.0 + 512.0
    loop
        exitwhen x > GetRectMaxX(bj_mapInitialPlayableArea) - 512.0 or bg_n == 60
        if BG_Free(x, bg_row) then
            set bg_x[bg_n] = x
            set bg_y[bg_n] = bg_row
            set bg_was[bg_n] = GetTerrainType(x, bg_row)
            call BG_Look(bg_n, "")
            set bg_n = bg_n + 1
        endif
        set x = x + 896.0
    endloop
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function BG_Remove)
    call DestroyGroup(g)
    set bg_row = I2R(R2I(GetRectMinY(bj_mapInitialPlayableArea) / 128.0)) * 128.0 + 512.0
    loop
        exitwhen bg_row > GetRectMaxY(bj_mapInitialPlayableArea) - 512.0
        call ExecuteFunc("BG_Row")
        set bg_row = bg_row + 896.0
    endloop
    call Preload("PROBE sites " + I2S(bg_n))
    call ExecuteFunc("BG_Types")
    call BG_Lay(true)
    call BG_Watch()
    call TimerStart(CreateTimer(), 0.02, true, function BG_Watch)
    call TimerStart(CreateTimer(), 1.0, true, function BG_Step)
endfunction

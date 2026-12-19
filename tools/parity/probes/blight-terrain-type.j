//===========================================================================
// PROBE (#3092): what ground Blight leaves. GetTerrainType and GetTerrainVariance of the 13x9 terrain corners round
// Player 0's start location on the stock map, north row first, as <tile><variance> with "*" behind a corner that
// IsPointBlighted: before; in the frame of SetBlight(true) with radius 400 and 1 s later; in the frame of
// SetBlight(false) and 1 s later; after SetBlightPoint on and off 4 corners west; after a Ziggurat stood 3 s there and
// was removed, and after a Town Hall (Blight Dispel) stood 3 s in its place.
//   PROBE <when> <row>: <corner> ...
// globals
//     real bt_x = 0.0
//     real bt_y = 0.0
//     integer bt_step = 0
//     unit bt_unit = null
//     string bt_table = "0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[/]^_`abcdefghijklmnopqrstuvwxyz"
// endglobals
//===========================================================================
function BT_Code takes integer id returns string
    local string s = ""
    local integer c
    loop
        exitwhen id <= 0
        set c = ModuloInteger(id, 256) - 48
        set s = SubString(bt_table, c, c + 1) + s
        set id = id / 256
    endloop
    return s
endfunction

function BT_Grid takes string when returns nothing
    local integer j = 4
    local integer i
    local real x
    local real y
    local string s
    loop
        exitwhen j < -4
        set s = "PROBE " + when + " " + I2S(j) + ":"
        set i = -6
        loop
            exitwhen i > 6
            set x = bt_x + 128.0 * i
            set y = bt_y + 128.0 * j
            set s = s + " " + BT_Code(GetTerrainType(x, y)) + I2S(GetTerrainVariance(x, y))
            if IsPointBlighted(x, y) then
                set s = s + "*"
            endif
            set i = i + 1
        endloop
        call Preload(s)
        set j = j - 1
    endloop
endfunction

function BT_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function BT_Step takes nothing returns nothing
    set bt_step = bt_step + 1
    if bt_step == 1 then
        call BT_Grid("before")
        call SetBlight(Player(0), bt_x, bt_y, 400.0, true)
        call BT_Grid("laid")
    elseif bt_step == 2 then
        call BT_Grid("laid-later")
        call SetBlight(Player(0), bt_x, bt_y, 400.0, false)
        call BT_Grid("cleared")
    elseif bt_step == 3 then
        call BT_Grid("cleared-later")
        call SetBlightPoint(Player(0), bt_x - 512.0, bt_y + 512.0, true)
        call BT_Grid("point")
        call SetBlightPoint(Player(0), bt_x - 512.0, bt_y + 512.0, false)
        call BT_Grid("point-cleared")
        set bt_unit = CreateUnit(Player(0), 'uzig', bt_x, bt_y, 270.0)
    elseif bt_step == 6 then
        call BT_Grid("ziggurat")
        call RemoveUnit(bt_unit)
        set bt_unit = CreateUnit(Player(0), 'htow', bt_x, bt_y, 270.0)
    elseif bt_step == 9 then
        call BT_Grid("town-hall")
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("blight-terrain-type.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function BT_Remove)
    call DestroyGroup(g)
    set bt_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set bt_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    call Preload("PROBE at " + R2S(bt_x) + " " + R2S(bt_y))
    call TimerStart(CreateTimer(), 1.0, true, function BT_Step)
endfunction
